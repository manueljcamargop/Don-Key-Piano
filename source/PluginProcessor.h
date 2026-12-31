#pragma once

#include "dsp/PianoEngine.h"
#include "dsp/SampleBank.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>

namespace donkey
{

class DonKeyPianoProcessor : public juce::AudioProcessor,
                             private juce::AudioProcessorValueTreeState::Listener
{
public:
    DonKeyPianoProcessor();
    ~DonKeyPianoProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }
    juce::MidiKeyboardState& getKeyboardState() noexcept { return keyboardState; }

    void loadCustomSfzFile (const juce::File& sfzFile);
    void applyCharacterPreset (int presetIndex); // 0=Estudio Grand, 1=Concierto, 2=Intimo
    void injectPedalCcFromUi (int ccNumber, bool down);

    juce::String getSampleStatusText() const;
    juce::String getActiveBankLicense() const;
    dsp::PianoModel getSelectedPianoModel() const noexcept;
    size_t getActiveBankRamBytes() const;
    bool isActiveBankMatchingModel (dsp::PianoModel model) const;
    bool isSampleLoading() const noexcept { return sampleManager.isLoading(); }
    float getSampleLoadProgress() const noexcept { return sampleManager.getLoadProgress(); }
    int getActiveVoiceCount() const noexcept { return engine.getActiveVoiceCount(); }
    bool isSustainDown() const noexcept { return engine.isSustainPedalDown(); }
    bool isSostenutoDown() const noexcept { return engine.isSostenutoPedalDown(); }
    bool isSoftDown() const noexcept { return engine.isSoftPedalDown(); }
    float getOutputLevelL() const noexcept { return engine.getOutputLevelL(); }
    float getOutputLevelR() const noexcept { return engine.getOutputLevelR(); }
    float getMidiActivityLevel() const noexcept { return midiActivityLevel.load (std::memory_order_relaxed); }

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

private:
    void parameterChanged (const juce::String& parameterID, float newValue) override;
    void syncEngineParameters();
    void triggerBankLoadForCurrentModel();

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;

    dsp::AsyncSampleBankManager sampleManager;
    dsp::PianoEngine engine;

    juce::File customSfzFile;
    mutable juce::CriticalSection customFileLock;

    juce::CriticalSection uiMidiLock;
    juce::MidiBuffer pendingUiMidi;
    std::atomic<float> midiActivityLevel { 0.0f };

    std::atomic<float>* paramModel = nullptr;
    std::atomic<float>* paramMasterGain = nullptr;
    std::atomic<float>* paramVelocityCurve = nullptr;
    std::atomic<float>* paramTone = nullptr;
    std::atomic<float>* paramLidPosition = nullptr;
    std::atomic<float>* paramMicDistance = nullptr;
    std::atomic<float>* paramAttackMs = nullptr;
    std::atomic<float>* paramReleaseScale = nullptr;
    std::atomic<float>* paramSustainResonance = nullptr;
    std::atomic<float>* paramReleaseNoise = nullptr;
    std::atomic<float>* paramPedalNoise = nullptr;
    std::atomic<float>* paramEqLow = nullptr;
    std::atomic<float>* paramEqMid = nullptr;
    std::atomic<float>* paramEqHigh = nullptr;
    std::atomic<float>* paramCompression = nullptr;
    std::atomic<float>* paramStereoWidth = nullptr;
    std::atomic<float>* paramReverbMix = nullptr;
    std::atomic<float>* paramReverbSize = nullptr;
    std::atomic<float>* paramReverbDamp = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DonKeyPianoProcessor)
};

} // namespace donkey
