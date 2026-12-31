#pragma once

#include "PluginProcessor.h"
#include "ui/DonKeyLookAndFeel.h"
#include "ui/PianoKeyboardWidget.h"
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
    void configureKnob (juce::Slider& slider, juce::Label& label, const juce::String& text,
                        bool isGold = false, bool isBipolar = false, float labelHeight = 16.0f);
    void updatePresetTabHighlight (int activeTab);
    void drawMeters (juce::Graphics& g, juce::Rectangle<float> area) const;

    DonKeyPianoProcessor& audioProcessor;
    ui::DonKeyLookAndFeel lnf;

    juce::Image harpImage;

    // Header bar controls
    juce::TextButton prevModelBtn { "<" };
    juce::TextButton nextModelBtn { ">" };
    juce::ComboBox modelSelector;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modelAttachment;
    juce::TextButton loadSfzButton { "SFZ..." };

    juce::TextButton presetStudioBtn { "Estudio Grand" };
    juce::TextButton presetConcertBtn { "Concierto" };
    juce::TextButton presetIntimateBtn { juce::String::fromUTF8 ("Íntimo") };
    int activePresetTab = 0;

    juce::Slider masterVolSlider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> masterVolAttachment;

    // Left rack: ACÚSTICA
    juce::Slider resonanceSlider, keyNoiseSlider, pedalNoiseSlider, micDistanceSlider;
    juce::Label resonanceLabel, keyNoiseLabel, pedalNoiseLabel, micTitleLabel, micNearLabel, micFarLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>
        resonanceAtt, keyNoiseAtt, pedalNoiseAtt, micDistanceAtt;

    // Right rack: AMBIENTE y EFECTOS
    juce::Slider reverbSlider, eqLowSlider, eqMidSlider, eqHighSlider, compSlider, toneSlider;
    juce::Label reverbLabel, eqTitleLabel, eqLowLabel, eqMidLabel, eqHighLabel, compLabel, toneTitleLabel, toneSoftLabel, toneBrightLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>
        reverbAtt, eqLowAtt, eqMidAtt, eqHighAtt, compAtt, toneAtt;

    // Interactive keyboard & pedals
    ui::PianoKeyboardWidget pianoKeyboard;

    // Footer status + credits
    juce::Label statusLabel;
    juce::Label creditsLabel;

    // Live metering state (smoothed in UI timer)
    float meterL = 0.0f;
    float meterR = 0.0f;
    float midiMeter = 0.0f;
    int lastVoiceCount = -1;
    bool isLoadingSamples = false;
    float loadProgress = 1.0f;
    int lastLoadPct = -1;
    dsp::PianoModel lastSelectedModel = dsp::PianoModel::SalamanderGrand;
    size_t lastRamBytes = 0;
    juce::String lastCreditsText;

    juce::Rectangle<int> headerBounds;
    juce::Rectangle<int> leftPanelBounds;
    juce::Rectangle<int> rightPanelBounds;
    juce::Rectangle<int> harpBounds;
    juce::Rectangle<int> meterBounds;
    juce::Rectangle<int> footerProgressBounds;

    juce::TooltipWindow tooltipWindow { this, 400 };
    std::unique_ptr<juce::FileChooser> fileChooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DonKeyPianoEditor)
};

} // namespace donkey
