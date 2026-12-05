#include "PluginEditor.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace
{
    constexpr int   kDefaultWidth  = 390;
    constexpr int   kDefaultHeight = 690;
    constexpr float kAspectRatio   = static_cast<float> (kDefaultWidth) / static_cast<float> (kDefaultHeight);
}

ForestGreenAudioProcessorEditor::ForestGreenAudioProcessorEditor (ForestGreenAudioProcessor& p)
    : AudioProcessorEditor (&p),
      audioProcessor (p)
{
    auto& apvts = audioProcessor.getAPVTS();

    auto setupKnob = [this, &apvts] (fgc::gui::PedalRotarySlider& knob,
                                     const char* paramId,
                                     double defaultValue)
    {
        knob.setLookAndFeel (&pedalLookAndFeel);
        addAndMakeVisible (knob);

        knob.onInteraction = [this, paramId] (fgc::gui::PedalRotarySlider* s, bool active)
        {
            updateReadoutForControl (s, s->getDisplayTitle(), paramId, active);
        };

        knob.onValueChange = [this, &knob, paramId]()
        {
            if (knob.isMouseOverOrDragging())
                updateReadoutForControl (&knob, knob.getDisplayTitle(), paramId, true);
        };

        // Must be set after attachment or preserved cleanly for double-click reset
        juce::ignoreUnused (apvts);
        knob.setDoubleClickReturnValue (true, defaultValue);
    };

    setupKnob (levelKnob, ParamIDs::level, 0.50);
    setupKnob (modeKnob,  ParamIDs::mode,  0.75);
    setupKnob (toneKnob,  ParamIDs::tone,  0.50);
    setupKnob (comprKnob, ParamIDs::compr, 0.50);

    levelAttachment = std::make_unique<SliderAttachment> (apvts, ParamIDs::level, levelKnob);
    modeAttachment  = std::make_unique<SliderAttachment> (apvts, ParamIDs::mode,  modeKnob);
    toneAttachment  = std::make_unique<SliderAttachment> (apvts, ParamIDs::tone,  toneKnob);
    comprAttachment = std::make_unique<SliderAttachment> (apvts, ParamIDs::compr, comprKnob);

    // Re-affirm double-click return defaults after SliderAttachment initializes ranges
    levelKnob.setDoubleClickReturnValue (true, 0.50);
    modeKnob.setDoubleClickReturnValue  (true, 0.75);
    toneKnob.setDoubleClickReturnValue  (true, 0.50);
    comprKnob.setDoubleClickReturnValue (true, 0.50);

    footswitchButton.setLookAndFeel (&pedalLookAndFeel);
    footswitchButton.setClickingTogglesState (true);
    footswitchButton.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    addAndMakeVisible (footswitchButton);

    bypassAttachment = std::make_unique<ButtonAttachment> (apvts, ParamIDs::bypass, footswitchButton);
    footswitchButton.onClick = [this]()
    {
        updateReadoutForControl (&footswitchButton, "STATUS", ParamIDs::bypass, true);
    };

    setResizable (true, true);
    setResizeLimits (312, 552, 624, 1104);
    if (auto* constrainer = getConstrainer())
        constrainer->setFixedAspectRatio (kAspectRatio);

    setSize (kDefaultWidth, kDefaultHeight);
    startTimerHz (60);
}

ForestGreenAudioProcessorEditor::~ForestGreenAudioProcessorEditor()
{
    stopTimer();

    levelKnob.setLookAndFeel (nullptr);
    modeKnob.setLookAndFeel  (nullptr);
    toneKnob.setLookAndFeel  (nullptr);
    comprKnob.setLookAndFeel (nullptr);
    footswitchButton.setLookAndFeel (nullptr);
}

void ForestGreenAudioProcessorEditor::updateReadoutForControl (juce::Component* control,
                                                               const juce::String& labelPrefix,
                                                               const char* paramId,
                                                               bool isActive)
{
    if (isActive && control != nullptr && paramId != nullptr)
    {
        activeControl     = control;
        activeLabelPrefix = labelPrefix;
        activeParamId     = paramId;
        readoutHoldFrames = 55; // Hold ~0.9s after wheel/click/release

        if (auto* param = audioProcessor.getAPVTS().getParameter (paramId))
        {
            activeReadoutText = labelPrefix + ": " + param->getCurrentValueAsText();
            if (std::strcmp (paramId, ParamIDs::compr) == 0 && smoothedGrDb > 0.15f)
                activeReadoutText += "  (GR -" + juce::String (smoothedGrDb, 1) + " dB)";
        }
    }
    else if (activeControl == control)
    {
        readoutHoldFrames = std::min (readoutHoldFrames, 20);
    }
}

