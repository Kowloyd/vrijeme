#include "PluginProcessor.h"
#include "PluginEditor.h"

const std::array<const char*, VrijemeProcessor::kNumLearnable> VrijemeProcessor::learnableIDs
{
    ParamIDs::speed, ParamIDs::pitch, ParamIDs::time, ParamIDs::length, ParamIDs::lengthDiv,
    ParamIDs::random, ParamIDs::blend, ParamIDs::direction, ParamIDs::hold, ParamIDs::bypass,
    ParamIDs::killDry, ParamIDs::tapeStop, ParamIDs::stopTime, ParamIDs::stopDiv,
    ParamIDs::loCut, ParamIDs::hiCut, ParamIDs::mono, ParamIDs::sync
};

//==============================================================================
namespace
{
    /** Logaritamski opseg (geometrijska sredina u centru knoba). */
    juce::NormalisableRange<float> logRange (float lo, float hi)
    {
        return { lo, hi,
                 [] (float a, float b, float x) { return a * std::pow (b / a, x); },
                 [] (float a, float b, float v) { return std::log (v / a) / std::log (b / a); },
                 [] (float a, float b, float v) { return juce::jlimit (a, b, v); } };
    }

    juce::String secondsText (float v)
    {
        return v < 1.0f ? juce::String (juce::roundToInt (v * 1000.0f)) + " ms" : juce::String (v, 2) + " s";
    }

    juce::String hzText (float v)
    {
        return v < 1000.0f ? juce::String (juce::roundToInt (v)) + " Hz" : juce::String (v / 1000.0f, v < 10000.0f ? 2 : 1) + " kHz";
    }
}

double VrijemeProcessor::divisionQuarters (int divIndex, double num, double den)
{
    const int i = juce::jlimit (0, SyncDivs::names.size() - 1, divIndex);
    const double q = SyncDivs::quarters[i];
    if (q > 0.0) return q;
    const double barQuarters = (num > 0 && den > 0) ? num * 4.0 / den : 4.0;
    return -q * barQuarters;
}

double VrijemeProcessor::divisionSeconds (int divIndex, double bpm, double num, double den)
{
    return divisionQuarters (divIndex, num, den) * 60.0 / juce::jmax (1.0, bpm);
}

juce::AudioProcessorValueTreeState::ParameterLayout VrijemeProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    // ---------------- TAPE ----------------
    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::speed, 1 }, "Speed",
        NormalisableRange<float> (-2.0f, 2.0f, 0.0f), 1.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
        {
            if (std::abs (v) < 0.005f) return String ("STOP");
            return (v < 0 ? String ("REV ") : String()) + String (std::abs (v), 2) + "x";
        })));

    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::tapeStop, 1 }, "Tape Stop", false));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::stopTime, 1 }, "Stop Time", logRange (0.05f, 4.0f), 0.8f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return secondsText (v); })));

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::stopDiv, 1 }, "Stop Time Sync",
                                                        SyncDivs::names, 9));

    // ---------------- PITCH ----------------
    layout.add (std::make_unique<AudioParameterInt> (
        ParameterID { ParamIDs::pitch, 1 }, "Pitch", -24, 24, 0,
        AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int)
        {
            return (v > 0 ? "+" : "") + String (v) + " st";
        })));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::random, 1 }, "Random", NormalisableRange<float> (0.0f, 1.0f), 0.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; })));

    // ---------------- TIME ----------------
    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::time, 1 }, "Time", logRange (0.25f, 4.0f), 1.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
        {
            if (std::abs (v - 1.0f) < 0.01f) return String ("1:1");
            return v >= 1.0f ? String (v, 2) + ":1" : "1:" + String (1.0f / v, 2);
        })));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::length, 1 }, "Length", logRange (0.05f, 4.7f), 1.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return secondsText (v); })));

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::lengthDiv, 1 }, "Length Sync",
                                                        SyncDivs::names, 7));

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::direction, 1 }, "Direction",
                                                        StringArray { "FWD", "ALT", "REV" }, 0));

    // ---------------- OUTPUT ----------------
    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::loCut, 1 }, "Lo Cut", logRange (20.0f, 2000.0f), 20.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
        {
            return v <= vrijeme::CutFilters::kLoOff + 0.5f ? String ("OFF") : hzText (v);
        })));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::hiCut, 1 }, "Hi Cut", logRange (1000.0f, 20000.0f), 20000.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
        {
            return v >= vrijeme::CutFilters::kHiOff - 1.0f ? String ("OFF") : hzText (v);
        })));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::blend, 1 }, "Blend", NormalisableRange<float> (0.0f, 1.0f), 0.5f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; })));

    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::killDry, 1 }, "Kill Dry", false));

    // ---------------- performance / globalno ----------------
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::hold, 1 },   "Hold",   false));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::bypass, 1 }, "Bypass", false));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::mono, 1 },   "Mono",   false));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::sync, 1 },   "Sync",   false));

    return layout;
}

