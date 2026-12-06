#include "SfzParser.h"

#include <algorithm>
#include <cctype>
#include <sstream>

namespace donkey::dsp
{
namespace
{
std::string trimCopy (const std::string& s)
{
    size_t start = 0;
    while (start < s.size() && std::isspace (static_cast<unsigned char> (s[start])))
        ++start;
    size_t end = s.size();
    while (end > start && std::isspace (static_cast<unsigned char> (s[end - 1])))
        --end;
    return s.substr (start, end - start);
}

std::string toLowerCopy (std::string s)
{
    std::transform (s.begin(), s.end(), s.begin(),
                    [] (unsigned char c) { return static_cast<char> (std::tolower (c)); });
    return s;
}

std::string normalizePathSlashes (std::string p)
{
    std::replace (p.begin(), p.end(), '\\', '/');
    return p;
}

bool isOpcodeChar (char c)
{
    return std::isalnum (static_cast<unsigned char> (c)) || c == '_';
}

struct SectionState
{
    std::unordered_map<std::string, std::string> opcodes;
};

void applyOpcode (SfzRegion& region, const std::string& key, const std::string& value)
{
    const auto k = toLowerCopy (key);
    const auto v = trimCopy (value);
    const auto vLower = toLowerCopy (v);

    auto parseFloatSafe = [] (const std::string& str, float fallback) -> float
    {
        try
        {
            return std::stof (str);
        }
        catch (...)
        {
            return fallback;
        }
    };

    auto parseInt64Safe = [] (const std::string& str, int64_t fallback) -> int64_t
    {
        try
        {
            return std::stoll (str);
        }
        catch (...)
        {
            return fallback;
        }
    };

    if (k == "sample")
    {
        region.rawSamplePath = normalizePathSlashes (v);
    }
    else if (k == "key")
    {
        const int note = SfzParser::parseMidiNote (v, 60);
        region.lokey = note;
        region.hikey = note;
        region.pitchKeycenter = note;
    }
    else if (k == "lokey")
    {
        const auto trimmed = trimCopy (v);
        if (trimmed == "-1")
            region.lokey = -1;
        else
            region.lokey = SfzParser::parseMidiNote (v, 0);
    }
    else if (k == "hikey")
    {
        const auto trimmed = trimCopy (v);
        if (trimmed == "-1")
            region.hikey = -1;
        else
            region.hikey = SfzParser::parseMidiNote (v, 127);
    }
    else if (k == "pitch_keycenter")
    {
        region.pitchKeycenter = SfzParser::parseMidiNote (v, 60);
    }
    else if (k == "pitch_keytrack")
    {
        region.pitchKeytrack = static_cast<int> (parseInt64Safe (v, 100));
    }
    else if (k == "lovel")
    {
        region.lovel = static_cast<int> (std::clamp<int64_t> (parseInt64Safe (v, 0), 0, 127));
    }
    else if (k == "hivel")
    {
        region.hivel = static_cast<int> (std::clamp<int64_t> (parseInt64Safe (v, 127), 0, 127));
    }
    else if (k == "amp_veltrack")
    {
        region.ampVeltrack = parseFloatSafe (v, 100.0f);
    }
    else if (k == "volume")
    {
        region.volumeDb = parseFloatSafe (v, 0.0f);
    }
    else if (k == "pan")
    {
        region.pan = std::clamp (parseFloatSafe (v, 0.0f), -100.0f, 100.0f);
    }
    else if (k == "tune")
    {
        region.tuneCents = parseFloatSafe (v, 0.0f);
    }
    else if (k == "transpose")
    {
        region.transposeSemitones = static_cast<int> (parseInt64Safe (v, 0));
    }
    else if (k == "offset")
    {
        region.offsetSamples = std::max<int64_t> (0, parseInt64Safe (v, 0));
    }
    else if (k == "end")
    {
        region.endSample = parseInt64Safe (v, -1);
    }
    else if (k == "loop_mode")
    {
        if (vLower == "one_shot")
            region.loopMode = LoopMode::OneShot;
        else if (vLower == "loop_continuous")
            region.loopMode = LoopMode::LoopContinuous;
        else if (vLower == "loop_sustain")
            region.loopMode = LoopMode::LoopSustain;
        else
            region.loopMode = LoopMode::NoLoop;
    }
    else if (k == "loop_start" || k == "loopstart")
    {
        region.loopStart = std::max<int64_t> (0, parseInt64Safe (v, 0));
    }
    else if (k == "loop_end" || k == "loopend")
    {
        region.loopEnd = parseInt64Safe (v, -1);
    }
    else if (k == "ampeg_attack")
    {
        region.ampegAttack = std::max (0.0f, parseFloatSafe (v, 0.001f));
    }
    else if (k == "ampeg_hold")
    {
        region.ampegHold = std::max (0.0f, parseFloatSafe (v, 0.0f));
    }
    else if (k == "ampeg_decay")
    {
        region.ampegDecay = std::max (0.0f, parseFloatSafe (v, 0.0f));
    }
    else if (k == "ampeg_sustain")
    {
        region.ampegSustain = std::clamp (parseFloatSafe (v, 100.0f), 0.0f, 100.0f);
    }
    else if (k == "ampeg_release")
    {
        region.ampegRelease = std::max (0.005f, parseFloatSafe (v, 0.25f));
    }
    else if (k == "rt_decay")
    {
        region.rtDecayDbPerSec = std::max (0.0f, parseFloatSafe (v, 0.0f));
    }
    else if (k == "trigger")
    {
        if (vLower == "release")
            region.trigger = TriggerMode::Release;
        else if (vLower == "release_key")
            region.trigger = TriggerMode::ReleaseKey;
        else if (vLower == "first")
            region.trigger = TriggerMode::First;
        else if (vLower == "legato")
            region.trigger = TriggerMode::Legato;
        else
            region.trigger = TriggerMode::Attack;
    }
    else if (k == "lorand")
    {
        region.lorand = std::clamp (parseFloatSafe (v, 0.0f), 0.0f, 1.0f);
    }
    else if (k == "hirand")
    {
        region.hirand = std::clamp (parseFloatSafe (v, 1.0f), 0.0f, 1.0f);
    }
    else if (k == "seq_length")
    {
        region.seqLength = std::max (1, static_cast<int> (parseInt64Safe (v, 1)));
    }
    else if (k == "seq_position")
    {
        region.seqPosition = std::max (1, static_cast<int> (parseInt64Safe (v, 1)));
    }
    else if (k == "group")
    {
        region.group = static_cast<int> (parseInt64Safe (v, 0));
    }
    else if (k == "off_by")
    {
        region.offBy = static_cast<int> (parseInt64Safe (v, 0));
    }
    else if (k == "on_locc64")
    {
        region.onLocc64 = static_cast<int> (std::clamp<int64_t> (parseInt64Safe (v, -1), 0, 127));
    }
    else if (k == "on_hicc64")
    {
        region.onHicc64 = static_cast<int> (std::clamp<int64_t> (parseInt64Safe (v, 127), 0, 127));
    }
    else if (k == "fil_type")
    {
        if (vLower == "lpf_2p")
            region.filterType = FilterType::Lpf2p;
        else if (vLower == "lpf_1p")
            region.filterType = FilterType::Lpf1p;
        else if (vLower == "hpf_2p")
            region.filterType = FilterType::Hpf2p;
        else if (vLower == "bpf_2p")
            region.filterType = FilterType::Bpf2p;
    }
    else if (k == "cutoff")
    {
        region.cutoffHz = std::clamp (parseFloatSafe (v, 20000.0f), 20.0f, 22000.0f);
        if (region.filterType == FilterType::None)
            region.filterType = FilterType::Lpf2p;
    }
    else if (k == "resonance")
    {
        region.resonanceDb = parseFloatSafe (v, 0.0f);
    }
}

SfzRegion buildRegion (const SectionState& globalState,
                       const SectionState& masterState,
                       const SectionState& groupState,
                       const SectionState& regionState,
                       const std::string& defaultPath,
                       const juce::File& baseDirectory)
{
    SfzRegion region;
    for (const auto& [k, v] : globalState.opcodes)
        applyOpcode (region, k, v);
    for (const auto& [k, v] : masterState.opcodes)
        applyOpcode (region, k, v);
    for (const auto& [k, v] : groupState.opcodes)
        applyOpcode (region, k, v);
    for (const auto& [k, v] : regionState.opcodes)
        applyOpcode (region, k, v);

    if (! region.rawSamplePath.empty())
    {
        std::string combined = region.rawSamplePath;
        if (! defaultPath.empty())
        {
            std::string dp = normalizePathSlashes (defaultPath);
            if (! dp.empty() && dp.back() != '/' && combined.front() != '/')
                dp.push_back ('/');
            combined = dp + combined;
        }
        region.sampleFile = baseDirectory.getChildFile (juce::String (combined));
    }

    return region;
}
} // namespace

int SfzParser::parseMidiNote (const std::string& token, int fallback)
{
    const auto trimmed = toLowerCopy (trimCopy (token));
    if (trimmed.empty())
        return fallback;

    bool allDigits = true;
    for (size_t i = 0; i < trimmed.size(); ++i)
    {
        if (i == 0 && (trimmed[i] == '-' || trimmed[i] == '+'))
            continue;
        if (! std::isdigit (static_cast<unsigned char> (trimmed[i])))
        {
            allDigits = false;
            break;
        }
    }

    if (allDigits)
    {
        try
        {
            return std::clamp (std::stoi (trimmed), 0, 127);
        }
        catch (...)
        {
            return fallback;
        }
    }

    static const std::unordered_map<char, int> baseNotes {
        { 'c', 0 }, { 'd', 2 }, { 'e', 4 }, { 'f', 5 }, { 'g', 7 }, { 'a', 9 }, { 'b', 11 }
    };

    auto it = baseNotes.find (trimmed[0]);
    if (it == baseNotes.end())
        return fallback;

    int note = it->second;
    size_t idx = 1;
    if (idx < trimmed.size() && (trimmed[idx] == '#' || trimmed[idx] == 'b'))
    {
        note += (trimmed[idx] == '#') ? 1 : -1;
        ++idx;
    }

    if (idx >= trimmed.size())
        return fallback;

    try
    {
        const int octave = std::stoi (trimmed.substr (idx));
        const int midi = (octave + 1) * 12 + note;
        return std::clamp (midi, 0, 127);
    }
    catch (...)
    {
        return fallback;
    }
}

std::string SfzParser::preprocessIncludesAndComments (
    const std::string& content,
    const juce::File& currentDir,
    std::unordered_map<std::string, std::string>& defines,
    int includeDepth)
{
    if (includeDepth > 8)
        return {};

    // Strip /* ... */ and // ... comments line by line while handling #define and #include
    std::string withoutBlockComments;
    withoutBlockComments.reserve (content.size());
    bool inBlockComment = false;
    for (size_t i = 0; i < content.size(); ++i)
    {
        if (! inBlockComment && i + 1 < content.size() && content[i] == '/' && content[i + 1] == '*')
        {
            inBlockComment = true;
            ++i;
            continue;
        }
        if (inBlockComment && i + 1 < content.size() && content[i] == '*' && content[i + 1] == '/')
        {
            inBlockComment = false;
            ++i;
            continue;
        }
        if (! inBlockComment)
            withoutBlockComments.push_back (content[i]);
    }

    std::istringstream stream (withoutBlockComments);
    std::ostringstream output;
    std::string line;

    while (std::getline (stream, line))
    {
        const auto slashPos = line.find ("//");
        if (slashPos != std::string::npos)
            line = line.substr (0, slashPos);

        auto trimmed = trimCopy (line);
        if (trimmed.empty())
            continue;

        if (trimmed.rfind ("#define", 0) == 0)
        {
            std::istringstream ds (trimmed.substr (7));
            std::string varName;
            ds >> varName;
            std::string rest;
            std::getline (ds, rest);
            rest = trimCopy (rest);
            if (! varName.empty())
                defines[varName] = rest;
            continue;
        }

        if (trimmed.rfind ("#include", 0) == 0)
        {
            auto firstQuote = trimmed.find ('"');
            auto lastQuote = trimmed.rfind ('"');
            if (firstQuote != std::string::npos && lastQuote > firstQuote)
            {
                auto relPath = normalizePathSlashes (trimmed.substr (firstQuote + 1, lastQuote - firstQuote - 1));
                const auto incFile = currentDir.getChildFile (juce::String (relPath));
                if (incFile.existsAsFile())
                {
                    const auto incText = incFile.loadFileAsString().toStdString();
                    output << preprocessIncludesAndComments (incText, incFile.getParentDirectory(), defines, includeDepth + 1) << "\n";
                }
            }
            continue;
        }

        for (const auto& [varName, val] : defines)
        {
            size_t pos = 0;
            while ((pos = line.find (varName, pos)) != std::string::npos)
            {
                line.replace (pos, varName.size(), val);
                pos += val.size();
            }
        }

        output << line << "\n";
    }

    return output.str();
}

SfzParseResult SfzParser::parseFile (const juce::File& sfzFile)
{
    SfzParseResult result;
    if (! sfzFile.existsAsFile())
    {
        result.errorMessage = "SFZ file not found: " + sfzFile.getFullPathName().toStdString();
        return result;
    }

    const auto content = sfzFile.loadFileAsString().toStdString();
    return parseText (content, sfzFile.getParentDirectory());
}

SfzParseResult SfzParser::parseText (const std::string& content, const juce::File& baseDirectory)
{
    SfzParseResult result;
    std::unordered_map<std::string, std::string> defines;
    const std::string preprocessed = preprocessIncludesAndComments (content, baseDirectory, defines, 0);

    enum class CurrentSection
    {
        None,
        Control,
        Global,
        Master,
        Group,
        Region
    };

    CurrentSection currentSection = CurrentSection::None;
    SectionState globalState, masterState, groupState, regionState;
    std::string defaultPath;
    bool hasPendingRegion = false;

    auto flushRegionIfNeeded = [&]()
    {
        if (hasPendingRegion)
        {
            auto region = buildRegion (globalState, masterState, groupState, regionState, defaultPath, baseDirectory);
            if (! region.rawSamplePath.empty())
                result.regions.push_back (std::move (region));
            regionState.opcodes.clear();
            hasPendingRegion = false;
        }
    };

    auto applyToCurrentSection = [&](const std::string& opcode, const std::string& value)
    {
        const auto opLower = toLowerCopy (opcode);
        switch (currentSection)
        {
            case CurrentSection::Control:
                if (opLower == "default_path")
                    defaultPath = normalizePathSlashes (trimCopy (value));
                break;
            case CurrentSection::Global:
                globalState.opcodes[opLower] = trimCopy (value);
                break;
            case CurrentSection::Master:
                masterState.opcodes[opLower] = trimCopy (value);
                break;
            case CurrentSection::Group:
                groupState.opcodes[opLower] = trimCopy (value);
                break;
            case CurrentSection::Region:
                regionState.opcodes[opLower] = trimCopy (value);
                break;
            case CurrentSection::None:
                break;
        }
    };

    // Tokenize sections and opcodes sequentially.
    // Values can contain spaces (like sample paths), ending right before the next <section> or opcode=.
    const size_t n = preprocessed.size();
    size_t i = 0;

    auto findNextOpcodeStart = [&](size_t from) -> size_t
    {
        size_t pos = from;
        while (pos < n)
        {
            if (preprocessed[pos] == '<')
            {
                // Verify if it's a known header <...>
                const auto close = preprocessed.find ('>', pos + 1);
                if (close != std::string::npos && close - pos < 20)
                    return pos;
            }

            // An opcode begins at start of line or after whitespace: [a-zA-Z_][a-zA-Z0-9_]*=
            const bool atTokenBoundary = (pos == 0 || std::isspace (static_cast<unsigned char> (preprocessed[pos - 1])));
            if (atTokenBoundary && (std::isalpha (static_cast<unsigned char> (preprocessed[pos])) || preprocessed[pos] == '_'))
            {
                size_t scan = pos + 1;
                while (scan < n && isOpcodeChar (preprocessed[scan]))
                    ++scan;
                if (scan < n && preprocessed[scan] == '=')
                    return pos;
            }
            ++pos;
        }
        return n;
    };

    while (i < n)
    {
        while (i < n && std::isspace (static_cast<unsigned char> (preprocessed[i])))
            ++i;
        if (i >= n)
            break;

        if (preprocessed[i] == '<')
        {
            const auto close = preprocessed.find ('>', i + 1);
            if (close != std::string::npos)
            {
                const auto header = toLowerCopy (trimCopy (preprocessed.substr (i + 1, close - i - 1)));
                i = close + 1;

                if (header == "control")
                {
                    flushRegionIfNeeded();
                    currentSection = CurrentSection::Control;
                }
                else if (header == "global")
                {
                    flushRegionIfNeeded();
                    globalState.opcodes.clear();
                    masterState.opcodes.clear();
                    groupState.opcodes.clear();
                    currentSection = CurrentSection::Global;
                }
                else if (header == "master")
                {
                    flushRegionIfNeeded();
                    masterState.opcodes.clear();
                    groupState.opcodes.clear();
                    currentSection = CurrentSection::Master;
                }
                else if (header == "group")
                {
                    flushRegionIfNeeded();
                    groupState.opcodes.clear();
                    currentSection = CurrentSection::Group;
                }
                else if (header == "region")
                {
                    flushRegionIfNeeded();
                    hasPendingRegion = true;
                    currentSection = CurrentSection::Region;
                }
                continue;
            }
        }

        // Parse opcode=value
        size_t eqPos = i;
        while (eqPos < n && isOpcodeChar (preprocessed[eqPos]))
            ++eqPos;

        if (eqPos < n && preprocessed[eqPos] == '=' && eqPos > i)
        {
            const std::string opcode = preprocessed.substr (i, eqPos - i);
            const size_t valStart = eqPos + 1;
            const size_t nextToken = findNextOpcodeStart (valStart);
            std::string value = preprocessed.substr (valStart, nextToken - valStart);
            // If opcode is sample or default_path, keep single line up to newline if multiline, else trim
            const auto newlinePos = value.find ('\n');
            if (newlinePos != std::string::npos)
                value = value.substr (0, newlinePos);
            applyToCurrentSection (opcode, value);
            i = nextToken;
        }
        else
        {
            // Skip unrecognized token safely
            while (i < n && ! std::isspace (static_cast<unsigned char> (preprocessed[i])))
                ++i;
        }
    }

    flushRegionIfNeeded();

    result.success = ! result.regions.empty();
    if (! result.success && result.errorMessage.empty())
        result.errorMessage = "No valid SFZ regions found.";
    return result;
}

} // namespace donkey::dsp