void ForestGreenAudioProcessorEditor::timerCallback()
{
    const bool isBypassed = footswitchButton.getToggleState();
    const float rawGrDb   = isBypassed ? 0.0f : audioProcessor.getGainReductionDb();

    // Smooth optical meter ballistics for visual LED modulation
    const float grLerp = (rawGrDb > smoothedGrDb) ? 0.32f : 0.10f;
    smoothedGrDb += grLerp * (rawGrDb - smoothedGrDb);
    if (smoothedGrDb < 0.01f)
        smoothedGrDb = 0.0f;

    // Target LED brightness: 0 when bypassed; 0.68 baseline when engaged + dynamic breathing up to 1.0 with GR
    const float grNormalized = std::clamp (smoothedGrDb / 10.0f, 0.0f, 1.0f);
    const float targetLed = isBypassed ? 0.0f : (0.68f + 0.32f * std::sqrt (grNormalized));
    smoothedLedGlow += 0.24f * (targetLed - smoothedLedGlow);

    // Refresh live text if user is actively holding/hovering a knob
    if (activeControl != nullptr && activeParamId != nullptr)
    {
        const bool stillInteracting = activeControl->isMouseOverOrDragging();
        if (stillInteracting)
        {
            readoutHoldFrames = 45;
            if (auto* param = audioProcessor.getAPVTS().getParameter (activeParamId))
            {
                activeReadoutText = activeLabelPrefix + ": " + param->getCurrentValueAsText();
                if (std::strcmp (activeParamId, ParamIDs::compr) == 0 && smoothedGrDb > 0.15f)
                    activeReadoutText += "  (GR -" + juce::String (smoothedGrDb, 1) + " dB)";
            }
        }
        else if (readoutHoldFrames > 0)
        {
            --readoutHoldFrames;
        }
    }

    const float targetAlpha = (readoutHoldFrames > 0) ? 1.0f : 0.0f;
    readoutAlpha += 0.22f * (targetAlpha - readoutAlpha);
    if (readoutAlpha < 0.005f)
        readoutAlpha = 0.0f;

    repaint();
}

void ForestGreenAudioProcessorEditor::resized()
{
    const auto fullBounds = getLocalBounds().toFloat();
    const float marginX = fullBounds.getWidth()  * 0.068f;
    const float marginY = fullBounds.getHeight() * 0.032f;
    const auto pedal = fullBounds.reduced (marginX, marginY);

    const float knobSize = pedal.getWidth() * 0.335f;

    const float leftColX  = pedal.getX() + pedal.getWidth()  * 0.255f;
    const float rightColX = pedal.getX() + pedal.getWidth()  * 0.745f;
    const float topRowY   = pedal.getY() + pedal.getHeight() * 0.168f;
    const float botRowY   = pedal.getY() + pedal.getHeight() * 0.375f;

    auto placeCentred = [] (juce::Component& comp, float cx, float cy, float size)
    {
        comp.setBounds (juce::Rectangle<float> (cx - size * 0.5f, cy - size * 0.5f, size, size).toNearestInt());
    };

    placeCentred (levelKnob, leftColX,  topRowY, knobSize);
    placeCentred (modeKnob,  rightColX, topRowY, knobSize);
    placeCentred (toneKnob,  leftColX,  botRowY, knobSize);
    placeCentred (comprKnob, rightColX, botRowY, knobSize);

    const float switchSize = pedal.getWidth() * 0.245f;
    const float switchY    = pedal.getY() + pedal.getHeight() * 0.742f;
    placeCentred (footswitchButton, pedal.getCentreX(), switchY, switchSize);
}

