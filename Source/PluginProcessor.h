#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include "TensorEngine.h"
#include "CutFilters.h"

namespace ParamIDs
{
    inline constexpr const char* speed     = "speed";
    inline constexpr const char* pitch     = "pitch";
    inline constexpr const char* time      = "time";
    inline constexpr const char* length    = "length";
    inline constexpr const char* lengthDiv = "lengthdiv";
    inline constexpr const char* random    = "random";
    inline constexpr const char* blend     = "blend";
    inline constexpr const char* direction = "direction";
    inline constexpr const char* hold      = "hold";
    inline constexpr const char* bypass    = "bypass";
    inline constexpr const char* killDry   = "killdry";
    inline constexpr const char* tapeStop  = "tapestop";
    inline constexpr const char* stopTime  = "stoptime";
    inline constexpr const char* stopDiv   = "stopdiv";
    inline constexpr const char* loCut     = "locut";
    inline constexpr const char* hiCut     = "hicut";
    inline constexpr const char* mono      = "mono";
    inline constexpr const char* sync      = "sync";
}

/** Muzicke podjele za SYNC (u cetvrtinkama). */
namespace SyncDivs
{
    inline const juce::StringArray names { "1/32", "1/16T", "1/16", "1/8T", "1/8", "1/8D", "1/4T", "1/4",
                                           "1/4D", "1/2", "1/2D", "1 BAR", "2 BARS" };
    inline constexpr double quarters[] = { 0.125, 1.0 / 6.0, 0.25, 1.0 / 3.0, 0.5, 0.75, 2.0 / 3.0, 1.0,
                                           1.5, 2.0, 3.0, -1.0, -2.0 };   // negativno = broj taktova
}

#include "PresetManager.h"

