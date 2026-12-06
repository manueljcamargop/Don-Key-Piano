#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>

namespace donkey::ui
{

namespace Palette
{
    inline const juce::Colour bgChassis     { 0xff141311 };
    inline const juce::Colour bgHeader      { 0xff191714 };
    inline const juce::Colour bgPanel       { 0xff1b1916 };
    inline const juce::Colour bgPanelInner  { 0xff141210 };
    inline const juce::Colour borderDark    { 0xff090807 };
    inline const juce::Colour borderSubtle  { 0xff322d26 };
    inline const juce::Colour goldAccent    { 0xffd4ab68 };
    inline const juce::Colour goldMuted     { 0xff8f7447 };
    inline const juce::Colour textPrimary   { 0xffe9e2d5 };
    inline const juce::Colour textSecondary { 0xffa69c8b };
    inline const juce::Colour textMuted     { 0xff6f675b };
} // namespace Palette

class DonKeyLookAndFeel : public juce::LookAndFeel_V4
{
public:
    DonKeyLookAndFeel()
    {
        setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff211e1a));
        setColour (juce::ComboBox::textColourId, Palette::textPrimary);
        setColour (juce::ComboBox::outlineColourId, Palette::borderSubtle);
        setColour (juce::ComboBox::arrowColourId, Palette::goldAccent);
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff1d1b18));
        setColour (juce::PopupMenu::textColourId, Palette::textPrimary);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff3a3123));
        setColour (juce::PopupMenu::highlightedTextColourId, Palette::goldAccent);
    }

    void drawRotarySlider (juce::Graphics& g,
                           int x, int y, int width, int height,
                           float sliderPosProportional,
                           float rotaryStartAngle,
                           float rotaryEndAngle,
                           juce::Slider& slider) override
    {
        const bool isGold = static_cast<bool> (slider.getProperties().getWithDefault ("goldKnob", false));
        const bool isBipolar = static_cast<bool> (slider.getProperties().getWithDefault ("bipolar", false));

        const float size = static_cast<float> (juce::jmin (width, height));
        const float cx = static_cast<float> (x) + static_cast<float> (width) * 0.5f;
        const float cy = static_cast<float> (y) + static_cast<float> (height) * 0.5f;
        const float outerRadius = size * 0.44f;
        const float knobRadius = outerRadius * 0.78f;

        // Tick dots around arc
        const int numTicks = 11;
        for (int i = 0; i < numTicks; ++i)
        {
            const float t = static_cast<float> (i) / static_cast<float> (numTicks - 1);
            const float a = rotaryStartAngle + t * (rotaryEndAngle - rotaryStartAngle);
            const float tr = outerRadius * 0.98f;
            const float tx = cx + std::sin (a) * tr;
            const float ty = cy - std::cos (a) * tr;
            const bool active = isBipolar
                ? ((sliderPosProportional >= 0.5f && t >= 0.5f && t <= sliderPosProportional)
                   || (sliderPosProportional < 0.5f && t <= 0.5f && t >= sliderPosProportional))
                : (t <= sliderPosProportional + 0.02f);

            g.setColour (active ? Palette::goldAccent.withAlpha (0.85f) : Palette::textMuted.withAlpha (0.38f));
            g.fillEllipse (tx - 1.1f, ty - 1.1f, 2.2f, 2.2f);
        }

        // Value arc track
        const float trackR = outerRadius * 0.87f;
        juce::Path trackPath;
        trackPath.addCentredArc (cx, cy, trackR, trackR, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
        g.setColour (juce::Colour (0xff0d0c0a));
        g.strokePath (trackPath, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const float angle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);
        const float arcStart = isBipolar ? (rotaryStartAngle + 0.5f * (rotaryEndAngle - rotaryStartAngle)) : rotaryStartAngle;
        if (std::abs (angle - arcStart) > 0.01f)
        {
            juce::Path valPath;
            valPath.addCentredArc (cx, cy, trackR, trackR, 0.0f,
                                   std::min (arcStart, angle), std::max (arcStart, angle), true);
            g.setColour (isGold ? Palette::goldAccent : juce::Colour (0xffc9b289));
            g.strokePath (valPath, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // Drop shadow
        g.setColour (juce::Colours::black.withAlpha (0.65f));
        g.fillEllipse (cx - knobRadius + 1.0f, cy - knobRadius + 2.5f, knobRadius * 2.0f, knobRadius * 2.0f);

        // Outer metallic bezel
        const juce::Colour bezelTop = isGold ? juce::Colour (0xff8c6d3f) : juce::Colour (0xff666460);
        const juce::Colour bezelBot = isGold ? juce::Colour (0xff2e2212) : juce::Colour (0xff1b1a18);
        juce::ColourGradient bezelGrad (bezelTop, cx, cy - knobRadius, bezelBot, cx, cy + knobRadius, false);
        g.setGradientFill (bezelGrad);
        g.fillEllipse (cx - knobRadius, cy - knobRadius, knobRadius * 2.0f, knobRadius * 2.0f);

        // Inner brushed cap
        const float capR = knobRadius * 0.82f;
        const juce::Colour capTop = isGold ? juce::Colour (0xffd5b074) : juce::Colour (0xffb4b2ae);
        const juce::Colour capMid = isGold ? juce::Colour (0xff7c5e34) : juce::Colour (0xff494845);
        const juce::Colour capBot = isGold ? juce::Colour (0xff4c381c) : juce::Colour (0xff272624);

        juce::ColourGradient capGrad (capTop, cx - capR * 0.35f, cy - capR * 0.65f,
                                      capBot, cx + capR * 0.45f, cy + capR * 0.75f, true);
        capGrad.addColour (0.52, capMid);
        g.setGradientFill (capGrad);
        g.fillEllipse (cx - capR, cy - capR, capR * 2.0f, capR * 2.0f);

        // Rim specular
        g.setColour (juce::Colours::white.withAlpha (0.18f));
        g.drawEllipse (cx - capR, cy - capR, capR * 2.0f, capR * 2.0f, 0.9f);

        // Indicator notch
        const float pInner = capR * 0.24f;
        const float pOuter = capR * 0.88f;
        const float sinA = std::sin (angle);
        const float cosA = std::cos (angle);

        g.setColour (juce::Colour (0xff11100e));
        g.drawLine (cx + sinA * pInner, cy - cosA * pInner,
                    cx + sinA * pOuter, cy - cosA * pOuter, 2.6f);
        g.setColour (isGold ? juce::Colour (0xffffefc8) : juce::Colour (0xfff4efe6));
        g.drawLine (cx + sinA * (pInner + 1.0f), cy - cosA * (pInner + 1.0f),
                    cx + sinA * (pOuter - 0.5f), cy - cosA * (pOuter - 0.5f), 1.5f);
    }

    void drawLinearSlider (juce::Graphics& g,
                           int x, int y, int width, int height,
                           float sliderPos,
                           float /*minSliderPos*/,
                           float /*maxSliderPos*/,
                           const juce::Slider::SliderStyle style,
                           juce::Slider& /*slider*/) override
    {
        if (style != juce::Slider::LinearVertical)
            return;

        const float cx = static_cast<float> (x) + static_cast<float> (width) * 0.5f;
        const float trackW = 6.0f;
        const float topY = static_cast<float> (y) + 6.0f;
        const float botY = static_cast<float> (y + height) - 6.0f;

        // Recessed slot
        g.setColour (juce::Colour (0xff0b0a09));
        g.fillRoundedRectangle (cx - trackW * 0.5f, topY, trackW, botY - topY, 3.0f);
        g.setColour (Palette::borderSubtle);
        g.drawRoundedRectangle (cx - trackW * 0.5f, topY, trackW, botY - topY, 3.0f, 0.8f);

        // Subtle tick marks along fader
        g.setColour (Palette::textMuted.withAlpha (0.45f));
        for (int i = 0; i <= 4; ++i)
        {
            const float ty = topY + (botY - topY) * (static_cast<float> (i) / 4.0f);
            g.drawLine (cx - 10.0f, ty, cx - 5.5f, ty, 1.0f);
            g.drawLine (cx + 5.5f, ty, cx + 10.0f, ty, 1.0f);
        }

        // Machined metallic fader cap
        const float capW = 20.0f;
        const float capH = 14.0f;
        const float cy = juce::jlimit (topY + capH * 0.5f, botY - capH * 0.5f, sliderPos);
        const juce::Rectangle<float> capRect (cx - capW * 0.5f, cy - capH * 0.5f, capW, capH);

        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillRoundedRectangle (capRect.translated (0.0f, 2.0f), 2.5f);

        juce::ColourGradient capGrad (juce::Colour (0xffd5c3a3), capRect.getX(), capRect.getY(),
                                      juce::Colour (0xff594b37), capRect.getX(), capRect.getBottom(), false);
        capGrad.addColour (0.5, juce::Colour (0xff9b8563));
        g.setGradientFill (capGrad);
        g.fillRoundedRectangle (capRect, 2.5f);

        g.setColour (juce::Colour (0xff231d15));
        g.drawRoundedRectangle (capRect, 2.5f, 1.0f);

        // Center notch line on cap
        g.setColour (juce::Colour (0xff191510));
        g.drawLine (capRect.getX() + 3.0f, cy, capRect.getRight() - 3.0f, cy, 1.4f);
    }

    void drawComboBox (juce::Graphics& g, int width, int height, bool /*isButtonDown*/,
                       int /*buttonX*/, int /*buttonY*/, int /*buttonW*/, int /*buttonH*/,
                       juce::ComboBox& box) override
    {
        const auto bounds = juce::Rectangle<float> (0.0f, 0.0f, static_cast<float> (width), static_cast<float> (height)).reduced (0.5f);
        g.setColour (juce::Colour (0xff12100e));
        g.fillRoundedRectangle (bounds, 4.0f);
        g.setColour (box.isMouseOver() ? Palette::goldMuted : Palette::borderSubtle);
        g.drawRoundedRectangle (bounds, 4.0f, 1.0f);
    }
};

} // namespace donkey::ui
