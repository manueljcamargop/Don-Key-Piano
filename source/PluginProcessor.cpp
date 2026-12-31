#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace donkey
{
namespace
{
constexpr const char* kParamModel = "pianoModel";
constexpr const char* kParamMasterGain = "masterGain";
constexpr const char* kParamVelocityCurve = "velocityCurve";
constexpr const char* kParamTone = "tone";
constexpr const char* kParamLidPosition = "lidPosition";
constexpr const char* kParamMicDistance = "micDistance";
constexpr const char* kParamAttackMs = "attackMs";
constexpr const char* kParamReleaseScale = "releaseScale";
constexpr const char* kParamSustainResonance = "sustainResonance";
constexpr const char* kParamReleaseNoise = "releaseNoise";
constexpr const char* kParamPedalNoise = "pedalNoise";
constexpr const char* kParamEqLow = "eqLow";
constexpr const char* kParamEqMid = "eqMid";
constexpr const char* kParamEqHigh = "eqHigh";
constexpr const char* kParamCompression = "compression";
constexpr const char* kParamStereoWidth = "stereoWidth";
constexpr const char* kParamReverbMix = "reverbMix";
constexpr const char* kParamReverbSize = "reverbSize";
constexpr const char* kParamReverbDamp = "reverbDamp";
} // namespace

DonKeyPianoProcessor::DonKeyPianoProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "DonKeyPianoParams", createParameterLayout())
{
    paramModel = apvts.getRawParameterValue (kParamModel);
    paramMasterGain = apvts.getRawParameterValue (kParamMasterGain);
    paramVelocityCurve = apvts.getRawParameterValue (kParamVelocityCurve);
    paramTone = apvts.getRawParameterValue (kParamTone);
    paramLidPosition = apvts.getRawParameterValue (kParamLidPosition);
    paramMicDistance = apvts.getRawParameterValue (kParamMicDistance);
    paramAttackMs = apvts.getRawParameterValue (kParamAttackMs);
    paramReleaseScale = apvts.getRawParameterValue (kParamReleaseScale);
    paramSustainResonance = apvts.getRawParameterValue (kParamSustainResonance);
    paramReleaseNoise = apvts.getRawParameterValue (kParamReleaseNoise);
    paramPedalNoise = apvts.getRawParameterValue (kParamPedalNoise);
    paramEqLow = apvts.getRawParameterValue (kParamEqLow);
    paramEqMid = apvts.getRawParameterValue (kParamEqMid);
    paramEqHigh = apvts.getRawParameterValue (kParamEqHigh);
    paramCompression = apvts.getRawParameterValue (kParamCompression);
    paramStereoWidth = apvts.getRawParameterValue (kParamStereoWidth);
    paramReverbMix = apvts.getRawParameterValue (kParamReverbMix);
    paramReverbSize = apvts.getRawParameterValue (kParamReverbSize);
    paramReverbDamp = apvts.getRawParameterValue (kParamReverbDamp);

    apvts.addParameterListener (kParamModel, this);

    sampleManager.setOnLoadedCallback ([this] (std::shared_ptr<const dsp::SampleBank> bank, const std::string&)
    {
        if (bank != nullptr)
            engine.setPendingBank (bank.get());
    });

    // Prefer Salamander Grand if installed, otherwise auto-select Upright KW if available
    const auto salamanderSfz = dsp::SampleBankLoader::findSampleBankSfz (dsp::PianoModel::SalamanderGrand);
    if (! salamanderSfz.existsAsFile())
    {
        const auto uprightSfz = dsp::SampleBankLoader::findSampleBankSfz (dsp::PianoModel::UprightKW);
        if (uprightSfz.existsAsFile())
        {
            if (auto* p = apvts.getParameter (kParamModel))
                p->setValueNotifyingHost (p->convertTo0to1 (1.0f));
        }
    }

    triggerBankLoadForCurrentModel();
}

DonKeyPianoProcessor::~DonKeyPianoProcessor()
{
    apvts.removeParameterListener (kParamModel, this);
    sampleManager.setOnLoadedCallback (nullptr);
}

