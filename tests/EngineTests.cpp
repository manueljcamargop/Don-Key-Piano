#include "dsp/PianoEngine.h"
#include "dsp/SampleBank.h"
#include "dsp/SfzParser.h"

#include <juce_audio_formats/juce_audio_formats.h>
#include <cmath>
#include <iostream>

using namespace donkey::dsp;

namespace
{
#define REQUIRE(cond)                                                                               \
    do                                                                                              \
    {                                                                                               \
        if (! (cond))                                                                               \
        {                                                                                           \
            std::cerr << "[FAIL] " << __func__ << ": " << #cond << " (line " << __LINE__ << ")\n"; \
            return false;                                                                           \
        }                                                                                           \
    } while (false)

bool testMidiNoteParsing()
{
    REQUIRE (SfzParser::parseMidiNote ("60") == 60);
    REQUIRE (SfzParser::parseMidiNote ("c4") == 60);
    REQUIRE (SfzParser::parseMidiNote ("C4") == 60);
    REQUIRE (SfzParser::parseMidiNote ("c#4") == 61);
    REQUIRE (SfzParser::parseMidiNote ("db4") == 61);
    REQUIRE (SfzParser::parseMidiNote ("A0") == 21);
    REQUIRE (SfzParser::parseMidiNote ("C8") == 108);
    std::cout << "[PASS] testMidiNoteParsing\n";
    return true;
}

bool testSfzParserCascading()
{
    const std::string sfz = R"(
// Comment line
#define $REL 0.45

<control>
default_path=samples\grand\

<global>
ampeg_release=$REL
amp_veltrack=95

<group>
lovel=64 hivel=127
loop_mode=no_loop

<region>
key=c4
sample=Piano C4 Forte.flac
volume=-3.5
)";

    const auto tempDir = juce::File::getSpecialLocation (juce::File::tempDirectory);
    const auto parsed = SfzParser::parseText (sfz, tempDir);
    REQUIRE (parsed.success);
    REQUIRE (parsed.regions.size() == 1);

    const auto& r = parsed.regions[0];
    REQUIRE (r.lokey == 60 && r.hikey == 60 && r.pitchKeycenter == 60);
    REQUIRE (r.lovel == 64 && r.hivel == 127);
    REQUIRE (std::abs (r.ampegRelease - 0.45f) < 0.001f);
    REQUIRE (std::abs (r.volumeDb - (-3.5f)) < 0.001f);
    REQUIRE (r.rawSamplePath == "Piano C4 Forte.flac");
    REQUIRE (r.sampleFile.getFullPathName().contains ("samples/grand/Piano C4 Forte.flac")
          || r.sampleFile.getFullPathName().contains ("samples\\grand\\Piano C4 Forte.flac"));

    std::cout << "[PASS] testSfzParserCascading\n";
    return true;
}

