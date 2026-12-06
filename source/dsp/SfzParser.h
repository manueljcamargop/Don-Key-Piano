#pragma once

#include <juce_core/juce_core.h>
#include <string>
#include <vector>
#include <unordered_map>

namespace donkey::dsp
{

enum class TriggerMode
{
    Attack = 0,
    Release,
    ReleaseKey,
    First,
    Legato
};

enum class LoopMode
{
    NoLoop = 0,
    OneShot,
    LoopContinuous,
    LoopSustain
};

enum class FilterType
{
    None = 0,
    Lpf2p,
    Lpf1p,
    Hpf2p,
    Bpf2p
};

struct SfzRegion
{
    juce::File sampleFile;
    std::string rawSamplePath;

    int lokey = 0;
    int hikey = 127;
    int pitchKeycenter = 60;
    int pitchKeytrack = 100;

    int lovel = 0;
    int hivel = 127;
    float ampVeltrack = 100.0f;

    float volumeDb = 0.0f;
    float pan = 0.0f;         // -100 to 100
    float tuneCents = 0.0f;
    int transposeSemitones = 0;

    int64_t offsetSamples = 0;
    int64_t endSample = -1;
    LoopMode loopMode = LoopMode::NoLoop;
    int64_t loopStart = 0;
    int64_t loopEnd = -1;

    float ampegAttack = 0.001f;
    float ampegHold = 0.0f;
    float ampegDecay = 0.0f;
    float ampegSustain = 100.0f; // 0 to 100 %
    float ampegRelease = 0.25f;
    float rtDecayDbPerSec = 0.0f;

    TriggerMode trigger = TriggerMode::Attack;

    float lorand = 0.0f;
    float hirand = 1.0f;
    int seqLength = 1;
    int seqPosition = 1;

    int group = 0;
    int offBy = 0;

    int onLocc64 = -1;
    int onHicc64 = -1;

    FilterType filterType = FilterType::None;
    float cutoffHz = 20000.0f;
    float resonanceDb = 0.0f;
};

struct SfzParseResult
{
    bool success = false;
    std::string errorMessage;
    std::vector<SfzRegion> regions;
};

class SfzParser
{
public:
    static SfzParseResult parseFile (const juce::File& sfzFile);
    static SfzParseResult parseText (const std::string& content, const juce::File& baseDirectory);
    static int parseMidiNote (const std::string& token, int fallback = 60);

private:
    static std::string preprocessIncludesAndComments (
        const std::string& content,
        const juce::File& currentDir,
        std::unordered_map<std::string, std::string>& defines,
        int includeDepth);
};

} // namespace donkey::dsp
