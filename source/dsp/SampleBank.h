#pragma once

#include "SfzParser.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <array>
#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace donkey::dsp
{

enum class PianoModel
{
    SalamanderGrand = 0, // Studio Grand C5 (Accurate-Salamander V6 / Salamander V3)
    UprightKW = 1,       // Kawai Upright KW
    ConcertGrandD = 2,   // Concert Grand D (The bitKlavier Grand / Steinway D)
    CustomSfz = 3
};

struct SampleAsset
{
    juce::AudioBuffer<float> buffer;
    double sampleRate = 44100.0;
};

struct LoadedRegion
{
    SfzRegion sfz;
    std::shared_ptr<const SampleAsset> asset;
};

struct SampleBank
{
    std::string bankName;
    std::string licenseInfo;
    juce::File sfzFile;
    std::vector<LoadedRegion> regions;
    size_t estimatedRamBytes = 0;

    // Pre-indexed region indices per MIDI note [0..127] for lock-free O(1) audio-thread lookup
    std::array<std::vector<size_t>, 128> attackByNote;
    std::array<std::vector<size_t>, 128> releaseByNote;
    std::vector<size_t> cc64Regions;

    bool isValid() const noexcept { return ! regions.empty(); }
};

class SampleBankLoader
{
public:
    static std::shared_ptr<SampleBank> loadFromSfz (
        const juce::File& sfzFile,
        const std::string& bankName,
        const std::string& licenseInfo,
        const std::atomic<bool>* cancelFlag = nullptr,
        std::string* outError = nullptr,
        std::atomic<float>* progressOut = nullptr);

    static juce::File findSampleBankSfz (PianoModel model);
    static std::vector<juce::File> getSampleSearchRoots();
    static bool isHighRamModel (PianoModel model) noexcept;
    static std::string getRamNotice (PianoModel model);
    static std::string formatBytes (size_t bytes);
};

class AsyncSampleBankManager : private juce::Thread
{
public:
    using OnLoadedCallback = std::function<void (std::shared_ptr<const SampleBank>, const std::string& statusMsg)>;

    AsyncSampleBankManager();
    ~AsyncSampleBankManager() override;

    void requestLoad (PianoModel model, const juce::File& customSfz = {});
    std::shared_ptr<const SampleBank> getCurrentBank() const;
    std::string getStatusText() const;
    bool isLoading() const noexcept { return loadingFlag.load(); }
    float getLoadProgress() const noexcept { return loadProgress.load (std::memory_order_relaxed); }

    void setOnLoadedCallback (OnLoadedCallback cb);

private:
    void run() override;

    struct PendingRequest
    {
        PianoModel model = PianoModel::SalamanderGrand;
        juce::File customSfz;
        uint64_t generation = 0;
    };

    juce::CriticalSection lock;
    PendingRequest pendingRequest;
    std::atomic<uint64_t> requestedGeneration { 0 };
    std::atomic<bool> cancelCurrent { false };
    std::atomic<bool> loadingFlag { false };
    std::atomic<float> loadProgress { 1.0f };

    mutable juce::CriticalSection stateLock;
    std::shared_ptr<const SampleBank> currentBank;
    std::vector<std::shared_ptr<const SampleBank>> bankCache;
    std::string statusText { "Initializing..." };
    OnLoadedCallback onLoadedCallback;
};

} // namespace donkey::dsp