juce::AudioProcessorValueTreeState::ParameterLayout DonKeyPianoProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { kParamModel, 1 },
        "Piano Model",
        juce::StringArray {
            "Studio Grand C5 (Yamaha)",
            "Kawai Upright KW",
            juce::String::fromUTF8 ("Concert Grand D (Alta RAM)"),
            "Custom SFZ"
        },
        0));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { kParamMasterGain, 1 },
        "Output Gain",
        juce::NormalisableRange<float> (-24.0f, 12.0f, 0.1f),
        0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB")));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { kParamVelocityCurve, 1 },
        "Velocity Curve",
        juce::NormalisableRange<float> (-1.0f, 1.0f, 0.01f),
        0.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { kParamTone, 1 },
        "Tone",
        juce::NormalisableRange<float> (-1.0f, 1.0f, 0.01f),
        0.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { kParamLidPosition, 1 },
        "Lid Position",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f),
        1.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { kParamMicDistance, 1 },
        "Mic Distance",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f),
        0.25f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { kParamAttackMs, 1 },
        "Attack",
        juce::NormalisableRange<float> (0.0f, 150.0f, 0.5f),
        0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("ms")));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { kParamReleaseScale, 1 },
        "Release",
        juce::NormalisableRange<float> (0.25f, 2.5f, 0.01f),
        1.0f,
        juce::AudioParameterFloatAttributes().withLabel ("x")));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { kParamSustainResonance, 1 },
        "String Resonance",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f),
        0.35f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { kParamReleaseNoise, 1 },
        "Key-Off Noise",
        juce::NormalisableRange<float> (0.0f, 1.5f, 0.01f),
        0.8f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { kParamPedalNoise, 1 },
        "Pedal Noise",
        juce::NormalisableRange<float> (0.0f, 1.5f, 0.01f),
        0.8f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { kParamEqLow, 1 },
        "EQ Low",
        juce::NormalisableRange<float> (-9.0f, 9.0f, 0.1f),
        0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB")));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { kParamEqMid, 1 },
        "EQ Mid",
        juce::NormalisableRange<float> (-9.0f, 9.0f, 0.1f),
        0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB")));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { kParamEqHigh, 1 },
        "EQ High",
        juce::NormalisableRange<float> (-9.0f, 9.0f, 0.1f),
        0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB")));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { kParamCompression, 1 },
        "Compression",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f),
        0.15f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { kParamStereoWidth, 1 },
        "Stereo Width",
        juce::NormalisableRange<float> (0.0f, 2.0f, 0.01f),
        1.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { kParamReverbMix, 1 },
        "Reverb Mix",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f),
        0.18f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { kParamReverbSize, 1 },
        "Reverb Size",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f),
        0.55f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { kParamReverbDamp, 1 },
        "Reverb Damping",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f),
        0.45f));

    return { params.begin(), params.end() };
}

void DonKeyPianoProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock, getTotalNumOutputChannels());
    keyboardState.reset();

    if (const auto bank = sampleManager.getCurrentBank(); bank != nullptr)
        engine.setPendingBank (bank.get());
}

void DonKeyPianoProcessor::releaseResources()
{
    engine.reset();
}

bool DonKeyPianoProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void DonKeyPianoProcessor::syncEngineParameters()
{
    dsp::PianoParameters p;
    p.masterGainDb = paramMasterGain->load();
    p.velocityCurve = paramVelocityCurve->load();
    p.tone = paramTone->load();
    p.lidPosition = paramLidPosition->load();
    p.micDistance = paramMicDistance->load();
    p.attackMs = paramAttackMs->load();
    p.releaseScale = paramReleaseScale->load();
    p.sustainResonance = paramSustainResonance->load();
    p.releaseNoiseLevel = paramReleaseNoise->load();
    p.pedalNoiseLevel = paramPedalNoise->load();
    p.eqLowDb = paramEqLow->load();
    p.eqMidDb = paramEqMid->load();
    p.eqHighDb = paramEqHigh->load();
    p.compression = paramCompression->load();
    p.stereoWidth = paramStereoWidth->load();
    p.reverbMix = paramReverbMix->load();
    p.reverbSize = paramReverbSize->load();
    p.reverbDamp = paramReverbDamp->load();
    engine.setParameters (p);
}

void DonKeyPianoProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;

    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    {
        const juce::ScopedTryLock tl (uiMidiLock);
        if (tl.isLocked() && ! pendingUiMidi.isEmpty())
        {
            midiMessages.addEvents (pendingUiMidi, 0, buffer.getNumSamples(), 0);
            pendingUiMidi.clear();
        }
    }

    float maxVel = midiActivityLevel.load (std::memory_order_relaxed) * 0.88f;
    for (const auto metadata : midiMessages)
    {
        const auto m = metadata.getMessage();
        if (m.isNoteOn() && m.getVelocity() > 0)
            maxVel = std::max (maxVel, static_cast<float> (m.getVelocity()) / 127.0f);
    }
    midiActivityLevel.store (maxVel, std::memory_order_relaxed);

    keyboardState.processNextMidiBuffer (midiMessages, 0, buffer.getNumSamples(), true);
    syncEngineParameters();
    engine.process (buffer, midiMessages);
}

void DonKeyPianoProcessor::injectPedalCcFromUi (int ccNumber, bool down)
{
    const juce::ScopedLock sl (uiMidiLock);
    pendingUiMidi.addEvent (juce::MidiMessage::controllerEvent (1, ccNumber, down ? 127 : 0), 0);
}

void DonKeyPianoProcessor::applyCharacterPreset (int presetIndex)
{
    auto setParam = [this] (const char* id, float plainVal)
    {
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (plainVal));
    };

    if (presetIndex == 0) // Estudio Grand
    {
        setParam (kParamModel, 0.0f);
        setParam (kParamMicDistance, 0.25f);
        setParam (kParamTone, 0.05f);
        setParam (kParamLidPosition, 0.90f);
        setParam (kParamSustainResonance, 0.35f);
        setParam (kParamReleaseNoise, 0.75f);
        setParam (kParamPedalNoise, 0.70f);
        setParam (kParamEqLow, 0.5f);
        setParam (kParamEqMid, 0.0f);
        setParam (kParamEqHigh, 1.0f);
        setParam (kParamCompression, 0.20f);
        setParam (kParamReverbMix, 0.20f);
        setParam (kParamReverbSize, 0.52f);
        setParam (kParamStereoWidth, 1.05f);
    }
    else if (presetIndex == 1) // Concierto
    {
        const bool hasConcertGrandD = dsp::SampleBankLoader::findSampleBankSfz (dsp::PianoModel::ConcertGrandD).existsAsFile();
        setParam (kParamModel, hasConcertGrandD ? 2.0f : 0.0f);
        setParam (kParamMicDistance, 0.60f);
        setParam (kParamTone, 0.30f);
        setParam (kParamLidPosition, 1.00f);
        setParam (kParamSustainResonance, 0.55f);
        setParam (kParamReleaseNoise, 0.65f);
        setParam (kParamPedalNoise, 0.55f);
        setParam (kParamEqLow, 1.2f);
        setParam (kParamEqMid, -0.5f);
        setParam (kParamEqHigh, 2.0f);
        setParam (kParamCompression, 0.15f);
        setParam (kParamReverbMix, 0.38f);
        setParam (kParamReverbSize, 0.78f);
        setParam (kParamStereoWidth, 1.30f);
    }
    else if (presetIndex == 2) // Intimo (Upright KW)
    {
        setParam (kParamModel, 1.0f);
        setParam (kParamMicDistance, 0.08f);
        setParam (kParamTone, -0.35f);
        setParam (kParamLidPosition, 0.55f);
        setParam (kParamSustainResonance, 0.22f);
        setParam (kParamReleaseNoise, 0.95f);
        setParam (kParamPedalNoise, 0.90f);
        setParam (kParamEqLow, 1.5f);
        setParam (kParamEqMid, 0.5f);
        setParam (kParamEqHigh, -2.0f);
        setParam (kParamCompression, 0.28f);
        setParam (kParamReverbMix, 0.10f);
        setParam (kParamReverbSize, 0.32f);
        setParam (kParamStereoWidth, 0.85f);
    }
}

