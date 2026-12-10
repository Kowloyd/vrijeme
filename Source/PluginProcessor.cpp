#include "PluginProcessor.h"
#include "PluginEditor.h"

const std::array<const char*, VrijemeProcessor::kNumLearnable> VrijemeProcessor::learnableIDs
{
    ParamIDs::speed, ParamIDs::pitch, ParamIDs::time, ParamIDs::length, ParamIDs::random,
    ParamIDs::blend, ParamIDs::direction, ParamIDs::hold, ParamIDs::bypass, ParamIDs::killDry
};

//==============================================================================
namespace
{
    // Logaritamski opseg sa zadatim centrom (npr. 0.25..4 sa 1.0 u sredini)
    juce::NormalisableRange<float> logRange (float lo, float hi)
    {
        return { lo, hi,
                 [] (float a, float b, float x) { return a * std::pow (b / a, x); },
                 [] (float a, float b, float v) { return std::log (v / a) / std::log (b / a); },
                 [] (float a, float b, float v) { return juce::jlimit (a, b, v); } };
    }

    struct Preset
    {
        const char* name;
        float speed, pitch, time, length, random, blend;
        int direction;
    };

    const Preset presets[] =
    {
        { "Init",              1.00f,   0.0f, 1.00f, 1.00f, 0.00f, 0.50f, 0 },
        { "Pola brzine",       0.50f,   0.0f, 1.00f, 2.00f, 0.00f, 0.60f, 0 },
        { "Unazad",           -1.00f,   0.0f, 1.00f, 1.20f, 0.00f, 0.60f, 0 },
        { "Oktava gore",       1.00f,  12.0f, 1.00f, 0.50f, 0.00f, 0.50f, 0 },
        { "Rastegnuto vrijeme",1.00f,   0.0f, 4.00f, 2.50f, 0.00f, 0.70f, 0 },
        { "CD skip",           1.00f,   0.0f, 1.00f, 0.60f, 0.35f, 0.60f, 0 },
        { "Klatno",            1.00f,   0.0f, 1.00f, 0.50f, 0.00f, 0.60f, 1 },
        { "Reverse oktava",   -1.00f, -12.0f, 1.00f, 1.50f, 0.00f, 0.65f, 2 },
        { "Haos",             -1.30f,   7.0f, 2.00f, 0.80f, 0.90f, 0.70f, 1 },
    };
    constexpr int numPresets = (int) (sizeof (presets) / sizeof (presets[0]));
}

juce::AudioProcessorValueTreeState::ParameterLayout VrijemeProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::speed, 1 }, "Speed",
        NormalisableRange<float> (-2.0f, 2.0f, 0.0f), 1.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
        {
            if (std::abs (v) < 0.005f) return String ("STOP");
            return (v < 0 ? String ("REV ") : String()) + String (std::abs (v), 2) + "x";
        })));

    layout.add (std::make_unique<AudioParameterInt> (
        ParameterID { ParamIDs::pitch, 1 }, "Pitch", -24, 24, 0,
        AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int)
        {
            return (v > 0 ? "+" : "") + String (v) + " st";
        })));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::time, 1 }, "Time", logRange (0.25f, 4.0f), 1.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
        {
            if (std::abs (v - 1.0f) < 0.01f) return String ("1:1");
            return v >= 1.0f ? String (v, 2) + ":1" : "1:" + String (1.0f / v, 2);
        })));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::length, 1 }, "Length", logRange (0.05f, 4.7f), 1.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
        {
            return v < 1.0f ? String (juce::roundToInt (v * 1000.0f)) + " ms" : String (v, 2) + " s";
        })));

    auto percent = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
    {
        return String (juce::roundToInt (v * 100.0f)) + " %";
    });

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::random, 1 }, "Random",
                                                       NormalisableRange<float> (0.0f, 1.0f), 0.0f, percent));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::blend, 1 }, "Blend",
                                                       NormalisableRange<float> (0.0f, 1.0f), 0.5f, percent));

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::direction, 1 }, "Direction",
                                                        StringArray { "FWD", "ALT", "REV" }, 0));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::hold, 1 },    "Hold",     false));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::bypass, 1 },  "Bypass",   false));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::killDry, 1 }, "Kill Dry", false));

    return layout;
}

