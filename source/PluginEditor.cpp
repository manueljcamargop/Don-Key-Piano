#include "PluginEditor.h"
#include "BinaryData.h"

namespace donkey
{

DonKeyPianoEditor::DonKeyPianoEditor (DonKeyPianoProcessor& p)
    : AudioProcessorEditor (&p),
      audioProcessor (p),
      pianoKeyboard (p.getKeyboardState())
{
    setLookAndFeel (&lnf);

    harpImage = juce::ImageCache::getFromMemory (BinaryData::piano_harp_jpg, BinaryData::piano_harp_jpgSize);

    setSize (1120, 590);
    setResizable (true, true);
    setResizeLimits (940, 520, 1500, 900);

    // Header model selector & buttons
    auto styleNavBtn = [] (juce::TextButton& b)
    {
        b.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff1a1714));
        b.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff2c2419));
        b.setColour (juce::TextButton::textColourOffId, ui::Palette::textPrimary);
        b.setColour (juce::TextButton::textColourOnId, ui::Palette::goldAccent);
    };

    styleNavBtn (prevModelBtn);
    styleNavBtn (nextModelBtn);
    styleNavBtn (loadSfzButton);

    prevModelBtn.onClick = [this]
    {
        const int idx = modelSelector.getSelectedItemIndex();
        const int next = (idx <= 0 || idx > 2) ? 2 : (idx - 1);
        modelSelector.setSelectedItemIndex (next, juce::sendNotification);
    };
    nextModelBtn.onClick = [this]
    {
        const int idx = modelSelector.getSelectedItemIndex();
        const int next = (idx >= 2 || idx < 0) ? 0 : (idx + 1);
        modelSelector.setSelectedItemIndex (next, juce::sendNotification);
    };

    addAndMakeVisible (prevModelBtn);
    addAndMakeVisible (nextModelBtn);

    modelSelector.addItem ("Studio Grand C5 (Yamaha)", 1);
    modelSelector.addItem ("Kawai Upright KW", 2);
    modelSelector.addItem (juce::String::fromUTF8 ("Concert Grand D (Alta RAM)"), 3);
    modelSelector.addItem ("Custom SFZ...", 4);
    modelSelector.setTooltip (juce::String::fromUTF8 ("Selecciona el modelo de piano. Concert Grand D (Steinway) usa mucha más RAM (1-3+ GB)."));
    modelSelector.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (modelSelector);
    modelAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        audioProcessor.getAPVTS(), "pianoModel", modelSelector);

    loadSfzButton.setTooltip ("Cargar archivo .sfz personalizado");
    loadSfzButton.onClick = [this]
    {
        fileChooser = std::make_unique<juce::FileChooser> ("Seleccionar archivo SFZ de piano", juce::File(), "*.sfz");
        fileChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [this] (const juce::FileChooser& fc)
                                  {
                                      const auto f = fc.getResult();
                                      if (f.existsAsFile())
                                          audioProcessor.loadCustomSfzFile (f);
                                  });
    };
    addAndMakeVisible (loadSfzButton);

    // Preset tabs
    auto initTab = [this] (juce::TextButton& btn, int tabIdx)
    {
        btn.setClickingTogglesState (false);
        btn.onClick = [this, tabIdx]
        {
            updatePresetTabHighlight (tabIdx);
            audioProcessor.applyCharacterPreset (tabIdx);
        };
        addAndMakeVisible (btn);
    };
    initTab (presetStudioBtn, 0);
    initTab (presetConcertBtn, 1);
    initTab (presetIntimateBtn, 2);
    updatePresetTabHighlight (0);

    // Master Volume knob
    masterVolSlider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    masterVolSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    masterVolSlider.setTooltip ("Volumen maestro (dB)");
    addAndMakeVisible (masterVolSlider);
    masterVolAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        audioProcessor.getAPVTS(), "masterGain", masterVolSlider);

    // Left rack: ACÚSTICA
    configureKnob (resonanceSlider, resonanceLabel, "Resonancia de pedal");
    configureKnob (keyNoiseSlider, keyNoiseLabel, "Ruido de teclas");
    configureKnob (pedalNoiseSlider, pedalNoiseLabel, "Ruido de pedal", true);

    micDistanceSlider.setSliderStyle (juce::Slider::LinearVertical);
    micDistanceSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    micDistanceSlider.setTooltip (juce::String::fromUTF8 ("Distancia de micrófonos (Cerca / Lejos)"));
    addAndMakeVisible (micDistanceSlider);

    auto styleTinyLabel = [] (juce::Label& l, const juce::String& txt, juce::Justification just = juce::Justification::centred)
    {
        l.setText (txt, juce::dontSendNotification);
        l.setFont (juce::FontOptions (11.5f));
        l.setColour (juce::Label::textColourId, ui::Palette::textSecondary);
        l.setJustificationType (just);
    };
    styleTinyLabel (micTitleLabel, juce::String::fromUTF8 ("Posición de micrófono"));
    micTitleLabel.setColour (juce::Label::textColourId, ui::Palette::textPrimary);
    styleTinyLabel (micNearLabel, "Cerca", juce::Justification::centredRight);
    styleTinyLabel (micFarLabel, "Lejos", juce::Justification::centredRight);
    addAndMakeVisible (micTitleLabel);
    addAndMakeVisible (micNearLabel);
    addAndMakeVisible (micFarLabel);

    auto& apvts = audioProcessor.getAPVTS();
    resonanceAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "sustainResonance", resonanceSlider);
    keyNoiseAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "releaseNoise", keyNoiseSlider);
    pedalNoiseAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "pedalNoise", pedalNoiseSlider);
    micDistanceAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "micDistance", micDistanceSlider);

    // Right rack: AMBIENTE y EFECTOS
    configureKnob (reverbSlider, reverbLabel, juce::String::fromUTF8 ("Reverberación natural"));

    styleTinyLabel (eqTitleLabel, juce::String::fromUTF8 ("Ecualización"));
    eqTitleLabel.setColour (juce::Label::textColourId, ui::Palette::textPrimary);
    addAndMakeVisible (eqTitleLabel);

    configureKnob (eqLowSlider, eqLowLabel, "Graves", false, true, 14.0f);
    configureKnob (eqMidSlider, eqMidLabel, "Medios", false, true, 14.0f);
    configureKnob (eqHighSlider, eqHighLabel, "Agudos", false, true, 14.0f);

    configureKnob (compSlider, compLabel, juce::String::fromUTF8 ("Compresión"));

    configureKnob (toneSlider, toneTitleLabel, "Timbre", true, true);
    styleTinyLabel (toneSoftLabel, "Suave", juce::Justification::centredRight);
    styleTinyLabel (toneBrightLabel, "Brillante", juce::Justification::centredLeft);
    addAndMakeVisible (toneSoftLabel);
    addAndMakeVisible (toneBrightLabel);

    reverbAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "reverbMix", reverbSlider);
    eqLowAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "eqLow", eqLowSlider);
    eqMidAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "eqMid", eqMidSlider);
    eqHighAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "eqHigh", eqHighSlider);
    compAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "compression", compSlider);
    toneAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "tone", toneSlider);

    // Playable keyboard + clickable 3 pedals
    pianoKeyboard.onPedalClicked = [this] (int cc, bool down)
    {
        audioProcessor.injectPedalCcFromUi (cc, down);
    };
    addAndMakeVisible (pianoKeyboard);

    // Bottom status & credits
    statusLabel.setFont (juce::FontOptions (11.0f));
    statusLabel.setColour (juce::Label::textColourId, ui::Palette::textSecondary);
    addAndMakeVisible (statusLabel);

    creditsLabel.setFont (juce::FontOptions (11.0f));
    creditsLabel.setJustificationType (juce::Justification::centredRight);
    creditsLabel.setColour (juce::Label::textColourId, ui::Palette::textMuted);
    addAndMakeVisible (creditsLabel);

    timerCallback();
    startTimerHz (24);
}