void DonKeyPianoProcessor::parameterChanged (const juce::String& parameterID, float)
{
    if (parameterID == kParamModel)
        triggerBankLoadForCurrentModel();
}

void DonKeyPianoProcessor::triggerBankLoadForCurrentModel()
{
    const auto model = getSelectedPianoModel();

    juce::File customCopy;
    {
        const juce::ScopedLock sl (customFileLock);
        customCopy = customSfzFile;
    }

    sampleManager.requestLoad (model, customCopy);
}

void DonKeyPianoProcessor::loadCustomSfzFile (const juce::File& sfzFile)
{
    {
        const juce::ScopedLock sl (customFileLock);
        customSfzFile = sfzFile;
    }
    if (auto* p = apvts.getParameter (kParamModel))
        p->setValueNotifyingHost (p->convertTo0to1 (3.0f));
    sampleManager.requestLoad (dsp::PianoModel::CustomSfz, sfzFile);
}

juce::String DonKeyPianoProcessor::getSampleStatusText() const
{
    return juce::String (sampleManager.getStatusText());
}

juce::String DonKeyPianoProcessor::getActiveBankLicense() const
{
    if (const auto bank = sampleManager.getCurrentBank(); bank != nullptr)
        return juce::String (bank->licenseInfo);
    return "Salamander/Accurate (CC-BY 3.0 Holm/Yamauchi) | bitKlavier D (CC-BY 4.0 Trueman) | Upright KW (CC0)";
}

dsp::PianoModel DonKeyPianoProcessor::getSelectedPianoModel() const noexcept
{
    const int idx = static_cast<int> (std::round (paramModel->load()));
    return static_cast<dsp::PianoModel> (std::clamp (idx, 0, 3));
}

size_t DonKeyPianoProcessor::getActiveBankRamBytes() const
{
    if (const auto bank = sampleManager.getCurrentBank(); bank != nullptr)
        return bank->estimatedRamBytes;
    return 0;
}

bool DonKeyPianoProcessor::isActiveBankMatchingModel (dsp::PianoModel model) const
{
    const auto bank = sampleManager.getCurrentBank();
    if (bank == nullptr)
        return false;

    const juce::String name (bank->bankName);
    switch (model)
    {
        case dsp::PianoModel::SalamanderGrand:
            return name.containsIgnoreCase ("Studio Grand C5") || name.containsIgnoreCase ("Salamander");
        case dsp::PianoModel::UprightKW:
            return name.containsIgnoreCase ("Upright");
        case dsp::PianoModel::ConcertGrandD:
            return name.containsIgnoreCase ("Concert Grand D") || name.containsIgnoreCase ("bitKlavier");
        case dsp::PianoModel::CustomSfz:
            return name.containsIgnoreCase ("Custom SFZ");
    }
    return false;
}

juce::AudioProcessorEditor* DonKeyPianoProcessor::createEditor()
{
    return new DonKeyPianoEditor (*this);
}

void DonKeyPianoProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    {
        const juce::ScopedLock sl (customFileLock);
        if (customSfzFile.existsAsFile())
            state.setProperty ("customSfzPath", customSfzFile.getFullPathName(), nullptr);
    }
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void DonKeyPianoProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState (getXmlFromBinary (data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName (apvts.state.getType()))
    {
        auto tree = juce::ValueTree::fromXml (*xmlState);
        const auto customPath = tree.getProperty ("customSfzPath").toString();
        if (customPath.isNotEmpty())
        {
            const juce::ScopedLock sl (customFileLock);
            customSfzFile = juce::File (customPath);
        }
        apvts.replaceState (tree);
        triggerBankLoadForCurrentModel();
    }
}

} // namespace donkey

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new donkey::DonKeyPianoProcessor();
}
