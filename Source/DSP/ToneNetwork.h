#pragma once

#include <cmath>
#include "CircuitConstants.h"

namespace fgc::dsp
{

/**
 * Passive RC Tone & Sustain Frequency-Shaping Network:
 * 1. SUSTAIN C12/R26 + Q1 (2SK170) source RC branch: adds subtle upper-mid attack sheen
 *    and harmonic clarity (~1.75 kHz) when blended toward SUST. mode.
 * 2. TONE 20KA network (C9=100nF + R12=5K6 / R18=5K6 + C8=22uF): phase-coherent 1st-order
 *    TPT tilt/shelf equalizer centered at 960 Hz for smooth warm-to-bright voicing without
 *    harshness or modulation artifacts.
 */
class ToneNetwork
{
public:
    void prepare (double sampleRate) noexcept
    {
        sustainShelfG = calcTptG (CircuitConstants::kSustainBrillianceHz, sampleRate);
        tonePivotG    = calcTptG (CircuitConstants::kTonePivotHz, sampleRate);
        reset();
    }

    void reset() noexcept
    {
        sustainLpState = 0.0f;
        toneLpState    = 0.0f;
    }

    /**
     * Processes one sample through the Sustain brilliance branch and Tone 20KA tilt EQ.
     *
     * @param input     Input sample
     * @param toneNorm  Normalized TONE knob [0.0 = Dark/Warm, 0.5 = Flat, 1.0 = Bright/Chime]
     * @param modeNorm  Normalized SUST./COMP. knob [0.0 = SUST., 1.0 = COMP.]
     */
    [[nodiscard]] float processSample (float input, float toneNorm, float modeNorm) noexcept
    {
        const float x = sanitizeSample (input, 8.0f);

        // 1. SUSTAIN mode upper-mid/treble articulation sheen (C12/C15 + Q1 source RC network)
        const float sustainBlend = 1.0f - std::clamp (modeNorm, 0.0f, 1.0f);
        const float sv  = (x - sustainLpState) * sustainShelfG;
        const float slp = sv + sustainLpState;
        sustainLpState  = sanitizeSample (slp + sv, 8.0f);
        const float shp = x - slp;

        // Up to +2.3 dB (~1.30x) upper-harmonic articulation lift in full SUST. mode
        const float sustainGainHi = 1.0f + 0.30f * sustainBlend;
        const float postSustain   = slp + sustainGainHi * shp;

        // 2. TONE 20KA dual-action tilt/shelf EQ around 960 Hz
        const float tv  = (postSustain - toneLpState) * tonePivotG;
        const float tlp = tv + toneLpState;
        toneLpState     = sanitizeSample (tlp + tv, 8.0f);
        const float thp = postSustain - tlp;

        // Bipolar tilt [-1.0, +1.0]: 0.0 at noon is 100% flat (tlp + thp == postSustain)
        const float tilt = (std::clamp (toneNorm, 0.0f, 1.0f) - 0.5f) * 2.0f;

        // High shelf +/-6.0 dB, paired with gentle complementary low-mid balance (-/+1.6 dB)
        // matching the dual-gang TONE 20KA C9/R12 + C8 interaction
        const float highGain = std::pow (10.0f, (6.0f * tilt) / 20.0f);
        const float lowGain  = std::pow (10.0f, (-1.6f * tilt) / 20.0f);

        return sanitizeSample (lowGain * tlp + highGain * thp, 8.0f);
    }

private:
    float sustainShelfG  = 0.05f;
    float tonePivotG     = 0.03f;

    float sustainLpState = 0.0f;
    float toneLpState    = 0.0f;
};

} // namespace fgc::dsp