DonKeyPianoEditor::~DonKeyPianoEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void DonKeyPianoEditor::configureKnob (juce::Slider& slider, juce::Label& label, const juce::String& text,
                                       bool isGold, bool isBipolar, float)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setPopupDisplayEnabled (true, true, this);
    slider.getProperties().set ("goldKnob", isGold);
    slider.getProperties().set ("bipolar", isBipolar);
    addAndMakeVisible (slider);

    label.setText (text, juce::dontSendNotification);
    label.setFont (juce::FontOptions (12.0f));
    label.setColour (juce::Label::textColourId, ui::Palette::textPrimary);
    label.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (label);
}

void DonKeyPianoEditor::updatePresetTabHighlight (int activeTab)
{
    activePresetTab = activeTab;
    const std::array<juce::TextButton*, 3> tabs { &presetStudioBtn, &presetConcertBtn, &presetIntimateBtn };
    for (int i = 0; i < 3; ++i)
    {
        const bool isActive = (i == activeTab);
        tabs[static_cast<size_t> (i)]->setColour (juce::TextButton::buttonColourId,
                                                   isActive ? juce::Colour (0xff31281d) : juce::Colour (0xff191714));
        tabs[static_cast<size_t> (i)]->setColour (juce::TextButton::textColourOffId,
                                                   isActive ? ui::Palette::goldAccent : ui::Palette::textSecondary);
    }
}

