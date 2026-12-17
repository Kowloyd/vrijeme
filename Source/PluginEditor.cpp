#include "PluginEditor.h"
#include "BinaryData.h"

using namespace juce;
using Ui::Weight;

//==============================================================================
//  MIDI learn
//==============================================================================
bool MidiLearnTarget::handleLearnMouse (const MouseEvent& e, Component* owner)
{
    if (paramIndex < 0) return false;

    if (e.mods.isPopupMenu())
    {
        showMidiMenu (owner);
        return true;
    }
    if (proc.learnModeUI.load())
    {
        if (proc.getMidiLearnIndex() == paramIndex) proc.cancelMidiLearn();
        else                                        proc.startMidiLearn (paramIndex);
        return true;
    }
    return false;
}

void MidiLearnTarget::showMidiMenu (Component* owner)
{
    const int cc = proc.getMidiCC (paramIndex);
    const bool learning = proc.getMidiLearnIndex() == paramIndex;

    PopupMenu m;
    m.setLookAndFeel (&owner->getLookAndFeel());
    m.addSectionHeader (cc >= 0 ? "MIDI: CC " + String (cc) : String ("MIDI: not assigned"));
    m.addItem (1, learning ? String ("Cancel MIDI Learn") : String ("MIDI Learn"));
    m.addItem (2, "Remove MIDI assignment", cc >= 0);
    m.addSeparator();
    m.addItem (3, "Remove all MIDI assignments");

    auto* p = &proc;
    const int idx = paramIndex;
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (owner),
                     [p, idx, learning] (int result)
                     {
                         if (result == 1)      { if (learning) p->cancelMidiLearn(); else p->startMidiLearn (idx); }
                         else if (result == 2) p->clearMidiCC (idx);
                         else if (result == 3) p->clearAllMidiCC();
                     });
}

//==============================================================================
//  Knob
//==============================================================================
Knob::Knob (VrijemeProcessor& p, const char* paramID, String labelText, bool bipolar, double centre)
    : Slider (RotaryHorizontalVerticalDrag, NoTextBox),
      MidiLearnTarget (p, p.indexOfParam (paramID)),
      label (std::move (labelText))
{
    setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    if (bipolar)
        getProperties().set ("bipolarCentre", centre);

    attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (p.apvts, paramID, *this);

    if (auto* prm = p.apvts.getParameter (paramID))
        setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));

    setMouseDragSensitivity (280);
    setPopupDisplayEnabled (false, false, nullptr);   // nikakav tekst iznad knoba pri vucenju
    setMouseCursor (MouseCursor::PointingHandCursor);
}

void Knob::mouseDown (const MouseEvent& e) { if (! handleLearnMouse (e, this)) Slider::mouseDown (e); }
void Knob::mouseDrag (const MouseEvent& e) { if (! e.mods.isPopupMenu() && ! proc.learnModeUI.load()) Slider::mouseDrag (e); }
void Knob::mouseUp   (const MouseEvent& e) { if (! e.mods.isPopupMenu() && ! proc.learnModeUI.load()) Slider::mouseUp (e); }

void Knob::paint (Graphics& g)
{
    Slider::paint (g);
    if (learnHighlight)
    {
        g.setColour (Ui::cashmere);
        g.drawEllipse (getLocalBounds().toFloat().reduced (1.5f), 2.5f);
    }
}

//==============================================================================
//  Metalni preklopnik
//==============================================================================
MetalToggle::MetalToggle (VrijemeProcessor& p, const char* paramID, StringArray positionLabels)
    : MidiLearnTarget (p, p.indexOfParam (paramID)), labels (std::move (positionLabels))
{
    auto* prm = p.apvts.getParameter (paramID);
    jassert (prm != nullptr);
    attachment = std::make_unique<ParameterAttachment> (*prm, [this] (float v)
    {
        position = jlimit (0, labels.size() - 1, roundToInt (v));
        repaint();
    });
    attachment->sendInitialUpdate();
    setMouseCursor (MouseCursor::PointingHandCursor);
}

MetalToggle::MetalToggle (VrijemeProcessor& p, StringArray positionLabels)
    : MidiLearnTarget (p, -1), labels (std::move (positionLabels))
{
    setMouseCursor (MouseCursor::PointingHandCursor);
}

void MetalToggle::setPosition (int newPos)
{
    newPos = jlimit (0, labels.size() - 1, newPos);
    if (newPos == position) return;
    position = newPos;
    repaint();
}

void MetalToggle::mouseDown (const MouseEvent& e)
{
    if (handleLearnMouse (e, this)) return;

    const int n = labels.size();
    int idx = jlimit (0, n - 1, (int) ((float) e.x / ((float) getWidth() / (float) n)));
    if (n == 2 && idx == position) idx = 1 - position;       // klik bilo gdje preklapa 2-pol. prekidac

    if (attachment != nullptr) attachment->setValueAsCompleteGesture ((float) idx);
    else
    {
        position = idx;
        repaint();
        if (onChange) onChange (idx);
    }
}

