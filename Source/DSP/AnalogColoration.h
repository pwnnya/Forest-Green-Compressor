#pragma once

#include <array>
#include <juce_dsp/juce_dsp.h>
#include "CircuitConstants.h"

namespace fgc::dsp
{

/**
 * 4x Polyphase IIR Oversampled Analog Coloration Stage:
 * Models the subtle even-order harmonic warmth of the 2SK170 N-channel JFET (Q1)
 * paired with the BC560C PNP output stage (Q5) and AD797 rail soft-clipping headroom,
 * followed by the C7 (1uF) + R10 (147K) output DC-coupling filter.
 */
class AnalogColoration
{
public:
    static constexpr size_t kMaxChannels = 2;
    static constexpr size_t kOversamplingOrder = 2; // 2^2 = 4x oversampling

    AnalogColoration()
        : oversampler (kMaxChannels,
                       kOversamplingOrder,
                       juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR,
                       true)
    {
    }

    void prepare (double sampleRate, int maxBlockSize)
    {
        oversampler.reset();
        oversampler.initProcessing (static_cast<size_t> (std::max (maxBlockSize, 64)));

        const double osSampleRate = sampleRate * static_cast<double> (oversampler.getOversamplingFactor());
        dcBlockG = calcTptG (CircuitConstants::kOutputDcBlockHz, osSampleRate);
        reset();
    }

    void reset() noexcept
    {
        oversampler.reset();
        dcBlockState.fill (0.0f);
    }

    [[nodiscard]] int getLatencySamples() const noexcept
    {
        return static_cast<int> (std::lround (oversampler.getLatencyInSamples()));
    }

    /**
     * Processes an in-place AudioBlock (1 or 2 channels) through 4x oversampled
     * 2SK170 JFET asymmetric even-harmonic warmth + BC560C soft clipping.
     * Zero heap allocations on the audio thread.
     */
    void processBlock (juce::dsp::AudioBlock<float>& block, float harmonicDrive) noexcept
    {
        const size_t numChannels = std::min (block.getNumChannels(), kMaxChannels);
        if (numChannels == 0 || block.getNumSamples() == 0)
            return;

        auto upBlock = oversampler.processSamplesUp (block);
        const size_t osSamples = upBlock.getNumSamples();

        // Subtle 2SK170 JFET square-law asymmetry & soft rail drive
        const float drive = std::clamp (0.85f + 0.45f * harmonicDrive, 0.5f, 1.8f);
        const float invDrive = 1.0f / fastTanh (drive);
        const float evenAsym = 0.048f + 0.035f * harmonicDrive;

        for (size_t ch = 0; ch < numChannels; ++ch)
        {
            float* samples = upBlock.getChannelPointer (ch);
            float dcState  = dcBlockState[ch];

            for (size_t i = 0; i < osSamples; ++i)
            {
                const float x = sanitizeSample (samples[i], 8.0f);

                // 1. 2SK170 JFET subtle quadratic triode transfer (generates musical 2nd harmonic)
                const float jfetBiased = x + evenAsym * (x * x) / (1.0f + x * x);

                // 2. BC560C / AD797 smooth rail headroom soft clipping
                const float saturated = fastTanh (jfetBiased * drive) * invDrive;

                // 3. C7 (1uF) + R10 (147K) output coupling capacitor removes asymmetric DC shift
                const float v  = (saturated - dcState) * dcBlockG;
                const float lp = v + dcState;
                dcState        = sanitizeSample (lp + v, 8.0f);

                samples[i] = saturated - lp;
            }

            dcBlockState[ch] = dcState;
        }

        oversampler.processSamplesDown (block);
    }

private:
    juce::dsp::Oversampling<float> oversampler;
    std::array<float, kMaxChannels> dcBlockState { 0.0f, 0.0f };
    float dcBlockG = 0.0005f;
};

} // namespace fgc::dsp
