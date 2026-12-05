#pragma once

#include "CircuitConstants.h"

namespace fgc::dsp
{

/**
 * Gray-box model of the Forest Green Compressor optical feedback sidechain:
 * - Q4 (BC550C) concertina phase splitter + C10/C11 (100nF) AC coupling HPF
 * - D1/D2 (1N914) + Q2/Q3 (BC550C) + R16/R17 (110R) full-wave current rectifier
 * - IC2 (78L05) +5V regulated LED rail with R23 (285R) & D3 (5mm Red LED)
 * - C13 (22uF) reservoir + CdS LDR dual-state photoconductive memory (program-dependent
 *   attack and smooth two-stage logarithmic release)
 */
class OpticalSidechain
{
public:
    void prepare (double newSampleRate) noexcept
    {
        sampleRate = (newSampleRate > 1000.0) ? newSampleRate : 44100.0;
        scHpfG = calcTptG (CircuitConstants::kSidechainHpfHz, sampleRate);
        slowChargeCoeff = calcOnePoleCoeff (0.095f, sampleRate);
        reset();
    }

    void reset() noexcept
    {
        scHpfState    = 0.0f;
        fastCarrier   = 0.0f;
        slowTrapState = 0.0f;
    }

    /**
     * Advances the optical sidechain by one sample from the feedback tap (IC1 output)
     * and returns the instantaneous CdS LDR resistance in Ohms.
     *
     * @param feedbackSignal  Post-IC1 signal (stereo-linked energy or mono sample)
     * @param comprNorm       Normalized COMPR. knob [0.0, 1.0]
     * @param modeNorm        Normalized SUST./COMP. knob [0.0 = SUST., 1.0 = COMP.]
     */
    [[nodiscard]] float processSample (float feedbackSignal, float comprNorm, float modeNorm) noexcept
    {
        const float cleanIn = sanitizeSample (feedbackSignal, 8.0f);

        // 1. C10/C11 (100nF) sidechain high-pass coupling into Q4/Q2/Q3 rectifier
        // Prevents low-E bass fundamentals from causing intermodulation or pumping.
        const float v  = (cleanIn - scHpfState) * scHpfG;
        const float lp = v + scHpfState;
        scHpfState     = sanitizeSample (lp + v, 8.0f);
        const float scFiltered = cleanIn - lp;

        // 2. Drive sensitivity shaped by COMPR. (A500K) and SUST./COMP. mode
        // SUST. mode (modeNorm -> 0) lowers threshold / boosts low-level sensitivity.
        const float sustainFactor = 1.0f - std::clamp (modeNorm, 0.0f, 1.0f);
        const float driveGain = (0.35f + 3.45f * comprNorm) * (1.0f + 0.85f * sustainFactor);
        const float rectAbs = std::abs (scFiltered) * driveGain;

        // 3. 1N914 + BC550C + Red LED forward conduction knee & +5V (78L05) current ceiling
        constexpr float kneeThreshold = 0.075f;
        float ledDrive = 0.0f;
        if (rectAbs > kneeThreshold * 0.35f)
        {
            const float excess = std::max (0.0f, rectAbs - kneeThreshold * 0.35f);
            // Smooth quadratic-to-linear diode turn-on transition
            const float softRect = (excess * excess) / (excess + kneeThreshold);
            // Regulated VC (+5V) + R23 current ceiling prevents harsh brickwall slamming
            ledDrive = softRect / std::sqrt (1.0f + 0.28f * softRect * softRect);
        }

        // 4. Program-dependent Attack & Two-Stage Logarithmic CdS LDR Release
        // Stronger transients above current carrier state charge C13 (22uF) faster via 110R emitters.
        if (ledDrive > fastCarrier)
        {
            const float delta = ledDrive - fastCarrier;
            const float programAccel = std::clamp (delta * 1.85f, 0.0f, 1.0f);

            // COMP. mode preserves crisp pick attack (2.8ms..17ms); SUST. mode catches faster (1.6ms..9ms)
            const float slowAttackSec = 0.0090f + 0.0080f * modeNorm;
            const float fastAttackSec = 0.0016f + 0.0012f * modeNorm;
            const float dynamicAttackSec = slowAttackSec + (fastAttackSec - slowAttackSec) * programAccel;

            const float attackCoeff = calcOnePoleCoeff (dynamicAttackSec, sampleRate);
            fastCarrier += attackCoeff * (ledDrive - fastCarrier);
        }
        else
        {
            // Stage 1 primary optical release (~68ms in COMP., ~115ms in SUST.)
            const float primaryRelSec = 0.115f - 0.047f * modeNorm;
            const float primaryRelCoeff = calcOnePoleCoeff (primaryRelSec, sampleRate);
            fastCarrier += primaryRelCoeff * (ledDrive - fastCarrier);
        }

        // Stage 2 deep CdS trap memory + R19 (47K) / SUSTAIN (C12/R26) hold tail
        if (fastCarrier > slowTrapState)
        {
            slowTrapState += slowChargeCoeff * (fastCarrier - slowTrapState);
        }
        else
        {
            // Slow logarithmic memory recovery (~400ms in COMP., ~880ms in SUST.)
            const float tailRelSec = 0.880f - 0.480f * modeNorm;
            const float tailRelCoeff = calcOnePoleCoeff (tailRelSec, sampleRate);
            slowTrapState += tailRelCoeff * (fastCarrier - slowTrapState);
        }

        fastCarrier   = sanitizeSample (std::max (0.0f, fastCarrier), 8.0f);
        slowTrapState = sanitizeSample (std::max (0.0f, slowTrapState), 8.0f);

        // Program-dependent memory blend: sustained compression smoothly weights the slow tail
        const float memoryWeight = std::clamp (0.26f + 0.28f * sustainFactor + 0.22f * slowTrapState, 0.22f, 0.72f);
        const float effectiveIllum = std::max (fastCarrier, (1.0f - memoryWeight) * fastCarrier + memoryWeight * slowTrapState);

        // 5. CdS Photoconductance power law (gamma ~ 0.86): maps LED illumination to LDR Ohms
        const float shapedIllum = std::pow (effectiveIllum + 1.0e-7f, 0.86f);
        constexpr float gDark = 1.0f / CircuitConstants::kLdrDarkOhm;
        constexpr float gMax  = 1.0f / CircuitConstants::kLdrMinIlluminatedOhm;
        const float normIllum = shapedIllum / (0.42f + shapedIllum);
        const float conductance = gDark + (gMax - gDark) * normIllum;

        return 1.0f / std::max (conductance, gDark);
    }

private:
    double sampleRate       = 44100.0;
    float  scHpfG           = 0.01f;
    float  slowChargeCoeff  = 0.001f;

    float  scHpfState       = 0.0f;
    float  fastCarrier      = 0.0f;
    float  slowTrapState    = 0.0f;
};

} // namespace fgc::dsp
