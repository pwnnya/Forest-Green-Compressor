#include "PedalLookAndFeel.h"

#include <cmath>

namespace fgc::gui
{

void PedalLookAndFeel::drawRotarySlider (juce::Graphics& g,
                                         int x, int y, int width, int height,
                                         float sliderPosProportional,
                                         float rotaryStartAngle,
                                         float rotaryEndAngle,
                                         juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat();
    const auto centre = bounds.getCentre();
    const float radius = std::min (bounds.getWidth(), bounds.getHeight()) * 0.43f;
    const float angle  = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);

    // 1. Soft 3D cast drop shadow onto the forest green chassis
    {
        const auto shadowOffset = juce::Point<float> (radius * 0.08f, radius * 0.16f);
        juce::ColourGradient shadowGrad (juce::Colour (0x8802120D),
                                         centre + shadowOffset,
                                         juce::Colours::transparentBlack,
                                         centre + shadowOffset + juce::Point<float> (radius * 1.18f, 0.0f),
                                         true);
        shadowGrad.addColour (0.68, juce::Colour (0x4A02120D));
        g.setGradientFill (shadowGrad);
        g.fillEllipse (centre.x + shadowOffset.x - radius * 1.16f,
                       centre.y + shadowOffset.y - radius * 1.16f,
                       radius * 2.32f,
                       radius * 2.32f);
    }

    // 2. Subtle dark shaft collar beneath the skirt
    g.setColour (juce::Colour (0xFF0A241C));
    g.fillEllipse (centre.x - radius * 1.02f, centre.y - radius * 1.02f, radius * 2.04f, radius * 2.04f);

    // 3. Fluted vintage cream/white Davies-style knob skirt (rotates tactily with angle)
    constexpr int numFlutes = 11;
    juce::Path flutedSkirt;
    constexpr int numSteps = 132;
    for (int i = 0; i <= numSteps; ++i)
    {
        const float t = static_cast<float> (i) / static_cast<float> (numSteps);
        const float theta = t * juce::MathConstants<float>::twoPi;

        // Pointer nose protrusion at `angle` (0 rad in JUCE polar is 12 o'clock: sin(a), -cos(a))
        const float relAngle = theta - angle;
        const float fluteWave = 0.028f * std::cos (relAngle * static_cast<float> (numFlutes));

        // Subtle pointer nose bump at the indicator tip
        const float noseCos = std::max (0.0f, std::cos (relAngle));
        const float noseBump = 0.055f * std::pow (noseCos, 12.0f);

        const float r = radius * (0.975f + fluteWave + noseBump);
        const float px = centre.x + r * std::sin (theta);
        const float py = centre.y - r * std::cos (theta);

        if (i == 0)
            flutedSkirt.startNewSubPath (px, py);
        else
            flutedSkirt.lineTo (px, py);
    }
    flutedSkirt.closeSubPath();

    juce::ColourGradient skirtGrad (juce::Colour (0xFFFAFBF7),
                                    centre.x - radius * 0.65f, centre.y - radius * 0.75f,
                                    PedalPalette::kKnobCreamSkirt,
                                    centre.x + radius * 0.70f, centre.y + radius * 0.80f,
                                    false);
    g.setGradientFill (skirtGrad);
    g.fillPath (flutedSkirt);

    g.setColour (juce::Colour (0xFFB5B9AE));
    g.strokePath (flutedSkirt, juce::PathStrokeType (std::max (1.0f, radius * 0.025f)));

    // 4. Inner raised vintage phenolic top cap with specular rim highlight
    const float capRadius = radius * 0.78f;
    juce::ColourGradient capGrad (juce::Colour (0xFFFFFFFF),
                                  centre.x - capRadius * 0.5f, centre.y - capRadius * 0.6f,
                                  juce::Colour (0xFFE9ECE4),
                                  centre.x + capRadius * 0.6f, centre.y + capRadius * 0.7f,
                                  false);
    g.setGradientFill (capGrad);
    g.fillEllipse (centre.x - capRadius, centre.y - capRadius, capRadius * 2.0f, capRadius * 2.0f);

    // Subtle hover/drag focus halo on the rim
    if (slider.isMouseOverOrDragging())
    {
        g.setColour (PedalPalette::kSilkscreenYellow.withAlpha (0.45f));
        g.drawEllipse (centre.x - capRadius, centre.y - capRadius, capRadius * 2.0f, capRadius * 2.0f, 1.4f);
    }
    else
    {
        g.setColour (juce::Colour (0xFFD0D4C9));
        g.drawEllipse (centre.x - capRadius, centre.y - capRadius, capRadius * 2.0f, capRadius * 2.0f, 1.0f);
    }

    // 5. Crisp dark engraved pointer line from inner cap to outer nose tip
    juce::Path pointerLine;
    const float innerR = radius * 0.20f;
    const float outerR = radius * 1.01f;
    const float strokeW = std::max (2.2f, radius * 0.088f);