void ForestGreenAudioProcessorEditor::paint (juce::Graphics& g)
{
    using namespace fgc::gui;

    const auto fullBounds = getLocalBounds().toFloat();

    // Studio dark matte backdrop with subtle radial vignette
    juce::ColourGradient bgGrad (juce::Colour (0xFF1A201E),
                                 fullBounds.getCentreX(), fullBounds.getCentreY() * 0.8f,
                                 PedalPalette::kBackdropDark,
                                 0.0f, fullBounds.getBottom(),
                                 true);
    g.setGradientFill (bgGrad);
    g.fillRect (fullBounds);

    const float marginX = fullBounds.getWidth()  * 0.068f;
    const float marginY = fullBounds.getHeight() * 0.032f;
    const auto pedalBounds = fullBounds.reduced (marginX, marginY);

    drawSideAudioJacks (g, pedalBounds);
    drawMetallicEnclosure (g, pedalBounds);
    drawSilkscreenArtwork (g, pedalBounds);

    // Top-centre 5mm diffused Red LED
    const juce::Point<float> ledCentre (pedalBounds.getCentreX(),
                                        pedalBounds.getY() + pedalBounds.getHeight() * 0.072f);
    const float ledRadius = pedalBounds.getWidth() * 0.033f;
    drawRedLedIndicator (g, ledCentre, ledRadius);

    // Bottom custom Gemini Sparkle silkscreen badge
    const float badgeW = pedalBounds.getWidth()  * 0.68f;
    const float badgeH = pedalBounds.getHeight() * 0.048f;
    const juce::Rectangle<float> badgeBounds (pedalBounds.getCentreX() - badgeW * 0.5f,
                                              pedalBounds.getBottom() - pedalBounds.getHeight() * 0.082f,
                                              badgeW,
                                              badgeH);
    drawGeminiBottomBadge (g, badgeBounds);

    // Real-time exact parameter value HUD pill when hovering/dragging/scrolling
    if (readoutAlpha > 0.01f && activeReadoutText.isNotEmpty())
        drawFloatingValueReadout (g, pedalBounds);
}

void ForestGreenAudioProcessorEditor::drawSideAudioJacks (juce::Graphics& g,
                                                          juce::Rectangle<float> pedalBounds) const
{
    const float jackY = pedalBounds.getY() + pedalBounds.getHeight() * 0.548f;
    const float nutH  = pedalBounds.getHeight() * 0.062f;
    const float nutW  = pedalBounds.getWidth()  * 0.038f;

    auto drawJackSide = [&] (float xEdge, float dir)
    {
        const float xStart = (dir < 0.0f) ? (xEdge - nutW) : xEdge;
        const juce::Rectangle<float> nutRect (xStart, jackY - nutH * 0.5f, nutW, nutH);

        juce::ColourGradient chromeGrad (juce::Colour (0xFFDDE2E6),
                                         nutRect.getX(), nutRect.getY(),
                                         juce::Colour (0xFF555D63),
                                         nutRect.getX(), nutRect.getBottom(),
                                         false);
        chromeGrad.addColour (0.35, juce::Colour (0xFFF4F7F9));
        chromeGrad.addColour (0.72, juce::Colour (0xFF8C949B));
        g.setGradientFill (chromeGrad);
        g.fillRoundedRectangle (nutRect, 2.2f);

        g.setColour (juce::Colour (0xFF2B3135));
        g.drawRoundedRectangle (nutRect, 2.2f, 1.0f);

        // Inner sleeve lip
        const float sleeveH = nutH * 0.68f;
        const float sleeveW = nutW * 0.48f;
        const float sleeveX = (dir < 0.0f) ? (nutRect.getX() - sleeveW * 0.7f)
                                           : (nutRect.getRight() - sleeveW * 0.3f);
        g.setColour (juce::Colour (0xFFAAB2B9));
        g.fillRoundedRectangle (sleeveX, jackY - sleeveH * 0.5f, sleeveW, sleeveH, 1.5f);
    };

    drawJackSide (pedalBounds.getX(), -1.0f);     // Left: OUT jack
    drawJackSide (pedalBounds.getRight(), +1.0f); // Right: IN jack
}