void DonKeyPianoEditor::paint (juce::Graphics& g)
{
    // Main chassis background
    g.fillAll (ui::Palette::bgChassis);

    // Header gradient bar
    {
        juce::ColourGradient hg (juce::Colour (0xff23201c), 0.0f, static_cast<float> (headerBounds.getY()),
                                 juce::Colour (0xff151311), 0.0f, static_cast<float> (headerBounds.getBottom()), false);
        g.setGradientFill (hg);
        g.fillRect (headerBounds);

        g.setColour (ui::Palette::borderSubtle);
        g.drawLine (0.0f, static_cast<float> (headerBounds.getBottom()),
                    static_cast<float> (getWidth()), static_cast<float> (headerBounds.getBottom()), 1.0f);
    }

    // Top-left emblem + DON-KEY PIANO VST3 title
    {
        const float logoCx = 28.0f;
        const float logoCy = static_cast<float> (headerBounds.getCentreY());
        g.setColour (ui::Palette::goldAccent.withAlpha (0.88f));
        g.drawEllipse (logoCx - 11.0f, logoCy - 11.0f, 22.0f, 22.0f, 1.8f);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText ("DK", static_cast<int> (logoCx - 11.0f), static_cast<int> (logoCy - 11.0f), 22, 22, juce::Justification::centred);

        g.setFont (juce::FontOptions (17.5f, juce::Font::bold));
        g.setColour (ui::Palette::textPrimary);
        g.drawText ("DON-KEY PIANO", 48, headerBounds.getY(), 170, headerBounds.getHeight(), juce::Justification::centredLeft);

        g.setFont (juce::FontOptions (11.5f));
        g.setColour (ui::Palette::goldMuted);
        g.drawText (juce::String ("VST3 v") + JucePlugin_VersionString, 206, headerBounds.getY() + 2, 86, headerBounds.getHeight(), juce::Justification::centredLeft);
    }

    // Center Piano Harp Artwork
    if (harpImage.isValid())
    {
        auto harpF = harpBounds.toFloat();
        g.saveState();
        g.reduceClipRegion (harpBounds);

        g.drawImage (harpImage, harpF, juce::RectanglePlacement::centred | juce::RectanglePlacement::fillDestination);

        // Edge vignette so top-right rim blends cleanly into chassis
        juce::ColourGradient leftVig (juce::Colour (0xff0b0907).withAlpha (0.75f), harpF.getX(), harpF.getCentreY(),
                                      juce::Colours::transparentBlack, harpF.getX() + 34.0f, harpF.getCentreY(), false);
        g.setGradientFill (leftVig);
        g.fillRect (harpF);

        juce::ColourGradient rightVig (juce::Colours::transparentBlack, harpF.getRight() - 48.0f, harpF.getCentreY(),
                                       juce::Colour (0xff0b0907).withAlpha (0.85f), harpF.getRight(), harpF.getCentreY(), false);
        g.setGradientFill (rightVig);
        g.fillRect (harpF);

        juce::ColourGradient topVig (juce::Colours::black.withAlpha (0.50f), harpF.getCentreX(), harpF.getY(),
                                     juce::Colours::transparentBlack, harpF.getCentreX(), harpF.getY() + 22.0f, false);
        g.setGradientFill (topVig);
        g.fillRect (harpF);

        // Warm subtle glow when notes are sounding
        const int voices = audioProcessor.getActiveVoiceCount();
        if (voices > 0)
        {
            const float glowAlpha = juce::jmin (0.14f, static_cast<float> (voices) * 0.015f);
            g.setColour (ui::Palette::goldAccent.withAlpha (glowAlpha));
            g.fillRect (harpF);
        }

        // Fallboard brass plate / trim above keyboard
        const auto fallboard = harpF.removeFromBottom (10.0f);
        g.setColour (juce::Colour (0xff19110c));
        g.fillRect (fallboard);
        g.setColour (ui::Palette::goldMuted.withAlpha (0.65f));
        g.fillRoundedRectangle (fallboard.getCentreX() - 26.0f, fallboard.getY() + 2.5f, 52.0f, 5.0f, 1.5f);

        // High-RAM warning badge for Concert Grand D (Steinway D / bitKlavier)
        const auto selectedModel = audioProcessor.getSelectedPianoModel();
        if (dsp::SampleBankLoader::isHighRamModel (selectedModel))
        {
            const bool matched = audioProcessor.isActiveBankMatchingModel (selectedModel);
            const size_t ramBytes = matched ? audioProcessor.getActiveBankRamBytes() : 0;
            const juce::String ramText = (matched && ramBytes > 0)
                ? juce::String::fromUTF8 ("ALTO CONSUMO DE RAM  ·  Concert Grand D usando ")
                    + juce::String (dsp::SampleBankLoader::formatBytes (ramBytes)) + " RAM"
                : juce::String::fromUTF8 ("AVISO: ALTO CONSUMO DE RAM  ·  Concert Grand D puede usar 1–3+ GB RAM (recomendado 16 GB)");

            const float pillW = juce::jmin (harpF.getWidth() - 28.0f, 540.0f);
            const float pillH = 26.0f;
            const juce::Rectangle<float> pill (harpF.getCentreX() - pillW * 0.5f, harpF.getY() + 10.0f, pillW, pillH);

            g.setColour (juce::Colour (0xff261b0b).withAlpha (0.90f));
            g.fillRoundedRectangle (pill, 13.0f);
            g.setColour (ui::Palette::goldAccent.withAlpha (0.85f));
            g.drawRoundedRectangle (pill, 13.0f, 1.1f);

            // Crisp vector warning triangle (no font/emoji fallback issues)
            const float triX = pill.getX() + 18.0f;
            const float triY = pill.getCentreY();
            juce::Path tri;
            tri.addTriangle (triX, triY - 6.0f, triX - 6.5f, triY + 5.5f, triX + 6.5f, triY + 5.5f);
            g.setColour (ui::Palette::goldAccent);
            g.fillPath (tri);
            g.setColour (juce::Colour (0xff191208));
            g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
            g.drawText ("!", static_cast<int> (triX - 4.0f), static_cast<int> (triY - 4.0f), 8, 10, juce::Justification::centred);

            g.setColour (juce::Colour (0xfff8dfab));
            g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
            g.drawText (ramText, pill.withTrimmedLeft (30.0f).withTrimmedRight (10.0f).toNearestInt(),
                        juce::Justification::centredLeft, true);
        }

        // Loading percentage overlay meter while decoding samples
        if (isLoadingSamples)
        {
            const float prog = juce::jlimit (0.0f, 1.0f, loadProgress);
            const int pct = juce::jlimit (0, 100, static_cast<int> (std::round (prog * 100.0f)));

            const auto card = harpF.withSizeKeepingCentre (juce::jmin (360.0f, harpF.getWidth() - 28.0f), 58.0f);
            g.setColour (juce::Colour (0xff0d0c0a).withAlpha (0.86f));
            g.fillRoundedRectangle (card, 8.0f);
            g.setColour (ui::Palette::goldMuted.withAlpha (0.85f));
            g.drawRoundedRectangle (card, 8.0f, 1.2f);

            auto inner = card.reduced (14.0f, 9.0f);
            auto textRow = inner.removeFromTop (20.0f);

            g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
            g.setColour (ui::Palette::textPrimary);
            g.drawText (juce::String::fromUTF8 ("Cargando librería de sonidos..."),
                        textRow.withTrimmedRight (52.0f).toNearestInt(), juce::Justification::centredLeft);

            g.setFont (juce::FontOptions (13.5f, juce::Font::bold));
            g.setColour (ui::Palette::goldAccent);
            g.drawText (juce::String (pct) + "%",
                        textRow.removeFromRight (52.0f).toNearestInt(), juce::Justification::centredRight);

            inner.removeFromTop (6.0f);
            const auto barTrack = inner.withHeight (10.0f);
            g.setColour (juce::Colour (0xff1f1c17));
            g.fillRoundedRectangle (barTrack, 5.0f);
            g.setColour (ui::Palette::borderSubtle);
            g.drawRoundedRectangle (barTrack, 5.0f, 0.8f);

            if (prog > 0.005f)
            {
                const auto fillRect = barTrack.withWidth (juce::jmax (10.0f, barTrack.getWidth() * prog)).reduced (1.0f);
                juce::ColourGradient barGrad (juce::Colour (0xffa98245), fillRect.getX(), fillRect.getY(),
                                              juce::Colour (0xfff0cc84), fillRect.getRight(), fillRect.getY(), false);
                g.setGradientFill (barGrad);
                g.fillRoundedRectangle (fillRect, 4.0f);
            }
        }

        g.restoreState();
    }

    // Left & Right Rack Panels
    auto drawRack = [&] (juce::Rectangle<int> bounds, const juce::String& title)
    {
        const auto r = bounds.toFloat().reduced (4.0f);
        g.setColour (ui::Palette::bgPanel);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (ui::Palette::borderSubtle);
        g.drawRoundedRectangle (r, 6.0f, 1.0f);

        const auto hdr = r.withHeight (28.0f);
        g.setColour (juce::Colour (0xff24201b));
        g.fillRoundedRectangle (hdr, 5.0f);
        g.setColour (ui::Palette::borderSubtle);
        g.drawLine (r.getX(), hdr.getBottom(), r.getRight(), hdr.getBottom(), 1.0f);

        g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
        g.setColour (ui::Palette::textPrimary);
        g.drawText (title, hdr.toNearestInt(), juce::Justification::centred);
    };

    drawRack (leftPanelBounds, juce::String::fromUTF8 ("ACÚSTICA"));
    drawRack (rightPanelBounds, "AMBIENTE y EFECTOS");

    // Meters in header right
    drawMeters (g, meterBounds.toFloat());

    // Footer bar separator & compact loading meter
    const float footerTop = static_cast<float> (getHeight() - 22);
    g.setColour (ui::Palette::borderSubtle.withAlpha (0.6f));
    g.drawLine (0.0f, footerTop, static_cast<float> (getWidth()), footerTop, 1.0f);

    if (isLoadingSamples && ! footerProgressBounds.isEmpty())
    {
        const auto track = footerProgressBounds.toFloat().reduced (2.0f, 5.0f);
        g.setColour (juce::Colour (0xff0e0d0b));
        g.fillRoundedRectangle (track, 4.0f);
        g.setColour (ui::Palette::borderSubtle);
        g.drawRoundedRectangle (track, 4.0f, 0.8f);

        const float prog = juce::jlimit (0.0f, 1.0f, loadProgress);
        if (prog > 0.01f)
        {
            g.setColour (ui::Palette::goldAccent);
            g.fillRoundedRectangle (track.withWidth (juce::jmax (6.0f, track.getWidth() * prog)).reduced (1.0f), 3.0f);
        }
    }
}