void MetalToggle::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    const auto labelRow = b.removeFromTop (15.0f);
    const int n = labels.size();
    const float seg = b.getWidth() / (float) n;

    g.setFont (Ui::font (10.5f, Weight::SemiBold, 0.06f));
    for (int i = 0; i < n; ++i)
    {
        g.setColour (Ui::black.withAlpha (i == position ? 1.0f : 0.45f));
        g.drawText (labels[i], Rectangle<float> (b.getX() + seg * (float) i, labelRow.getY(), seg, labelRow.getHeight()),
                    Justification::centred, false);
    }

    const auto c = b.getCentre().translated (0.0f, 3.0f);
    const float r = jmin (b.getHeight(), b.getWidth()) * 0.30f;

    // crni prsten + aluminijumska navrtka
    g.setColour (Ui::black.withAlpha (0.35f));
    g.fillEllipse (c.x - r * 1.25f, c.y - r * 1.25f + 2.0f, r * 2.5f, r * 2.5f);
    g.setColour (Ui::black);
    g.fillEllipse (c.x - r * 1.18f, c.y - r * 1.18f, r * 2.36f, r * 2.36f);

    Path nut;
    for (int i = 0; i < 6; ++i)
    {
        const auto pt = c.getPointOnCircumference (r, (float) i * MathConstants<float>::pi / 3.0f + MathConstants<float>::pi / 6.0f);
        if (i == 0) nut.startNewSubPath (pt); else nut.lineTo (pt);
    }
    nut.closeSubPath();
    g.setGradientFill (ColourGradient (Ui::aluLight, c.x - r, c.y - r, Ui::aluDark, c.x + r, c.y + r, false));
    g.fillPath (nut);
    g.setColour (Ui::black.withAlpha (0.6f));
    g.strokePath (nut, PathStrokeType (0.8f));
    g.setColour (Ui::graphite);
    g.fillEllipse (c.x - r * 0.45f, c.y - r * 0.45f, r * 0.9f, r * 0.9f);

    // poluga prema izabranom polozaju
    const float spread = n == 2 ? 0.75f : 0.85f;
    const float t = n > 1 ? (float) position / (float) (n - 1) : 0.5f;
    const float angle = (t - 0.5f) * 2.0f * spread;
    const auto tip = c.getPointOnCircumference (r * 1.55f, angle);

    Path lever;
    lever.startNewSubPath (c);
    lever.lineTo (tip);
    g.setColour (Ui::black.withAlpha (0.45f));
    g.strokePath (lever, PathStrokeType (r * 0.42f, PathStrokeType::curved, PathStrokeType::rounded), AffineTransform::translation (1.5f, 2.0f));
    g.setGradientFill (ColourGradient (Ui::aluLight, c.x - r * 0.3f, c.y - r, Ui::aluDark, c.x + r * 0.3f, c.y + r * 0.2f, false));
    g.strokePath (lever, PathStrokeType (r * 0.36f, PathStrokeType::curved, PathStrokeType::rounded));
    const float br = r * 0.30f;
    g.setGradientFill (ColourGradient (Colours::white, tip.x - br * 0.5f, tip.y - br * 0.5f, Ui::aluMid, tip.x + br, tip.y + br, true));
    g.fillEllipse (tip.x - br, tip.y - br, br * 2.0f, br * 2.0f);
    g.setColour (Ui::black.withAlpha (0.5f));
    g.drawEllipse (tip.x - br, tip.y - br, br * 2.0f, br * 2.0f, 0.8f);

    if (learnHighlight)
    {
        g.setColour (Ui::cashmere);
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), 6.0f, 2.0f);
    }
}

//==============================================================================
//  Metalno dugme
//==============================================================================
MetalButton::MetalButton (VrijemeProcessor& p, const char* paramID, bool invertLed)
    : Button (paramID), MidiLearnTarget (p, p.indexOfParam (paramID)), invert (invertLed)
{
    setClickingTogglesState (true);
    attachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, paramID, *this);
    setMouseCursor (MouseCursor::PointingHandCursor);
}

MetalButton::MetalButton (VrijemeProcessor& p)
    : Button ("momentary"), MidiLearnTarget (p, -1)
{
    setMouseCursor (MouseCursor::PointingHandCursor);
}

bool MetalButton::isLedOn() const
{
    if (! getClickingTogglesState()) return flashFrames > 0;
    return getToggleState() != invert;
}

void MetalButton::mouseDown (const MouseEvent& e)
{
    if (! handleLearnMouse (e, this)) Button::mouseDown (e);
}