bool testEngineAudioAndSustainPedal()
{
    const auto tempDir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("donkey_test_bank");
    tempDir.deleteRecursively();
    tempDir.createDirectory();

    const double sr = 44100.0;
    const int numSamples = 44100;
    juce::AudioBuffer<float> wavBuf (2, numSamples);
    for (int i = 0; i < numSamples; ++i)
    {
        const float s = 0.5f * std::sin (2.0f * juce::MathConstants<float>::pi * 440.0f * static_cast<float> (i) / static_cast<float> (sr));
        wavBuf.setSample (0, i, s);
        wavBuf.setSample (1, i, s);
    }

    const auto wavFile = tempDir.getChildFile ("A4.wav");
    {
        juce::WavAudioFormat wavFormat;
        auto fos = wavFile.createOutputStream();
        REQUIRE (fos != nullptr);
        std::unique_ptr<juce::OutputStream> baseStream (std::move (fos));
        auto options = juce::AudioFormatWriterOptions{}
                           .withSampleRate (sr)
                           .withNumChannels (2)
                           .withBitsPerSample (16);
        auto writer = wavFormat.createWriterFor (baseStream, options);
        REQUIRE (writer != nullptr);
        writer->writeFromAudioSampleBuffer (wavBuf, 0, numSamples);
    }

    const auto sfzFile = tempDir.getChildFile ("test.sfz");
    sfzFile.replaceWithText ("<group>\nampeg_release=0.05\n<region>\nlokey=60 hikey=72 pitch_keycenter=69 sample=A4.wav\n");

    std::string err;
    std::atomic<float> loadProg { 0.0f };
    auto bank = SampleBankLoader::loadFromSfz (sfzFile, "Test Piano", "CC0", nullptr, &err, &loadProg);
    REQUIRE (bank != nullptr);
    REQUIRE (bank->isValid());
    REQUIRE (bank->estimatedRamBytes > 0);
    REQUIRE (loadProg.load() >= 0.99f);

    PianoEngine engine;
    engine.prepare (sr, 512, 2);
    engine.setPendingBank (bank.get());

    PianoParameters params;
    params.reverbMix = 0.0f;
    params.sustainResonance = 0.0f;
    engine.setParameters (params);

    juce::AudioBuffer<float> out (2, 512);
    juce::MidiBuffer midi;

    midi.addEvent (juce::MidiMessage::controllerEvent (1, 64, 127), 0);
    midi.addEvent (juce::MidiMessage::noteOn (1, 69, static_cast<juce::uint8> (100)), 0);
    engine.process (out, midi);

    const float rmsDuringNote = out.getRMSLevel (0, 0, 512);
    REQUIRE (rmsDuringNote > 0.05f);
    REQUIRE (engine.getActiveVoiceCount() == 1);
    REQUIRE (engine.isSustainPedalDown());

    midi.clear();
    midi.addEvent (juce::MidiMessage::noteOff (1, 69), 0);
    for (int block = 0; block < 10; ++block)
    {
        engine.process (out, midi);
        midi.clear();
    }
    REQUIRE (engine.getActiveVoiceCount() == 1);
    REQUIRE (out.getRMSLevel (0, 0, 512) > 0.05f);

    midi.addEvent (juce::MidiMessage::controllerEvent (1, 64, 0), 0);
    for (int block = 0; block < 20; ++block)
    {
        engine.process (out, midi);
        midi.clear();
    }
    REQUIRE (! engine.isSustainPedalDown());
    REQUIRE (engine.getActiveVoiceCount() == 0);

    tempDir.deleteRecursively();
    std::cout << "[PASS] testEngineAudioAndSustainPedal\n";
    return true;
}

bool testRealUprightKwBankIfPresent()
{
    const auto uprightSfz = SampleBankLoader::findSampleBankSfz (PianoModel::UprightKW);
    if (! uprightSfz.existsAsFile())
    {
        std::cout << "[SKIP] testRealUprightKwBankIfPresent (UprightPianoKW not downloaded yet)\n";
        return true;
    }

    std::string err;
    auto bank = SampleBankLoader::loadFromSfz (uprightSfz, "Upright Piano KW", "CC0 1.0", nullptr, &err);
    REQUIRE (bank != nullptr);
    REQUIRE (bank->isValid());
    REQUIRE (bank->regions.size() >= 30);

    PianoEngine engine;
    engine.prepare (48000.0, 512, 2);
    engine.setPendingBank (bank.get());

    juce::AudioBuffer<float> out (2, 512);
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (1, 60, static_cast<juce::uint8> (96)), 0);
    midi.addEvent (juce::MidiMessage::noteOn (1, 64, static_cast<juce::uint8> (88)), 0);
    midi.addEvent (juce::MidiMessage::noteOn (1, 67, static_cast<juce::uint8> (92)), 0);
    engine.process (out, midi);

    const float rms = out.getRMSLevel (0, 0, 512);
    REQUIRE (rms > 0.005f);
    REQUIRE (engine.getActiveVoiceCount() == 3);
    std::cout << "[PASS] testRealUprightKwBankIfPresent (regions=" << bank->regions.size() << ", rms=" << rms << ")\n";
    return true;
}

