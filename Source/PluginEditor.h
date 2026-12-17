#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "UiLookAndFeel.h"

//==============================================================================
/** Zajednicko za kontrole koje podrzavaju MIDI learn (prekidac MIDI LEARN ili desni klik). */
struct MidiLearnTarget
{
    MidiLearnTarget (VrijemeProcessor& p, int idx) : proc (p), paramIndex (idx) {}
    virtual ~MidiLearnTarget() = default;

    /** true = dogadjaj je potrosen za MIDI learn (meni ili learn mod). */
    bool handleLearnMouse (const juce::MouseEvent& e, juce::Component* owner);
    void showMidiMenu (juce::Component* owner);

    bool learnHighlight = false;
    VrijemeProcessor& proc;
    const int paramIndex;     // -1 = kontrola bez parametra
};

//==============================================================================
/** Crni knob. Bez tooltipa i bez "popup" oblacica -> nista ne iskace dok se vuce. */
class Knob : public juce::Slider, public MidiLearnTarget
{
public:
    Knob (VrijemeProcessor& p, const char* paramID, juce::String labelText, bool bipolar = false, double centre = 0.0);

    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void paint (juce::Graphics& g) override;

    juce::String label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

//==============================================================================
/** Metalni preklopnik (toggle) sa 2 ili 3 polozaja; poluga pokazuje na izabrani natpis. */
class MetalToggle : public juce::Component, public MidiLearnTarget
{
public:
    MetalToggle (VrijemeProcessor& p, const char* paramID, juce::StringArray positionLabels);   // vezan za parametar
    MetalToggle (VrijemeProcessor& p, juce::StringArray positionLabels);                        // slobodan (MIDI LEARN)

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;

    void setPosition (int newPos);
    int  getPosition() const noexcept { return position; }
    std::function<void (int)> onChange;

private:
    juce::StringArray labels;
    int position = 0;
    std::unique_ptr<juce::ParameterAttachment> attachment;
};

//==============================================================================
/** Okruglo aluminijumsko dugme sa LED-om (HOLD, STOP, ACTIVE, RETRIGGER). */
class MetalButton : public juce::Button, public MidiLearnTarget
{
public:
    MetalButton (VrijemeProcessor& p, const char* paramID, bool invertLed);   // vezano za bool parametar
    MetalButton (VrijemeProcessor& p);                                       // trenutno dugme (RETRIGGER)

    void mouseDown (const juce::MouseEvent& e) override;
    void paintButton (juce::Graphics& g, bool over, bool down) override;
    bool isLedOn() const;
    void flash()  { flashFrames = 6; }
    bool tickFlash() { if (flashFrames > 0) { --flashFrames; return true; } return false; }

private:
    bool invert = false;
    int flashFrames = 0;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
};

//==============================================================================
/** Glavni displej preseta: <  naziv  >, klik na naziv otvara listu i komande. */
class PresetDisplay : public juce::Component
{
public:
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent&) override { hover = 0; repaint(); }

    void setInfo (const juce::String& name, const juce::String& tag, bool modified);

    std::function<void()> onPrev, onNext, onMenu;

private:
    int zoneAt (int x) const;   // -1 prev, 0 naziv, +1 next
    juce::String name, tag;
    bool modified = false;
    int hover = 0;
};

//==============================================================================
/** Cijeli interfejs u osnovnoj velicini 1100 x 760; editor ga skalira (50 % .. 150 %). */
class MainView : public juce::Component, private juce::Timer
{
public:
    static constexpr int baseW = 1100, baseH = 760;

    explicit MainView (VrijemeProcessor&);
    ~MainView() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    std::function<void (float)> onZoomChosen;
    void showZoom (float scale);

private:
    void timerCallback() override;
    void updatePresetDisplay();
    void showPresetMenu();
    void stepPreset (int delta);
    void savePreset();
    void saveAsDialog (bool renameMode);
    void deletePresetDialog();
    void updateSyncVisibility();

    void drawKnobCaption (juce::Graphics&, const Knob&) const;
    void drawTimeline (juce::Graphics&, juce::Rectangle<float>) const;
    void drawBrand (juce::Graphics&, juce::Rectangle<float>) const;
    void drawCaption (juce::Graphics&, juce::Rectangle<int>, const juce::String&, float size = 11.5f) const;
    void drawMappingTag (juce::Graphics&, juce::Rectangle<int>, const MidiLearnTarget&) const;

    VrijemeProcessor& proc;

    Knob speed, stopTime, stopDiv, pitch, random, time, length, lengthDiv, blend, loCut, hiCut;
    MetalToggle direction, killDry, syncSw, monoSw, learnSw;
    MetalButton stopBtn, holdBtn, retrigBtn, activeBtn;

    PresetDisplay presetDisplay;
    juce::TextButton saveBtn { "SAVE" }, saveAsBtn { "SAVE AS" }, renameBtn { "RENAME" }, deleteBtn { "DELETE" };
    juce::TextButton thruBtn { "THRU" }, ccOutBtn { "CC OUT" };
    juce::ComboBox midiInBox, midiOutBox, zoomBox;

    std::unique_ptr<juce::Drawable> logo;
    std::vector<std::pair<juce::Component*, MidiLearnTarget*>> learnTargets;

    juce::Rectangle<float> timelineArea, logoArea, brandArea, bpmArea;
    juce::Point<float> ledIn, ledOut;

    uint32_t lastPresetVersion = 0, lastIn = 0, lastOut = 0;
    int inFrames = 0, outFrames = 0, blinkCounter = 0;
    bool inLit = false, outLit = false, lastLearnMode = false, lastSync = false, lastModified = false;
    float lastPhase = -1.0f, lastTape = -1.0f;
    double lastBpm = -1.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainView)
};

//==============================================================================
class VrijemeEditor : public juce::AudioProcessorEditor
{
public:
    explicit VrijemeEditor (VrijemeProcessor&);
    ~VrijemeEditor() override;

    void resized() override;
    void setScale (float scale);

private:
    VrijemeProcessor& proc;
    Ui::LookAndFeel lnf;
    MainView view;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VrijemeEditor)
};