void MetalButton::paintButton (Graphics& g, bool over, bool down)
{
    const auto b = getLocalBounds().toFloat().reduced (2.0f);
    const auto c = b.getCentre();
    const float r = jmin (b.getWidth(), b.getHeight()) * 0.5f;

    g.setColour (Ui::black.withAlpha (0.35f));
    g.fillEllipse (c.x - r, c.y - r + 3.0f, r * 2.0f, r * 2.0f);
    g.setColour (Ui::black);
    g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);

    const float cr = r * (down ? 0.74f : 0.78f);
    const float dy = down ? 1.0f : 0.0f;
    g.setGradientFill (ColourGradient (down ? Ui::aluMid : Ui::aluLight, c.x - cr * 0.4f, c.y - cr * 0.6f + dy,
                                       Ui::aluDark, c.x + cr * 0.8f, c.y + cr + dy, true));
    g.fillEllipse (c.x - cr, c.y - cr + dy, cr * 2.0f, cr * 2.0f);
    for (int i = 1; i <= 4; ++i)
    {
        const float rr = cr * (0.22f + 0.19f * (float) i);
        g.setColour (Ui::black.withAlpha (0.07f));
        g.drawEllipse (c.x - rr, c.y - rr + dy, rr * 2.0f, rr * 2.0f, 0.8f);
    }
    g.setColour (Colours::white.withAlpha (over ? 0.65f : 0.45f));
    Path arc;
    arc.addCentredArc (c.x, c.y + dy, cr * 0.8f, cr * 0.8f, 0.0f, -2.1f, -0.7f, true);
    g.strokePath (arc, PathStrokeType (1.6f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (Ui::black.withAlpha (0.55f));
    g.drawEllipse (c.x - cr, c.y - cr + dy, cr * 2.0f, cr * 2.0f, 1.0f);

    if (learnHighlight)
    {
        g.setColour (Ui::cashmere);
        g.drawEllipse (b.reduced (0.5f), 2.0f);
    }
}

//==============================================================================
//  Displej preseta
//==============================================================================
void PresetDisplay::setInfo (const String& n, const String& t, bool mod)
{
    if (n == name && t == tag && mod == modified) return;
    name = n; tag = t; modified = mod;
    repaint();
}

int PresetDisplay::zoneAt (int x) const
{
    if (x < 44) return -1;
    if (x > getWidth() - 44) return 1;
    return 0;
}

void PresetDisplay::mouseMove (const MouseEvent& e)
{
    const int z = zoneAt (e.x) + 2;   // 1 = prev, 2 = naziv, 3 = next
    if (z != hover) { hover = z; repaint(); }
}

void PresetDisplay::mouseDown (const MouseEvent& e)
{
    const int z = zoneAt (e.x);
    if (z < 0 && onPrev) onPrev();
    else if (z > 0 && onNext) onNext();
    else if (z == 0 && onMenu) onMenu();
}

void PresetDisplay::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    Ui::drawDisplay (g, r, 7.0f);

    auto arrow = [&] (float cx, bool left, bool hot)
    {
        Path p;
        const float cy = r.getCentreY();
        if (left) p.addTriangle (cx + 5.0f, cy - 7.0f, cx + 5.0f, cy + 7.0f, cx - 6.0f, cy);
        else      p.addTriangle (cx - 5.0f, cy - 7.0f, cx - 5.0f, cy + 7.0f, cx + 6.0f, cy);
        g.setColour (Ui::cashmere.withAlpha (hot ? 1.0f : 0.65f));
        g.fillPath (p);
    };
    arrow (r.getX() + 22.0f, true, hover == 1);
    arrow (r.getRight() - 22.0f, false, hover == 3);

    g.setColour (Ui::cashmere.withAlpha (0.18f));
    g.drawVerticalLine (44, r.getY() + 9.0f, r.getBottom() - 9.0f);
    g.drawVerticalLine (getWidth() - 45, r.getY() + 9.0f, r.getBottom() - 9.0f);

    auto mid = r.reduced (52.0f, 4.0f);
    g.setFont (Ui::font (9.5f, Weight::SemiBold, 0.12f));
    g.setColour (Ui::aluMid.withAlpha (0.9f));
    g.drawText (tag, mid.removeFromTop (13.0f), Justification::centred, false);

    g.setFont (Ui::font (17.0f, Weight::SemiBold, 0.01f));
    g.setColour (hover == 2 ? Colours::white : Ui::cashmere);
    g.drawFittedText (name + (modified ? " *" : ""), mid.toNearestInt().translated (0, -2), Justification::centred, 1, 0.8f);
}

//==============================================================================
//  MainView
//==============================================================================
MainView::MainView (VrijemeProcessor& p)
    : proc (p),
      speed     (p, ParamIDs::speed,     "SPEED", true, 0.0),
      stopTime  (p, ParamIDs::stopTime,  "STOP TIME"),
      stopDiv   (p, ParamIDs::stopDiv,   "STOP TIME"),
      pitch     (p, ParamIDs::pitch,     "PITCH", true, 0.0),
      random    (p, ParamIDs::random,    "RANDOM"),
      time      (p, ParamIDs::time,      "TIME", true, 1.0),
      length    (p, ParamIDs::length,    "LENGTH"),
      lengthDiv (p, ParamIDs::lengthDiv, "LENGTH"),
      blend     (p, ParamIDs::blend,     "BLEND"),
      loCut     (p, ParamIDs::loCut,     "LO CUT"),
      hiCut     (p, ParamIDs::hiCut,     "HI CUT"),
      direction (p, ParamIDs::direction, { "FWD", "ALT", "REV" }),
      killDry   (p, ParamIDs::killDry,   { "DRY", "KILL" }),
      syncSw    (p, ParamIDs::sync,      { "OFF", "ON" }),
      monoSw    (p, ParamIDs::mono,      { "STEREO", "MONO" }),
      learnSw   (p, { "OFF", "ON" }),
      stopBtn   (p, ParamIDs::tapeStop, false),
      holdBtn   (p, ParamIDs::hold, false),
      retrigBtn (p),
      activeBtn (p, ParamIDs::bypass, true)
{
    for (auto* k : { &speed, &stopTime, &stopDiv, &pitch, &random, &time, &length, &lengthDiv, &blend, &loCut, &hiCut })
    {
        addAndMakeVisible (k);
        learnTargets.push_back ({ k, k });
        k->onValueChange = [this, k]
        {
            const auto b = k->getBounds();
            repaint (b.getX() - 20, b.getBottom() - 6, b.getWidth() + 40, 44);
        };
    }
    for (auto* t : { &direction, &killDry, &syncSw, &monoSw })
    {
        addAndMakeVisible (t);
        learnTargets.push_back ({ t, t });
    }
    for (auto* b : { &stopBtn, &holdBtn, &activeBtn })
    {
        addAndMakeVisible (b);
        learnTargets.push_back ({ b, b });
        b->onStateChange = [this, b] { repaint (b->getX() - 10, b->getY() - 26, b->getWidth() + 20, 26); };
    }
    addAndMakeVisible (retrigBtn);
    retrigBtn.onClick = [this] { proc.requestRetrigger(); retrigBtn.flash(); };

    addAndMakeVisible (learnSw);
    learnSw.setPosition (proc.learnModeUI.load() ? 1 : 0);
    learnSw.onChange = [this] (int pos)
    {
        proc.learnModeUI = pos == 1;
        if (pos == 0) proc.cancelMidiLearn();
        repaint();
    };

    // ---- preseti
    addAndMakeVisible (presetDisplay);
    presetDisplay.onPrev = [this] { stepPreset (-1); };
    presetDisplay.onNext = [this] { stepPreset (+1); };
    presetDisplay.onMenu = [this] { showPresetMenu(); };
    for (auto* b : { &saveBtn, &saveAsBtn, &renameBtn, &deleteBtn })
        addAndMakeVisible (b);
    saveBtn.onClick   = [this] { savePreset(); };
    saveAsBtn.onClick = [this] { saveAsDialog (false); };
    renameBtn.onClick = [this] { saveAsDialog (true); };
    deleteBtn.onClick = [this] { deletePresetDialog(); };

    // ---- MIDI
    addAndMakeVisible (midiInBox);
    midiInBox.addItem ("OMNI", 1);
    for (int ch = 1; ch <= 16; ++ch) midiInBox.addItem ("CH " + String (ch), ch + 1);
    midiInBox.setSelectedId (proc.midiInChannel.load() + 1, dontSendNotification);
    midiInBox.onChange = [this] { proc.midiInChannel = midiInBox.getSelectedId() - 1; };

    addAndMakeVisible (midiOutBox);
    for (int ch = 1; ch <= 16; ++ch) midiOutBox.addItem ("CH " + String (ch), ch);
    midiOutBox.setSelectedId (proc.midiOutChannel.load(), dontSendNotification);
    midiOutBox.onChange = [this] { proc.midiOutChannel = midiOutBox.getSelectedId(); };

    for (auto* b : { &thruBtn, &ccOutBtn })
    {
        addAndMakeVisible (b);
        b->setClickingTogglesState (true);
    }
    thruBtn.setToggleState (proc.midiThru.load(), dontSendNotification);
    ccOutBtn.setToggleState (proc.midiCCOut.load(), dontSendNotification);
    thruBtn.onClick  = [this] { proc.midiThru  = thruBtn.getToggleState(); };
    ccOutBtn.onClick = [this] { proc.midiCCOut = ccOutBtn.getToggleState(); };

    addAndMakeVisible (zoomBox);
    for (int z : { 50, 75, 100, 125, 150 }) zoomBox.addItem (String (z) + " %", z);
    zoomBox.onChange = [this]
    {
        if (const int id = zoomBox.getSelectedId(); id > 0 && onZoomChosen)
            onZoomChosen ((float) id / 100.0f);
    };

    // ---- logo
    for (int i = 0; i < BinaryData::namedResourceListSize && logo == nullptr; ++i)
    {
        if (! String (BinaryData::originalFilenames[i]).startsWith ("logo.")) continue;
        int size = 0;
        if (const char* data = BinaryData::getNamedResource (BinaryData::namedResourceList[i], size))
            logo = Drawable::createFromImageData (data, (size_t) size);
    }

    setSize (baseW, baseH);
    updateSyncVisibility();
    updatePresetDisplay();
    showZoom (proc.editorScale.load());
    startTimerHz (30);
}