class VrijemeProcessor : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    VrijemeProcessor();
    ~VrijemeProcessor() override { cancelPendingUpdate(); }

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    //==============================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                  { return true; }

    const juce::String getName() const override      { return "VRIJEME"; }
    bool acceptsMidi() const override                { return true; }
    bool producesMidi() const override               { return true; }
    bool isMidiEffect() const override               { return false; }
    double getTailLengthSeconds() const override     { return 0.5; }

    int getNumPrograms() override                    { return PresetManager::kNumFactory; }
    int getCurrentProgram() override                 { return juce::jlimit (0, PresetManager::kNumFactory - 1, presets.getCurrentIndex()); }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override { return presets.getName (index); }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorParameter* getBypassParameter() const override { return bypassParam; }

    //==============================================================================
    juce::AudioProcessorValueTreeState apvts;
    PresetManager presets;

    // ---------------- MIDI learn ----------------
    static constexpr int kNumLearnable = 18;
    static const std::array<const char*, kNumLearnable> learnableIDs;

    int  indexOfParam (const juce::String& paramID) const;
    void startMidiLearn (int index)          { learnIndex.store (index); }
    void cancelMidiLearn()                   { learnIndex.store (-1); }
    int  getMidiLearnIndex() const noexcept  { return learnIndex.load(); }
    int  getMidiCC (int index) const noexcept { return midiCC[(size_t) index].load(); }
    void setMidiCC (int index, int cc);
    void clearMidiCC (int index)             { midiCC[(size_t) index].store (-1); }
    void clearAllMidiCC()                    { for (auto& c : midiCC) c.store (-1); }

    /** GUI "MIDI LEARN" mod: klik na kontrolu = cekaj CC za nju. */
    std::atomic<bool> learnModeUI { false };

    // ---------------- MIDI IN / OUT ----------------
    std::atomic<int>  midiInChannel  { 0 };   // 0 = Omni, 1..16
    std::atomic<int>  midiOutChannel { 1 };   // 1..16
    std::atomic<bool> midiThru       { false };
    std::atomic<bool> midiCCOut      { true };

    uint32_t getMidiInActivity() const noexcept  { return midiInActivity.load(); }
    uint32_t getMidiOutActivity() const noexcept { return midiOutActivity.load(); }

    // ---------------- stanje za GUI ----------------
    void requestRetrigger()                  { retriggerRequest.store (true); }
    float getPlayPhase() const noexcept      { return playPhase.load(); }
    float getLoopSeconds() const noexcept    { return loopSeconds.load(); }
    float getTapeSpeed() const noexcept      { return tapeSpeed.load(); }
    bool  isLoopHeld() const noexcept        { return engineHeld.load(); }
    double getHostBpm() const noexcept       { return hostBpm.load(); }
    bool  isHostPlaying() const noexcept     { return hostPlaying.load(); }
    bool  hasHostTempo() const noexcept      { return hostHasTempo.load(); }

    /** Zoom GUI-ja (0.5 .. 1.5), cuva se u projektu. */
    std::atomic<float> editorScale { 1.0f };

    void loadPresetFromUI (int index);

    /** Trajanje podjele u sekundama za dati tempo (javno zbog testova). */
    static double divisionSeconds (int divIndex, double bpm, double timeSigNum, double timeSigDen);
    static double divisionQuarters (int divIndex, double timeSigNum, double timeSigDen);

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void handleMidiIn (const juce::MidiBuffer& in, juce::MidiBuffer& out);
    void sendMidiFeedback (juce::MidiBuffer& out);
    void setParamFromAudioThread (juce::RangedAudioParameter* p, float normalised);
    void handleAsyncUpdate() override;
    void renderChunk (float* L, float* R, int n, bool outStereo);

    vrijeme::TensorEngine engine;
    vrijeme::CutFilters cutFilters;

    std::atomic<float>* pSpeed = nullptr;   std::atomic<float>* pPitch = nullptr;
    std::atomic<float>* pTime = nullptr;    std::atomic<float>* pLength = nullptr;
    std::atomic<float>* pLengthDiv = nullptr;
    std::atomic<float>* pRandom = nullptr;  std::atomic<float>* pBlend = nullptr;
    std::atomic<float>* pDirection = nullptr;
    std::atomic<float>* pHold = nullptr;    std::atomic<float>* pBypass = nullptr;
    std::atomic<float>* pKillDry = nullptr;
    std::atomic<float>* pTapeStop = nullptr; std::atomic<float>* pStopTime = nullptr;
    std::atomic<float>* pStopDiv = nullptr;
    std::atomic<float>* pLoCut = nullptr;   std::atomic<float>* pHiCut = nullptr;
    std::atomic<float>* pMono = nullptr;    std::atomic<float>* pSync = nullptr;
    juce::AudioParameterBool* bypassParam = nullptr;

    std::array<juce::RangedAudioParameter*, kNumLearnable> learnParams {};
    std::array<bool, kNumLearnable> learnIsToggle {};
    std::array<std::atomic<int>, kNumLearnable> midiCC;
    std::array<int, kNumLearnable> lastSentCC {};      // samo audio thread
    std::atomic<int> learnIndex { -1 };
    std::atomic<uint32_t> midiInActivity { 0 }, midiOutActivity { 0 };
    std::atomic<bool> engineHeld { false }, retriggerRequest { false };
    std::atomic<float> playPhase { 0.0f }, loopSeconds { 1.0f }, tapeSpeed { 1.0f };
    std::atomic<double> hostBpm { 120.0 };
    std::atomic<bool> hostPlaying { false }, hostHasTempo { false };
    std::atomic<int> pendingPreset { -1 }, pendingProgramOut { -1 };

    float transposeSemis = 0.0f;
    double sampleRateHz = 44100.0;
    bool wasPlaying = false;
    double lastPpqEnd = -1.0;

    juce::AudioBuffer<float> scratch;   // 0,1 = wet;  2 = mono suma
    juce::SmoothedValue<float> activeSm, drySm, wetSm;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VrijemeProcessor)
};
