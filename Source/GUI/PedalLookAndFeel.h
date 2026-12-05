#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace fgc::gui
{

/**
 * Palette constants matching the Mad Professor Forest Green Compressor hardware
 * and vintage yellow silkscreen ink.
 */
struct PedalPalette
{
    static inline const juce::Colour kBackdropDark      { 0xFF111514 };
    static inline const juce::Colour kGreenHighlight    { 0xFF0E5A46 };
    static inline const juce::Colour kGreenBody         { 0xFF094737 };
    static inline const juce::Colour kGreenDeepEdge     { 0xFF052B21 };
    static inline const juce::Colour kSilkscreenYellow  { 0xFFF0DF4B };
    static inline const juce::Colour kSilkscreenShadow  { 0x55021811 };
    static inline const juce::Colour kKnobCreamTop      { 0xFFF5F6F0 };
    static inline const juce::Colour kKnobCreamSkirt    { 0xFFDCDFD6 };
    static inline const juce::Colour kKnobPointerDark   { 0xFF1A1E1C };
};

/**
 * Custom rotary knob with fine scroll-wheel control and hover/drag callbacks
 * for exact real-time value display.
 */
class PedalRotarySlider final : public juce::Slider
{
public:
    explicit PedalRotarySlider (const juce::String& displayTitle)
        : juce::Slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox),
          title (displayTitle)
    {
        setScrollWheelEnabled (true);
        setRotaryParameters (juce::MathConstants<float>::pi * 1.22f,
                             juce::MathConstants<float>::pi * 2.78f,
                             true);
        setMouseDragSensitivity (145);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void mouseWheelMove (const juce::MouseEvent& event,
                         const juce::MouseWheelDetails& wheel) override
    {
        // Fine, controlled wheel increments without sudden jumps
        juce::MouseWheelDetails fineWheel = wheel;
        fineWheel.deltaY *= 0.35f;
        fineWheel.deltaX *= 0.35f;
        juce::Slider::mouseWheelMove (event, fineWheel);

        if (onInteraction)
            onInteraction (this, true);
    }

    void mouseEnter (const juce::MouseEvent& event) override
    {
        juce::Slider::mouseEnter (event);
        if (onInteraction)
            onInteraction (this, true);
    }

    void mouseExit (const juce::MouseEvent& event) override
    {
        juce::Slider::mouseExit (event);
        if (! isMouseButtonDown() && onInteraction)
            onInteraction (this, false);
    }

    void mouseDown (const juce::MouseEvent& event) override
    {
        juce::Slider::mouseDown (event);
        if (onInteraction)
            onInteraction (this, true);
    }

    void mouseDrag (const juce::MouseEvent& event) override
    {
        juce::Slider::mouseDrag (event);
        if (onInteraction)
            onInteraction (this, true);
    }

    void mouseUp (const juce::MouseEvent& event) override
    {
        juce::Slider::mouseUp (event);
        if (onInteraction)
            onInteraction (this, isMouseOver());
    }

    [[nodiscard]] const juce::String& getDisplayTitle() const noexcept { return title; }

    std::function<void (PedalRotarySlider*, bool /*active*/)> onInteraction;

private:
    juce::String title;
};

/**
 * Pure vector LookAndFeel rendering fluted vintage white Davies-style pointer knobs
 * and a heavy-duty 3PDT metallic chrome footswitch at any Retina scale factor.
 */
class PedalLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    PedalLookAndFeel() = default;
    ~PedalLookAndFeel() override = default;

    void drawRotarySlider (juce::Graphics& g,
                           int x, int y, int width, int height,
                           float sliderPosProportional,
                           float rotaryStartAngle,
                           float rotaryEndAngle,
                           juce::Slider& slider) override;

    void drawToggleButton (juce::Graphics& g,
                           juce::ToggleButton& button,
                           bool shouldDrawButtonAsHighlighted,
                           bool shouldDrawButtonAsDown) override;

    /**
     * Draws a crisp concave 4-pointed Gemini Sparkle icon in vintage yellow silkscreen style.
     */
    static void drawGeminiSparkle (juce::Graphics& g,
                                   juce::Rectangle<float> bounds,
                                   juce::Colour colour);

    /**
     * Draws the classic stepped 3-feather winged motif flanking the footswitch.
     */
    static void drawWingedEmblem (juce::Graphics& g,
                                  juce::Point<float> switchCentre,
                                  float switchRadius,
                                  float wingSpanWidth,
                                  juce::Colour colour);
};

} // namespace fgc::gui