MainView::~MainView()
{
    stopTimer();
}

//==============================================================================
void MainView::resized()
{
    // ---- zaglavlje
    syncSw.setBounds (40, 28, 96, 56);
    bpmArea = { 146.0f, 44.0f, 92.0f, 26.0f };
    monoSw.setBounds (964, 28, 96, 56);

    presetDisplay.setBounds (330, 112, 440, 46);
    saveBtn.setBounds   (168, 120, 76, 30);
    saveAsBtn.setBounds (250, 120, 76, 30);
    renameBtn.setBounds (774, 120, 76, 30);
    deleteBtn.setBounds (856, 120, 76, 30);

    // ---- cetiri sekcije: TAPE STOP | PITCH | TIME | OUTPUT
    const int cx[] = { 160, 420, 680, 940 };
    const int bigY = 288, big = 140, smallY = 458, small = 80;
    auto at = [] (Component& c, int x, int y, int size) { c.setBounds (Rectangle<int> (size, size).withCentre ({ x, y })); };

    at (speed, cx[0], bigY, big);
    at (pitch, cx[1], bigY, big);
    at (time,  cx[2], bigY, big);
    at (blend, cx[3], bigY, big);

    at (stopTime, cx[0] - 62, smallY, small);
    at (stopDiv,  cx[0] - 62, smallY, small);
    at (stopBtn,  cx[0] + 62, smallY - 2, 54);

    at (random,   cx[1], smallY, small);

    at (length,    cx[2] - 62, smallY, small);
    at (lengthDiv, cx[2] - 62, smallY, small);
    direction.setBounds (Rectangle<int> (112, 58).withCentre ({ cx[2] + 62, smallY - 4 }));

    at (loCut, cx[3] - 62, smallY, small);
    at (hiCut, cx[3] + 62, smallY, small);

    // ---- izvodjenje
    timelineArea = { 30.0f, 566.0f, 520.0f, 82.0f };
    at (holdBtn,   622, 614, 52);
    at (retrigBtn, 712, 614, 52);
    at (activeBtn, 802, 614, 52);
    killDry.setBounds (Rectangle<int> (100, 56).withCentre ({ 960, 606 }));

    // ---- podnozje
    learnSw.setBounds (36, 676, 92, 56);
    ledIn  = { 226.0f, 687.0f };
    midiInBox.setBounds  (150, 698, 88, 26);
    ledOut = { 336.0f, 687.0f };
    midiOutBox.setBounds (260, 698, 88, 26);
    thruBtn.setBounds    (364, 682, 70, 24);
    ccOutBtn.setBounds   (364, 710, 70, 24);

    logoArea  = { 494.0f, 674.0f, 112.0f, 54.0f };
    brandArea = { 450.0f, 727.0f, 200.0f, 22.0f };

    zoomBox.setBounds (978, 698, 86, 26);
}

//==============================================================================
void MainView::drawCaption (Graphics& g, Rectangle<int> r, const String& text, float size) const
{
    g.setFont (Ui::font (size, Weight::SemiBold, 0.10f));
    g.setColour (Ui::black);
    g.drawText (text, r, Justification::centred, false);
}

