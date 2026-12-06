#pragma once

#include "SampleBank.h"
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <random>
#include <vector>

namespace donkey::dsp
{

struct PianoParameters
{
    float masterGainDb = 0.0f;
    float velocityCurve = 0.0f;       // -1.0 (soft) .. +1.0 (hard)
    float tone = 0.0f;                // -1.0 (suave/warm) .. +1.0 (brillante/bright)
    float lidPosition = 1.0f;         // 0.0 (closed) .. 1.0 (open)
    float micDistance = 0.25f;        // 0.0 (cerca/close) .. 1.0 (lejos/far)
    float attackMs = 0.0f;            // 0 .. 150 ms added attack
    float releaseScale = 1.0f;        // 0.25 .. 2.5 multiplier
    float sustainResonance = 0.35f;   // 0.0 .. 1.0
    float releaseNoiseLevel = 0.8f;   // 0.0 .. 1.5 (key-off noise)
    float pedalNoiseLevel = 0.8f;     // 0.0 .. 1.5 (pedal mechanism noise)
    float eqLowDb = 0.0f;             // -9.0 .. +9.0 dB
    float eqMidDb = 0.0f;             // -9.0 .. +9.0 dB
    float eqHighDb = 0.0f;            // -9.0 .. +9.0 dB
    float compression = 0.15f;        // 0.0 .. 1.0
    float stereoWidth = 1.0f;         // 0.0 .. 2.0
    float reverbMix = 0.22f;          // 0.0 .. 1.0
    float reverbSize = 0.55f;         // 0.0 .. 1.0
    float reverbDamp = 0.45f;         // 0.0 .. 1.0
};

class PianoEngine
{
public:
    static constexpr int kMaxVoices = 96;

    PianoEngine();

    void prepare (double sampleRate, int maxBlockSize, int numOutputChannels);
    void reset();

    // Lock-free bank handoff: pointer must remain valid until getAcknowledgedBank() matches newBank.
    void setPendingBank (const SampleBank* newBank) noexcept;
    const SampleBank* getAcknowledgedBank() const noexcept { return acknowledgedBank.load (std::memory_order_acquire); }

    void setParameters (const PianoParameters& params) noexcept;
    void process (juce::AudioBuffer<float>& outputBuffer, const juce::MidiBuffer& midiMessages);

    int getActiveVoiceCount() const noexcept { return activeVoiceCount.load (std::memory_order_relaxed); }
    bool isSustainPedalDown() const noexcept { return sustainPedalDown; }
    bool isSostenutoPedalDown() const noexcept { return sostenutoPedalDown; }
    bool isSoftPedalDown() const noexcept { return softPedalDown; }
    float getOutputLevelL() const noexcept { return outputLevelL.load (std::memory_order_relaxed); }
    float getOutputLevelR() const noexcept { return outputLevelR.load (std::memory_order_relaxed); }

private:
    enum class EnvStage
    {
        Idle = 0,
        Attack,
        Hold,
        Decay,
        Sustain,
        Release,
        FastFadeOut
    };

    struct Voice
    {
        bool active = false;
        bool keyHeld = false;
        bool sustainedByDamper = false;
        bool sustainedBySostenuto = false;
        bool isReleaseSample = false;

        int midiNote = 60;
        int velocity = 100;
        int sfzGroup = 0;
        uint64_t ageCounter = 0;
        double heldSeconds = 0.0;

        const LoadedRegion* region = nullptr;
        double samplePos = 0.0;
        double sampleIncrement = 1.0;

        float baseGainL = 0.0f;
        float baseGainR = 0.0f;

        // Envelope
        EnvStage envStage = EnvStage::Idle;
        float envLevel = 0.0f;
        float envAttackInc = 0.0f;
        float envHoldSamplesRemaining = 0.0f;
        float envDecayCoeff = 0.0f;
        float envSustainLevel = 1.0f;
        float envReleaseCoeff = 0.0f;
        float fastFadeDecrement = 0.01f;

        // Per-voice 1-pole brightness / lid filter (stereo)
        float lpStateL = 0.0f;
        float lpStateR = 0.0f;
        float lpCoeff = 1.0f;
    };

    // Sympathetic resonance comb network
    struct SympatheticResonator
    {
        static constexpr int kNumStrings = 12;
        std::array<std::vector<float>, kNumStrings> delayLines;
        std::array<int, kNumStrings> writeIndices {};
        std::array<int, kNumStrings> delayLengths {};
        std::array<float, kNumStrings> lpStates {};

        void prepare (double sampleRate);
        void reset();
        void processSample (float inL, float inR, float amount, bool pedalDown, float& outL, float& outR);
    };

    void handleMidiEvent (const juce::MidiMessage& msg);
    void handleNoteOn (int midiNote, int velocity);
    void handleNoteOff (int midiNote);
    void handleSustainPedal (int ccValue);
    void handleSostenutoPedal (bool down);
    void handleAllNotesOff();

    void triggerRegion (const SampleBank& bank,
                        const LoadedRegion& reg,
                        int midiNote,
                        int velocity,
                        bool isReleaseTrigger,
                        float extraGainScale);

    Voice& allocateVoice (int midiNote, int offByGroup);
    void startVoiceRelease (Voice& v);
    void renderVoice (Voice& v, float* outL, float* outR, int numSamples);

    double currentSampleRate = 44100.0;
    int currentBlockSize = 512;

    std::atomic<const SampleBank*> pendingBank { nullptr };
    std::atomic<const SampleBank*> acknowledgedBank { nullptr };
    const SampleBank* activeBank = nullptr;

    PianoParameters params;
    std::array<Voice, kMaxVoices> voices;
    std::array<uint32_t, 128> roundRobinCounters {};
    uint64_t voiceAgeCounter = 0;

    bool sustainPedalDown = false;
    bool sostenutoPedalDown = false;
    bool softPedalDown = false;

    std::atomic<int> activeVoiceCount { 0 };
    std::mt19937 rng { 0x444F4E4Bu };

    SympatheticResonator resonance;
    juce::dsp::Reverb reverb;
    juce::AudioBuffer<float> reverbBuffer;
    juce::AudioBuffer<float> dryCompBuffer;

    using StereoIIR = juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>>;
    StereoIIR eqLowShelf;
    StereoIIR eqMidBell;
    StereoIIR eqHighShelf;
    float lastEqLowDb = 999.0f;
    float lastEqMidDb = 999.0f;
    float lastEqHighDb = 999.0f;

    juce::dsp::Compressor<float> compressor;

    std::atomic<float> outputLevelL { 0.0f };
    std::atomic<float> outputLevelR { 0.0f };

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedMasterGain;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedReverbMix;
};

} // namespace donkey::dsp
