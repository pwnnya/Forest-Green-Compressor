#pragma once

#include <atomic>
#include <juce_audio_processors/juce_audio_processors.h>
#include "DSP/ForestGreenDSP.h"

namespace ParamIDs
{
    inline constexpr const char* level  = "level";
    inline constexpr const char* compr  = "compr";
    inline constexpr const char* tone   = "tone";
    inline constexpr const char* mode   = "mode";
    inline constexpr const char* bypass = "bypass";
}

class ForestGreenAudioProcessor final : public juce::AudioProcessor
{
public:
    ForestGreenAudioProcessor();
    ~ForestGreenAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

#ifdef JucePlugin_Name
    const juce::String getName() const override { return JucePlugin_Name; }
#else
    const juce::String getName() const override { return "Forest Green Compressor"; }
#endif

    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.25; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int index) override { juce::ignoreUnused (index); }
    const juce::String getProgramName (int index) override { juce::ignoreUnused (index); return {}; }
    void changeProgramName (int index, const juce::String& newName) override { juce::ignoreUnused (index, newName); }

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorParameter* getBypassParameter() const override { return bypassParameterPtr; }

    [[nodiscard]] juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }
    [[nodiscard]] float getGainReductionDb() const noexcept
    {
        return gainReductionDbAtomic.load (std::memory_order_relaxed);
    }

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

private:
    juce::AudioProcessorValueTreeState apvts;

    std::atomic<float>* levelRawPtr  = nullptr;
    std::atomic<float>* comprRawPtr  = nullptr;
    std::atomic<float>* toneRawPtr   = nullptr;
    std::atomic<float>* modeRawPtr   = nullptr;
    std::atomic<float>* bypassRawPtr = nullptr;
    juce::AudioProcessorParameter* bypassParameterPtr = nullptr;

    fgc::dsp::ForestGreenDSP dspEngine;
    std::atomic<float> gainReductionDbAtomic { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ForestGreenAudioProcessor)
};
