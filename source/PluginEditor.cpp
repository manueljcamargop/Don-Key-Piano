#include "PluginEditor.h"

namespace donkey
{

DonKeyPianoEditor::DonKeyPianoEditor (DonKeyPianoProcessor& p)
    : AudioProcessorEditor (&p),
      audioProcessor (p),
      genericParams (p),
      keyboard (p.getKeyboardState(), juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setSize (740, 560);
    setResizable (true, true);
    setResizeLimits (600, 460, 1200, 900);

    titleLabel.setText ("DON-KEY PIANO  (Open-Source Acoustic Piano Engine)", juce::dontSendNotification);
    titleLabel.setFont (juce::FontOptions (17.0f, juce::Font::bold));
    titleLabel.setColour (juce::Label::textColourId, juce::Colours::white);
    addAndMakeVisible (titleLabel);

    modelSelector.addItem ("Salamander Grand (Yamaha C5 - CC-BY 3.0)", 1);
    modelSelector.addItem ("Upright Piano KW (Kawai - CC0 1.0)", 2);
    modelSelector.addItem ("Custom SFZ...", 3);
    addAndMakeVisible (modelSelector);
    modelAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        audioProcessor.getAPVTS(), "pianoModel", modelSelector);

    loadSfzButton.onClick = [this]
    {
        fileChooser = std::make_unique<juce::FileChooser> ("Select SFZ Piano File", juce::File(), "*.sfz");
        fileChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [this] (const juce::FileChooser& fc)
                                  {
                                      const auto f = fc.getResult();
                                      if (f.existsAsFile())
                                          audioProcessor.loadCustomSfzFile (f);
                                  });
    };
    addAndMakeVisible (loadSfzButton);

    statusLabel.setFont (juce::FontOptions (12.5f));
    statusLabel.setColour (juce::Label::textColourId, juce::Colours::lightgrey);
    addAndMakeVisible (statusLabel);

    voiceLabel.setFont (juce::FontOptions (12.5f));
    voiceLabel.setJustificationType (juce::Justification::centredRight);
    voiceLabel.setColour (juce::Label::textColourId, juce::Colours::skyblue);
    addAndMakeVisible (voiceLabel);

    creditsLabel.setFont (juce::FontOptions (11.5f));
    creditsLabel.setColour (juce::Label::textColourId, juce::Colours::silver);
    addAndMakeVisible (creditsLabel);

    addAndMakeVisible (genericParams);

    keyboard.setAvailableRange (21, 108); // 88-key piano A0..C8
    keyboard.setKeyWidth (16.0f);
    addAndMakeVisible (keyboard);

    timerCallback();
    startTimerHz (10);
}

DonKeyPianoEditor::~DonKeyPianoEditor()
{
    stopTimer();
}

void DonKeyPianoEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff1a1d24));
}

void DonKeyPianoEditor::resized()
{
    auto area = getLocalBounds().reduced (10);

    auto topBar = area.removeFromTop (32);
    titleLabel.setBounds (topBar.removeFromLeft (420));
    loadSfzButton.setBounds (topBar.removeFromRight (95));
    topBar.removeFromRight (8);
    modelSelector.setBounds (topBar);

    area.removeFromTop (6);
    auto infoBar = area.removeFromTop (22);
    voiceLabel.setBounds (infoBar.removeFromRight (160));
    statusLabel.setBounds (infoBar);

    auto bottomCredits = area.removeFromBottom (22);
    creditsLabel.setBounds (bottomCredits);

    area.removeFromBottom (6);
    keyboard.setBounds (area.removeFromBottom (88));

    area.removeFromBottom (6);
    genericParams.setBounds (area);
}

void DonKeyPianoEditor::timerCallback()
{
    statusLabel.setText (audioProcessor.getSampleStatusText(), juce::dontSendNotification);
    creditsLabel.setText ("License & Credits: " + audioProcessor.getActiveBankLicense(), juce::dontSendNotification);

    const auto pedalText = audioProcessor.isSustainDown() ? " | Sustain: ON" : "";
    voiceLabel.setText ("Voices: " + juce::String (audioProcessor.getActiveVoiceCount()) + pedalText,
                        juce::dontSendNotification);
}

} // namespace donkey