void ForestGreenAudioProcessorEditor::drawMetallicEnclosure (juce::Graphics& g,
                                                             juce::Rectangle<float> pedalBounds) const
{
    using namespace fgc::gui;
    const float cornerR = pedalBounds.getWidth() * 0.045f;

    // 1. Deep multi-layer ambient drop shadow beneath chassis
    for (int i = 3; i >= 1; --i)
    {
        const float expand = static_cast<float> (i) * 3.2f;
        const float offsetY = static_cast<float> (i) * 2.4f;
        g.setColour (juce::Colour (0x36000000));
        g.fillRoundedRectangle (pedalBounds.expanded (expand).translated (0.0f, offsetY),
                                cornerR + expand * 0.6f);
    }

    // 2. Main deep forest green metallic powder-coat body gradient
    juce::ColourGradient bodyGrad (PedalPalette::kGreenHighlight,
                                   pedalBounds.getX() + pedalBounds.getWidth() * 0.30f,
                                   pedalBounds.getY() + pedalBounds.getHeight() * 0.14f,
                                   PedalPalette::kGreenDeepEdge,
                                   pedalBounds.getRight(),
                                   pedalBounds.getBottom(),
                                   true);
    bodyGrad.addColour (0.52, PedalPalette::kGreenBody);
    g.setGradientFill (bodyGrad);
    g.fillRoundedRectangle (pedalBounds, cornerR);

    // 3. Deterministic metallic micro-flake sheen (zero per-frame flicker, crisp on Retina)
    {
        juce::Graphics::ScopedSaveState state (g);
        juce::Path clipPath;
        clipPath.addRoundedRectangle (pedalBounds, cornerR);
        g.reduceClipRegion (clipPath);

        // Diagonal subtle metallic specular band
        juce::ColourGradient sheen (juce::Colours::white.withAlpha (0.045f),
                                    pedalBounds.getX(), pedalBounds.getY() + pedalBounds.getHeight() * 0.18f,
                                    juce::Colours::transparentWhite,
                                    pedalBounds.getRight(), pedalBounds.getY() + pedalBounds.getHeight() * 0.62f,
                                    false);
        sheen.addColour (0.45, juce::Colours::white.withAlpha (0.02f));
        g.setGradientFill (sheen);
        g.fillRect (pedalBounds);

        // Deterministic powder-coat metallic micro-grain stipple
        std::uint32_t seed = 0x51F15EEDu;
        const float pw = pedalBounds.getWidth();
        const float ph = pedalBounds.getHeight();
        for (int n = 0; n < 420; ++n)
        {
            seed = seed * 1664525u + 1013904223u;
            const float rx = static_cast<float> (seed & 0xFFFFu) / 65535.0f;
            seed = seed * 1664525u + 1013904223u;
            const float ry = static_cast<float> (seed & 0xFFFFu) / 65535.0f;
            const bool bright = (n & 1) == 0;

            g.setColour (bright ? juce::Colours::white.withAlpha (0.026f)
                                : juce::Colours::black.withAlpha (0.038f));
            g.fillEllipse (pedalBounds.getX() + rx * pw,
                           pedalBounds.getY() + ry * ph,
                           1.3f, 1.3f);
        }
    }

    // 4. Cast-aluminum 3D beveled outer rim & top specular catchlight
    const auto innerBevel = pedalBounds.reduced (2.0f);
    juce::ColourGradient rimGrad (juce::Colours::white.withAlpha (0.22f),
                                  pedalBounds.getX(), pedalBounds.getY(),
                                  juce::Colours::black.withAlpha (0.48f),
                                  pedalBounds.getRight(), pedalBounds.getBottom(),
                                  false);
    rimGrad.addColour (0.45, juce::Colour (0x220E6A52));
    g.setGradientFill (rimGrad);
    g.drawRoundedRectangle (innerBevel, cornerR - 1.5f, 2.2f);

    g.setColour (juce::Colour (0xFF031D16));
    g.drawRoundedRectangle (pedalBounds, cornerR, 1.3f);
}