void MainView::drawMappingTag (Graphics& g, Rectangle<int> r, const MidiLearnTarget& t) const
{
    const int cc = proc.getMidiCC (t.paramIndex);
    const bool learning = proc.getMidiLearnIndex() == t.paramIndex;
    const String text = learning ? String ("LEARN...") : cc >= 0 ? "CC " + String (cc) : String ("-");
    Ui::drawDisplay (g, r.toFloat(), 3.0f);
    g.setFont (Ui::font (10.5f, Weight::SemiBold, 0.04f));
    g.setColour (learning ? Colours::white : Ui::cashmere);
    g.drawText (text, r, Justification::centred, false);
}

void MainView::drawKnobCaption (Graphics& g, const Knob& k) const
{
    const auto kb = k.getBounds();
    const bool big = kb.getWidth() > 100;
    drawCaption (g, Rectangle<int> (kb.getX() - 30, kb.getBottom() - (big ? 2 : 4), kb.getWidth() + 60, 16), k.label, big ? 13.5f : 11.5f);

    const int pw = big ? 84 : 70, ph = big ? 19 : 17;
    const auto pill = Rectangle<int> (pw, ph).withCentre ({ kb.getCentreX(), kb.getBottom() + (big ? 24 : 20) });
    if (proc.learnModeUI.load())
    {
        drawMappingTag (g, pill, k);
        return;
    }
    Ui::drawDisplay (g, pill.toFloat(), 3.0f);
    g.setFont (Ui::font (big ? 11.5f : 10.5f, Weight::SemiBold, 0.02f));
    g.setColour (Ui::cashmere);
    g.drawText (const_cast<Knob&> (k).getTextFromValue (k.getValue()), pill, Justification::centred, false);
}

void MainView::drawTimeline (Graphics& g, Rectangle<float> area) const
{
    Ui::drawDisplay (g, area, 7.0f);
    auto r = area.reduced (18.0f, 12.0f);

    const bool held = proc.isLoopHeld();
    const float tape = proc.getTapeSpeed();
    const bool stopping = tape < 0.999f;

    auto left = r.removeFromLeft (110.0f);
    g.setFont (Ui::font (20.0f, Weight::ExtraBold, -0.01f));
    g.setColour (Ui::cashmere);
    g.drawText (stopping ? (tape <= 0.001f ? "STOP" : "BRAKE") : held ? "HOLD" : "LIVE",
                left.removeFromTop (26.0f), Justification::centredLeft, false);
    g.setFont (Ui::font (10.5f, Weight::Regular));
    g.setColour (Ui::aluMid);
    g.drawText ("LOOP " + String (proc.getLoopSeconds(), 2) + " s", left.removeFromTop (16.0f), Justification::centredLeft, false);
    g.drawText ("TAPE " + String (roundToInt (tape * 100.0f)) + " %", left, Justification::centredLeft, false);

    auto top = r.removeFromTop (16.0f);
    const bool syncOn = proc.apvts.getRawParameterValue (ParamIDs::sync)->load() > 0.5f;
    String syncText = "FREE RUN";
    if (syncOn)
        syncText = proc.hasHostTempo() ? "SYNC  " + String (proc.getHostBpm(), 1) + " BPM" + (proc.isHostPlaying() ? "  PLAY" : "  STOPPED")
                                       : String ("SYNC  (no host tempo)");
    g.setFont (Ui::font (10.5f, Weight::SemiBold, 0.06f));
    g.setColour (syncOn ? Ui::cashmere : Ui::aluMid.withAlpha (0.7f));
    g.drawText (syncText, top, Justification::centredRight, false);

    const auto strip = Rectangle<float> (r.getX(), r.getCentreY() - 6.0f, r.getWidth(), 12.0f);
    g.setColour (Ui::graphite.brighter (0.15f));
    g.fillRoundedRectangle (strip, 6.0f);
    g.setColour (Ui::aluDark.withAlpha (0.6f));
    for (int i = 1; i <= 9; ++i)
    {
        const float x = strip.getX() + strip.getWidth() * ((float) i * 0.5f / 4.7f);
        g.drawLine (x, strip.getY() + 2.0f, x, strip.getBottom() - 2.0f, 1.0f);
    }
    const float frac = jlimit (0.01f, 1.0f, proc.getLoopSeconds() / 4.7f);
    const auto region = strip.withWidth (jmax (12.0f, strip.getWidth() * frac));
    g.setColour (Ui::cashmere.withAlpha (held ? 0.55f : 0.28f));
    g.fillRoundedRectangle (region, 6.0f);

    const float x = region.getX() + region.getWidth() * jlimit (0.0f, 1.0f, proc.getPlayPhase());
    g.setColour (Colours::white);
    g.fillRoundedRectangle (x - 1.25f, strip.getY() - 6.0f, 2.5f, strip.getHeight() + 12.0f, 1.2f);
}

void MainView::drawBrand (Graphics& g, Rectangle<float> area) const
{
    const String main ("fiftyONE"), cube ("3");
    const auto fMain = Ui::font (15.0f, Weight::ExtraBold, -0.02f);
    const auto fCube = Ui::font (10.0f, Weight::ExtraBold);
    const float wMain = GlyphArrangement::getStringWidth (fMain, main);
    const float wCube = GlyphArrangement::getStringWidth (fCube, cube);
    const float x0 = area.getCentreX() - (wMain + wCube + 1.0f) * 0.5f;

    g.setFont (fMain);
    g.setColour (Ui::black);
    g.drawText (main, Rectangle<float> (x0, area.getY(), wMain + 4.0f, area.getHeight()), Justification::centredLeft, false);
    g.setFont (fCube);
    g.setColour (Ui::copper);
    g.drawText (cube, Rectangle<float> (x0 + wMain + 1.0f, area.getY() - 5.0f, wCube + 4.0f, area.getHeight()),
                Justification::centredLeft, false);
}