void DonKeyPianoEditor::drawMeters (juce::Graphics& g, juce::Rectangle<float> area) const
{
    g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    g.setColour (ui::Palette::textSecondary);

    const auto volRow = area.removeFromTop (area.getHeight() * 0.5f).reduced (0.0f, 2.0f);
    const auto midiRow = area.reduced (0.0f, 2.0f);

    g.drawText ("VOL", volRow.withWidth (30.0f).toNearestInt(), juce::Justification::centredLeft);
    g.drawText ("MIDI", midiRow.withWidth (30.0f).toNearestInt(), juce::Justification::centredLeft);

    auto drawSegmentedBar = [&] (juce::Rectangle<float> r, float level, bool isMidi)
    {
        g.setColour (juce::Colour (0xff0c0b09));
        g.fillRoundedRectangle (r, 2.0f);

        const int numSegs = 14;
        const float segW = (r.getWidth() - 4.0f) / static_cast<float> (numSegs);
        for (int i = 0; i < numSegs; ++i)
        {
            const float thresh = static_cast<float> (i + 1) / static_cast<float> (numSegs);
            const bool lit = level >= (thresh - 0.04f);

            juce::Colour col;
            if (isMidi)
                col = lit ? juce::Colour (0xff5cd669) : juce::Colour (0xff1a2b1c);
            else if (i >= 12)
                col = lit ? juce::Colour (0xffe65445) : juce::Colour (0xff351917);
            else if (i >= 9)
                col = lit ? ui::Palette::goldAccent : juce::Colour (0xff302719);
            else
                col = lit ? juce::Colour (0xff74c66d) : juce::Colour (0xff1b281a);

            g.setColour (col);
            g.fillRect (r.getX() + 2.0f + static_cast<float> (i) * segW, r.getY() + 2.0f, segW - 1.5f, r.getHeight() - 4.0f);
        }
    };

    const float stereoLevel = juce::jlimit (0.0f, 1.0f, std::sqrt (0.5f * (meterL + meterR)));
    drawSegmentedBar (volRow.withTrimmedLeft (34.0f), stereoLevel, false);
    drawSegmentedBar (midiRow.withTrimmedLeft (34.0f), midiMeter, true);
}