void ForestGreenAudioProcessorEditor::drawSilkscreenArtwork (juce::Graphics& g,
                                                             juce::Rectangle<float> pedalBounds) const
{
    using namespace fgc::gui;

    const float w = pedalBounds.getWidth();
    const float h = pedalBounds.getHeight();

    const float leftColX  = pedalBounds.getX() + w * 0.255f;
    const float rightColX = pedalBounds.getX() + w * 0.745f;
    const float topLabelY = pedalBounds.getY() + h * 0.044f;
    const float botLabelY = pedalBounds.getY() + h * 0.264f;

    const auto labelFont = juce::Font (
        juce::FontOptions{}
            .withHeight (w * 0.040f)
            .withStyle ("Bold"));

    auto drawSilkText = [&] (const juce::String& text,
                             juce::Rectangle<float> area,
                             juce::Justification just,
                             const juce::Font& font)
    {
        g.setFont (font);
        g.setColour (PedalPalette::kSilkscreenShadow);
        g.drawText (text, area.translated (0.6f, 0.9f), just, false);
        g.setColour (PedalPalette::kSilkscreenYellow);
        g.drawText (text, area, just, false);
    };

    // 1. Knob silkscreen labels matching reference hardware photo:
    // Top-Left: LEVEL
    drawSilkText ("LEVEL",
                  { leftColX - w * 0.18f, topLabelY, w * 0.36f, h * 0.032f },
                  juce::Justification::centred,
                  labelFont);

    // Top-Right: SUST. (left with signature yellow calibration dot) and COMP. (right)
    const auto modeSmallFont = juce::Font (
        juce::FontOptions{}
            .withHeight (w * 0.035f)
            .withStyle ("Bold"));

    drawSilkText ("SUST.",
                  { rightColX - w * 0.225f, topLabelY, w * 0.18f, h * 0.030f },
                  juce::Justification::centredRight,
                  modeSmallFont);
    drawSilkText ("COMP.",
                  { rightColX + w * 0.045f, topLabelY, w * 0.185f, h * 0.030f },
                  juce::Justification::centredLeft,
                  modeSmallFont);

    // Signature small yellow silkscreen dot below SUST. (~10:30 position of upper-right knob)
    {
        const float dotR = w * 0.0085f;
        const float dotX = rightColX - w * 0.132f;
        const float dotY = topLabelY + h * 0.036f;
        g.setColour (PedalPalette::kSilkscreenYellow);
        g.fillEllipse (dotX - dotR, dotY - dotR, dotR * 2.0f, dotR * 2.0f);
    }

    // Bottom-Left: TONE
    drawSilkText ("TONE",
                  { leftColX - w * 0.18f, botLabelY, w * 0.36f, h * 0.032f },
                  juce::Justification::centred,
                  labelFont);

    // Bottom-Right: COMPR.
    drawSilkText ("COMPR.",
                  { rightColX - w * 0.18f, botLabelY, w * 0.36f, h * 0.032f },
                  juce::Justification::centred,
                  labelFont);

    // 2. Centre stacked vintage silkscreen title: "Forest Green" / "Compressor"
    const auto titleFont = juce::Font (
        juce::FontOptions{}
            .withHeight (w * 0.095f)
            .withStyle ("Bold"));

    const float titleTopY = pedalBounds.getY() + h * 0.492f;
    drawSilkText ("Forest Green",
                  { pedalBounds.getX() + w * 0.08f, titleTopY, w * 0.84f, h * 0.056f },
                  juce::Justification::centred,
                  titleFont);
    drawSilkText ("Compressor",
                  { pedalBounds.getX() + w * 0.08f, titleTopY + h * 0.048f, w * 0.84f, h * 0.056f },
                  juce::Justification::centred,
                  titleFont);

    // 3. Vertical side jack labels ("OUT" on left, "IN" on right)
    const auto ioFont = juce::Font (
        juce::FontOptions{}
            .withHeight (w * 0.036f)
            .withStyle ("Bold"));
    const float jackCenterY = pedalBounds.getY() + h * 0.548f;

    {
        juce::Graphics::ScopedSaveState s (g);
        const juce::Point<float> leftPivot (pedalBounds.getX() + w * 0.052f, jackCenterY);
        g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi,
                                                         leftPivot.x, leftPivot.y));
        drawSilkText ("OUT",
                      { leftPivot.x - w * 0.10f, leftPivot.y - h * 0.016f, w * 0.20f, h * 0.032f },
                      juce::Justification::centred,
                      ioFont);
    }

    {
        juce::Graphics::ScopedSaveState s (g);
        const juce::Point<float> rightPivot (pedalBounds.getRight() - w * 0.052f, jackCenterY);
        g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi,
                                                         rightPivot.x, rightPivot.y));
        drawSilkText ("IN",
                      { rightPivot.x - w * 0.10f, rightPivot.y - h * 0.016f, w * 0.20f, h * 0.032f },
                      juce::Justification::centred,
                      ioFont);
    }

    // 4. Classic 3-tier winged decoration flanking the footswitch
    const juce::Point<float> switchCentre (pedalBounds.getCentreX(), pedalBounds.getY() + h * 0.742f);
    const float switchRadius = w * 0.118f;
    const float wingSpan     = w * 0.345f;

    PedalLookAndFeel::drawWingedEmblem (g,
                                        switchCentre.translated (0.6f, 0.9f),
                                        switchRadius,
                                        wingSpan,
                                        PedalPalette::kSilkscreenShadow);
    PedalLookAndFeel::drawWingedEmblem (g,
                                        switchCentre,
                                        switchRadius,
                                        wingSpan,
                                        PedalPalette::kSilkscreenYellow);
}