    pointerLine.startNewSubPath (centre.x + innerR * std::sin (angle),
                                 centre.y - innerR * std::cos (angle));
    pointerLine.lineTo (centre.x + outerR * std::sin (angle),
                        centre.y - outerR * std::cos (angle));

    g.setColour (PedalPalette::kKnobPointerDark);
    g.strokePath (pointerLine, juce::PathStrokeType (strokeW,
                                                     juce::PathStrokeType::curved,
                                                     juce::PathStrokeType::rounded));
}

void PedalLookAndFeel::drawToggleButton (juce::Graphics& g,
                                         juce::ToggleButton& button,
                                         bool shouldDrawButtonAsHighlighted,
                                         bool shouldDrawButtonAsDown)
{
    const auto bounds = button.getLocalBounds().toFloat();
    const auto centre = bounds.getCentre();
    const float maxR  = std::min (bounds.getWidth(), bounds.getHeight()) * 0.46f;

    // Cast shadow beneath 3PDT switch hardware
    {
        juce::ColourGradient shadow (juce::Colour (0x90010E0A),
                                     centre.x, centre.y + maxR * 0.14f,
                                     juce::Colours::transparentBlack,
                                     centre.x + maxR * 1.15f, centre.y + maxR * 0.14f,
                                     true);
        g.setGradientFill (shadow);
        g.fillEllipse (centre.x - maxR * 1.08f, centre.y - maxR * 0.96f, maxR * 2.16f, maxR * 2.16f);
    }

    // 1. Outer brushed steel dress washer
    {
        juce::ColourGradient washerGrad (juce::Colour (0xFFE4E8EC),
                                         centre.x - maxR, centre.y - maxR,
                                         juce::Colour (0xFF7D858C),
                                         centre.x + maxR, centre.y + maxR,
                                         false);
        washerGrad.addColour (0.5, juce::Colour (0xFFB8C0C7));
        g.setGradientFill (washerGrad);
        g.fillEllipse (centre.x - maxR, centre.y - maxR, maxR * 2.0f, maxR * 2.0f);

        g.setColour (juce::Colour (0xFF3E464C));
        g.drawEllipse (centre.x - maxR, centre.y - maxR, maxR * 2.0f, maxR * 2.0f, 1.2f);
    }

    // 2. Hexagonal mounting nut
    {
        const float hexR = maxR * 0.84f;
        juce::Path hexPath;
        for (int i = 0; i < 6; ++i)
        {
            const float a = juce::MathConstants<float>::pi / 6.0f
                          + static_cast<float> (i) * (juce::MathConstants<float>::pi / 3.0f);
            const float px = centre.x + hexR * std::cos (a);
            const float py = centre.y + hexR * std::sin (a);
            if (i == 0)
                hexPath.startNewSubPath (px, py);
            else
                hexPath.lineTo (px, py);
        }
        hexPath.closeSubPath();

        juce::ColourGradient hexGrad (juce::Colour (0xFFF2F5F7),
                                      centre.x - hexR, centre.y - hexR,
                                      juce::Colour (0xFF697178),
                                      centre.x + hexR, centre.y + hexR,
                                      false);
        hexGrad.addColour (0.45, juce::Colour (0xFFBCC3C9));
        g.setGradientFill (hexGrad);
        g.fillPath (hexPath);

        g.setColour (juce::Colour (0xFF3A4146));
        g.strokePath (hexPath, juce::PathStrokeType (1.3f, juce::PathStrokeType::mitered));
    }

    // 3. Dark threaded collar / bushing recess
    const float collarR = maxR * 0.62f;
    g.setColour (juce::Colour (0xFF1F2527));
    g.fillEllipse (centre.x - collarR, centre.y - collarR, collarR * 2.0f, collarR * 2.0f);

    // 4. Polished chrome actuator plunger (depresses slightly on click)
    const float pressScale = shouldDrawButtonAsDown ? 0.93f : 1.0f;
    const float plungerR = maxR * 0.50f * pressScale;
    const auto plungerOffset = shouldDrawButtonAsDown ? juce::Point<float> (0.0f, 1.2f)
                                                      : juce::Point<float> (0.0f, 0.0f);
    const auto pCentre = centre + plungerOffset;

    juce::ColourGradient plungerGrad (juce::Colour (0xFFFFFFFF),
                                      pCentre.x - plungerR * 0.45f, pCentre.y - plungerR * 0.50f,
                                      juce::Colour (0xFF7B838B),
                                      pCentre.x + plungerR * 0.70f, pCentre.y + plungerR * 0.75f,
                                      true);
    plungerGrad.addColour (0.48, juce::Colour (0xFFD5DBE0));
    g.setGradientFill (plungerGrad);
    g.fillEllipse (pCentre.x - plungerR, pCentre.y - plungerR, plungerR * 2.0f, plungerR * 2.0f);

    // Specular chrome ring & highlight
    if (shouldDrawButtonAsHighlighted)
    {
        g.setColour (PedalPalette::kSilkscreenYellow.withAlpha (0.50f));
        g.drawEllipse (centre.x - maxR * 1.03f, centre.y - maxR * 1.03f, maxR * 2.06f, maxR * 2.06f, 1.5f);
    }
    g.setColour (juce::Colour (0xAAFFFFFF));
    g.drawEllipse (pCentre.x - plungerR * 0.75f, pCentre.y - plungerR * 0.75f,
                   plungerR * 1.5f, plungerR * 1.5f, 0.9f);
}

