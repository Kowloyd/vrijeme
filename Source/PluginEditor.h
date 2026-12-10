#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "PedalLookAndFeel.h"

//==============================================================================
/** Zajednicko za sve kontrole koje podrzavaju MIDI learn (desni klik). */
struct MidiLearnTarget
{
    MidiLearnTarget (VrijemeProcessor& p, int idx) : proc (p), paramIndex (idx) {}
    virtual ~MidiLearnTarget() = default;

    void showMidiMenu (juce::Component* owner);
    bool learnHighlight = false;

    VrijemeProcessor& proc;
    const int paramIndex;
};

//==============================================================================
class PedalKnob : public juce::Slider, public MidiLearnTarget
{
public:
    PedalKnob (VrijemeProcessor& p, const char* paramID, bool bipolar, double centre = 0.0);

    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;

    void mouseDown (const juce::MouseEvent& e) override;
    void paint (juce::Graphics& g) override;

    juce::String label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

//==============================================================================
class Footswitch : public juce::Button, public MidiLearnTarget
{
public:
    Footswitch (VrijemeProcessor& p, const char* paramID);

    void mouseDown (const juce::MouseEvent& e) override;
    void paintButton (juce::Graphics& g, bool highlighted, bool down) override;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
};

//==============================================================================
/** Mali preklopnik sa 2 ili 3 polozaja (DIRECTION, KILL DRY). */
class LeverSwitch : public juce::Component, public juce::SettableTooltipClient, public MidiLearnTarget
{
public:
    LeverSwitch (VrijemeProcessor& p, const char* paramID, juce::StringArray positionLabels);

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;

private:
    juce::StringArray labels;
    int position = 0;
    std::unique_ptr<juce::ParameterAttachment> attachment;
};

//==============================================================================
class VrijemeEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VrijemeEditor (VrijemeProcessor&);
    ~VrijemeEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void drawScrew (juce::Graphics&, juce::Point<float> c, float angle) const;
    void drawLed (juce::Graphics&, juce::Point<float> c, bool on) const;
    void drawLogo (juce::Graphics&, juce::Rectangle<float> area) const;
    void drawBrand (juce::Graphics&, juce::Rectangle<float> area) const;

    VrijemeProcessor& proc;
    Pedal::LookAndFeel lnf;
    juce::TooltipWindow tooltipWindow { this, 700 };

    PedalKnob speed, pitch, time, length, random, blend;
    LeverSwitch direction, killDry;
    Footswitch bypassSwitch, holdSwitch;

    std::unique_ptr<juce::Drawable> logo;
    std::vector<std::pair<juce::Component*, MidiLearnTarget*>> learnTargets;

    juce::Point<float> ledBypass, ledHold, ledMidi;
    juce::Rectangle<float> logoArea, brandArea;

    bool blink = false, lastBypass = false, lastHold = false, midiLit = false;
    uint32_t lastMidiActivity = 0;
    int midiHoldFrames = 0, blinkCounter = 0;

    static constexpr int W = 440, H = 770;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VrijemeEditor)
};
