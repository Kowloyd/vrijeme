#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include "TensorEngine.h"

namespace ParamIDs
{
    inline constexpr const char* speed     = "speed";
    inline constexpr const char* pitch     = "pitch";
    inline constexpr const char* time      = "time";
    inline constexpr const char* length    = "length";
    inline constexpr const char* random    = "random";
    inline constexpr const char* blend     = "blend";
    inline constexpr const char* direction = "direction";
    inline constexpr const char* hold      = "hold";
    inline constexpr const char* bypass    = "bypass";
    inline constexpr const char* killDry   = "killdry";
}

class VrijemeProcessor : public juce::AudioProcessor
{
public:
    VrijemeProcessor();
    ~VrijemeProcessor() override = default;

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
    bool producesMidi() const override               { return false; }
    bool isMidiEffect() const override               { return false; }
    double getTailLengthSeconds() const override     { return 0.5; }

    int getNumPrograms() override;
    int getCurrentProgram() override                 { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorParameter* getBypassParameter() const override { return bypassParam; }

    //==============================================================================
    juce::AudioProcessorValueTreeState apvts;

    // ---------------- MIDI learn ----------------
    static constexpr int kNumLearnable = 10;
    static const std::array<const char*, kNumLearnable> learnableIDs;

    int  indexOfParam (const juce::String& paramID) const;
    void startMidiLearn (int index)          { learnIndex.store (index); }
    void cancelMidiLearn()                   { learnIndex.store (-1); }
    int  getMidiLearnIndex() const noexcept  { return learnIndex.load(); }
    int  getMidiCC (int index) const noexcept { return midiCC[(size_t) index].load(); }
    void clearMidiCC (int index)             { midiCC[(size_t) index].store (-1); }
    void clearAllMidiCC()                    { for (auto& c : midiCC) c.store (-1); }

    /** Broj koji se mijenja svaki put kad stigne MIDI poruka (za MIDI LED u GUI-ju). */
    uint32_t getMidiActivity() const noexcept { return midiActivity.load(); }
    bool isLoopHeld() const noexcept          { return engineHeld.load(); }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void handleMidi (const juce::MidiBuffer& midi);
    void setParamFromAudioThread (juce::RangedAudioParameter* p, float normalised);

    vrijeme::TensorEngine engine;

    std::atomic<float>* pSpeed = nullptr;
    std::atomic<float>* pPitch = nullptr;
    std::atomic<float>* pTime = nullptr;
    std::atomic<float>* pLength = nullptr;
    std::atomic<float>* pRandom = nullptr;
    std::atomic<float>* pBlend = nullptr;
    std::atomic<float>* pDirection = nullptr;
    std::atomic<float>* pHold = nullptr;
    std::atomic<float>* pBypass = nullptr;
    std::atomic<float>* pKillDry = nullptr;
    juce::AudioParameterBool* bypassParam = nullptr;

    std::array<juce::RangedAudioParameter*, kNumLearnable> learnParams {};
    std::array<std::atomic<int>, kNumLearnable> midiCC;
    std::atomic<int> learnIndex { -1 };
    std::atomic<uint32_t> midiActivity { 0 };
    std::atomic<bool> engineHeld { false };

    float transposeSemis = 0.0f;
    int currentProgram = 0;

    juce::AudioBuffer<float> scratch;   // wetL, wetR, monoCopy
    juce::SmoothedValue<float> activeSm, drySm, wetSm;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VrijemeProcessor)
};