void PedalLookAndFeel::drawGeminiSparkle (juce::Graphics& g,
                                          juce::Rectangle<float> bounds,
                                          juce::Colour colour)
{
    const auto c = bounds.getCentre();
    const float rx = bounds.getWidth() * 0.5f;
    const float ry = bounds.getHeight() * 0.5f;
    // Concave cubic/quadratic Bezier control pull toward centre for signature Gemini 4-point star
    const float ctrlX = rx * 0.14f;
    const float ctrlY = ry * 0.14f;

    juce::Path star;
    star.startNewSubPath (c.x, c.y - ry); // Top tip
    star.quadraticTo (c.x + ctrlX, c.y - ctrlY, c.x + rx, c.y); // Right tip
    star.quadraticTo (c.x + ctrlX, c.y + ctrlY, c.x, c.y + ry); // Bottom tip
    star.quadraticTo (c.x - ctrlX, c.y + ctrlY, c.x - rx, c.y); // Left tip
    star.quadraticTo (c.x - ctrlX, c.y - ctrlY, c.x, c.y - ry); // Back to top
    star.closeSubPath();

    g.setColour (colour);
    g.fillPath (star);
}

void PedalLookAndFeel::drawWingedEmblem (juce::Graphics& g,
                                         juce::Point<float> switchCentre,
                                         float switchRadius,
                                         float wingSpanWidth,
                                         juce::Colour colour)
{
    g.setColour (colour);
    const float stroke = std::max (1.6f, switchRadius * 0.085f);
    const juce::PathStrokeType strokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

    // Subtle circular silkscreen collar arcs around the footswitch
    const float ringR = switchRadius * 1.16f;
    {
        juce::Path arcPath;
        arcPath.addCentredArc (switchCentre.x, switchCentre.y, ringR, ringR,
                               0.0f,
                               juce::MathConstants<float>::pi * 0.72f,
                               juce::MathConstants<float>::pi * 1.28f,
                               true);
        arcPath.addCentredArc (switchCentre.x, switchCentre.y, ringR, ringR,
                               0.0f,
                               -juce::MathConstants<float>::pi * 0.28f,
                               juce::MathConstants<float>::pi * 0.28f,
                               true);
        g.strokePath (arcPath, strokeType);
    }

    // Draw mirrored left (-1) and right (+1) 3-tier vintage wing feathers matching reference photo
    for (int side : { -1, 1 })
    {
        const float dir = static_cast<float> (side);
        const float innerX = switchCentre.x + dir * (ringR * 0.96f);

        const float yTop = switchCentre.y - switchRadius * 0.46f;
        const float yMid1 = switchCentre.y - switchRadius * 0.14f;
        const float yMid2 = switchCentre.y + switchRadius * 0.18f;
        const float yBot  = switchCentre.y + switchRadius * 0.48f;

        const float xOuter1 = switchCentre.x + dir * wingSpanWidth;
        const float xOuter2 = switchCentre.x + dir * (wingSpanWidth * 0.80f);
        const float xOuter3 = switchCentre.x + dir * (wingSpanWidth * 0.60f);

        juce::Path wing;
        // Tier 1 (longest upper feather with curved vintage tip)
        wing.startNewSubPath (innerX * 0.99f + dir * 1.0f, yTop);
        wing.lineTo (xOuter1, yTop);
        wing.quadraticTo (xOuter1 - dir * stroke * 1.2f, yMid1, xOuter2 * 0.96f + innerX * 0.04f, yMid1);
        wing.lineTo (innerX, yMid1);

        // Tier 2 (middle feather)
        wing.startNewSubPath (innerX, yMid1);
        wing.lineTo (xOuter2, yMid1);
        wing.quadraticTo (xOuter2 - dir * stroke * 1.1f, yMid2, xOuter3 * 0.96f + innerX * 0.04f, yMid2);
        wing.lineTo (innerX, yMid2);

        // Tier 3 (lower feather)
        wing.startNewSubPath (innerX + dir * 1.5f, yMid2);
        wing.lineTo (xOuter3, yMid2);
        wing.quadraticTo (xOuter3 - dir * stroke * 1.1f, yBot, innerX + dir * 4.0f, yBot);

        g.strokePath (wing, strokeType);
    }
}

} // namespace fgc::gui