void ForestGreenAudioProcessorEditor::drawRedLedIndicator (juce::Graphics& g,
                                                           juce::Point<float> ledCentre,
                                                           float ledRadius) const
{
    // 1. Ambient red glow halo onto surrounding forest green paint when engaged
    if (smoothedLedGlow > 0.02f)
    {
        const float haloR = ledRadius * (2.6f + 1.9f * smoothedLedGlow);
        juce::ColourGradient halo (juce::Colour (0xFFFF2218).withAlpha (0.52f * smoothedLedGlow),
                                   ledCentre.x, ledCentre.y,
                                   juce::Colours::transparentBlack,
                                   ledCentre.x + haloR, ledCentre.y,
                                   true);
        halo.addColour (0.45, juce::Colour (0xFFD81212).withAlpha (0.22f * smoothedLedGlow));
        g.setGradientFill (halo);
        g.fillEllipse (ledCentre.x - haloR, ledCentre.y - haloR, haloR * 2.0f, haloR * 2.0f);
    }

    // 2. Dark recessed LED bezel ring
    const float bezelR = ledRadius * 1.32f;
    g.setColour (juce::Colour (0xFF141B19));
    g.fillEllipse (ledCentre.x - bezelR, ledCentre.y - bezelR, bezelR * 2.0f, bezelR * 2.0f);
    g.setColour (juce::Colour (0x55000000));
    g.drawEllipse (ledCentre.x - bezelR, ledCentre.y - bezelR, bezelR * 2.0f, bezelR * 2.0f, 1.0f);

    // 3. 5mm diffused red epoxy dome (unlit dark ruby vs glowing active crimson)
    const auto coreColour = juce::Colour (0xFF420A0A).interpolatedWith (juce::Colour (0xFFFF684B), smoothedLedGlow);
    const auto edgeColour = juce::Colour (0xFF210404).interpolatedWith (juce::Colour (0xFFB80A0A), smoothedLedGlow);

    juce::ColourGradient domeGrad (coreColour,
                                   ledCentre.x - ledRadius * 0.25f,
                                   ledCentre.y - ledRadius * 0.25f,
                                   edgeColour,
                                   ledCentre.x + ledRadius * 0.85f,
                                   ledCentre.y + ledRadius * 0.85f,
                                   true);
    g.setGradientFill (domeGrad);
    g.fillEllipse (ledCentre.x - ledRadius, ledCentre.y - ledRadius, ledRadius * 2.0f, ledRadius * 2.0f);

    // 4. Specular glass reflection highlight
    g.setColour (juce::Colours::white.withAlpha (0.35f + 0.30f * smoothedLedGlow));
    g.fillEllipse (ledCentre.x - ledRadius * 0.48f,
                   ledCentre.y - ledRadius * 0.52f,
                   ledRadius * 0.46f,
                   ledRadius * 0.34f);
}

