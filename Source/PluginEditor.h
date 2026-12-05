#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PluginProcessor.h"
#include "GUI/PedalLookAndFeel.h"

class ForestGreenAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                              private juce::Timer
{
public:
    explicit ForestGreenAudioProcessorEditor (ForestGreenAudioProcessor&);
    ~ForestGreenAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void updateReadoutForControl (juce::Component* control,
                                  const juce::String& labelPrefix,
                                  const char* paramId,
                                  bool isActive);

    void drawSideAudioJacks (juce::Graphics& g, juce::Rectangle<float> pedalBounds) const;
    void drawMetallicEnclosure (juce::Graphics& g, juce::Rectangle<float> pedalBounds) const;
    void drawSilkscreenArtwork (juce::Graphics& g, juce::Rectangle<float> pedalBounds) const;
    void drawRedLedIndicator (juce::Graphics& g, juce::Point<float> ledCentre, float ledRadius) const;
    void drawGeminiBottomBadge (juce::Graphics& g, juce::Rectangle<float> badgeBounds) const;
    void drawFloatingValueReadout (juce::Graphics& g, juce::Rectangle<float> pedalBounds) const;

    ForestGreenAudioProcessor& audioProcessor;

    // Declared before controls so it outlives them cleanly
    fgc::gui::PedalLookAndFeel pedalLookAndFeel;

    fgc::gui::PedalRotarySlider levelKnob { "LEVEL" };
    fgc::gui::PedalRotarySlider modeKnob  { "SUST./COMP." };
    fgc::gui::PedalRotarySlider toneKnob  { "TONE" };
    fgc::gui::PedalRotarySlider comprKnob { "COMPR." };
    juce::ToggleButton footswitchButton;

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    std::unique_ptr<SliderAttachment> levelAttachment;
    std::unique_ptr<SliderAttachment> modeAttachment;
    std::unique_ptr<SliderAttachment> toneAttachment;
    std::unique_ptr<SliderAttachment> comprAttachment;
    std::unique_ptr<ButtonAttachment> bypassAttachment;

    // Smooth 60 Hz LED & HUD state
    float smoothedLedGlow    = 0.72f;
    float smoothedGrDb       = 0.0f;
    float readoutAlpha       = 0.0f;
    int   readoutHoldFrames  = 0;

    juce::Component* activeControl = nullptr;
    juce::String     activeLabelPrefix;
    const char*      activeParamId = nullptr;
    juce::String     activeReadoutText;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ForestGreenAudioProcessorEditor)
};