//==============================================================================
VrijemeProcessor::VrijemeProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "VRIJEME", createLayout()),
      presets (apvts)
{
    pSpeed     = apvts.getRawParameterValue (ParamIDs::speed);
    pPitch     = apvts.getRawParameterValue (ParamIDs::pitch);
    pTime      = apvts.getRawParameterValue (ParamIDs::time);
    pLength    = apvts.getRawParameterValue (ParamIDs::length);
    pLengthDiv = apvts.getRawParameterValue (ParamIDs::lengthDiv);
    pRandom    = apvts.getRawParameterValue (ParamIDs::random);
    pBlend     = apvts.getRawParameterValue (ParamIDs::blend);
    pDirection = apvts.getRawParameterValue (ParamIDs::direction);
    pHold      = apvts.getRawParameterValue (ParamIDs::hold);
    pBypass    = apvts.getRawParameterValue (ParamIDs::bypass);
    pKillDry   = apvts.getRawParameterValue (ParamIDs::killDry);
    pTapeStop  = apvts.getRawParameterValue (ParamIDs::tapeStop);
    pStopTime  = apvts.getRawParameterValue (ParamIDs::stopTime);
    pStopDiv   = apvts.getRawParameterValue (ParamIDs::stopDiv);
    pLoCut     = apvts.getRawParameterValue (ParamIDs::loCut);
    pHiCut     = apvts.getRawParameterValue (ParamIDs::hiCut);
    pMono      = apvts.getRawParameterValue (ParamIDs::mono);
    pSync      = apvts.getRawParameterValue (ParamIDs::sync);
    bypassParam = dynamic_cast<juce::AudioParameterBool*> (apvts.getParameter (ParamIDs::bypass));

    for (size_t i = 0; i < learnableIDs.size(); ++i)
    {
        learnParams[i] = apvts.getParameter (learnableIDs[i]);
        jassert (learnParams[i] != nullptr);
        learnIsToggle[i] = dynamic_cast<juce::AudioParameterBool*> (learnParams[i]) != nullptr;
        midiCC[i].store (-1);
        lastSentCC[i] = -1;
    }
}

int VrijemeProcessor::indexOfParam (const juce::String& paramID) const
{
    for (size_t i = 0; i < learnableIDs.size(); ++i)
        if (paramID == learnableIDs[i])
            return (int) i;
    return -1;
}

void VrijemeProcessor::setMidiCC (int index, int cc)
{
    for (auto& c : midiCC)
        if (c.load() == cc) c.store (-1);          // jedan CC = jedna kontrola
    midiCC[(size_t) index].store (cc);
}

bool VrijemeProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in  = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();

    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;

    return in == out || (in == juce::AudioChannelSet::mono() && out == juce::AudioChannelSet::stereo());
}

void VrijemeProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sampleRateHz = sampleRate;
    engine.prepare (sampleRate);
    cutFilters.prepare (sampleRate);
    scratch.setSize (3, juce::jmax (64, samplesPerBlock), false, true, true);

    activeSm.reset (sampleRate, 0.020);
    drySm.reset (sampleRate, 0.030);
    wetSm.reset (sampleRate, 0.030);
    activeSm.setCurrentAndTargetValue (pBypass->load() > 0.5f ? 0.0f : 1.0f);
    drySm.setCurrentAndTargetValue (1.0f);
    wetSm.setCurrentAndTargetValue (0.0f);

    wasPlaying = false;
    lastPpqEnd = -1.0;
}

//==============================================================================
void VrijemeProcessor::setParamFromAudioThread (juce::RangedAudioParameter* p, float normalised)
{
    if (p != nullptr && std::abs (p->getValue() - normalised) > 1.0e-6f)
    {
        // gest oko promjene -> host ispravno snima MIDI pokrete u Touch/Latch automatizaciji
        p->beginChangeGesture();
        p->setValueNotifyingHost (normalised);
        p->endChangeGesture();
    }
}