void ForestGreenAudioProcessorEditor::drawGeminiBottomBadge (juce::Graphics& g,
                                                             juce::Rectangle<float> badgeBounds) const
{
    using namespace fgc::gui;

    const float cornerR = badgeBounds.getHeight() * 0.5f;

    // Vintage yellow silkscreen stadium frame matching original pedal's bottom badge balance
    g.setColour (PedalPalette::kSilkscreenShadow);
    g.drawRoundedRectangle (badgeBounds.translated (0.6f, 0.9f), cornerR, 1.6f);

    g.setColour (PedalPalette::kSilkscreenYellow);
    g.drawRoundedRectangle (badgeBounds, cornerR, 1.6f);

    // Left & right vintage silkscreen rivet dots inside stadium ends
    const float dotR = badgeBounds.getHeight() * 0.085f;
    const float cy   = badgeBounds.getCentreY();
    g.fillEllipse (badgeBounds.getX() + badgeBounds.getHeight() * 0.36f - dotR, cy - dotR, dotR * 2.0f, dotR * 2.0f);
    g.fillEllipse (badgeBounds.getRight() - badgeBounds.getHeight() * 0.36f - dotR, cy - dotR, dotR * 2.0f, dotR * 2.0f);

    // Concave 4-pointed Gemini Sparkle icon + "POWERED BY GEMINI" in vintage yellow silkscreen
    const float starSize = badgeBounds.getHeight() * 0.58f;
    const auto badgeFont = juce::Font (
        juce::FontOptions{}
            .withHeight (badgeBounds.getHeight() * 0.44f)
            .withStyle ("Bold"));

    const juce::String badgeText = "POWERED BY GEMINI";
    g.setFont (badgeFont);

    const float gap = badgeBounds.getHeight() * 0.22f;
    const float textW = juce::GlyphArrangement::getStringWidth (badgeFont, badgeText);
    const float totalContentW = starSize + gap + textW;
    const float startX = badgeBounds.getCentreX() - totalContentW * 0.5f;

    const juce::Rectangle<float> starRect (startX, cy - starSize * 0.5f, starSize, starSize);
    PedalLookAndFeel::drawGeminiSparkle (g, starRect.translated (0.5f, 0.8f), PedalPalette::kSilkscreenShadow);
    PedalLookAndFeel::drawGeminiSparkle (g, starRect, PedalPalette::kSilkscreenYellow);

    // Companion micro sparkle at upper-right of main Gemini star for authentic constellation touch
    const float miniStar = starSize * 0.36f;
    const juce::Rectangle<float> miniRect (starRect.getRight() - miniStar * 0.25f,
                                           starRect.getY() - miniStar * 0.12f,
                                           miniStar, miniStar);
    PedalLookAndFeel::drawGeminiSparkle (g, miniRect, PedalPalette::kSilkscreenYellow);

    const juce::Rectangle<float> textArea (starRect.getRight() + gap,
                                           badgeBounds.getY(),
                                           textW + 6.0f,
                                           badgeBounds.getHeight());
    g.setColour (PedalPalette::kSilkscreenShadow);
    g.drawText (badgeText, textArea.translated (0.5f, 0.8f), juce::Justification::centredLeft, false);
    g.setColour (PedalPalette::kSilkscreenYellow);
    g.drawText (badgeText, textArea, juce::Justification::centredLeft, false);
}

void ForestGreenAudioProcessorEditor::drawFloatingValueReadout (juce::Graphics& g,
                                                                juce::Rectangle<float> pedalBounds) const
{
    using namespace fgc::gui;

    const float pillH = pedalBounds.getHeight() * 0.040f;
    const float pillW = pedalBounds.getWidth()  * 0.74f;

    // Position cleanly near the active control or centred between rows without obscuring pointer tips
    float pillCenterY = pedalBounds.getY() + pedalBounds.getHeight() * 0.618f;
    if (activeControl != nullptr)
    {
        const auto ctrlBounds = activeControl->getBounds().toFloat();
        if (ctrlBounds.getCentreY() < pedalBounds.getY() + pedalBounds.getHeight() * 0.30f)
            pillCenterY = ctrlBounds.getBottom() + pillH * 0.42f;
        else if (ctrlBounds.getCentreY() < pedalBounds.getY() + pedalBounds.getHeight() * 0.55f)
            pillCenterY = ctrlBounds.getBottom() + pillH * 0.40f;
        else
            pillCenterY = ctrlBounds.getY() - pillH * 0.65f;
    }

    const juce::Rectangle<float> pillRect (pedalBounds.getCentreX() - pillW * 0.5f,
                                           pillCenterY - pillH * 0.5f,
                                           pillW,
                                           pillH);

    g.setColour (juce::Colour (0xE8041F18).withMultipliedAlpha (readoutAlpha));
    g.fillRoundedRectangle (pillRect, pillH * 0.45f);

    g.setColour (PedalPalette::kSilkscreenYellow.withAlpha (0.85f * readoutAlpha));
    g.drawRoundedRectangle (pillRect, pillH * 0.45f, 1.2f);

    const auto readoutFont = juce::Font (
        juce::FontOptions{}
            .withHeight (pillH * 0.54f)
            .withStyle ("Bold"));
    g.setFont (readoutFont);
    g.setColour (PedalPalette::kSilkscreenYellow.withMultipliedAlpha (readoutAlpha));
    g.drawText (activeReadoutText, pillRect.reduced (8.0f, 0.0f), juce::Justification::centred, false);
}
