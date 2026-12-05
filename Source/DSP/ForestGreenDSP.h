#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

#include "AnalogColoration.h"
#include "CircuitConstants.h"
#include "OpticalSidechain.h"
#include "ToneNetwork.h"

namespace fgc::dsp
{

/**
 * Complete Stereo/Mono Circuit-Informed Gray-Box DSP Engine for the
 * Forest Green Compressor:
 * - Zero dynamic memory allocations & zero locks in processBlock
 * - Phase-aligned clickless hard-bypass crossfade matching 4x oversampler latency
 * - SmoothedValue transitions on all parameters (eliminates zipper noise)
 * - IEEE-754 NaN/Inf/denormal protection at input, feedback loop, and output
 */
class ForestGreenDSP
{
public:
    static constexpr size_t kMaxChannels   = 2;
    static constexpr int    kMaxSubBlock   = 512;
    static constexpr size_t kDelayRingMask = 31; // 32-sample power-of-2 ring buffer for latency alignment

    void prepare (double newSampleRate, int maxBlockSize)
    {
        sampleRate = (newSampleRate > 1000.0) ? newSampleRate : 44100.0;

        inputHpfG = calcTptG (CircuitConstants::kInputSubsonicCutoffHz, sampleRate);
        inputLpfG = calcTptG (CircuitConstants::kInputRfRollOffHz, sampleRate);

        opticalSidechain.prepare (sampleRate);
        analogColoration.prepare (sampleRate, std::min (std::max (maxBlockSize, 64), kMaxSubBlock));

        for (auto& tn : toneNetworks)
            tn.prepare (sampleRate);

        // Configure parameter smoothers (15 ms for knobs, 6 ms for clickless footswitch bypass)
        levelSmoothed.reset (sampleRate, 0.015);
        comprSmoothed.reset (sampleRate, 0.015);
        toneSmoothed.reset  (sampleRate, 0.015);
        modeSmoothed.reset  (sampleRate, 0.015);
        activeMixSmoothed.reset (sampleRate, 0.006);

        reset();
    }

    void reset() noexcept
    {
        opticalSidechain.reset();
        analogColoration.reset();

        for (auto& tn : toneNetworks)
            tn.reset();

        inputHpfState.fill (0.0f);
        inputLpfState.fill (0.0f);
        feedbackPrevSample = 0.0f;

        for (auto& ring : dryLatencyRing)
            ring.fill (0.0f);
        dryWritePos = 0;

        lastGainReductionDb = 0.0f;
    }

    [[nodiscard]] int getLatencySamples() const noexcept
    {
        return std::clamp (analogColoration.getLatencySamples(), 0, static_cast<int> (kDelayRingMask));
    }

    void setTargetParameters (float levelNorm,
                              float comprNorm,
                              float toneNorm,
                              float modeNorm,
                              bool  isBypassed,
                              bool  forceImmediate = false) noexcept
    {
        const float lvl = std::clamp (levelNorm, 0.0f, 1.0f);
        const float cmp = std::clamp (comprNorm, 0.0f, 1.0f);
        const float ton = std::clamp (toneNorm,  0.0f, 1.0f);
        const float mod = std::clamp (modeNorm,  0.0f, 1.0f);
        const float act = isBypassed ? 0.0f : 1.0f;

        if (forceImmediate)
        {
            levelSmoothed.setCurrentAndTargetValue (lvl);
            comprSmoothed.setCurrentAndTargetValue (cmp);
            toneSmoothed.setCurrentAndTargetValue  (ton);
            modeSmoothed.setCurrentAndTargetValue  (mod);
            activeMixSmoothed.setCurrentAndTargetValue (act);
        }
        else
        {
            levelSmoothed.setTargetValue (lvl);
            comprSmoothed.setTargetValue (cmp);
            toneSmoothed.setTargetValue  (ton);
            modeSmoothed.setTargetValue  (mod);
            activeMixSmoothed.setTargetValue (act);
        }
    }

    /**
     * Processes audio in fixed-size sub-blocks so scratch buffers never allocate
     * even if a host passes an unexpectedly large buffer size.
     */
    void process (juce::AudioBuffer<float>& buffer) noexcept
    {
        const int numChannels = std::min (buffer.getNumChannels(), static_cast<int> (kMaxChannels));
        const int totalSamples = buffer.getNumSamples();

        if (numChannels <= 0 || totalSamples <= 0)
            return;

        int offset = 0;
        while (offset < totalSamples)
        {
            const int subSamples = std::min (kMaxSubBlock, totalSamples - offset);
            processSubBlock (buffer, offset, subSamples, numChannels);
            offset += subSamples;
        }
    }