void VrijemeProcessor::handleMidiIn (const juce::MidiBuffer& in, juce::MidiBuffer& out)
{
    const int inCh = midiInChannel.load();
    const bool thru = midiThru.load();
    static const int holdIndex = 8;   // learnableIDs[8] == hold

    for (const auto meta : in)
    {
        const auto m = meta.getMessage();

        if (thru)
            out.addEvent (m, meta.samplePosition);

        if (inCh > 0 && m.getChannel() != inCh)
            continue;                                  // MIDI IN kanal filter

        midiInActivity.fetch_add (1, std::memory_order_relaxed);

        if (m.isController())
        {
            const int cc = m.getControllerNumber();
            const int val = m.getControllerValue();

            const int li = learnIndex.load();
            if (li >= 0)
            {
                setMidiCC (li, cc);
                learnIndex.store (-1);
            }

            bool mapped = false;
            for (size_t i = 0; i < learnParams.size(); ++i)
            {
                if (midiCC[i].load() != cc) continue;
                mapped = true;
                const float norm = learnIsToggle[i] ? (val >= 64 ? 1.0f : 0.0f) : (float) val / 127.0f;
                setParamFromAudioThread (learnParams[i], norm);
                lastSentCC[i] = juce::roundToInt (learnParams[i]->getValue() * 127.0f);   // bez eha nazad
            }

            if (! mapped)
            {
                if (cc == 64)                       // sustain pedala = HOLD
                    setParamFromAudioThread (learnParams[holdIndex], val >= 64 ? 1.0f : 0.0f);
                else if (cc == 120 || cc == 123)    // all sound / notes off
                    transposeSemis = 0.0f;
            }
        }
        else if (m.isNoteOn())
        {
            transposeSemis = (float) juce::jlimit (-24, 24, m.getNoteNumber() - 60);
            engine.setTranspose (transposeSemis);
            engine.retrigger();
        }
        else if (m.isProgramChange())
        {
            pendingPreset.store (m.getProgramChangeNumber());
            triggerAsyncUpdate();
        }
    }
}

void VrijemeProcessor::sendMidiFeedback (juce::MidiBuffer& out)
{
    const int ch = juce::jlimit (1, 16, midiOutChannel.load());
    bool sent = false;

    const int prog = pendingProgramOut.exchange (-1);
    if (prog >= 0)
    {
        out.addEvent (juce::MidiMessage::programChange (ch, prog), 0);
        sent = true;
    }

    if (midiCCOut.load())
    {
        for (size_t i = 0; i < learnParams.size(); ++i)
        {
            const int cc = midiCC[i].load();
            if (cc < 0) continue;
            const int v = juce::roundToInt (learnParams[i]->getValue() * 127.0f);
            if (v != lastSentCC[i])
            {
                lastSentCC[i] = v;
                out.addEvent (juce::MidiMessage::controllerEvent (ch, cc, v), 0);
                sent = true;
            }
        }
    }

    if (sent || ! out.isEmpty())
        midiOutActivity.fetch_add (1, std::memory_order_relaxed);
}

//==============================================================================
void VrijemeProcessor::renderChunk (float* L, float* R, int n, bool engineMono)
{
    float* wetL = scratch.getWritePointer (0);
    float* wetR = scratch.getWritePointer (1);

    engine.process (L, engineMono ? L : R, wetL, wetR, n);
    cutFilters.process (wetL, engineMono ? nullptr : wetR, n);

    for (int i = 0; i < n; ++i)
    {
        const float a = activeSm.getNextValue();
        const float d = drySm.getNextValue();
        const float w = wetSm.getNextValue();
        const float dl = L[i];
        L[i] = dl * (1.0f - a) + a * (dl * d + wetL[i] * w);
        if (R != L)
        {
            const float dr = R[i];
            const float wr = engineMono ? wetL[i] : wetR[i];
            R[i] = dr * (1.0f - a) + a * (dr * d + wr * w);
        }
    }
}

void VrijemeProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    const int numIn  = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    const int total  = buffer.getNumSamples();
    for (int ch = numIn; ch < numOut; ++ch)
        buffer.clear (ch, 0, total);

    // ---- MIDI IN -> parametri / learn / note / program;  MIDI OUT -> thru + CC feedback
    {
        juce::MidiBuffer out;
        if (! midi.isEmpty())
            handleMidiIn (midi, out);
        sendMidiFeedback (out);
        midi.swapWith (out);
    }

    if (retriggerRequest.exchange (false))
        engine.retrigger();

    if (numOut == 0 || total == 0) return;

    // ---- host tempo / transport
    const bool syncOn = pSync->load() > 0.5f;
    double bpm = 120.0, num = 4.0, den = 4.0;
    bool playing = false, haveTempo = false;
    juce::Optional<double> ppq;
    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm(); b.hasValue() && *b > 1.0) { bpm = *b; haveTempo = true; }
            if (auto ts = pos->getTimeSignature(); ts.hasValue()) { num = ts->numerator; den = ts->denominator; }
            playing = pos->getIsPlaying();
            ppq = pos->getPpqPosition();
        }
    }
    hostBpm.store (bpm);
    hostPlaying.store (playing);
    hostHasTempo.store (haveTempo);

    const bool tempoSync = syncOn && haveTempo;
    const int lenDiv  = juce::roundToInt (pLengthDiv->load());
    const int stopDiv = juce::roundToInt (pStopDiv->load());

    // ---- parametri -> engine
    vrijeme::TensorEngine::Params p;
    p.speed       = pSpeed->load();
    p.pitchSemis  = std::round (pPitch->load());
    p.stretch     = pTime->load();
    p.lengthSec   = tempoSync ? (float) divisionSeconds (lenDiv, bpm, num, den) : pLength->load();
    p.random      = pRandom->load();
    p.direction   = juce::roundToInt (pDirection->load());
    p.hold        = pHold->load() > 0.5f;
    p.tapeStop    = pTapeStop->load() > 0.5f;
    p.stopTimeSec = tempoSync ? (float) divisionSeconds (stopDiv, bpm, num, den) : pStopTime->load();

    const bool monoParam  = pMono->load() > 0.5f;
    const bool engineMono = monoParam || numIn == 1 || numOut == 1;   // mono izvor -> racunaj jedan kanal
    p.mono = engineMono;

    // ---- tacke restarta po taktu (samo kad host svira i SYNC je ukljucen)
    int restarts[64];
    int numRestarts = 0;
    const bool clocked = tempoSync && playing && ppq.hasValue();
    p.externalClock = clocked;
    if (clocked)
    {
        const double divQ = divisionQuarters (lenDiv, num, den);
        const double qPerSample = bpm / 60.0 / sampleRateHz;
        const double start = *ppq;
        const double end = start + qPerSample * total;

        // start transporta ili skok (loop, premotavanje) -> poravnaj odmah
        const bool jumped = ! wasPlaying || std::abs (start - lastPpqEnd) > qPerSample * 4.0 + 1.0e-6;
        double next = std::ceil (start / divQ - 1.0e-9) * divQ;
        if (jumped && (next - start) / qPerSample >= 1.0)
            restarts[numRestarts++] = 0;
        while (next < end - 1.0e-12 && numRestarts < 64)
        {
            const int off = juce::jlimit (0, total - 1, (int) std::llround ((next - start) / qPerSample));
            if (numRestarts == 0 || off != restarts[numRestarts - 1])
                restarts[numRestarts++] = off;
            next += divQ;
        }
        lastPpqEnd = end;
    }
    wasPlaying = playing && ppq.hasValue();

    engine.setParams (p);
    engine.setTranspose (transposeSemis);
    cutFilters.setCutoffs (pLoCut->load(), pHiCut->load());

    const float blend = pBlend->load();
    const bool killDry = pKillDry->load() > 0.5f;
    const float halfPi = juce::MathConstants<float>::halfPi;
    activeSm.setTargetValue (pBypass->load() > 0.5f ? 0.0f : 1.0f);
    drySm.setTargetValue (killDry ? 0.0f : std::cos (blend * halfPi));
    wetSm.setTargetValue (std::sin (blend * halfPi));

    float* outL = buffer.getWritePointer (0);
    float* outR = numOut > 1 ? buffer.getWritePointer (1) : outL;

    if (numIn == 1 && numOut > 1)                       // mono ulaz -> stereo izlaz
        juce::FloatVectorOperations::copy (outR, outL, total);
    else if (monoParam && numOut > 1)                   // MONO: (L+R)/2 na oba kanala
    {
        juce::FloatVectorOperations::add (outL, outR, total);
        juce::FloatVectorOperations::multiply (outL, 0.5f, total);
        juce::FloatVectorOperations::copy (outR, outL, total);
    }

    // Bypass: samo "slusaj" u bafer (uvijek spreman za rewind), skoro bez CPU-a
    if (! activeSm.isSmoothing() && activeSm.getTargetValue() < 0.5f)
    {
        engine.listenOnly (outL, outR, total);
        engineHeld.store (engine.isHeld());
        tapeSpeed.store (engine.getTapeSpeed());
        return;
    }

    // ---- obrada u komadima: granice = restart tacke + velicina scratch bafera
    const int chunk = scratch.getNumSamples();
    int r = 0;
    for (int pos = 0; pos < total;)
    {
        if (r < numRestarts && restarts[r] == pos) { engine.syncRestart(); ++r; }
        int end = juce::jmin (total, pos + chunk);
        if (r < numRestarts) end = juce::jmin (end, restarts[r]);
        renderChunk (outL + pos, outR + pos, end - pos, engineMono);
        pos = end;
    }

    engineHeld.store (engine.isHeld());
    playPhase.store (engine.getPlayPhase());
    loopSeconds.store (engine.getLoopSeconds());
    tapeSpeed.store (engine.getTapeSpeed());
}

