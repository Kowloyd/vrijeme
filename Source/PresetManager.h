#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>

/**
    20 fabrickih preseta + korisnicki preseti (XML fajlovi *.vrijeme).
    Korisnicki folder:  Documents/fiftyONE3/VRIJEME/Presets  (isti na Windows, macOS i Linuxu)
    Sve metode osim loadFactory() pozivati sa message thread-a.

    Preset cuva zvuk (tape, pitch, time, filteri, sync podjele, mix). NE cuva stanje izvodjenja
    (HOLD, TAPE STOP, BYPASS) ni rutiranje (MONO) - to se ne mijenja kad promijenis preset.
*/
class PresetManager
{
public:
    struct Factory
    {
        const char* name;
        float speed, pitch, time, length, random, blend;
        int direction;
        bool killDry;
        float stopTime, loCut, hiCut;
        bool sync;
        int lengthDiv, stopDiv;
    };

    static constexpr int kNumFactory = 20;
    static const Factory factory[kNumFactory];
    static const juce::StringArray presetParamIDs;

    explicit PresetManager (juce::AudioProcessorValueTreeState& state);

    static juce::File getUserFolder();
    void refreshUserList();

    int  getNumPresets() const               { return kNumFactory + userFiles.size(); }
    int  getNumUser() const                  { return userFiles.size(); }
    bool isUserPreset (int index) const      { return index >= kNumFactory && index < getNumPresets(); }
    juce::String getName (int index) const;

    bool load (int index);
    void loadFactory (int index);             // bez fajlova -> bezbjedno i sa audio thread-a
    bool save();                              // prepisuje izabrani korisnicki preset
    bool saveAs (const juce::String& name);   // novi korisnicki preset
    bool rename (int index, const juce::String& newName);
    bool remove (int index);
    bool userPresetExists (const juce::String& name) const;

    int  getCurrentIndex() const noexcept    { return current.load(); }
    juce::String getCurrentName() const      { return getName (current.load()); }
    void restoreByName (const juce::String& name);

    /** true kad se parametri razlikuju od ucitanog preseta (prikazuje se "*"). */
    bool isModified() const;

    uint32_t getVersion() const noexcept     { return version.load(); }

private:
    void setParam (const juce::String& id, float value);
    void snapshot();
    juce::File fileFor (const juce::String& name) const;
    void selectFile (const juce::File& f);

    juce::AudioProcessorValueTreeState& apvts;
    juce::Array<juce::File> userFiles;
    std::atomic<int> current { 0 };
    std::atomic<uint32_t> version { 1 };
    std::vector<float> loadedValues;          // normalizovane vrijednosti pri ucitavanju
};