void MainView::paint (Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();

    // ---- petrol kuciste, blagi gradijent, fino brusena tekstura
    g.setGradientFill (ColourGradient (Ui::petrol.brighter (0.10f), 0.0f, 0.0f, Ui::petrol.darker (0.18f), 0.0f, bounds.getBottom(), false));
    g.fillRect (bounds);
    g.setColour (Colours::white.withAlpha (0.018f));
    for (int y = 0; y < baseH; y += 3)
        g.drawHorizontalLine (y, 0.0f, bounds.getRight());
    g.setColour (Ui::black.withAlpha (0.55f));
    g.drawRect (bounds, 2.0f);

    // ---- naslov
    g.setColour (Ui::black);
    g.setFont (Ui::font (54.0f, Weight::ExtraBold, -0.035f));
    g.drawText (Ui::utf8 ("VRIJEME\xe2\x80\xa6"), Rectangle<int> (250, 14, 600, 64), Justification::centred, false);
    g.setFont (Ui::font (14.0f, Weight::Regular, 0.01f));
    g.drawText ("Tape stop effects  |  Pitch shifting  |  Time stretching", Rectangle<int> (250, 76, 600, 20), Justification::centred, false);

    drawCaption (g, syncSw.getBounds().withY (syncSw.getBottom()).withHeight (16), "SYNC");
    drawCaption (g, monoSw.getBounds().withY (monoSw.getBottom()).withHeight (16).expanded (20, 0), "MONO / STEREO");

    {
        const bool syncOn = proc.apvts.getRawParameterValue (ParamIDs::sync)->load() > 0.5f;
        Ui::drawDisplay (g, bpmArea, 4.0f);
        g.setFont (Ui::font (12.0f, Weight::SemiBold, 0.02f));
        g.setColour (syncOn ? Ui::cashmere : Ui::aluMid.withAlpha (0.55f));
        g.drawText (proc.hasHostTempo() ? String (proc.getHostBpm(), 1) + " BPM" : String ("--- BPM"), bpmArea, Justification::centred, false);
    }

    Ui::drawRule (g, 30.0f, 172.0f, 1070.0f, 172.0f);

    // ---- sekcije
    const char* titles[] = { "TAPE STOP", "PITCH", "TIME", "OUTPUT" };
    for (int i = 0; i < 4; ++i)
    {
        const float x0 = 30.0f + 260.0f * (float) i;
        g.setFont (Ui::font (12.5f, Weight::ExtraBold, 0.22f));
        g.setColour (Ui::black);
        g.drawText (titles[i], Rectangle<float> (x0, 184.0f, 260.0f, 18.0f), Justification::centred, false);
        if (i > 0) Ui::drawRule (g, x0, 188.0f, x0, 544.0f);
    }

    for (auto* k : { &speed, &pitch, &time, &blend, &random, &loCut, &hiCut })
        drawKnobCaption (g, *k);
    drawKnobCaption (g, stopTime.isVisible() ? stopTime : stopDiv);
    drawKnobCaption (g, length.isVisible() ? length : lengthDiv);

    const bool learnMode = proc.learnModeUI.load();
    auto caption = [&] (Component& c, const String& text, int dy)
    {
        const auto b = c.getBounds();
        drawCaption (g, Rectangle<int> (b.getX() - 24, b.getBottom() + dy, b.getWidth() + 48, 16), text, 11.5f);
    };
    // MIDI oznaka (u learn modu): za dugmad na mjestu LED-a, za prekidace iznad/ispod natpisa
    auto tagAt = [&] (MidiLearnTarget& t, Point<int> centre)
    {
        if (learnMode) drawMappingTag (g, Rectangle<int> (62, 16).withCentre (centre), t);
    };
    auto led = [&] (MetalButton& b, int dy)
    {
        const Point<float> c ((float) b.getBounds().getCentreX(), (float) b.getY() - (float) dy);
        if (learnMode && b.paramIndex >= 0) tagAt (b, c.toInt());
        else Ui::drawLed (g, c, b.isLedOn());
    };

    led (stopBtn, 12);
    caption (stopBtn, "STOP", 6);
    caption (direction, "DIRECTION", 6);
    tagAt (direction, { direction.getBounds().getCentreX(), direction.getBottom() + 30 });
    tagAt (syncSw, { syncSw.getBounds().getCentreX(), syncSw.getBottom() + 26 });
    tagAt (monoSw, { monoSw.getBounds().getCentreX(), monoSw.getBottom() + 26 });

    Ui::drawRule (g, 30.0f, 552.0f, 1070.0f, 552.0f);

    // ---- izvodjenje
    drawTimeline (g, timelineArea);
    led (holdBtn, 13);
    led (retrigBtn, 13);
    led (activeBtn, 13);
    caption (holdBtn, "HOLD", 4);
    caption (retrigBtn, "RETRIG", 4);
    caption (activeBtn, "ACTIVE", 4);
    caption (killDry, "MIX MODE", 4);
    tagAt (killDry, { killDry.getBounds().getCentreX(), killDry.getY() - 10 });

    Ui::drawRule (g, 30.0f, 664.0f, 1070.0f, 664.0f);

    // ---- podnozje
    drawCaption (g, learnSw.getBounds().withY (learnSw.getBottom()).withHeight (16).expanded (16, 0), "MIDI LEARN", 11.0f);
    drawCaption (g, Rectangle<int> (150, 680, 66, 14), "MIDI IN", 10.5f);
    drawCaption (g, Rectangle<int> (260, 680, 66, 14), "MIDI OUT", 10.5f);
    Ui::drawLed (g, ledIn, inLit, 3.8f);
    Ui::drawLed (g, ledOut, outLit, 3.8f);
    drawCaption (g, Rectangle<int> (978, 680, 86, 14), "ZOOM", 10.5f);

    if (learnMode)
    {
        g.setFont (Ui::font (11.0f, Weight::Regular));
        g.setColour (Ui::black);
        g.drawFittedText ("MIDI LEARN: click a control, then move a knob or fader on your MIDI controller.\nRight-click a control to remove its assignment.",
                          Rectangle<int> (640, 684, 320, 40), Justification::centredLeft, 2);
    }

    if (logo != nullptr)
        logo->drawWithin (g, logoArea, RectanglePlacement::centred, 1.0f);
    drawBrand (g, brandArea);
}