void DonKeyPianoEditor::resized()
{
    auto area = getLocalBounds();

    // Footer (22px)
    auto footer = area.removeFromBottom (22).reduced (10, 2);
    creditsLabel.setBounds (footer.removeFromRight (juce::jmin (560, footer.getWidth() / 2)));
    footerProgressBounds = footer.removeFromRight (110);
    statusLabel.setBounds (footer);

    // Header (64px)
    headerBounds = area.removeFromTop (64);
    auto hdrInner = headerBounds.reduced (10, 6);
    hdrInner.removeFromLeft (280); // Space for logo & DON-KEY PIANO VST3 version label

    auto rightHdr = hdrInner.removeFromRight (235);
    meterBounds = rightHdr.removeFromRight (168).reduced (6, 8);
    masterVolSlider.setBounds (rightHdr.reduced (4, 2));

    // Center header: Model selector + preset tabs
    auto centerHdr = hdrInner.reduced (18, 0);
    auto topSelectorRow = centerHdr.removeFromTop (25);
    prevModelBtn.setBounds (topSelectorRow.removeFromLeft (26));
    loadSfzButton.setBounds (topSelectorRow.removeFromRight (48));
    topSelectorRow.removeFromRight (4);
    nextModelBtn.setBounds (topSelectorRow.removeFromRight (26));
    modelSelector.setBounds (topSelectorRow.reduced (4, 0));

    centerHdr.removeFromTop (4);
    auto tabRow = centerHdr;
    const int tabW = tabRow.getWidth() / 3;
    presetStudioBtn.setBounds (tabRow.removeFromLeft (tabW).reduced (2, 0));
    presetConcertBtn.setBounds (tabRow.removeFromLeft (tabW).reduced (2, 0));
    presetIntimateBtn.setBounds (tabRow.reduced (2, 0));

    // Main body: Left Rack | Center Piano | Right Rack
    const int rackWidth = juce::jlimit (174, 200, getWidth() / 6);
    leftPanelBounds = area.removeFromLeft (rackWidth);
    rightPanelBounds = area.removeFromRight (rackWidth);

    // Center Piano: Upper Harp + Lower Keyboard/Pedals
    auto centerArea = area;
    const int keyboardHeight = juce::jlimit (152, 200, static_cast<int> (static_cast<float> (centerArea.getHeight()) * 0.42f));
    pianoKeyboard.setBounds (centerArea.removeFromBottom (keyboardHeight));
    harpBounds = centerArea;

    // Layout Left Rack ("ACÚSTICA")
    {
        auto r = leftPanelBounds.reduced (12, 8);
        r.removeFromTop (28); // title bar
        const int totalH = r.getHeight();
        const int rowH = totalH / 4;

        auto placeKnobRow = [&] (juce::Slider& s, juce::Label& l, int h, int knobSize)
        {
            auto block = r.removeFromTop (h);
            l.setBounds (block.removeFromTop (18));
            const int kSize = juce::jmin (knobSize, block.getHeight() - 4);
            s.setBounds (block.withSizeKeepingCentre (kSize, kSize));
        };

        placeKnobRow (resonanceSlider, resonanceLabel, rowH, 52);
        placeKnobRow (keyNoiseSlider, keyNoiseLabel, rowH, 52);
        placeKnobRow (pedalNoiseSlider, pedalNoiseLabel, rowH, 56);

        auto micBlock = r;
        micTitleLabel.setBounds (micBlock.removeFromTop (18));
        auto faderRow = micBlock.reduced (4, 6);
        const int faderW = 36;
        auto labelCol = faderRow.withWidth ((faderRow.getWidth() - faderW) / 2);
        micFarLabel.setBounds (labelCol.removeFromTop (20));
        micNearLabel.setBounds (labelCol.removeFromBottom (20));
        micDistanceSlider.setBounds (faderRow.withSizeKeepingCentre (faderW, faderRow.getHeight()));
    }

    // Layout Right Rack ("AMBIENTE y EFECTOS")
    {
        auto r = rightPanelBounds.reduced (10, 8);
        r.removeFromTop (28); // title bar
        const int totalH = r.getHeight();
        const int rowH = totalH / 4;

        auto revBlock = r.removeFromTop (rowH);
        reverbLabel.setBounds (revBlock.removeFromTop (18));
        const int revSize = juce::jmin (52, revBlock.getHeight() - 4);
        reverbSlider.setBounds (revBlock.withSizeKeepingCentre (revSize, revSize));

        auto eqBlock = r.removeFromTop (rowH);
        eqTitleLabel.setBounds (eqBlock.removeFromTop (18));
        eqBlock.removeFromBottom (6);
        const int colW = eqBlock.getWidth() / 3;
        auto placeMiniEq = [&] (juce::Slider& s, juce::Label& l, juce::Rectangle<int> col)
        {
            l.setBounds (col.removeFromBottom (15));
            const int ks = juce::jmin (38, col.getWidth() - 4, col.getHeight() - 2);
            s.setBounds (col.withSizeKeepingCentre (ks, ks));
        };
        placeMiniEq (eqLowSlider, eqLowLabel, eqBlock.removeFromLeft (colW));
        placeMiniEq (eqMidSlider, eqMidLabel, eqBlock.removeFromLeft (colW));
        placeMiniEq (eqHighSlider, eqHighLabel, eqBlock);

        auto compBlock = r.removeFromTop (rowH);
        compLabel.setBounds (compBlock.removeFromTop (18));
        const int compSize = juce::jmin (52, compBlock.getHeight() - 4);
        compSlider.setBounds (compBlock.withSizeKeepingCentre (compSize, compSize));

        auto toneBlock = r;
        toneTitleLabel.setBounds (toneBlock.removeFromTop (18));
        auto toneRow = toneBlock.reduced (2, 2);
        const int sideW = 46;
        toneSoftLabel.setBounds (toneRow.removeFromLeft (sideW).removeFromBottom (20));
        toneBrightLabel.setBounds (toneRow.removeFromRight (sideW).removeFromBottom (20));
        const int toneSize = juce::jmin (56, toneRow.getWidth() - 4, toneRow.getHeight() - 2);
        toneSlider.setBounds (toneRow.withSizeKeepingCentre (toneSize, toneSize));
    }
}

