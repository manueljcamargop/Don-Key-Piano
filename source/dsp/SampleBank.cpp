#include "SampleBank.h"

#include <unordered_map>

namespace donkey::dsp
{
namespace
{
std::shared_ptr<const SampleAsset> decodeAudioFile (juce::AudioFormatManager& formatManager, const juce::File& file)
{
    if (! file.existsAsFile())
        return nullptr;

    std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (file));
    if (reader == nullptr || reader->lengthInSamples <= 0)
        return nullptr;

    auto asset = std::make_shared<SampleAsset>();
    asset->sampleRate = reader->sampleRate;

    const int channels = std::clamp (static_cast<int> (reader->numChannels), 1, 2);
    const int numSamples = static_cast<int> (reader->lengthInSamples);
    asset->buffer.setSize (channels, numSamples);
    reader->read (&asset->buffer, 0, numSamples, 0, true, channels > 1);
    return asset;
}

juce::File findBestSfzInDirectory (const juce::File& dir, const juce::StringArray& preferredNames)
{
    if (! dir.isDirectory())
        return {};

    for (const auto& name : preferredNames)
    {
        const auto direct = dir.getChildFile (name);
        if (direct.existsAsFile())
            return direct;
    }

    auto sfzFiles = dir.findChildFiles (juce::File::findFiles, true, "*.sfz");
    sfzFiles.sort();

    for (const auto& pref : preferredNames)
    {
        for (const auto& f : sfzFiles)
        {
            if (f.getFileName().equalsIgnoreCase (pref))
                return f;
        }
    }

    return sfzFiles.isEmpty() ? juce::File() : sfzFiles.getFirst();
}
} // namespace

std::shared_ptr<SampleBank> SampleBankLoader::loadFromSfz (
    const juce::File& sfzFile,
    const std::string& bankName,
    const std::string& licenseInfo,
    const std::atomic<bool>* cancelFlag,
    std::string* outError,
    std::atomic<float>* progressOut)
{
    if (progressOut != nullptr)
        progressOut->store (0.02f, std::memory_order_relaxed);

    const auto parsed = SfzParser::parseFile (sfzFile);
    if (! parsed.success)
    {
        if (outError != nullptr)
            *outError = parsed.errorMessage;
        return nullptr;
    }

    if (progressOut != nullptr)
        progressOut->store (0.05f, std::memory_order_relaxed);

    juce::AudioFormatManager formatManager;
    formatManager.registerBasicFormats();

    auto bank = std::make_shared<SampleBank>();
    bank->bankName = bankName;
    bank->licenseInfo = licenseInfo;
    bank->sfzFile = sfzFile;

    std::unordered_map<std::string, std::shared_ptr<const SampleAsset>> assetCache;
    assetCache.reserve (parsed.regions.size());

    const size_t totalRegions = parsed.regions.size();
    size_t processedCount = 0;

    for (const auto& region : parsed.regions)
    {
        if (cancelFlag != nullptr && cancelFlag->load())
            return nullptr;

        ++processedCount;
        const float prog = 0.05f + 0.95f * (static_cast<float> (processedCount) / static_cast<float> (totalRegions));
        if (progressOut != nullptr)
            progressOut->store (prog, std::memory_order_relaxed);

        if (! region.sampleFile.existsAsFile())
            continue;

        const auto key = region.sampleFile.getFullPathName().toStdString();
        std::shared_ptr<const SampleAsset> asset;
        if (auto it = assetCache.find (key); it != assetCache.end())
        {
            asset = it->second;
        }
        else
        {
            asset = decodeAudioFile (formatManager, region.sampleFile);
            if (asset != nullptr)
                assetCache.emplace (key, asset);
        }

        if (asset == nullptr)
            continue;

        const size_t regionIndex = bank->regions.size();
        bank->regions.push_back (LoadedRegion { region, asset });

        if (region.onLocc64 >= 0 || region.onHicc64 >= 0)
        {
            bank->cc64Regions.push_back (regionIndex);
        }

        if (region.lokey < 0 || region.hikey < 0)
            continue;

        const int lo = std::clamp (region.lokey, 0, 127);
        const int hi = std::clamp (region.hikey, lo, 127);

        const bool isRelease = (region.trigger == TriggerMode::Release || region.trigger == TriggerMode::ReleaseKey);
        for (int note = lo; note <= hi; ++note)
        {
            if (isRelease)
                bank->releaseByNote[static_cast<size_t> (note)].push_back (regionIndex);
            else
                bank->attackByNote[static_cast<size_t> (note)].push_back (regionIndex);
        }
    }

    if (bank->regions.empty())
    {
        if (outError != nullptr)
            *outError = "SFZ parsed, but no readable audio samples were found in: " + sfzFile.getParentDirectory().getFullPathName().toStdString();
        return nullptr;
    }

    return bank;
}