    [[nodiscard]] float getCurrentGainReductionDb() const noexcept
    {
        return lastGainReductionDb;
    }

private:
    void processSubBlock (juce::AudioBuffer<float>& buffer,
                          int startSample,
                          int numSamples,
                          int numChannels) noexcept
    {
        const int latency = getLatencySamples();
        float peakGrDbInBlock = 0.0f;
        float avgHarmonicDrive = 0.0f;

        std::array<float*, kMaxChannels> chPtrs { nullptr, nullptr };
        for (int ch = 0; ch < numChannels; ++ch)
            chPtrs[static_cast<size_t> (ch)] = buffer.getWritePointer (ch, startSample);

        // Stage A: Per-sample Input Conditioning + AD797/LDR Feedback Optical Compression + Tone Network
        for (int i = 0; i < numSamples; ++i)
        {
            const float levelNorm = levelSmoothed.getNextValue();
            const float comprNorm = comprSmoothed.getNextValue();
            const float toneNorm  = toneSmoothed.getNextValue();
            const float modeNorm  = modeSmoothed.getNextValue();
            const float activeMix = activeMixSmoothed.getNextValue();

            scratchLevel[static_cast<size_t> (i)]     = levelNorm;
            scratchActiveMix[static_cast<size_t> (i)] = activeMix;
            avgHarmonicDrive += comprNorm;

            // Advance optical sidechain from previous sample's IC1 output (1-sample feedback loop)
            const float rLdrOhm = opticalSidechain.processSample (feedbackPrevSample, comprNorm, modeNorm);

            // COMP A500K audio-taper pot resistance in parallel with CdS LDR
            const float audioTaper = std::pow (comprNorm, 1.85f);
            const float rPotCeiling = CircuitConstants::kR7MinFeedbackOhm
                                    + audioTaper * CircuitConstants::kCompPotMaxOhm;

            const float rFeedbackDark = (CircuitConstants::kLdrDarkOhm * rPotCeiling)
                                      / (CircuitConstants::kLdrDarkOhm + rPotCeiling);
            const float rFeedbackNow  = (rLdrOhm * rPotCeiling)
                                      / (rLdrOhm + rPotCeiling);

            // Closed-loop non-inverting gain ratio of IC1 (AD797): G = 1 + R_fb / R_shunt
            const float quiescentGain = 1.0f + (rFeedbackDark / CircuitConstants::kR8ShuntRefOhm);
            const float instantGain   = 1.0f + (rFeedbackNow  / CircuitConstants::kR8ShuntRefOhm);
            const float compGainRatio = std::clamp (instantGain / std::max (quiescentGain, 1.0f), 0.05f, 1.0f);

            const float grDb = -20.0f * std::log10 (std::max (compGainRatio, 1.0e-4f));
            if (grDb > peakGrDbInBlock)
                peakGrDbInBlock = grDb;

            // Natural circuit makeup lift as COMPR. & SUST. increase quiescent sensitivity
            const float sustainFactor = 1.0f - modeNorm;
            const float autoMakeupDb  = comprNorm * (4.8f + 4.2f * sustainFactor);
            const float autoMakeupLin = std::pow (10.0f, autoMakeupDb / 20.0f);

            // Parallel Q1 (2SK170) uncompressed attack/articulation feedthrough into node A
            // Stronger in COMP. mode for punchy pick transient snap; smoother in SUST. mode
            const float parallelDryFeed = 0.04f + 0.14f * modeNorm * comprNorm;

            float linkedIc1Out = 0.0f;

            for (int ch = 0; ch < numChannels; ++ch)
            {
                const auto chIdx = static_cast<size_t> (ch);
                const float rawIn = sanitizeSample (chPtrs[chIdx][i]);

                // Store latency-aligned clean dry signal for phase-coherent bypass crossfading
                dryLatencyRing[chIdx][dryWritePos] = rawIn;
                const size_t readPos = (dryWritePos + kDelayRingMask + 1u - static_cast<size_t> (latency)) & kDelayRingMask;
                scratchAlignedDry[chIdx][static_cast<size_t> (i)] = dryLatencyRing[chIdx][readPos];

                // C17/C1 subsonic high-pass + R3/C3 ultrasonic conditioning
                const float hv  = (rawIn - inputHpfState[chIdx]) * inputHpfG;
                const float hlp = hv + inputHpfState[chIdx];
                inputHpfState[chIdx] = sanitizeSample (hlp + hv, 8.0f);
                const float subBlocked = rawIn - hlp;

                const float lv  = (subBlocked - inputLpfState[chIdx]) * inputLpfG;
                const float llp = lv + inputLpfState[chIdx];
                inputLpfState[chIdx] = sanitizeSample (llp + lv, 8.0f);

                // IC1 (AD797) optical gain cell output (feeds both sidechain and VOL/TONE network)
                const float ic1Compressed = llp * compGainRatio * autoMakeupLin;
                linkedIc1Out += std::abs (ic1Compressed);

                // Summing node A (IC1 compressed path + Q1 2SK170 parallel articulation path)
                const float nodeASum = ic1Compressed * (1.0f - parallelDryFeed) + llp * parallelDryFeed;

                // TONE 20KA & SUSTAIN C12/R26 passive RC tilt/shelf shaping
                chPtrs[chIdx][i] = toneNetworks[chIdx].processSample (nodeASum, toneNorm, modeNorm);
            }

            // Stereo-linked feedback tap back into Q4 concertina phase splitter
            feedbackPrevSample = sanitizeSample (linkedIc1Out / static_cast<float> (numChannels), 8.0f);
            dryWritePos = (dryWritePos + 1u) & kDelayRingMask;
        }

        avgHarmonicDrive /= static_cast<float> (numSamples);

        // Stage B: 4x Oversampled 2SK170 JFET + BC560C BJT Analog Coloration & Soft Clipping
        juce::dsp::AudioBlock<float> fullBlock (buffer);
        auto subBlock = fullBlock.getSubsetChannelBlock (0, static_cast<size_t> (numChannels))
                                 .getSubBlock (static_cast<size_t> (startSample),
                                               static_cast<size_t> (numSamples));
        analogColoration.processBlock (subBlock, avgHarmonicDrive);

        // Stage C: VOL B50K Output Level + Clickless Phase-Aligned Hard Bypass + Safety Guard
        for (int i = 0; i < numSamples; ++i)
        {
            const auto sIdx = static_cast<size_t> (i);
            const float lvlNorm   = scratchLevel[sIdx];
            const float activeMix = scratchActiveMix[sIdx];

            // VOL B50K taper: 0.0 -> silent (-inf), 0.5 (noon) -> 0 dB unity, 1.0 -> +18 dB boost
            float makeupGain = 0.0f;
            if (lvlNorm > 0.0005f)
            {
                if (lvlNorm <= 0.5f)
                {
                    // Smooth perceptual taper from silence up to 0 dB unity at 12 o'clock
                    const float t = lvlNorm * 2.0f;
                    makeupGain = t * t;
                }
                else
                {
                    // 12 o'clock (0.5) to full CW (1.0): 0 dB to +18 dB clean/warm boost
                    const float boostDb = (lvlNorm - 0.5f) * 2.0f * 18.0f;
                    makeupGain = std::pow (10.0f, boostDb / 20.0f);
                }
            }

            for (int ch = 0; ch < numChannels; ++ch)
            {
                const auto chIdx = static_cast<size_t> (ch);
                const float wetSample = chPtrs[chIdx][i] * makeupGain;
                const float drySample = scratchAlignedDry[chIdx][sIdx];

                const float blended = drySample + activeMix * (wetSample - drySample);
                chPtrs[chIdx][i] = sanitizeSample (blended, CircuitConstants::kSafetyHardLimit);
            }
        }

        // Report effective gain reduction (0 dB when bypassed)
        const float currentActive = activeMixSmoothed.getCurrentValue();
        lastGainReductionDb = peakGrDbInBlock * currentActive;
    }

    double sampleRate = 44100.0;
    float  inputHpfG  = 0.001f;
    float  inputLpfG  = 0.85f;

    OpticalSidechain opticalSidechain;
    AnalogColoration analogColoration;
    std::array<ToneNetwork, kMaxChannels> toneNetworks;

    std::array<float, kMaxChannels> inputHpfState { 0.0f, 0.0f };
    std::array<float, kMaxChannels> inputLpfState { 0.0f, 0.0f };
    float feedbackPrevSample = 0.0f;

    std::array<std::array<float, kDelayRingMask + 1>, kMaxChannels> dryLatencyRing {};
    size_t dryWritePos = 0;

    std::array<float, kMaxSubBlock> scratchLevel {};
    std::array<float, kMaxSubBlock> scratchActiveMix {};
    std::array<std::array<float, kMaxSubBlock>, kMaxChannels> scratchAlignedDry {};

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> levelSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> comprSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> toneSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> modeSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> activeMixSmoothed;

    float lastGainReductionDb = 0.0f;
};

} // namespace fgc::dsp