//==============================================================================
VrijemeProcessor::VrijemeProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "VRIJEME", createLayout())
{
    pSpeed     = apvts.getRawParameterValue (ParamIDs::speed);
    pPitch     = apvts.getRawParameterValue (ParamIDs::pitch);
    pTime      = apvts.getRawParameterValue (ParamIDs::time);
    pLength    = apvts.getRawParameterValue (ParamIDs::length);
    pRandom    = apvts.getRawParameterValue (ParamIDs::random);
    pBlend     = apvts.getRawParameterValue (ParamIDs::blend);
    pDirection = apvts.getRawParameterValue (ParamIDs::direction);
    pHold      = apvts.getRawParameterValue (ParamIDs::hold);
    pBypass    = apvts.getRawParameterValue (ParamIDs::bypass);
    pKillDry   = apvts.getRawParameterValue (ParamIDs::killDry);
    bypassParam = dynamic_cast<juce::AudioParameterBool*> (apvts.getParameter (ParamIDs::bypass));

    for (size_t i = 0; i < learnableIDs.size(); ++i)
    {
        learnParams[i] = apvts.getParameter (learnableIDs[i]);
        midiCC[i].store (-1);
    }
}

int VrijemeProcessor::indexOfParam (const juce::String& paramID) const
{
    for (size_t i = 0; i < learnableIDs.size(); ++i)
        if (paramID == learnableIDs[i])
            return (int) i;
    return -1;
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
    engine.prepare (sampleRate);
    scratch.setSize (3, juce::jmax (64, samplesPerBlock), false, true, true);

    activeSm.reset (sampleRate, 0.020);
    drySm.reset (sampleRate, 0.030);
    wetSm.reset (sampleRate, 0.030);
    activeSm.setCurrentAndTargetValue (pBypass->load() > 0.5f ? 0.0f : 1.0f);
    drySm.setCurrentAndTargetValue (1.0f);
    wetSm.setCurrentAndTargetValue (0.0f);
}

//==============================================================================
void VrijemeProcessor::setParamFromAudioThread (juce::RangedAudioParameter* p, float normalised)
{
    if (p != nullptr && std::abs (p->getValue() - normalised) > 1.0e-6f)
        p->setValueNotifyingHost (normalised);
}

void VrijemeProcessor::handleMidi (const juce::MidiBuffer& midi)
{
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        midiActivity.fetch_add (1, std::memory_order_relaxed);

        if (m.isController())
        {
            const int cc = m.getControllerNumber();
            const int val = m.getControllerValue();

            // MIDI learn: prvi pristigli CC se dodjeljuje parametru koji ceka
            const int li = learnIndex.load();
            if (li >= 0)
            {
                for (auto& c : midiCC)
                    if (c.load() == cc) c.store (-1);
                midiCC[(size_t) li].store (cc);
                learnIndex.store (-1);
            }

            bool mapped = false;
            for (size_t i = 0; i < learnParams.size(); ++i)
            {
                if (midiCC[i].load() != cc) continue;
                mapped = true;
                auto* p = learnParams[i];
                const bool isToggle = dynamic_cast<juce::AudioParameterBool*> (p) != nullptr;
                setParamFromAudioThread (p, isToggle ? (val >= 64 ? 1.0f : 0.0f) : (float) val / 127.0f);
            }

            if (! mapped)
            {
                if (cc == 64)                       // sustain pedala = HOLD
                    setParamFromAudioThread (learnParams[7], val >= 64 ? 1.0f : 0.0f);
                else if (cc == 120 || cc == 123)    // all sound / notes off
                    transposeSemis = 0.0f;
            }
        }
        else if (m.isNoteOn())
        {
            // Nota = retrigger petlje + transpozicija u odnosu na C3 (60)
            transposeSemis = (float) juce::jlimit (-24, 24, m.getNoteNumber() - 60);
            engine.setTranspose (transposeSemis);
            engine.retrigger();
        }
        else if (m.isProgramChange())
        {
            const int prog = m.getProgramChangeNumber();
            if (prog < numPresets)
                setCurrentProgram (prog);
        }
    }
}

void VrijemeProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    const int numIn  = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    for (int ch = numIn; ch < numOut; ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    if (! midi.isEmpty())
    {
        handleMidi (midi);
        midi.clear();
    }

    // ---- parametri -> engine
    vrijeme::TensorEngine::Params p;
    p.speed      = pSpeed->load();
    p.pitchSemis = std::round (pPitch->load());
    p.stretch    = pTime->load();
    p.lengthSec  = pLength->load();
    p.random     = pRandom->load();
    p.direction  = juce::roundToInt (pDirection->load());
    p.hold       = pHold->load() > 0.5f;
    engine.setParams (p);
    engine.setTranspose (transposeSemis);

    const float blend = pBlend->load();
    const bool killDry = pKillDry->load() > 0.5f;
    const float halfPi = juce::MathConstants<float>::halfPi;
    activeSm.setTargetValue (pBypass->load() > 0.5f ? 0.0f : 1.0f);
    drySm.setTargetValue (killDry ? 0.0f : std::cos (blend * halfPi));
    wetSm.setTargetValue (std::sin (blend * halfPi));

    const int total = buffer.getNumSamples();
    if (numOut == 0 || total == 0) return;

    float* outL = buffer.getWritePointer (0);
    float* outR = numOut > 1 ? buffer.getWritePointer (1) : nullptr;

    if (numIn == 1 && outR != nullptr)  // mono ulaz -> stereo izlaz
        juce::FloatVectorOperations::copy (outR, outL, total);

    // Bypass: samo "slusaj" u bafer (uvijek spreman za rewind), skoro bez CPU-a
    if (! activeSm.isSmoothing() && activeSm.getTargetValue() < 0.5f)
    {
        engine.listenOnly (outL, outR != nullptr ? outR : outL, total);
        engineHeld.store (engine.isHeld());
        return;
    }

    const int chunk = scratch.getNumSamples();
    for (int start = 0; start < total; start += chunk)
    {
        const int n = juce::jmin (chunk, total - start);
        float* L = outL + start;
        float* R = outR != nullptr ? outR + start : L;
        float* wetL = scratch.getWritePointer (0);
        float* wetR = scratch.getWritePointer (1);

        engine.process (L, R, wetL, wetR, n);

        for (int i = 0; i < n; ++i)
        {
            const float a = activeSm.getNextValue();
            const float d = drySm.getNextValue();
            const float w = wetSm.getNextValue();
            const float dl = L[i], dr = R[i];
            L[i] = dl * (1.0f - a) + a * (dl * d + wetL[i] * w);
            if (outR != nullptr)
                R[i] = dr * (1.0f - a) + a * (dr * d + wetR[i] * w);
            else
                L[i] = dl * (1.0f - a) + a * (dl * d + 0.5f * (wetL[i] + wetR[i]) * w);
        }
    }

    engineHeld.store (engine.isHeld());
}

//==============================================================================
int VrijemeProcessor::getNumPrograms() { return numPresets; }

const juce::String VrijemeProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, numPresets) ? juce::String (juce::CharPointer_UTF8 (presets[index].name)) : juce::String();
}

void VrijemeProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, numPresets)) return;
    currentProgram = index;
    const auto& pr = presets[index];

    auto set = [this] (const char* id, float value)
    {
        if (auto* prm = apvts.getParameter (id))
            setParamFromAudioThread (prm, prm->convertTo0to1 (value));
    };
    set (ParamIDs::speed, pr.speed);
    set (ParamIDs::pitch, pr.pitch);
    set (ParamIDs::time, pr.time);
    set (ParamIDs::length, pr.length);
    set (ParamIDs::random, pr.random);
    set (ParamIDs::blend, pr.blend);
    set (ParamIDs::direction, (float) pr.direction);
}

//==============================================================================
void VrijemeProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();

    juce::ValueTree map ("MIDIMAP");
    for (size_t i = 0; i < learnableIDs.size(); ++i)
        map.setProperty (learnableIDs[i], midiCC[i].load(), nullptr);

    if (auto old = state.getChildWithName ("MIDIMAP"); old.isValid())
        state.removeChild (old, nullptr);
    state.appendChild (map, nullptr);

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

    apvts.replaceState (tree);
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