std::vector<juce::File> SampleBankLoader::getSampleSearchRoots()
{
    std::vector<juce::File> roots;

    const auto exe = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
    // macOS bundle: MyPlugin.vst3/Contents/MacOS/MyPlugin -> Contents/Resources/Samples
    const auto macResourcesSamples = exe.getParentDirectory().getParentDirectory().getChildFile ("Resources").getChildFile ("Samples");
    roots.push_back (macResourcesSamples);
    roots.push_back (exe.getParentDirectory().getChildFile ("Samples"));
    roots.push_back (exe.getParentDirectory().getParentDirectory().getChildFile ("Samples"));

    // User-standard locations on macOS, Windows, Linux
    const auto userMusic = juce::File::getSpecialLocation (juce::File::userMusicDirectory);
    roots.push_back (userMusic.getChildFile ("DonKeyPiano").getChildFile ("Samples"));

    const auto userAppData = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
    roots.push_back (userAppData.getChildFile ("Application Support").getChildFile ("DonKeyPiano").getChildFile ("Samples"));
    roots.push_back (userAppData.getChildFile ("DonKeyPiano").getChildFile ("Samples"));

    const auto commonAppData = juce::File::getSpecialLocation (juce::File::commonApplicationDataDirectory);
    roots.push_back (commonAppData.getChildFile ("Application Support").getChildFile ("DonKeyPiano").getChildFile ("Samples"));
    roots.push_back (commonAppData.getChildFile ("DonKeyPiano").getChildFile ("Samples"));

#ifdef DONKEY_DEV_SAMPLES_DIR
    roots.emplace_back (juce::String (DONKEY_DEV_SAMPLES_DIR));
#endif

    return roots;
}

juce::File SampleBankLoader::findSampleBankSfz (PianoModel model)
{
    const auto roots = getSampleSearchRoots();

    if (model == PianoModel::SalamanderGrand)
    {
        const juce::StringArray subdirs { "SalamanderGrandPiano", "SalamanderGrandPianoV3", "Salamander" };
        const juce::StringArray sfzPrefs {
            "SalamanderGrandPiano-V3+20200602.sfz",
            "SalamanderGrandPianoV3.sfz",
            "SalamanderGrandPiano.sfz",
            "salamander.sfz"
        };

        for (const auto& root : roots)
        {
            for (const auto& sub : subdirs)
            {
                const auto found = findBestSfzInDirectory (root.getChildFile (sub), sfzPrefs);
                if (found.existsAsFile())
                    return found;
            }
            // Also check direct subfolders matching Salamander*
            for (const auto& child : root.findChildFiles (juce::File::findDirectories, false, "*Salamander*"))
            {
                const auto found = findBestSfzInDirectory (child, sfzPrefs);
                if (found.existsAsFile())
                    return found;
            }
        }
    }
    else if (model == PianoModel::UprightKW)
    {
        const juce::StringArray subdirs { "UprightPianoKW", "UprightPianoKW-small", "Upright" };
        const juce::StringArray sfzPrefs {
            "UprightPianoKW-20220221.sfz",
            "UprightPianoKW.sfz",
            "UprightPianoKW-small.sfz"
        };

        for (const auto& root : roots)
        {
            for (const auto& sub : subdirs)
            {
                const auto found = findBestSfzInDirectory (root.getChildFile (sub), sfzPrefs);
                if (found.existsAsFile())
                    return found;
            }
            for (const auto& child : root.findChildFiles (juce::File::findDirectories, false, "*Upright*"))
            {
                const auto found = findBestSfzInDirectory (child, sfzPrefs);
                if (found.existsAsFile())
                    return found;
            }
        }
    }

    return {};
}

AsyncSampleBankManager::AsyncSampleBankManager()
    : juce::Thread ("DonKeySampleLoader")
{
    startThread (juce::Thread::Priority::normal);
}

AsyncSampleBankManager::~AsyncSampleBankManager()
{
    cancelCurrent.store (true);
    signalThreadShouldExit();
    notify();
    stopThread (5000);
}

