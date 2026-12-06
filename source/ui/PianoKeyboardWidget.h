#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <functional>

namespace donkey::ui
{

class PianoKeyboardWidget : public juce::Component
{
public:
    static constexpr int kLowestNote = 21;  // A0
    static constexpr int kHighestNote = 108; // C8 (88 keys)

    explicit PianoKeyboardWidget (juce::MidiKeyboardState& state)
        : keyboardState (state)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void setPedalStates (bool soft, bool sostenuto, bool sustain)
    {
        if (softDown != soft || sostenutoDown != sostenuto || sustainDown != sustain)
        {
            softDown = soft;
            sostenutoDown = sostenuto;
            sustainDown = sustain;
            repaint();
        }
    }

    std::function<void (int ccNumber, bool down)> onPedalClicked;

    void refreshNoteStates()
    {
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();
        const float pedalZoneHeight = 46.0f;
        const float feltStripHeight = 7.0f;
        const float keybedBottom = bounds.getBottom() - pedalZoneHeight;
        const juce::Rectangle<float> keybedRect (bounds.getX() + 14.0f, bounds.getY(),
                                                 bounds.getWidth() - 28.0f, keybedBottom - bounds.getY());

        // Dark mahogany cheek blocks on left & right of keyboard
        g.setColour (juce::Colour (0xff110c09));
        g.fillRect (bounds.getX(), bounds.getY(), 14.0f, keybedRect.getHeight() + 6.0f);
        g.fillRect (keybedRect.getRight(), bounds.getY(), 14.0f, keybedRect.getHeight() + 6.0f);

        // Hardwood floor beneath keybed + pedals
        const juce::Rectangle<float> floorRect (bounds.getX(), keybedBottom, bounds.getWidth(), pedalZoneHeight);
        juce::ColourGradient floorGrad (juce::Colour (0xff120e0b), 0.0f, floorRect.getY(),
                                        juce::Colour (0xff231a13), 0.0f, floorRect.getBottom(), false);
        g.setGradientFill (floorGrad);
        g.fillRect (floorRect);

        // Red felt strip above keys
        const juce::Rectangle<float> feltRect (keybedRect.getX(), keybedRect.getY(), keybedRect.getWidth(), feltStripHeight);
        g.setColour (juce::Colour (0xff6e1819));
        g.fillRect (feltRect);
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.drawLine (feltRect.getX(), feltRect.getBottom(), feltRect.getRight(), feltRect.getBottom(), 1.5f);

        const juce::Rectangle<float> keysArea = keybedRect.withTop (feltRect.getBottom());

        // Count white keys (52 for 88-key piano)
        constexpr int kNumWhiteKeys = 52;
        const float whiteW = keysArea.getWidth() / static_cast<float> (kNumWhiteKeys);
        const float whiteH = keysArea.getHeight();
        const float blackW = whiteW * 0.62f;
        const float blackH = whiteH * 0.62f;

        // Draw white keys first
        int whiteIdx = 0;
        for (int note = kLowestNote; note <= kHighestNote; ++note)
        {
            if (isBlackKey (note))
                continue;

            const float kx = keysArea.getX() + static_cast<float> (whiteIdx) * whiteW;
            const juce::Rectangle<float> kr (kx, keysArea.getY(), whiteW - 0.7f, whiteH);
            const bool down = keyboardState.isNoteOnForChannels (0xffff, note);

            juce::ColourGradient wg (down ? juce::Colour (0xffdfd3b8) : juce::Colour (0xfff7f3ea),
                                     kr.getX(), kr.getY(),
                                     down ? juce::Colour (0xffc2b18c) : juce::Colour (0xffe3dccd),
                                     kr.getX(), kr.getBottom(), false);
            g.setGradientFill (wg);
            g.fillRoundedRectangle (kr, 1.5f);

            // Key lip bevel at bottom
            const float lipH = down ? 2.5f : 5.0f;
            g.setColour (down ? juce::Colour (0xff9b8a6b) : juce::Colour (0xffc8bfa9));
            g.fillRect (kr.getX(), kr.getBottom() - lipH, kr.getWidth(), lipH);

            if (down)
            {
                g.setColour (juce::Colour (0xffd4ab68).withAlpha (0.35f));
                g.fillRect (kr);
            }

            g.setColour (juce::Colour (0xff2c2823));
            g.drawRect (kr, 0.6f);

            ++whiteIdx;
        }

        // Top keybed shadow onto white keys
        juce::ColourGradient topShadow (juce::Colours::black.withAlpha (0.45f), 0.0f, keysArea.getY(),
                                        juce::Colours::transparentBlack, 0.0f, keysArea.getY() + 8.0f, false);
        g.setGradientFill (topShadow);
        g.fillRect (keysArea.getX(), keysArea.getY(), keysArea.getWidth(), 8.0f);

        // Draw black keys on top
        whiteIdx = 0;
        for (int note = kLowestNote; note <= kHighestNote; ++note)
        {
            if (! isBlackKey (note))
            {
                ++whiteIdx;
                continue;
            }

            // Black key sits between previous white key (whiteIdx - 1) and next white key (whiteIdx)
            const float boundaryX = keysArea.getX() + static_cast<float> (whiteIdx) * whiteW;
            const float bx = boundaryX - blackW * 0.5f;
            const juce::Rectangle<float> br (bx, keysArea.getY(), blackW, blackH);
            const bool down = keyboardState.isNoteOnForChannels (0xffff, note);

            // Drop shadow onto white keys
            g.setColour (juce::Colours::black.withAlpha (0.45f));
            g.fillRoundedRectangle (br.translated (1.2f, 2.0f), 1.5f);

            // Ebony key body
            juce::ColourGradient bg (down ? juce::Colour (0xff453928) : juce::Colour (0xff2c2a27),
                                     br.getX(), br.getY(),
                                     down ? juce::Colour (0xff201a12) : juce::Colour (0xff0e0d0c),
                                     br.getX(), br.getBottom(), false);
            g.setGradientFill (bg);
            g.fillRoundedRectangle (br, 1.5f);

            // Specular highlight on top face
            const auto innerFace = br.reduced (1.4f, 1.8f).withTrimmedBottom (down ? 3.0f : 6.0f);
            g.setColour (down ? juce::Colour (0xffd4ab68).withAlpha (0.40f) : juce::Colours::white.withAlpha (0.12f));
            g.fillRoundedRectangle (innerFace, 1.0f);

            g.setColour (juce::Colours::black);
            g.drawRoundedRectangle (br, 1.5f, 0.8f);
        }

        // Keybed underside shadow over hardwood floor
        g.setColour (juce::Colours::black.withAlpha (0.75f));
        g.fillRect (bounds.getX(), keybedBottom, bounds.getWidth(), 4.0f);

        // Draw 3 realistic brass pedals centered at bottom
        drawPedals (g, floorRect);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto pos = e.position;
        if (const int pedal = hitTestPedal (pos); pedal >= 0)
        {
            if (onPedalClicked != nullptr)
            {
                if (pedal == 0)
                    onPedalClicked (67, ! softDown);
                else if (pedal == 1)
                    onPedalClicked (66, ! sostenutoDown);
                else if (pedal == 2)
                    onPedalClicked (64, ! sustainDown);
            }
            return;
        }

        const int note = hitTestNote (pos);
        if (note >= kLowestNote)
        {
            mouseActiveNote = note;
            const float relY = juce::jlimit (0.25f, 1.0f, pos.y / juce::jmax (1.0f, static_cast<float> (getHeight()) - 46.0f));
            keyboardState.noteOn (1, note, relY);
            repaint();
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (mouseActiveNote < 0 && hitTestPedal (e.position) >= 0)
            return;

        const int note = hitTestNote (e.position);
        if (note != mouseActiveNote)
        {
            if (mouseActiveNote >= kLowestNote)
                keyboardState.noteOff (1, mouseActiveNote, 0.5f);

            mouseActiveNote = note;
            if (mouseActiveNote >= kLowestNote)
                keyboardState.noteOn (1, mouseActiveNote, 0.78f);

            repaint();
        }
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (mouseActiveNote >= kLowestNote)
        {
            keyboardState.noteOff (1, mouseActiveNote, 0.5f);
            mouseActiveNote = -1;
            repaint();
        }
    }

private:
    static bool isBlackKey (int midiNote) noexcept
    {
        const int pc = midiNote % 12;
        return pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
    }

    void computePedalRects (juce::Rectangle<float> floorRect, std::array<juce::Rectangle<float>, 3>& outRects) const
    {
        const float cx = floorRect.getCentreX();
        const float pedalW = 16.0f;
        const float pedalH = 26.0f;
        const float spacing = 34.0f;
        const float y = floorRect.getY() + 9.0f;

        outRects[0] = { cx - spacing - pedalW * 0.5f, y, pedalW, pedalH };
        outRects[1] = { cx - pedalW * 0.5f, y, pedalW, pedalH };
        outRects[2] = { cx + spacing - pedalW * 0.5f, y, pedalW, pedalH };
    }

    void drawPedals (juce::Graphics& g, juce::Rectangle<float> floorRect) const
    {
        std::array<juce::Rectangle<float>, 3> rects;
        computePedalRects (floorRect, rects);
        const std::array<bool, 3> states { softDown, sostenutoDown, sustainDown };
        const std::array<const char*, 3> labels { "SOFT", "SOST", "SUSTAIN" };

        // Lyre box behind pedals
        const float lyreW = 112.0f;
        g.setColour (juce::Colour (0xff0d0a08));
        g.fillRoundedRectangle (floorRect.getCentreX() - lyreW * 0.5f, floorRect.getY(), lyreW, 14.0f, 3.0f);

        for (size_t i = 0; i < 3; ++i)
        {
            const bool down = states[i];
            auto r = rects[i].translated (0.0f, down ? 3.5f : 0.0f);

            // Pedal shadow on floor
            g.setColour (juce::Colours::black.withAlpha (0.65f));
            g.fillEllipse (r.getX() - 2.0f, r.getBottom() - 4.0f, r.getWidth() + 4.0f, 8.0f);

            // Brass pedal shaft & spoon
            juce::Path p;
            const float midX = r.getCentreX();
            p.startNewSubPath (midX - 3.5f, r.getY());
            p.lineTo (midX + 3.5f, r.getY());
            p.lineTo (r.getRight(), r.getBottom() - 6.0f);
            p.quadraticTo (midX, r.getBottom() + 3.0f, r.getX(), r.getBottom() - 6.0f);
            p.closeSubPath();

            const juce::Colour cTop = down ? juce::Colour (0xfff2d291) : juce::Colour (0xffcfa964);
            const juce::Colour cBot = down ? juce::Colour (0xff9b783c) : juce::Colour (0xff6b5227);
            juce::ColourGradient pg (cTop, r.getX(), r.getY(), cBot, r.getRight(), r.getBottom(), false);
            g.setGradientFill (pg);
            g.fillPath (p);

            g.setColour (down ? juce::Colour (0xfffff2cc) : juce::Colour (0xff3c2d15));
            g.strokePath (p, juce::PathStrokeType (1.0f));

            g.setFont (juce::FontOptions (8.5f, juce::Font::bold));
            g.setColour (down ? juce::Colour (0xffd4ab68) : juce::Colour (0xff7b7162));
            g.drawText (labels[i], static_cast<int> (rects[i].getX() - 10.0f),
                        static_cast<int> (floorRect.getBottom() - 12.0f),
                        static_cast<int> (rects[i].getWidth() + 20.0f), 11,
                        juce::Justification::centred);
        }
    }

    int hitTestPedal (juce::Point<float> pos) const
    {
        const auto bounds = getLocalBounds().toFloat();
        const float pedalZoneHeight = 46.0f;
        const float keybedBottom = bounds.getBottom() - pedalZoneHeight;
        if (pos.y < keybedBottom)
            return -1;

        const juce::Rectangle<float> floorRect (bounds.getX(), keybedBottom, bounds.getWidth(), pedalZoneHeight);
        std::array<juce::Rectangle<float>, 3> rects;
        computePedalRects (floorRect, rects);
        for (int i = 0; i < 3; ++i)
        {
            if (rects[static_cast<size_t> (i)].expanded (6.0f, 8.0f).contains (pos))
                return i;
        }
        return -1;
    }

    int hitTestNote (juce::Point<float> pos) const
    {
        const auto bounds = getLocalBounds().toFloat();
        const float pedalZoneHeight = 46.0f;
        const float feltStripHeight = 7.0f;
        const float keybedBottom = bounds.getBottom() - pedalZoneHeight;
        const juce::Rectangle<float> keysArea (bounds.getX() + 14.0f, bounds.getY() + feltStripHeight,
                                                 bounds.getWidth() - 28.0f, keybedBottom - bounds.getY() - feltStripHeight);

        if (! keysArea.contains (pos))
            return -1;

        constexpr int kNumWhiteKeys = 52;
        const float whiteW = keysArea.getWidth() / static_cast<float> (kNumWhiteKeys);
        const float blackW = whiteW * 0.62f;
        const float blackH = keysArea.getHeight() * 0.62f;

        // Check black keys first
        if (pos.y <= keysArea.getY() + blackH)
        {
            int whiteIdx = 0;
            for (int note = kLowestNote; note <= kHighestNote; ++note)
            {
                if (! isBlackKey (note))
                {
                    ++whiteIdx;
                    continue;
                }
                const float boundaryX = keysArea.getX() + static_cast<float> (whiteIdx) * whiteW;
                const juce::Rectangle<float> br (boundaryX - blackW * 0.5f, keysArea.getY(), blackW, blackH);
                if (br.contains (pos))
                    return note;
            }
        }

        // Then white keys
        int whiteIdx = 0;
        for (int note = kLowestNote; note <= kHighestNote; ++note)
        {
            if (isBlackKey (note))
                continue;
            const float kx = keysArea.getX() + static_cast<float> (whiteIdx) * whiteW;
            const juce::Rectangle<float> kr (kx, keysArea.getY(), whiteW, keysArea.getHeight());
            if (kr.contains (pos))
                return note;
            ++whiteIdx;
        }
        return -1;
    }

    juce::MidiKeyboardState& keyboardState;
    int mouseActiveNote = -1;
    bool softDown = false;
    bool sostenutoDown = false;
    bool sustainDown = false;
};

} // namespace donkey::ui