//==============================================================================
//  Preseti
//==============================================================================
void MainView::updatePresetDisplay()
{
    auto& pm = proc.presets;
    const int idx = pm.getCurrentIndex();
    const String tag = pm.isUserPreset (idx) ? String ("USER PRESET")
                                             : "FACTORY  " + String (idx + 1).paddedLeft ('0', 2) + " / " + String (PresetManager::kNumFactory);
    presetDisplay.setInfo (pm.getName (idx), tag, pm.isModified());
    renameBtn.setEnabled (pm.isUserPreset (idx));
    deleteBtn.setEnabled (pm.isUserPreset (idx));
    lastPresetVersion = pm.getVersion();
}

void MainView::stepPreset (int delta)
{
    const int n = proc.presets.getNumPresets();
    proc.loadPresetFromUI ((proc.presets.getCurrentIndex() + delta + n) % n);
}

void MainView::showPresetMenu()
{
    auto& pm = proc.presets;
    const int cur = pm.getCurrentIndex();

    PopupMenu m;
    m.setLookAndFeel (&getLookAndFeel());
    m.addSectionHeader ("FACTORY PRESETS");
    for (int i = 0; i < PresetManager::kNumFactory; ++i)
        m.addItem (i + 1, String (i + 1).paddedLeft ('0', 2) + "   " + pm.getName (i), true, i == cur);
    m.addSectionHeader ("USER PRESETS");
    if (pm.getNumUser() == 0)
        m.addItem (9999, "(none yet - use SAVE AS)", false);
    for (int i = PresetManager::kNumFactory; i < pm.getNumPresets(); ++i)
        m.addItem (i + 1, pm.getName (i), true, i == cur);
    m.addSeparator();
    m.addItem (12001, "Save", pm.isUserPreset (cur));
    m.addItem (12002, "Save As...");
    m.addItem (12003, "Rename...", pm.isUserPreset (cur));
    m.addItem (12004, "Delete", pm.isUserPreset (cur));
    m.addSeparator();
    m.addItem (12005, "Show preset folder");

    SafePointer<MainView> safe (this);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (&presetDisplay).withMinimumWidth (presetDisplay.getWidth()),
                     [safe] (int r)
                     {
                         if (safe == nullptr || r == 0) return;
                         if (r <= 10000)      safe->proc.loadPresetFromUI (r - 1);
                         else if (r == 12001) safe->savePreset();
                         else if (r == 12002) safe->saveAsDialog (false);
                         else if (r == 12003) safe->saveAsDialog (true);
                         else if (r == 12004) safe->deletePresetDialog();
                         else if (r == 12005)
                         {
                             auto dir = PresetManager::getUserFolder();
                             dir.createDirectory();
                             dir.startAsProcess();
                         }
                     });
}

void MainView::savePreset()
{
    auto& pm = proc.presets;
    if (pm.isUserPreset (pm.getCurrentIndex())) pm.save();
    else                                       saveAsDialog (false);   // fabricki preset se ne prepisuje
}

void MainView::saveAsDialog (bool renameMode)
{
    auto& pm = proc.presets;
    const int idx = pm.getCurrentIndex();
    if (renameMode && ! pm.isUserPreset (idx)) return;

    auto* w = new AlertWindow (renameMode ? "Rename preset" : "Save preset as", "Preset name:", MessageBoxIconType::NoIcon, this);
    w->setLookAndFeel (&getLookAndFeel());
    w->addTextEditor ("name", renameMode || pm.isUserPreset (idx) ? pm.getName (idx) : pm.getName (idx) + " (my)", {});
    w->addButton (renameMode ? "Rename" : "Save", 1, KeyPress (KeyPress::returnKey));
    w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));

    SafePointer<MainView> safe (this);
    w->enterModalState (true, ModalCallbackFunction::create ([safe, w, renameMode, idx] (int result)
    {
        if (result != 1 || safe == nullptr) return;
        const auto name = w->getTextEditorContents ("name").trim();
        if (name.isEmpty()) return;
        auto& presets = safe->proc.presets;

        auto fail = [safe] (const String& msg)
        {
            AlertWindow::showAsync (MessageBoxOptions().withIconType (MessageBoxIconType::WarningIcon)
                                        .withTitle ("VRIJEME").withMessage (msg).withButton ("OK")
                                        .withAssociatedComponent (safe.getComponent()), nullptr);
        };

        if (renameMode)
        {
            if (! presets.rename (idx, name))
                fail ("Could not rename the preset (the name may already exist).");
            return;
        }

        if (presets.userPresetExists (name))
        {
            AlertWindow::showAsync (MessageBoxOptions().withIconType (MessageBoxIconType::QuestionIcon)
                                        .withTitle ("Overwrite preset?")
                                        .withMessage ("A user preset named \"" + name + "\" already exists. Overwrite it?")
                                        .withButton ("Overwrite").withButton ("Cancel")
                                        .withAssociatedComponent (safe.getComponent()),
                                    [safe, name, fail] (int r)
                                    {
                                        if (r == 1 && safe != nullptr && ! safe->proc.presets.saveAs (name))
                                            fail ("The preset could not be saved:\n" + PresetManager::getUserFolder().getFullPathName());
                                    });
            return;
        }

        if (! presets.saveAs (name))
            fail ("The preset could not be saved:\n" + PresetManager::getUserFolder().getFullPathName());
    }), true);
}