//==============================================================================
void VrijemeProcessor::handleAsyncUpdate()
{
    const int idx = pendingPreset.exchange (-1);
    if (juce::isPositiveAndBelow (idx, presets.getNumPresets()))
        presets.load (idx);
}

void VrijemeProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, PresetManager::kNumFactory)) return;

    if (juce::MessageManager::existsAndIsCurrentThread())
        presets.loadFactory (index);
    else
    {
        pendingPreset.store (index);
        triggerAsyncUpdate();
    }
}

void VrijemeProcessor::loadPresetFromUI (int index)
{
    if (presets.load (index) && index < PresetManager::kNumFactory)
        pendingProgramOut.store (index);
}

//==============================================================================
void VrijemeProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();

    for (auto name : { "MIDIMAP", "SETTINGS" })
        if (auto old = state.getChildWithName (name); old.isValid())
            state.removeChild (old, nullptr);

    juce::ValueTree map ("MIDIMAP");
    for (size_t i = 0; i < learnableIDs.size(); ++i)
        map.setProperty (learnableIDs[i], midiCC[i].load(), nullptr);
    state.appendChild (map, nullptr);

    juce::ValueTree settings ("SETTINGS");
    settings.setProperty ("midiIn",  midiInChannel.load(), nullptr);
    settings.setProperty ("midiOut", midiOutChannel.load(), nullptr);
    settings.setProperty ("thru",    midiThru.load(), nullptr);
    settings.setProperty ("ccOut",   midiCCOut.load(), nullptr);
    settings.setProperty ("scale",   editorScale.load(), nullptr);
    settings.setProperty ("preset",  presets.getCurrentName(), nullptr);
    state.appendChild (settings, nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void VrijemeProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr) return;

    auto tree = juce::ValueTree::fromXml (*xml);
    if (! tree.hasType (apvts.state.getType())) return;

    if (auto map = tree.getChildWithName ("MIDIMAP"); map.isValid())
    {
        for (size_t i = 0; i < learnableIDs.size(); ++i)
            midiCC[i].store ((int) map.getProperty (learnableIDs[i], -1));
        tree.removeChild (map, nullptr);
    }

    juce::String presetName;
    if (auto st = tree.getChildWithName ("SETTINGS"); st.isValid())
    {
        midiInChannel.store  (juce::jlimit (0, 16, (int) st.getProperty ("midiIn", 0)));
        midiOutChannel.store (juce::jlimit (1, 16, (int) st.getProperty ("midiOut", 1)));
        midiThru.store  ((bool) st.getProperty ("thru", false));
        midiCCOut.store ((bool) st.getProperty ("ccOut", true));
        editorScale.store (juce::jlimit (0.5f, 1.5f, (float) st.getProperty ("scale", 1.0f)));
        presetName = st.getProperty ("preset").toString();
        tree.removeChild (st, nullptr);
    }

    apvts.replaceState (tree);
    presets.restoreByName (presetName);   // poslije parametara -> "izmijenjen" indikator je tacan
}

//==============================================================================
juce::AudioProcessorEditor* VrijemeProcessor::createEditor()
{
    return new VrijemeEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VrijemeProcessor();
}