void DonKeyPianoEditor::timerCallback()
{
    const float targetL = audioProcessor.getOutputLevelL();
    const float targetR = audioProcessor.getOutputLevelR();
    const float targetMidi = audioProcessor.getMidiActivityLevel();

    meterL = (targetL > meterL) ? targetL : (meterL * 0.80f);
    meterR = (targetR > meterR) ? targetR : (meterR * 0.80f);
    midiMeter = (targetMidi > midiMeter) ? targetMidi : (midiMeter * 0.82f);

    pianoKeyboard.setPedalStates (audioProcessor.isSoftDown(),
                                  audioProcessor.isSostenutoDown(),
                                  audioProcessor.isSustainDown());
    pianoKeyboard.refreshNoteStates();

    const bool loadingNow = audioProcessor.isSampleLoading();
    const float progressNow = audioProcessor.getSampleLoadProgress();
    const int pctNow = juce::jlimit (0, 100, static_cast<int> (std::round (progressNow * 100.0f)));
    const bool loadingChanged = (loadingNow != isLoadingSamples) || (loadingNow && pctNow != lastLoadPct);

    isLoadingSamples = loadingNow;
    loadProgress = progressNow;
    lastLoadPct = loadingNow ? pctNow : -1;

    const int voices = audioProcessor.getActiveVoiceCount();
    const juce::String statusText = loadingNow
        ? (audioProcessor.getSampleStatusText() + "  (" + juce::String (pctNow) + "%)")
        : (audioProcessor.getSampleStatusText() + "  |  Voces activas: " + juce::String (voices));

    statusLabel.setText (statusText, juce::dontSendNotification);
    const juce::String creditsNow = juce::String::fromUTF8 ("Créditos: ") + audioProcessor.getActiveBankLicense();
    if (creditsNow != lastCreditsText)
    {
        lastCreditsText = creditsNow;
        creditsLabel.setText (creditsNow, juce::dontSendNotification);
        creditsLabel.setTooltip (
            juce::String::fromUTF8 (
                "Créditos de muestras (ver CREDITS.md):\n"
                "• Studio Grand C5: Accurate-Salamander (CC-BY 3.0 — Chisato Yamauchi / Hiroharu Narikawa) "
                "y Salamander Grand V3 (CC-BY 3.0 — Alexander Holm / FreePats)\n"
                "• Kawai Upright KW: CC0 1.0 — Gonzalo & Roberto / FreePats\n"
                "• Concert Grand D: The bitKlavier Grand (CC-BY 4.0 — Dan Trueman / Princeton University)"));
    }

    repaint (meterBounds);
    if (loadingChanged)
        repaint (footerProgressBounds);

    const auto modelNow = audioProcessor.getSelectedPianoModel();
    const size_t ramNow = audioProcessor.getActiveBankRamBytes();
    const bool modelOrRamChanged = (modelNow != lastSelectedModel) || (ramNow != lastRamBytes);
    lastSelectedModel = modelNow;
    lastRamBytes = ramNow;

    if (voices != lastVoiceCount || loadingChanged || modelOrRamChanged)
    {
        lastVoiceCount = voices;
        repaint (harpBounds);
    }
}

} // namespace donkey