void MainView::deletePresetDialog()
{
    const int idx = proc.presets.getCurrentIndex();
    if (! proc.presets.isUserPreset (idx)) return;

    SafePointer<MainView> safe (this);
    AlertWindow::showAsync (MessageBoxOptions().withIconType (MessageBoxIconType::QuestionIcon)
                                .withTitle ("Delete preset")
                                .withMessage ("Delete the user preset \"" + proc.presets.getName (idx) + "\"?")
                                .withButton ("Delete").withButton ("Cancel")
                                .withAssociatedComponent (this),
                            [safe, idx] (int result)
                            {
                                if (result == 1 && safe != nullptr)
                                    safe->proc.presets.remove (idx);
                            });
}

void MainView::showZoom (float scale)
{
    const int pct = roundToInt (scale * 100.0f);
    if (pct == 50 || pct == 75 || pct == 100 || pct == 125 || pct == 150)
        zoomBox.setSelectedId (pct, dontSendNotification);
    else
        zoomBox.setText (String (pct) + " %", dontSendNotification);
}

void MainView::updateSyncVisibility()
{
    const bool syncOn = proc.apvts.getRawParameterValue (ParamIDs::sync)->load() > 0.5f;
    stopTime.setVisible (! syncOn);
    stopDiv.setVisible (syncOn);
    length.setVisible (! syncOn);
    lengthDiv.setVisible (syncOn);
    lastSync = syncOn;
    repaint();
}

//==============================================================================
void MainView::timerCallback()
{
    const bool blink = ((++blinkCounter / 8) % 2) == 0;
    const int learning = proc.getMidiLearnIndex();
    bool dirty = false;
    for (auto& [comp, target] : learnTargets)
    {
        const bool hl = learning == target->paramIndex && blink;
        if (hl != target->learnHighlight)
        {
            target->learnHighlight = hl;
            comp->repaint();
            dirty = true;
        }
    }

    const bool lm = proc.learnModeUI.load();
    if (lm != lastLearnMode || (lm && dirty))
    {
        lastLearnMode = lm;
        learnSw.setPosition (lm ? 1 : 0);
        repaint();
    }

    const bool syncOn = proc.apvts.getRawParameterValue (ParamIDs::sync)->load() > 0.5f;
    if (syncOn != lastSync) updateSyncVisibility();

    const bool mod = proc.presets.isModified();
    if (proc.presets.getVersion() != lastPresetVersion || mod != lastModified)
    {
        lastModified = mod;
        updatePresetDisplay();
    }

    const auto ledArea = [] (Point<float> c) { return Rectangle<float> (26.0f, 26.0f).withCentre (c).toNearestInt(); };
    if (const auto a = proc.getMidiInActivity(); a != lastIn)   { lastIn = a;  inFrames = 4; }
    if (const auto a = proc.getMidiOutActivity(); a != lastOut) { lastOut = a; outFrames = 4; }
    const bool nIn = inFrames > 0, nOut = outFrames > 0;
    if (inFrames > 0) --inFrames;
    if (outFrames > 0) --outFrames;
    if (nIn != inLit)   { inLit = nIn;   repaint (ledArea (ledIn)); }
    if (nOut != outLit) { outLit = nOut; repaint (ledArea (ledOut)); }

    const bool wasFlashing = retrigBtn.isLedOn();
    retrigBtn.tickFlash();
    if (wasFlashing)
        repaint (retrigBtn.getX() - 10, retrigBtn.getY() - 26, retrigBtn.getWidth() + 20, 26);

    const float ph = proc.getPlayPhase(), tape = proc.getTapeSpeed();
    const double bpm = proc.getHostBpm();
    if (std::abs (ph - lastPhase) > 0.0005f || std::abs (tape - lastTape) > 0.001f || bpm != lastBpm)
    {
        lastPhase = ph; lastTape = tape;
        if (bpm != lastBpm) { lastBpm = bpm; repaint (bpmArea.toNearestInt()); }
        repaint (timelineArea.toNearestInt());
    }
}

//==============================================================================
//  Editor (skaliranje 50 % .. 150 %)
//==============================================================================
VrijemeEditor::VrijemeEditor (VrijemeProcessor& p)
    : AudioProcessorEditor (&p), proc (p), view (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (view);
    view.onZoomChosen = [this] (float s) { setScale (s); };

    setResizable (true, true);
    setResizeLimits (MainView::baseW / 2, MainView::baseH / 2, MainView::baseW * 3 / 2, MainView::baseH * 3 / 2);
    getConstrainer()->setFixedAspectRatio ((double) MainView::baseW / (double) MainView::baseH);

    const float s = jlimit (0.5f, 1.5f, proc.editorScale.load());
    setSize (roundToInt (MainView::baseW * s), roundToInt (MainView::baseH * s));
}

VrijemeEditor::~VrijemeEditor()
{
    setLookAndFeel (nullptr);
}

void VrijemeEditor::setScale (float scale)
{
    scale = jlimit (0.5f, 1.5f, scale);
    setSize (roundToInt (MainView::baseW * scale), roundToInt (MainView::baseH * scale));
}

void VrijemeEditor::resized()
{
    const float s = jlimit (0.5f, 1.5f, (float) getWidth() / (float) MainView::baseW);
    view.setTransform (AffineTransform::scale (s));
    view.setBounds (0, 0, MainView::baseW, MainView::baseH);
    proc.editorScale = s;
    view.showZoom (s);
}
