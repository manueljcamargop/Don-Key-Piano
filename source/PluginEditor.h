#pragma once

#include "PluginProcessor.h"
#include <juce_gui_extra/juce_gui_extra.h>

namespace donkey
{

class DonKeyPianoEditor : public juce::AudioProcessorEditor,
                          private juce::Timer
{
public:
    explicit DonKeyPianoEditor (DonKeyPianoProcessor& processor);
    ~DonKeyPianoEditor() override;

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    void timerCallback() override;

    DonKeyPianoProcessor& audioProcessor;

    juce::Label titleLabel;
    juce::ComboBox modelSelector;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modelAttachment;
    juce::TextButton loadSfzButton { "Load SFZ..." };

    juce::Label statusLabel;
    juce::Label voiceLabel;
    juce::Label creditsLabel;

    juce::GenericAudioProcessorEditor genericParams;
    juce::MidiKeyboardComponent keyboard;

    std::unique_ptr<juce::FileChooser> fileChooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DonKeyPianoEditor)
};

} // namespace donkey
