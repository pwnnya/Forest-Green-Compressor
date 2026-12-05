#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <cmath>
#include <memory>
#include <vector>

ForestGreenAudioProcessor::ForestGreenAudioProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "ForestGreenState", createParameterLayout())
{
    levelRawPtr  = apvts.getRawParameterValue (ParamIDs::level);
    comprRawPtr  = apvts.getRawParameterValue (ParamIDs::compr);
    toneRawPtr   = apvts.getRawParameterValue (ParamIDs::tone);
    modeRawPtr   = apvts.getRawParameterValue (ParamIDs::mode);
    bypassRawPtr = apvts.getRawParameterValue (ParamIDs::bypass);
    bypassParameterPtr = apvts.getParameter (ParamIDs::bypass);
}

juce::AudioProcessorValueTreeState::ParameterLayout ForestGreenAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    params.reserve (5);

    // 1. LEVEL (VOL B50K): -inf dB .. 0.0 dB (noon) .. +18.0 dB
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { ParamIDs::level, 1 },
        "Level",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f),
        0.50f,
        juce::AudioParameterFloatAttributes{}
            .withStringFromValueFunction ([] (float value, int) -> juce::String
            {
                if (value <= 0.0005f)
                    return "-inf dB";

                if (value <= 0.5f)
                {
                    const float t = value * 2.0f;
                    const float db = 20.0f * std::log10 (std::max (t * t, 1.0e-4f));
                    if (std::abs (db) < 0.05f)
                        return "0.0 dB";
                    return juce::String (db, 1) + " dB";
                }

                const float boostDb = (value - 0.5f) * 36.0f;
                return "+" + juce::String (boostDb, 1) + " dB";
            })));

    // 2. COMPR. (COMP A500K): 0% .. 100%
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { ParamIDs::compr, 1 },
        "Compression",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f),
        0.50f,
        juce::AudioParameterFloatAttributes{}
            .withStringFromValueFunction ([] (float value, int) -> juce::String
            {
                return juce::String (value * 100.0f, 1) + " %";
            })));

    // 3. TONE (TONE 20KA): -6.0 dB (Warm) .. 0.0 dB .. +6.0 dB (Bright)
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { ParamIDs::tone, 1 },
        "Tone",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f),
        0.50f,
        juce::AudioParameterFloatAttributes{}
            .withStringFromValueFunction ([] (float value, int) -> juce::String
            {
                const float tiltDb = (value - 0.5f) * 12.0f;
                if (std::abs (tiltDb) < 0.08f)
                    return "0.0 dB (Flat)";
                if (tiltDb > 0.0f)
                    return "+" + juce::String (tiltDb, 1) + " dB (Bright)";
                return juce::String (tiltDb, 1) + " dB (Warm)";
            })));

    // 4. SUST. / COMP. (C12/R26 Sustain Switch & Rotary Blend): 0.0 = SUST., 1.0 = COMP.
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { ParamIDs::mode, 1 },
        "Sustain / Comp",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f),
        0.75f,
        juce::AudioParameterFloatAttributes{}
            .withStringFromValueFunction ([] (float value, int) -> juce::String
            {
                const int compPct = static_cast<int> (std::lround (value * 100.0f));
                const int sustPct = 100 - compPct;
                if (compPct >= 97)
                    return "COMP. (100%)";
                if (sustPct >= 97)
                    return "SUST. (100%)";
                return "SUST " + juce::String (sustPct) + "% / COMP " + juce::String (compPct) + "%";
            })));

    // 5. Footswitch Hard Bypass (synchronized with host bypass)
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { ParamIDs::bypass, 1 },
        "Bypass",
        false,
        juce::AudioParameterBoolAttributes{}
            .withStringFromValueFunction ([] (bool isBypassed, int) -> juce::String
            {
                return isBypassed ? "Bypassed" : "Engaged";
            })));

    return { params.begin(), params.end() };
}

void ForestGreenAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    dspEngine.prepare (sampleRate, samplesPerBlock);
    setLatencySamples (dspEngine.getLatencySamples());

    const float lvl = levelRawPtr  != nullptr ? levelRawPtr->load  (std::memory_order_relaxed) : 0.50f;
    const float cmp = comprRawPtr  != nullptr ? comprRawPtr->load  (std::memory_order_relaxed) : 0.50f;
    const float ton = toneRawPtr   != nullptr ? toneRawPtr->load   (std::memory_order_relaxed) : 0.50f;
    const float mod = modeRawPtr   != nullptr ? modeRawPtr->load   (std::memory_order_relaxed) : 0.75f;
    const bool  byp = bypassRawPtr != nullptr ? (bypassRawPtr->load (std::memory_order_relaxed) >= 0.5f) : false;

    dspEngine.setTargetParameters (lvl, cmp, ton, mod, byp, true);
    gainReductionDbAtomic.store (0.0f, std::memory_order_relaxed);
}

void ForestGreenAudioProcessor::releaseResources()
{
    dspEngine.reset();
    gainReductionDbAtomic.store (0.0f, std::memory_order_relaxed);
}

bool ForestGreenAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& mainIn  = layouts.getMainInputChannelSet();
    const auto& mainOut = layouts.getMainOutputChannelSet();

    if (mainIn != mainOut)
        return false;

    return mainOut == juce::AudioChannelSet::mono()
        || mainOut == juce::AudioChannelSet::stereo();
}

void ForestGreenAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                              juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    juce::ignoreUnused (midiMessages);

    const int totalNumInputChannels  = getTotalNumInputChannels();
    const int totalNumOutputChannels = getTotalNumOutputChannels();

    for (int ch = totalNumInputChannels; ch < totalNumOutputChannels; ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    if (totalNumInputChannels <= 0 || buffer.getNumSamples() <= 0)
        return;

    const float lvl = levelRawPtr->load  (std::memory_order_relaxed);
    const float cmp = comprRawPtr->load  (std::memory_order_relaxed);
    const float ton = toneRawPtr->load   (std::memory_order_relaxed);
    const float mod = modeRawPtr->load   (std::memory_order_relaxed);
    const bool  byp = bypassRawPtr->load (std::memory_order_relaxed) >= 0.5f;

    dspEngine.setTargetParameters (lvl, cmp, ton, mod, byp, false);
    dspEngine.process (buffer);

    gainReductionDbAtomic.store (dspEngine.getCurrentGainReductionDb(), std::memory_order_relaxed);
}

juce::AudioProcessorEditor* ForestGreenAudioProcessor::createEditor()
{
    return new ForestGreenAudioProcessorEditor (*this);
}

void ForestGreenAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    const auto state = apvts.copyState();
    if (const auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void ForestGreenAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (const auto xmlState = getXmlFromBinary (data, sizeInBytes))
    {
        if (xmlState->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xmlState));
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ForestGreenAudioProcessor();
}