void AsyncSampleBankManager::requestLoad (PianoModel model, const juce::File& customSfz)
{
    {
        const juce::ScopedLock sl (lock);
        pendingRequest.model = model;
        pendingRequest.customSfz = customSfz;
        pendingRequest.generation = requestedGeneration.fetch_add (1) + 1;
    }
    cancelCurrent.store (true);
    notify();
}

std::shared_ptr<const SampleBank> AsyncSampleBankManager::getCurrentBank() const
{
    const juce::ScopedLock sl (stateLock);
    return currentBank;
}

std::string AsyncSampleBankManager::getStatusText() const
{
    const juce::ScopedLock sl (stateLock);
    return statusText;
}

void AsyncSampleBankManager::setOnLoadedCallback (OnLoadedCallback cb)
{
    const juce::ScopedLock sl (stateLock);
    onLoadedCallback = std::move (cb);
}

void AsyncSampleBankManager::run()
{
    uint64_t lastHandledGen = 0;

    while (! threadShouldExit())
    {
        PendingRequest req;
        {
            const juce::ScopedLock sl (lock);
            req = pendingRequest;
        }

        if (req.generation == lastHandledGen || req.generation == 0)
        {
            wait (500);
            continue;
        }

        lastHandledGen = req.generation;
        cancelCurrent.store (false);
        loadProgress.store (0.0f, std::memory_order_relaxed);
        loadingFlag.store (true);

        std::string bankName = "Custom SFZ";
        std::string licenseInfo = "User SFZ Library";
        juce::File sfzFile = req.customSfz;

        if (req.model == PianoModel::SalamanderGrand)
        {
            bankName = "Salamander Grand Piano V3 (Yamaha C5)";
            licenseInfo = "CC-BY 3.0 — Alexander Holm / FreePats";
            sfzFile = SampleBankLoader::findSampleBankSfz (PianoModel::SalamanderGrand);
        }
        else if (req.model == PianoModel::UprightKW)
        {
            bankName = "Upright Piano KW (Kawai)";
            licenseInfo = "CC0 1.0 Public Domain — Gonzalo & Roberto / FreePats";
            sfzFile = SampleBankLoader::findSampleBankSfz (PianoModel::UprightKW);
        }

        std::string status;
        std::shared_ptr<SampleBank> loaded;

        if (! sfzFile.existsAsFile())
        {
            status = "Sample bank not found for " + bankName + ". Run scripts/download_samples.sh or load an .sfz file.";
        }
        else
        {
            std::shared_ptr<const SampleBank> cached;
            {
                const juce::ScopedLock sl (stateLock);
                for (const auto& b : bankCache)
                {
                    if (b != nullptr && b->sfzFile == sfzFile)
                    {
                        cached = b;
                        break;
                    }
                }
            }

            if (cached != nullptr)
            {
                loaded = std::const_pointer_cast<SampleBank> (cached);
                loadProgress.store (1.0f, std::memory_order_relaxed);
                status = "Loaded " + bankName + " (" + std::to_string (loaded->regions.size()) + " regions, cached)";
            }
            else
            {
                {
                    const juce::ScopedLock sl (stateLock);
                    statusText = "Loading " + bankName + "...";
                }

                std::string errorMsg;
                loaded = SampleBankLoader::loadFromSfz (sfzFile, bankName, licenseInfo, &cancelCurrent, &errorMsg, &loadProgress);
                if (loaded != nullptr)
                {
                    loadProgress.store (1.0f, std::memory_order_relaxed);
                    status = "Loaded " + bankName + " (" + std::to_string (loaded->regions.size()) + " regions)";
                }
                else if (cancelCurrent.load())
                {
                    status = "Loading switched...";
                }
                else
                {
                    status = errorMsg.empty() ? "Failed to load SFZ." : errorMsg;
                }
            }
        }

        if (! cancelCurrent.load())
        {
            OnLoadedCallback cb;
            {
                const juce::ScopedLock sl (stateLock);
                if (loaded != nullptr)
                {
                    currentBank = loaded;
                    bool alreadyCached = false;
                    for (const auto& b : bankCache)
                    {
                        if (b.get() == loaded.get())
                        {
                            alreadyCached = true;
                            break;
                        }
                    }
                    if (! alreadyCached)
                        bankCache.push_back (loaded);
                }
                statusText = status;
                cb = onLoadedCallback;
            }
            if (cb != nullptr)
                cb (loaded, status);
        }

        loadingFlag.store (false);
    }
}

} // namespace donkey::dsp
