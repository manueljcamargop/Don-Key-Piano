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
constexpr const char* kParamAttackMs = "attackMs";
constexpr const char* kParamReleaseScale = "releaseScale";
constexpr const char* kParamSustainResonance = "sustainResonance";
constexpr const char* kParamReleaseNoise = "releaseNoise";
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
    paramAttackMs = apvts.getRawParameterValue (kParamAttackMs);
    paramReleaseScale = apvts.getRawParameterValue (kParamReleaseScale);
    paramSustainResonance = apvts.getRawParameterValue (kParamSustainResonance);
    paramReleaseNoise = apvts.getRawParameterValue (kParamReleaseNoise);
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
        juce::StringArray { "Salamander Grand (Yamaha C5)", "Upright Piano KW (Kawai)", "Custom SFZ" },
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
    p.attackMs = paramAttackMs->load();
    p.releaseScale = paramReleaseScale->load();
    p.sustainResonance = paramSustainResonance->load();
    p.releaseNoiseLevel = paramReleaseNoise->load();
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

    keyboardState.processNextMidiBuffer (midiMessages, 0, buffer.getNumSamples(), true);
    syncEngineParameters();
    engine.process (buffer, midiMessages);
}

void DonKeyPianoProcessor::parameterChanged (const juce::String& parameterID, float)
{
    if (parameterID == kParamModel)
        triggerBankLoadForCurrentModel();
}

void DonKeyPianoProcessor::triggerBankLoadForCurrentModel()
{
    const int idx = static_cast<int> (std::round (paramModel->load()));
    const auto model = static_cast<dsp::PianoModel> (std::clamp (idx, 0, 2));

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
        p->setValueNotifyingHost (p->convertTo0to1 (2.0f));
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
    return "Salamander Grand (CC-BY 3.0 Alexander Holm) | Upright KW (CC0 1.0 FreePats)";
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
