#include "PianoEngine.h"

#include <algorithm>
#include <cmath>

namespace donkey::dsp
{
namespace
{
inline float dbToGain (float db) noexcept
{
    return std::pow (10.0f, db * 0.05f);
}

inline float catmullRom (float y0, float y1, float y2, float y3, float mu) noexcept
{
    const float mu2 = mu * mu;
    const float a0 = -0.5f * y0 + 1.5f * y1 - 1.5f * y2 + 0.5f * y3;
    const float a1 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
    const float a2 = -0.5f * y0 + 0.5f * y2;
    const float a3 = y1;
    return ((a0 * mu + a1) * mu2 + a2 * mu) + a3;
}

inline float sampleInterpolated (const float* data, int numSamples, double pos) noexcept
{
    const int i1 = static_cast<int> (pos);
    if (i1 < 0 || i1 >= numSamples)
        return 0.0f;

    const float frac = static_cast<float> (pos - static_cast<double> (i1));
    const int i0 = std::max (0, i1 - 1);
    const int i2 = std::min (numSamples - 1, i1 + 1);
    const int i3 = std::min (numSamples - 1, i1 + 2);
    return catmullRom (data[i0], data[i1], data[i2], data[i3], frac);
}

inline float computeOnePoleCoeff (float cutoffHz, double sampleRate) noexcept
{
    const float clamped = std::clamp (cutoffHz, 20.0f, static_cast<float> (sampleRate * 0.45));
    return 1.0f - std::exp (-2.0f * juce::MathConstants<float>::pi * clamped / static_cast<float> (sampleRate));
}

inline float computeReleaseCoeff (float timeSeconds, double sampleRate) noexcept
{
    const float clamped = std::max (0.004f, timeSeconds);
    // Reaches ~-60 dB (0.001) over timeSeconds
    return std::exp (-6.907755f / (clamped * static_cast<float> (sampleRate)));
}
} // namespace

void PianoEngine::SympatheticResonator::prepare (double sampleRate)
{
    // 12 chromatic string fundamentals in middle-low octave (C2..B2 = MIDI 36..47)
    static constexpr std::array<float, kNumStrings> freqs {
        65.41f, 69.30f, 73.42f, 77.78f, 82.41f, 87.31f,
        92.50f, 98.00f, 103.83f, 110.00f, 116.54f, 123.47f
    };

    for (int i = 0; i < kNumStrings; ++i)
    {
        const int len = std::max (16, static_cast<int> (std::round (sampleRate / freqs[static_cast<size_t> (i)])));
        delayLengths[static_cast<size_t> (i)] = len;
        delayLines[static_cast<size_t> (i)].assign (static_cast<size_t> (len), 0.0f);
        writeIndices[static_cast<size_t> (i)] = 0;
        lpStates[static_cast<size_t> (i)] = 0.0f;
    }
}

void PianoEngine::SympatheticResonator::reset()
{
    for (int i = 0; i < kNumStrings; ++i)
    {
        std::fill (delayLines[static_cast<size_t> (i)].begin(), delayLines[static_cast<size_t> (i)].end(), 0.0f);
        writeIndices[static_cast<size_t> (i)] = 0;
        lpStates[static_cast<size_t> (i)] = 0.0f;
    }
}

void PianoEngine::SympatheticResonator::processSample (float inL, float inR, float amount, bool pedalDown, float& outL, float& outR)
{
    if (amount <= 0.0001f)
    {
        outL = 0.0f;
        outR = 0.0f;
        return;
    }

    const float monoIn = 0.5f * (inL + inR);
    const float feedback = pedalDown ? 0.9915f : 0.965f;
    const float exciteGain = pedalDown ? 0.0055f : 0.0012f;

    float sumL = 0.0f;
    float sumR = 0.0f;

    for (int i = 0; i < kNumStrings; ++i)
    {
        const size_t idx = static_cast<size_t> (i);
        auto& line = delayLines[idx];
        if (line.empty())
            continue;

        const int len = delayLengths[idx];
        int w = writeIndices[idx];
        const float delayed = line[static_cast<size_t> (w)];

        // Damped string lowpass
        lpStates[idx] += 0.28f * (delayed - lpStates[idx]);
        const float nextVal = monoIn * exciteGain + lpStates[idx] * feedback;
        line[static_cast<size_t> (w)] = nextVal;

        w = (w + 1 >= len) ? 0 : (w + 1);
        writeIndices[idx] = w;

        // Subtle alternating stereo spread across strings
        const float pan = (i % 2 == 0) ? 0.65f : 0.35f;
        sumL += lpStates[idx] * pan;
        sumR += lpStates[idx] * (1.0f - pan);
    }

    outL = sumL * amount;
    outR = sumR * amount;
}

PianoEngine::PianoEngine() = default;

void PianoEngine::prepare (double sampleRate, int maxBlockSize, int /*numOutputChannels*/)
{
    currentSampleRate = std::max (8000.0, sampleRate);
    currentBlockSize = std::max (1, maxBlockSize);

    resonance.prepare (currentSampleRate);

    juce::dsp::ProcessSpec spec;
    spec.sampleRate = currentSampleRate;
    spec.maximumBlockSize = static_cast<juce::uint32> (currentBlockSize);
    spec.numChannels = 2;
    reverb.prepare (spec);
    reverbBuffer.setSize (2, currentBlockSize);
    dryCompBuffer.setSize (2, currentBlockSize);

    eqLowShelf.prepare (spec);
    eqMidBell.prepare (spec);
    eqHighShelf.prepare (spec);
    lastEqLowDb = 999.0f;
    lastEqMidDb = 999.0f;
    lastEqHighDb = 999.0f;

    compressor.prepare (spec);
    compressor.setAttack (14.0f);
    compressor.setRelease (140.0f);

    smoothedMasterGain.reset (currentSampleRate, 0.02);
    smoothedMasterGain.setCurrentAndTargetValue (dbToGain (params.masterGainDb));
    smoothedReverbMix.reset (currentSampleRate, 0.02);
    const float effectiveRev = std::clamp (params.reverbMix + params.micDistance * 0.18f, 0.0f, 1.0f);
    smoothedReverbMix.setCurrentAndTargetValue (effectiveRev);

    reset();
}

void PianoEngine::reset()
{
    for (auto& v : voices)
    {
        v.active = false;
        v.envStage = EnvStage::Idle;
        v.region = nullptr;
        v.lpStateL = 0.0f;
        v.lpStateR = 0.0f;
    }

    sustainPedalDown = false;
    sostenutoPedalDown = false;
    softPedalDown = false;
    activeVoiceCount.store (0, std::memory_order_relaxed);
    outputLevelL.store (0.0f, std::memory_order_relaxed);
    outputLevelR.store (0.0f, std::memory_order_relaxed);
    resonance.reset();
    reverb.reset();
    eqLowShelf.reset();
    eqMidBell.reset();
    eqHighShelf.reset();
    compressor.reset();
}

void PianoEngine::setPendingBank (const SampleBank* newBank) noexcept
{
    pendingBank.store (newBank, std::memory_order_release);
}

void PianoEngine::setParameters (const PianoParameters& newParams) noexcept
{
    params = newParams;
    smoothedMasterGain.setTargetValue (dbToGain (params.masterGainDb));
    const float effectiveRev = std::clamp (params.reverbMix + params.micDistance * 0.18f, 0.0f, 1.0f);
    smoothedReverbMix.setTargetValue (effectiveRev);
}

void PianoEngine::process (juce::AudioBuffer<float>& outputBuffer, const juce::MidiBuffer& midiMessages)
{
    const int numSamples = outputBuffer.getNumSamples();
    const int numChannels = outputBuffer.getNumChannels();
    if (numSamples <= 0 || numChannels <= 0)
        return;

    outputBuffer.clear();

    // Lock-free bank swap check at block boundary
    const SampleBank* nextBank = pendingBank.load (std::memory_order_acquire);
    if (nextBank != activeBank)
    {
        for (auto& v : voices)
        {
            v.active = false;
            v.envStage = EnvStage::Idle;
            v.region = nullptr;
        }
        activeBank = nextBank;
        acknowledgedBank.store (activeBank, std::memory_order_release);
    }

    if (activeBank == nullptr || ! activeBank->isValid())
    {
        activeVoiceCount.store (0, std::memory_order_relaxed);
        return;
    }

    if (reverbBuffer.getNumSamples() < numSamples)
        reverbBuffer.setSize (2, numSamples, false, false, true);
    if (dryCompBuffer.getNumSamples() < numSamples)
        dryCompBuffer.setSize (2, numSamples, false, false, true);

    // Ensure stereo rendering scratch if host is mono
    float* outL = outputBuffer.getWritePointer (0);
    float* outR = (numChannels > 1) ? outputBuffer.getWritePointer (1) : nullptr;

    // Sample-accurate MIDI splitting
    int currentSamplePos = 0;
    for (const auto metadata : midiMessages)
    {
        const int eventPos = std::clamp (metadata.samplePosition, 0, numSamples);
        const int chunkLen = eventPos - currentSamplePos;

        if (chunkLen > 0)
        {
            for (auto& v : voices)
            {
                if (v.active)
                    renderVoice (v, outL + currentSamplePos, outR != nullptr ? (outR + currentSamplePos) : nullptr, chunkLen);
            }
            currentSamplePos = eventPos;
        }

        handleMidiEvent (metadata.getMessage());
    }

    if (currentSamplePos < numSamples)
    {
        const int remaining = numSamples - currentSamplePos;
        for (auto& v : voices)
        {
            if (v.active)
                renderVoice (v, outL + currentSamplePos, outR != nullptr ? (outR + currentSamplePos) : nullptr, remaining);
        }
    }

    // Count active voices
    int activeCount = 0;
    for (const auto& v : voices)
    {
        if (v.active)
            ++activeCount;
    }
    activeVoiceCount.store (activeCount, std::memory_order_relaxed);

    // Master DSP: Sympathetic Resonance + Stereo Width + Reverb + Soft Limiter + Master Gain
    if (outR != nullptr)
    {
        for (int i = 0; i < numSamples; ++i)
        {
            float l = outL[i];
            float r = outR[i];

            float resL = 0.0f;
            float resR = 0.0f;
            resonance.processSample (l, r, params.sustainResonance, sustainPedalDown, resL, resR);
            l += resL;
            r += resR;

            // Mid/Side Stereo Width
            const float mid = 0.5f * (l + r);
            const float side = 0.5f * (l - r) * params.stereoWidth;
            outL[i] = mid + side;
            outR[i] = mid - side;
        }

        // 3-Band Acoustic Piano Mastering EQ
        if (std::abs (params.eqLowDb - lastEqLowDb) > 0.01f)
        {
            lastEqLowDb = params.eqLowDb;
            *eqLowShelf.state = *juce::dsp::IIR::Coefficients<float>::makeLowShelf (
                currentSampleRate, 115.0f, 0.707f, dbToGain (std::clamp (params.eqLowDb, -12.0f, 12.0f)));
        }
        if (std::abs (params.eqMidDb - lastEqMidDb) > 0.01f)
        {
            lastEqMidDb = params.eqMidDb;
            *eqMidBell.state = *juce::dsp::IIR::Coefficients<float>::makePeakFilter (
                currentSampleRate, 950.0f, 0.85f, dbToGain (std::clamp (params.eqMidDb, -12.0f, 12.0f)));
        }
        if (std::abs (params.eqHighDb - lastEqHighDb) > 0.01f)
        {
            lastEqHighDb = params.eqHighDb;
            *eqHighShelf.state = *juce::dsp::IIR::Coefficients<float>::makeHighShelf (
                currentSampleRate, 4400.0f, 0.707f, dbToGain (std::clamp (params.eqHighDb, -12.0f, 12.0f)));
        }

        {
            float* chans[2] = { outL, outR };
            juce::dsp::AudioBlock<float> stereoBlock (chans, 2, static_cast<size_t> (numSamples));
            juce::dsp::ProcessContextReplacing<float> eqCtx (stereoBlock);
            if (std::abs (params.eqLowDb) > 0.05f)
                eqLowShelf.process (eqCtx);
            if (std::abs (params.eqMidDb) > 0.05f)
                eqMidBell.process (eqCtx);
            if (std::abs (params.eqHighDb) > 0.05f)
                eqHighShelf.process (eqCtx);

            // Parallel Studio Glue Compressor
            const float compAmt = std::clamp (params.compression, 0.0f, 1.0f);
            if (compAmt > 0.01f)
            {
                dryCompBuffer.copyFrom (0, 0, outL, numSamples);
                dryCompBuffer.copyFrom (1, 0, outR, numSamples);

                compressor.setThreshold (-4.0f - compAmt * 22.0f);
                compressor.setRatio (1.4f + compAmt * 3.1f);
                compressor.process (eqCtx);

                const float makeup = dbToGain (compAmt * 4.5f);
                const float* dryL = dryCompBuffer.getReadPointer (0);
                const float* dryR = dryCompBuffer.getReadPointer (1);
                for (int i = 0; i < numSamples; ++i)
                {
                    outL[i] = dryL[i] * (1.0f - compAmt) + outL[i] * makeup * compAmt;
                    outR[i] = dryR[i] * (1.0f - compAmt) + outR[i] * makeup * compAmt;
                }
            }
        }

        // Acoustic Reverb (scaled by Reverb Mix + subtle Mic Distance room perspective)
        const float mixTarget = std::clamp (params.reverbMix + params.micDistance * 0.18f, 0.0f, 1.0f);
        if (mixTarget > 0.001f || smoothedReverbMix.isSmoothing())
        {
            juce::dsp::Reverb::Parameters revParams;
            revParams.roomSize = std::clamp (params.reverbSize + params.micDistance * 0.15f, 0.0f, 1.0f);
            revParams.damping = std::clamp (params.reverbDamp, 0.0f, 1.0f);
            revParams.wetLevel = 1.0f;
            revParams.dryLevel = 0.0f;
            revParams.width = 1.0f;
            revParams.freezeMode = 0.0f;
            reverb.setParameters (revParams);

            reverbBuffer.copyFrom (0, 0, outL, numSamples);
            reverbBuffer.copyFrom (1, 0, outR, numSamples);

            juce::dsp::AudioBlock<float> revBlock (reverbBuffer.getArrayOfWritePointers(), 2, static_cast<size_t> (numSamples));
            juce::dsp::ProcessContextReplacing<float> revCtx (revBlock);
            reverb.process (revCtx);

            const float* wetL = reverbBuffer.getReadPointer (0);
            const float* wetR = reverbBuffer.getReadPointer (1);
            for (int i = 0; i < numSamples; ++i)
            {
                const float mix = smoothedReverbMix.getNextValue();
                outL[i] = outL[i] * (1.0f - 0.35f * mix) + wetL[i] * mix;
                outR[i] = outR[i] * (1.0f - 0.35f * mix) + wetR[i] * mix;
            }
        }
        else
        {
            smoothedReverbMix.skip (numSamples);
        }

        // Master Gain + Transparent Soft Limiter + Peak Metering
        float peakL = 0.0f;
        float peakR = 0.0f;
        for (int i = 0; i < numSamples; ++i)
        {
            const float gain = smoothedMasterGain.getNextValue();
            outL[i] = std::tanh (outL[i] * gain * 0.9f) / 0.9f;
            outR[i] = std::tanh (outR[i] * gain * 0.9f) / 0.9f;
            peakL = std::max (peakL, std::abs (outL[i]));
            peakR = std::max (peakR, std::abs (outR[i]));
        }
        outputLevelL.store (peakL, std::memory_order_relaxed);
        outputLevelR.store (peakR, std::memory_order_relaxed);
    }
    else
    {
        float peakM = 0.0f;
        for (int i = 0; i < numSamples; ++i)
        {
            const float gain = smoothedMasterGain.getNextValue();
            outL[i] = std::tanh (outL[i] * gain * 0.9f) / 0.9f;
            peakM = std::max (peakM, std::abs (outL[i]));
        }
        outputLevelL.store (peakM, std::memory_order_relaxed);
        outputLevelR.store (peakM, std::memory_order_relaxed);
        smoothedReverbMix.skip (numSamples);
    }
}

void PianoEngine::handleMidiEvent (const juce::MidiMessage& msg)
{
    if (msg.isNoteOn())
    {
        const int vel = msg.getVelocity();
        if (vel > 0)
            handleNoteOn (msg.getNoteNumber(), vel);
        else
            handleNoteOff (msg.getNoteNumber());
    }
    else if (msg.isNoteOff())
    {
        handleNoteOff (msg.getNoteNumber());
    }
    else if (msg.isController())
    {
        const int cc = msg.getControllerNumber();
        const int val = msg.getControllerValue();
        if (cc == 64)
            handleSustainPedal (val);
        else if (cc == 66)
            handleSostenutoPedal (val >= 64);
        else if (cc == 67)
            softPedalDown = (val >= 64);
        else if (cc == 120 || cc == 123)
            handleAllNotesOff();
    }
    else if (msg.isAllNotesOff() || msg.isAllSoundOff())
    {
        handleAllNotesOff();
    }
}

void PianoEngine::handleNoteOn (int midiNote, int velocity)
{
    if (activeBank == nullptr || midiNote < 0 || midiNote > 127)
        return;

    // Smoothly damp any ringing attack voice on the exact same MIDI note (realistic re-strike)
    for (auto& v : voices)
    {
        if (v.active && ! v.isReleaseSample && v.midiNote == midiNote && v.envStage != EnvStage::FastFadeOut)
        {
            v.envStage = EnvStage::FastFadeOut;
            v.fastFadeDecrement = 1.0f / std::max (1.0f, static_cast<float> (currentSampleRate * 0.015));
        }
    }

    const auto& candidates = activeBank->attackByNote[static_cast<size_t> (midiNote)];
    if (candidates.empty())
        return;

    const uint32_t rrCount = ++roundRobinCounters[static_cast<size_t> (midiNote)];
    std::uniform_real_distribution<float> randDist (0.0f, 1.0f);
    const float r = randDist (rng);

    for (const size_t regIdx : candidates)
    {
        const auto& reg = activeBank->regions[regIdx];
        if (velocity < reg.sfz.lovel || velocity > reg.sfz.hivel)
            continue;
        if (r < reg.sfz.lorand || r >= reg.sfz.hirand)
            continue;
        if (reg.sfz.seqLength > 1)
        {
            const int expectedPos = static_cast<int> ((rrCount - 1) % static_cast<uint32_t> (reg.sfz.seqLength)) + 1;
            if (reg.sfz.seqPosition != expectedPos)
                continue;
        }

        triggerRegion (*activeBank, reg, midiNote, velocity, false, 1.0f);
    }
}

void PianoEngine::handleNoteOff (int midiNote)
{
    if (activeBank == nullptr || midiNote < 0 || midiNote > 127)
        return;

    double longestHeld = 0.0;
    int lastVelocity = 64;
    bool hadHeldVoice = false;

    for (auto& v : voices)
    {
        if (v.active && ! v.isReleaseSample && v.midiNote == midiNote && v.keyHeld)
        {
            v.keyHeld = false;
            hadHeldVoice = true;
            longestHeld = std::max (longestHeld, v.heldSeconds);
            lastVelocity = v.velocity;

            if (sustainPedalDown)
                v.sustainedByDamper = true;
            else if (! v.sustainedBySostenuto)
                startVoiceRelease (v);
        }
    }

    // Trigger release/damper samples only when damper actually touches strings (sustain pedal up)
    if (hadHeldVoice && ! sustainPedalDown && params.releaseNoiseLevel > 0.001f)
    {
        const auto& relCandidates = activeBank->releaseByNote[static_cast<size_t> (midiNote)];
        for (const size_t regIdx : relCandidates)
        {
            const auto& reg = activeBank->regions[regIdx];
            if (lastVelocity < reg.sfz.lovel || lastVelocity > reg.sfz.hivel)
                continue;
            const float decayDb = -reg.sfz.rtDecayDbPerSec * static_cast<float> (longestHeld);
            const float scale = params.releaseNoiseLevel * dbToGain (std::max (-48.0f, decayDb));
            triggerRegion (*activeBank, reg, midiNote, lastVelocity, true, scale);
        }
    }
}

void PianoEngine::handleSustainPedal (int ccValue)
{
    const bool down = (ccValue >= 64);
    const bool stateChanged = (sustainPedalDown != down);
    sustainPedalDown = down;

    if (stateChanged && activeBank != nullptr && ! activeBank->cc64Regions.empty() && params.pedalNoiseLevel > 0.001f)
    {
        std::uniform_real_distribution<float> randDist (0.0f, 1.0f);
        const float r = randDist (rng);

        for (const size_t regIdx : activeBank->cc64Regions)
        {
            const auto& reg = activeBank->regions[regIdx];
            const int lo = (reg.sfz.onLocc64 >= 0) ? reg.sfz.onLocc64 : 0;
            const int hi = (reg.sfz.onHicc64 >= 0) ? reg.sfz.onHicc64 : 127;
            if (ccValue < lo || ccValue > hi)
                continue;
            if (r < reg.sfz.lorand || r >= reg.sfz.hirand)
                continue;

            triggerRegion (*activeBank, reg, reg.sfz.pitchKeycenter, 100, true, params.pedalNoiseLevel);
        }
    }

    if (stateChanged && ! down)
    {
        for (auto& v : voices)
        {
            if (v.active && ! v.isReleaseSample && v.sustainedByDamper)
            {
                v.sustainedByDamper = false;
                if (! v.keyHeld && ! v.sustainedBySostenuto)
                    startVoiceRelease (v);
            }
        }
    }
}

void PianoEngine::handleSostenutoPedal (bool down)
{
    if (sostenutoPedalDown == down)
        return;

    sostenutoPedalDown = down;
    if (down)
    {
        for (auto& v : voices)
        {
            if (v.active && ! v.isReleaseSample && v.keyHeld)
                v.sustainedBySostenuto = true;
        }
    }
    else
    {
        for (auto& v : voices)
        {
            if (v.active && ! v.isReleaseSample && v.sustainedBySostenuto)
            {
                v.sustainedBySostenuto = false;
                if (! v.keyHeld && ! v.sustainedByDamper)
                    startVoiceRelease (v);
            }
        }
    }
}

void PianoEngine::handleAllNotesOff()
{
    sustainPedalDown = false;
    sostenutoPedalDown = false;
    for (auto& v : voices)
    {
        if (v.active)
        {
            v.keyHeld = false;
            v.sustainedByDamper = false;
            v.sustainedBySostenuto = false;
            v.envStage = EnvStage::FastFadeOut;
            v.fastFadeDecrement = 1.0f / std::max (1.0f, static_cast<float> (currentSampleRate * 0.01));
        }
    }
}

PianoEngine::Voice& PianoEngine::allocateVoice (int /*midiNote*/, int offByGroup)
{
    if (offByGroup > 0)
    {
        for (auto& v : voices)
        {
            if (v.active && v.sfzGroup == offByGroup)
            {
                v.envStage = EnvStage::FastFadeOut;
                v.fastFadeDecrement = 1.0f / std::max (1.0f, static_cast<float> (currentSampleRate * 0.01));
            }
        }
    }

    for (auto& v : voices)
    {
        if (! v.active)
            return v;
    }

    // Voice stealing: prefer voices already releasing with smallest amplitude, else oldest voice
    Voice* bestVictim = &voices[0];
    bool bestIsReleasing = (bestVictim->envStage == EnvStage::Release || bestVictim->envStage == EnvStage::FastFadeOut);

    for (size_t i = 1; i < voices.size(); ++i)
    {
        auto& cand = voices[i];
        const bool candReleasing = (cand.envStage == EnvStage::Release || cand.envStage == EnvStage::FastFadeOut);

        if (candReleasing && ! bestIsReleasing)
        {
            bestVictim = &cand;
            bestIsReleasing = true;
        }
        else if (candReleasing == bestIsReleasing)
        {
            if (candReleasing ? (cand.envLevel < bestVictim->envLevel) : (cand.ageCounter < bestVictim->ageCounter))
                bestVictim = &cand;
        }
    }

    return *bestVictim;
}

void PianoEngine::triggerRegion (const SampleBank& /*bank*/,
                                 const LoadedRegion& reg,
                                 int midiNote,
                                 int velocity,
                                 bool isReleaseTrigger,
                                 float extraGainScale)
{
    if (reg.asset == nullptr || reg.asset->buffer.getNumSamples() <= 0)
        return;

    auto& v = allocateVoice (midiNote, reg.sfz.offBy);
    v.active = true;
    v.keyHeld = ! isReleaseTrigger;
    v.sustainedByDamper = false;
    v.sustainedBySostenuto = false;
    v.isReleaseSample = isReleaseTrigger;
    v.midiNote = midiNote;
    v.velocity = velocity;
    v.sfzGroup = reg.sfz.group;
    v.ageCounter = ++voiceAgeCounter;
    v.heldSeconds = 0.0;
    v.region = &reg;

    v.samplePos = static_cast<double> (reg.sfz.offsetSamples);

    const double keyOffset = static_cast<double> (midiNote - reg.sfz.pitchKeycenter) * (static_cast<double> (reg.sfz.pitchKeytrack) / 100.0);
    const double semitones = keyOffset + static_cast<double> (reg.sfz.transposeSemitones) + static_cast<double> (reg.sfz.tuneCents) / 100.0;
    v.sampleIncrement = std::pow (2.0, semitones / 12.0) * (reg.asset->sampleRate / currentSampleRate);

    // Velocity curve shaping
    const float rawVelNorm = std::clamp (static_cast<float> (velocity) / 127.0f, 0.005f, 1.0f);
    const float velExponent = std::pow (2.0f, std::clamp (params.velocityCurve, -1.0f, 1.0f) * 1.15f);
    const float shapedVel = std::pow (rawVelNorm, velExponent);
    const float velTrack = std::clamp (reg.sfz.ampVeltrack / 100.0f, 0.0f, 1.0f);
    const float velGain = (1.0f - velTrack) + velTrack * (shapedVel * shapedVel * 0.7f + shapedVel * 0.3f);

    const float softPedalGain = softPedalDown ? 0.72f : 1.0f;
    const float regionGain = dbToGain (reg.sfz.volumeDb) * velGain * softPedalGain * extraGainScale;

    // Constant-power pan (-100..100)
    const float panNorm = std::clamp (reg.sfz.pan / 100.0f, -1.0f, 1.0f);
    const float panAngle = (panNorm + 1.0f) * 0.25f * juce::MathConstants<float>::pi;
    v.baseGainL = regionGain * std::cos (panAngle) * 1.4142f;
    v.baseGainR = regionGain * std::sin (panAngle) * 1.4142f;

    // Envelope setup (Mic Distance slightly softens initial hammer edge)
    const float micAttackOffsetSec = params.micDistance * 0.006f;
    const float attackSec = std::max (0.0005f, reg.sfz.ampegAttack + params.attackMs * 0.001f + micAttackOffsetSec);
    v.envAttackInc = 1.0f / std::max (1.0f, attackSec * static_cast<float> (currentSampleRate));
    v.envHoldSamplesRemaining = reg.sfz.ampegHold * static_cast<float> (currentSampleRate);
    v.envSustainLevel = std::clamp (reg.sfz.ampegSustain / 100.0f, 0.0f, 1.0f);
    v.envDecayCoeff = (reg.sfz.ampegDecay > 0.001f) ? computeReleaseCoeff (reg.sfz.ampegDecay, currentSampleRate) : 0.0f;
    v.envReleaseCoeff = computeReleaseCoeff (reg.sfz.ampegRelease * params.releaseScale, currentSampleRate);

    if (attackSec <= 0.0015f)
    {
        v.envLevel = 1.0f;
        v.envStage = (v.envHoldSamplesRemaining > 0.0f) ? EnvStage::Hold
                   : (v.envDecayCoeff > 0.0f && v.envSustainLevel < 0.999f) ? EnvStage::Decay
                   : EnvStage::Sustain;
    }
    else
    {
        v.envLevel = 0.0f;
        v.envStage = EnvStage::Attack;
    }

    // Dynamic Hammer Brightness / Lid Position / Mic Distance Filter
    const float lidCutoff = 2600.0f + params.lidPosition * 15400.0f; // 2.6 kHz closed .. 18 kHz open
    const float velBrightness = 0.45f + 0.55f * shapedVel;
    const float toneMul = std::pow (2.0f, params.tone * 1.4f);
    const float micToneMul = 1.0f - params.micDistance * 0.32f;
    const float softMul = softPedalDown ? 0.62f : 1.0f;
    const float effectiveCutoff = std::clamp (lidCutoff * velBrightness * toneMul * micToneMul * softMul, 300.0f, 20000.0f);

    v.lpCoeff = computeOnePoleCoeff (effectiveCutoff, currentSampleRate);
    v.lpStateL = 0.0f;
    v.lpStateR = 0.0f;
}

void PianoEngine::startVoiceRelease (Voice& v)
{
    if (v.envStage == EnvStage::FastFadeOut || v.envStage == EnvStage::Idle)
        return;

    if (v.region != nullptr && v.region->sfz.loopMode == LoopMode::OneShot)
        return;

    const float baseRel = (v.region != nullptr) ? v.region->sfz.ampegRelease : 0.25f;
    v.envReleaseCoeff = computeReleaseCoeff (baseRel * params.releaseScale, currentSampleRate);
    v.envStage = EnvStage::Release;
}

void PianoEngine::renderVoice (Voice& v, float* outL, float* outR, int numSamples)
{
    if (v.region == nullptr || v.region->asset == nullptr)
    {
        v.active = false;
        return;
    }

    const auto& buf = v.region->asset->buffer;
    const int assetChans = buf.getNumChannels();
    const int totalSamples = buf.getNumSamples();
    if (totalSamples <= 0)
    {
        v.active = false;
        return;
    }

    const float* srcL = buf.getReadPointer (0);
    const float* srcR = (assetChans > 1) ? buf.getReadPointer (1) : srcL;

    const int64_t endLimit = (v.region->sfz.endSample > 0 && v.region->sfz.endSample < totalSamples)
                           ? v.region->sfz.endSample
                           : static_cast<int64_t> (totalSamples);

    const bool hasLoop = (v.region->sfz.loopMode == LoopMode::LoopContinuous || v.region->sfz.loopMode == LoopMode::LoopSustain)
                      && (v.region->sfz.loopEnd > v.region->sfz.loopStart);
    const double loopStartD = static_cast<double> (v.region->sfz.loopStart);
    const double loopEndD = static_cast<double> (std::min<int64_t> (v.region->sfz.loopEnd, endLimit - 1));
    const double loopLenD = loopEndD - loopStartD;

    const double dt = 1.0 / currentSampleRate;

    for (int i = 0; i < numSamples; ++i)
    {
        if (v.keyHeld)
            v.heldSeconds += dt;

        // Advance envelope
        switch (v.envStage)
        {
            case EnvStage::Attack:
                v.envLevel += v.envAttackInc;
                if (v.envLevel >= 1.0f)
                {
                    v.envLevel = 1.0f;
                    v.envStage = (v.envHoldSamplesRemaining > 0.0f) ? EnvStage::Hold
                               : (v.envDecayCoeff > 0.0f && v.envSustainLevel < 0.999f) ? EnvStage::Decay
                               : EnvStage::Sustain;
                }
                break;

            case EnvStage::Hold:
                v.envHoldSamplesRemaining -= 1.0f;
                if (v.envHoldSamplesRemaining <= 0.0f)
                {
                    v.envStage = (v.envDecayCoeff > 0.0f && v.envSustainLevel < 0.999f) ? EnvStage::Decay
                               : EnvStage::Sustain;
                }
                break;

            case EnvStage::Decay:
                v.envLevel = v.envSustainLevel + (v.envLevel - v.envSustainLevel) * v.envDecayCoeff;
                if (std::abs (v.envLevel - v.envSustainLevel) < 0.0005f)
                {
                    v.envLevel = v.envSustainLevel;
                    v.envStage = EnvStage::Sustain;
                }
                break;

            case EnvStage::Sustain:
                break;

            case EnvStage::Release:
                v.envLevel *= v.envReleaseCoeff;
                if (v.envLevel < 0.0003f)
                {
                    v.active = false;
                    v.envStage = EnvStage::Idle;
                    return;
                }
                break;

            case EnvStage::FastFadeOut:
                v.envLevel -= v.fastFadeDecrement;
                if (v.envLevel <= 0.0f)
                {
                    v.active = false;
                    v.envStage = EnvStage::Idle;
                    return;
                }
                break;

            case EnvStage::Idle:
                v.active = false;
                return;
        }

        if (hasLoop && loopLenD > 1.0)
        {
            const bool loopActive = (v.region->sfz.loopMode == LoopMode::LoopContinuous)
                                 || (v.region->sfz.loopMode == LoopMode::LoopSustain && v.envStage != EnvStage::Release);
            if (loopActive && v.samplePos >= loopEndD)
                v.samplePos = loopStartD + std::fmod (v.samplePos - loopStartD, loopLenD);
        }

        if (v.samplePos >= static_cast<double> (endLimit - 1))
        {
            v.active = false;
            v.envStage = EnvStage::Idle;
            return;
        }

        const float rawL = sampleInterpolated (srcL, totalSamples, v.samplePos);
        const float rawR = (srcR == srcL) ? rawL : sampleInterpolated (srcR, totalSamples, v.samplePos);

        v.lpStateL += v.lpCoeff * (rawL - v.lpStateL);
        v.lpStateR += v.lpCoeff * (rawR - v.lpStateR);

        const float sL = v.lpStateL * v.baseGainL * v.envLevel;
        const float sR = v.lpStateR * v.baseGainR * v.envLevel;

        if (outR != nullptr)
        {
            outL[i] += sL;
            outR[i] += sR;
        }
        else
        {
            outL[i] += 0.5f * (sL + sR);
        }

        v.samplePos += v.sampleIncrement;
    }
}

} // namespace donkey::dsp