bool testRealSalamanderBankIfPresent()
{
    const auto salSfz = SampleBankLoader::findSampleBankSfz (PianoModel::SalamanderGrand);
    if (! salSfz.existsAsFile())
    {
        std::cout << "[SKIP] testRealSalamanderBankIfPresent (SalamanderGrandPiano not downloaded yet)\n";
        return true;
    }

    std::string err;
    auto bank = SampleBankLoader::loadFromSfz (salSfz, "Salamander Grand V3", "CC-BY 3.0", nullptr, &err);
    REQUIRE (bank != nullptr);
    REQUIRE (bank->isValid());
    REQUIRE (bank->regions.size() >= 600);
    REQUIRE (! bank->cc64Regions.empty());

    PianoEngine engine;
    engine.prepare (48000.0, 512, 2);
    engine.setPendingBank (bank.get());

    juce::AudioBuffer<float> out (2, 512);
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::controllerEvent (1, 64, 127), 0);
    midi.addEvent (juce::MidiMessage::noteOn (1, 60, static_cast<juce::uint8> (105)), 0);
    midi.addEvent (juce::MidiMessage::noteOn (1, 64, static_cast<juce::uint8> (95)), 0);
    midi.addEvent (juce::MidiMessage::noteOn (1, 67, static_cast<juce::uint8> (100)), 0);
    engine.process (out, midi);

    const float rms = out.getRMSLevel (0, 0, 512);
    REQUIRE (rms > 0.005f);
    std::cout << "[PASS] testRealSalamanderBankIfPresent (regions=" << bank->regions.size()
              << ", cc64Regions=" << bank->cc64Regions.size() << ", rms=" << rms << ")\n";
    return true;
}

bool testModelRamNoticesAndFormatting()
{
    REQUIRE (! SampleBankLoader::isHighRamModel (PianoModel::SalamanderGrand));
    REQUIRE (! SampleBankLoader::isHighRamModel (PianoModel::UprightKW));
    REQUIRE (SampleBankLoader::isHighRamModel (PianoModel::ConcertGrandD));
    REQUIRE (! SampleBankLoader::isHighRamModel (PianoModel::CustomSfz));
    REQUIRE (! SampleBankLoader::getRamNotice (PianoModel::ConcertGrandD).empty());
    REQUIRE (SampleBankLoader::getRamNotice (PianoModel::UprightKW).empty());
    REQUIRE (SampleBankLoader::formatBytes (512ULL * 1024ULL) == "512 KB");
    REQUIRE (SampleBankLoader::formatBytes (256ULL * 1024ULL * 1024ULL) == "256 MB");
    REQUIRE (SampleBankLoader::formatBytes (2ULL * 1024ULL * 1024ULL * 1024ULL) == "2.00 GB");
    std::cout << "[PASS] testModelRamNoticesAndFormatting\n";
    return true;
}

bool testRealConcertGrandDBankIfPresent()
{
    const auto concertSfz = SampleBankLoader::findSampleBankSfz (PianoModel::ConcertGrandD);
    if (! concertSfz.existsAsFile())
    {
        std::cout << "[SKIP] testRealConcertGrandDBankIfPresent (bitKlavierGrand not installed)\n";
        return true;
    }

    std::string err;
    auto bank = SampleBankLoader::loadFromSfz (concertSfz, "Concert Grand D", "CC-BY 4.0", nullptr, &err);
    REQUIRE (bank != nullptr);
    REQUIRE (bank->isValid());
    REQUIRE (bank->estimatedRamBytes > 0);
    std::cout << "[PASS] testRealConcertGrandDBankIfPresent (regions=" << bank->regions.size()
              << ", ram=" << SampleBankLoader::formatBytes (bank->estimatedRamBytes) << ")\n";
    return true;
}
} // namespace

int main()
{
    if (! testMidiNoteParsing()) return 1;
    if (! testSfzParserCascading()) return 1;
    if (! testEngineAudioAndSustainPedal()) return 1;
    if (! testModelRamNoticesAndFormatting()) return 1;
    if (! testRealUprightKwBankIfPresent()) return 1;
    if (! testRealSalamanderBankIfPresent()) return 1;
    if (! testRealConcertGrandDBankIfPresent()) return 1;
    std::cout << "All Don-Key Piano engine tests passed.\n";
    return 0;
}
