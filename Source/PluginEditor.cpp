#include "PluginEditor.h"

#include "BinaryData.h"

using namespace juce;

//==============================================================================
//  MIDI learn meni (desni klik na bilo koju kontrolu)
//==============================================================================
void MidiLearnTarget::showMidiMenu (Component* owner)
{
    const int cc = proc.getMidiCC (paramIndex);
    const bool learning = proc.getMidiLearnIndex() == paramIndex;

    PopupMenu m;
    m.setLookAndFeel (&owner->getLookAndFeel());
    m.addSectionHeader (cc >= 0 ? "MIDI: CC " + String (cc) : Pedal::utf8 ("MIDI: nije mapirano"));
    m.addItem (1, learning ? Pedal::utf8 ("Otkaži MIDI Learn") : String ("MIDI Learn"));
    m.addItem (2, Pedal::utf8 ("Ukloni MIDI mapiranje"), cc >= 0);
    m.addSeparator();
    m.addItem (3, Pedal::utf8 ("Ukloni sva MIDI mapiranja"));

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
PedalKnob::PedalKnob (VrijemeProcessor& p, const char* paramID, bool bipolar, double centre)
    : Slider (RotaryHorizontalVerticalDrag, NoTextBox),
      MidiLearnTarget (p, p.indexOfParam (paramID))
{
    setRotaryParameters (MathConstants<float>::pi * 1.22f, MathConstants<float>::pi * 2.78f, true);
    if (bipolar)
        getProperties().set ("bipolarCentre", centre);

    attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (p.apvts, paramID, *this);

    if (auto* prm = p.apvts.getParameter (paramID))
    {
        setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
        label = prm->getName (32).toUpperCase();
    }

    setMouseDragSensitivity (240);
    setVelocityBasedMode (false);
}

void PedalKnob::mouseDown (const MouseEvent& e)
{
    if (e.mods.isPopupMenu()) { showMidiMenu (this); return; }
    Slider::mouseDown (e);
}

void PedalKnob::mouseDrag (const MouseEvent& e)
{
    if (! e.mods.isPopupMenu()) Slider::mouseDrag (e);
}

void PedalKnob::mouseUp (const MouseEvent& e)
{
    if (! e.mods.isPopupMenu()) Slider::mouseUp (e);
}

void PedalKnob::paint (Graphics& g)
{
    Slider::paint (g);

    if (learnHighlight)
    {
        g.setColour (Pedal::white);
        g.drawEllipse (getLocalBounds().toFloat().reduced (1.5f), 2.0f);
    }
}

//==============================================================================
//  Nozni prekidac
//==============================================================================
Footswitch::Footswitch (VrijemeProcessor& p, const char* paramID)
    : Button (paramID), MidiLearnTarget (p, p.indexOfParam (paramID))
{
    setClickingTogglesState (true);
    attachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, paramID, *this);
    setMouseCursor (MouseCursor::PointingHandCursor);
}

void Footswitch::mouseDown (const MouseEvent& e)
{
    if (e.mods.isPopupMenu()) { showMidiMenu (this); return; }
    Button::mouseDown (e);
}

void Footswitch::paintButton (Graphics& g, bool highlighted, bool down)
{
    const auto b = getLocalBounds().toFloat().reduced (4.0f);
    const auto c = b.getCentre();
    const float r = jmin (b.getWidth(), b.getHeight()) * 0.5f;

    // meka senka na kucistu
    g.setGradientFill (ColourGradient (Colours::black.withAlpha (0.45f), c.x, c.y + 4.0f,
                                       Colours::black.withAlpha (0.0f), c.x + r * 1.05f, c.y + 4.0f, true));
    g.fillEllipse (c.x - r * 1.05f, c.y - r * 1.05f + 4.0f, r * 2.1f, r * 2.1f);

    // spoljni prsten (brusen metal) sa nazubljenom ivicom
    g.setGradientFill (ColourGradient (Colour (0xffe9ecec), c.x, c.y - r, Colour (0xff4b5152), c.x, c.y + r, false));
    g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
    g.setColour (Colours::black.withAlpha (0.18f));
    for (int i = 0; i < 48; ++i)
    {
        const float a = (float) i * MathConstants<float>::twoPi / 48.0f;
        const auto p1 = c.getPointOnCircumference (r * 0.88f, a);
        const auto p2 = c.getPointOnCircumference (r * 0.99f, a);
        g.drawLine (p1.x, p1.y, p2.x, p2.y, 1.2f);
    }
    g.setColour (Colours::black.withAlpha (0.55f));
    g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 1.0f);

    // udubljenje
    const float wr = r * 0.84f;
    g.setGradientFill (ColourGradient (Colour (0xff23292a), c.x, c.y - wr, Colour (0xff8c9293), c.x, c.y + wr, false));
    g.fillEllipse (c.x - wr, c.y - wr, wr * 2.0f, wr * 2.0f);

    // hromirana kapica (pritisnuta = spustena, tamnija)
    const float dr = r * (down ? 0.70f : 0.73f);
    const float dy = down ? 1.2f : -0.5f;
    const Point<float> dc (c.x, c.y + dy);
    g.setGradientFill (ColourGradient (Colour (down ? 0xffd9dddd : 0xffffffff), dc.x - dr * 0.35f, dc.y - dr * 0.45f,
                                       Colour (down ? 0xff5b6162 : 0xff7d8485), dc.x + dr * 0.9f, dc.y + dr * 0.9f, true));
    g.fillEllipse (dc.x - dr, dc.y - dr, dr * 2.0f, dr * 2.0f);

    // koncentricni prstenovi (tokareni metal)
    for (int i = 1; i <= 4; ++i)
    {
        const float rr = dr * (0.25f + 0.17f * (float) i);
        g.setColour (Colours::black.withAlpha (0.06f));
        g.drawEllipse (dc.x - rr, dc.y - rr, rr * 2.0f, rr * 2.0f, 0.8f);
    }

    // odsjaji
    g.setColour (Colours::white.withAlpha (highlighted ? 0.75f : 0.55f));
    Path arc;
    arc.addCentredArc (dc.x, dc.y, dr * 0.78f, dr * 0.78f, 0.0f, -2.1f, -0.6f, true);
    g.strokePath (arc, PathStrokeType (2.0f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (Colours::black.withAlpha (0.45f));
    g.drawEllipse (dc.x - dr, dc.y - dr, dr * 2.0f, dr * 2.0f, 1.0f);

    if (learnHighlight)
    {
        g.setColour (Pedal::white);
        g.drawEllipse (b.expanded (1.0f), 2.0f);
    }
}

//==============================================================================
//  Preklopnik (2/3 polozaja)
//==============================================================================
LeverSwitch::LeverSwitch (VrijemeProcessor& p, const char* paramID, StringArray positionLabels)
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

void LeverSwitch::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    const auto labelRow = b.removeFromTop (16.0f);
    const auto track = b.reduced (6.0f, 6.0f);
    const int n = labels.size();
    const float seg = track.getWidth() / (float) n;
    const float rad = track.getHeight() * 0.5f;

    g.setFont (Pedal::font (12.5f));
    for (int i = 0; i < n; ++i)
    {
        g.setColour (Pedal::white.withAlpha (i == position ? 1.0f : 0.45f));
        g.drawText (labels[i], Rectangle<float> (track.getX() + seg * (float) i, labelRow.getY(), seg, labelRow.getHeight()),
                    Justification::centred, false);
    }

    // udubljena staza
    g.setColour (Colours::white.withAlpha (0.18f));
    g.fillRoundedRectangle (track.translated (0.0f, 1.0f), rad);
    g.setGradientFill (ColourGradient (Colour (0xff030505), track.getX(), track.getY(),
                                       Colour (0xff1d2526), track.getX(), track.getBottom(), false));
    g.fillRoundedRectangle (track, rad);

    // tacke polozaja
    for (int i = 0; i < n; ++i)
    {
        const float x = track.getX() + seg * ((float) i + 0.5f);
        g.setColour (Colours::white.withAlpha (0.25f));
        g.fillEllipse (x - 1.5f, track.getCentreY() - 1.5f, 3.0f, 3.0f);
    }

    // hromirani klizac sa zljebovima
    const float tw = jmin (seg - 6.0f, track.getHeight() * 1.9f);
    const auto thumb = Rectangle<float> (tw, track.getHeight() - 4.0f)
                           .withCentre ({ track.getX() + seg * ((float) position + 0.5f), track.getCentreY() });
    g.setColour (Colours::black.withAlpha (0.45f));
    g.fillRoundedRectangle (thumb.translated (0.0f, 2.0f), thumb.getHeight() * 0.5f);
    g.setGradientFill (ColourGradient (Colour (0xfffcfcfc), thumb.getX(), thumb.getY(),
                                       Colour (0xff8a9091), thumb.getX(), thumb.getBottom(), false));
    g.fillRoundedRectangle (thumb, thumb.getHeight() * 0.5f);
    g.setColour (Colours::black.withAlpha (0.22f));
    for (int i = -1; i <= 1; ++i)
    {
        const float x = thumb.getCentreX() + (float) i * 4.0f;
        g.drawLine (x, thumb.getY() + 3.5f, x, thumb.getBottom() - 3.5f, 1.0f);
    }
    g.setColour (Colours::black.withAlpha (0.5f));
    g.drawRoundedRectangle (thumb, thumb.getHeight() * 0.5f, 0.8f);

    if (learnHighlight)
    {
        g.setColour (Pedal::white);
        g.drawRoundedRectangle (track.expanded (2.0f), rad + 2.0f, 1.6f);
    }
}

void LeverSwitch::mouseDown (const MouseEvent& e)
{
    if (e.mods.isPopupMenu()) { showMidiMenu (this); return; }

    const int n = labels.size();
    int idx = jlimit (0, n - 1, (int) ((float) e.x / ((float) getWidth() / (float) n)));
    if (n == 2 && idx == position) idx = 1 - position;   // klik na 2-pol. prekidac uvijek preklapa
    attachment->setValueAsCompleteGesture ((float) idx);
}

//==============================================================================
//  Editor
//==============================================================================
VrijemeEditor::VrijemeEditor (VrijemeProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      speed  (p, ParamIDs::speed,  true, 0.0),
      pitch  (p, ParamIDs::pitch,  true, 0.0),
      time   (p, ParamIDs::time,   true, 1.0),
      length (p, ParamIDs::length, false),
      random (p, ParamIDs::random, false),
      blend  (p, ParamIDs::blend,  false),
      direction (p, ParamIDs::direction, { "FWD", "ALT", "REV" }),
      killDry   (p, ParamIDs::killDry,   { "DRY", "KILL" }),
      bypassSwitch (p, ParamIDs::bypass),
      holdSwitch   (p, ParamIDs::hold)
{
    setLookAndFeel (&lnf);

    for (auto* k : { &speed, &pitch, &time, &length, &random, &blend })
    {
        addAndMakeVisible (k);
        k->setPopupDisplayEnabled (true, true, this);
        learnTargets.push_back ({ k, k });
    }
    for (auto* l : { &direction, &killDry })
    {
        addAndMakeVisible (l);
        learnTargets.push_back ({ l, l });
    }
    for (auto* f : { &bypassSwitch, &holdSwitch })
    {
        addAndMakeVisible (f);
        learnTargets.push_back ({ f, f });
    }

    const auto tip = Pedal::utf8 ("Desni klik: MIDI Learn");
    for (auto& t : learnTargets)
        if (auto* tc = dynamic_cast<SettableTooltipClient*> (t.first))
            tc->setTooltip (tip);

#if VRIJEME_HAS_LOGO
    for (int i = 0; i < BinaryData::namedResourceListSize && logo == nullptr; ++i)
    {
        if (! String (BinaryData::originalFilenames[i]).startsWith ("logo.")) continue;
        int size = 0;
        if (const char* data = BinaryData::getNamedResource (BinaryData::namedResourceList[i], size))
            logo = Drawable::createFromImageData (data, (size_t) size);
    }
#endif

    setSize (W, H);
    startTimerHz (20);
}

VrijemeEditor::~VrijemeEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void VrijemeEditor::resized()
{
    const int knob = 96;
    const int xs[] = { 105, 220, 335 };
    PedalKnob* row1[] = { &speed, &pitch, &time };
    PedalKnob* row2[] = { &length, &random, &blend };
    for (int i = 0; i < 3; ++i)
    {
        row1[i]->setBounds (Rectangle<int> (knob, knob).withCentre ({ xs[i], 192 }));
        row2[i]->setBounds (Rectangle<int> (knob, knob).withCentre ({ xs[i], 320 }));
    }

    direction.setBounds (Rectangle<int> (132, 44).withCentre ({ 150, 422 }));
    killDry.setBounds   (Rectangle<int> (92, 44).withCentre ({ 310, 422 }));

    ledBypass = { 125.0f, 486.0f };
    ledMidi   = { 220.0f, 486.0f };
    ledHold   = { 315.0f, 486.0f };

    bypassSwitch.setBounds (Rectangle<int> (82, 82).withCentre ({ 125, 546 }));
    holdSwitch.setBounds   (Rectangle<int> (82, 82).withCentre ({ 315, 546 }));

    logoArea  = { 150.0f, 612.0f, 140.0f, 96.0f };
    brandArea = { 100.0f, 710.0f, 240.0f, 30.0f };
}

//==============================================================================
void VrijemeEditor::drawScrew (Graphics& g, Point<float> c, float angle) const
{
    const float r = 7.0f;
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillEllipse (c.x - r + 0.5f, c.y - r + 1.5f, r * 2.0f, r * 2.0f);
    g.setGradientFill (ColourGradient (Colour (0xffe4e4e4), c.x - r, c.y - r, Colour (0xff6c6c6c), c.x + r, c.y + r, false));
    g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
    g.setColour (Colour (0xff3a3a3a));
    const auto a = c.getPointOnCircumference (r * 0.7f, angle);
    const auto b = c.getPointOnCircumference (r * 0.7f, angle + MathConstants<float>::pi);
    g.drawLine (a.x, a.y, b.x, b.y, 1.6f);
}

void VrijemeEditor::drawLed (Graphics& g, Point<float> c, bool on) const
{
    const float r = 5.5f;
    if (on)
    {
        g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.55f), c.x, c.y,
                                           Colours::white.withAlpha (0.0f), c.x + r * 3.2f, c.y, true));
        g.fillEllipse (c.x - r * 3.2f, c.y - r * 3.2f, r * 6.4f, r * 6.4f);
        g.setGradientFill (ColourGradient (Colour (0xffffffff), c.x - 1.5f, c.y - 1.5f, Colour (0xffc9e9ea), c.x + r, c.y + r, true));
    }
    else
    {
        g.setGradientFill (ColourGradient (Colour (0xff3b4647), c.x - 1.5f, c.y - 1.5f, Colour (0xff0c1011), c.x + r, c.y + r, true));
    }
    g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
    g.setColour (Colours::black.withAlpha (0.7f));
    g.drawEllipse (c.x - r - 1.0f, c.y - r - 1.0f, r * 2.0f + 2.0f, r * 2.0f + 2.0f, 1.5f);
}

void VrijemeEditor::drawLogo (Graphics& g, Rectangle<float> area) const
{
    if (logo != nullptr)
    {
        logo->drawWithin (g, area, RectanglePlacement::centred, 1.0f);
        return;
    }

    // Privremeni logo (kocka = "3") dok se ne ubaci Resources/logo.png ili logo.svg
    const auto c = area.getCentre();
    const float s = area.getHeight() * 0.46f;
    const float k = 0.866f * s;
    const Point<float> top (c.x, c.y - s), ur (c.x + k, c.y - s * 0.5f), lr (c.x + k, c.y + s * 0.5f),
                       bot (c.x, c.y + s), ll (c.x - k, c.y + s * 0.5f), ul (c.x - k, c.y - s * 0.5f), mid = c;

    auto face = [&g] (std::initializer_list<Point<float>> pts, Colour col)
    {
        Path p;
        bool first = true;
        for (auto pt : pts) { if (first) p.startNewSubPath (pt); else p.lineTo (pt); first = false; }
        p.closeSubPath();
        g.setColour (col);
        g.fillPath (p);
        g.setColour (Colours::black.withAlpha (0.55f));
        g.strokePath (p, PathStrokeType (1.2f, PathStrokeType::curved));
    };
    face ({ top, ur, mid, ul }, Pedal::white);
    face ({ ul, mid, bot, ll }, Colour (0xff1a1a1a));
    face ({ mid, ur, lr, bot }, Colour (0xff000000));
}

void VrijemeEditor::drawBrand (Graphics& g, Rectangle<float> area) const
{
    const String main ("fiftyONE"), cube ("3");
    const auto fMain = Pedal::font (22.0f, true);
    const auto fCube = Pedal::font (14.0f, true, 0.0f);

    const float wMain = GlyphArrangement::getStringWidth (fMain, main);
    const float wCube = GlyphArrangement::getStringWidth (fCube, cube);
    const float x0 = area.getCentreX() - (wMain + wCube + 1.0f) * 0.5f;

    g.setFont (fMain);
    g.setColour (Pedal::white);
    g.drawText (main, Rectangle<float> (x0, area.getY(), wMain + 4.0f, area.getHeight()), Justification::centredLeft, false);

    g.setFont (fCube);                       // eksponent ³ (kub) - bakarni
    g.setColour (Pedal::copper);
    g.drawText (cube, Rectangle<float> (x0 + wMain + 1.0f, area.getY() - 7.0f, wCube + 4.0f, area.getHeight()),
                Justification::centredLeft, false);
}

//==============================================================================
void VrijemeEditor::paint (Graphics& g)
{
    g.fillAll (Colour (0xff0c1112));

    const auto body = getLocalBounds().toFloat().reduced (10.0f);
    const float corner = 30.0f;

    // senka i kuciste pedale
    g.setColour (Colours::black.withAlpha (0.55f));
    g.fillRoundedRectangle (body.translated (0.0f, 4.0f), corner);

    ColourGradient grad (Pedal::teal.brighter (0.20f), body.getX(), body.getY(),
                         Pedal::teal.darker (0.30f), body.getX(), body.getBottom(), false);
    grad.addColour (0.45, Pedal::teal);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (body, corner);

    // blagi metalik odsjaj s lijeve strane
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.07f), body.getX(), body.getY(),
                                       Colours::white.withAlpha (0.0f), body.getX() + body.getWidth() * 0.5f, body.getY(), false));
    g.fillRoundedRectangle (body, corner);

    g.setColour (Pedal::tealDeep.darker (0.45f));
    g.drawRoundedRectangle (body, corner, 2.0f);
    g.setColour (Colours::white.withAlpha (0.13f));
    g.drawRoundedRectangle (body.reduced (3.0f), corner - 3.0f, 1.0f);

    drawScrew (g, { body.getX() + 22.0f,     body.getY() + 22.0f },      0.6f);
    drawScrew (g, { body.getRight() - 22.0f, body.getY() + 22.0f },      2.1f);
    drawScrew (g, { body.getX() + 22.0f,     body.getBottom() - 22.0f }, 1.2f);
    drawScrew (g, { body.getRight() - 22.0f, body.getBottom() - 22.0f }, 2.7f);

    // ---- naziv na vrhu
    const auto title = Pedal::utf8 ("VRIJEME\xe2\x80\xa6");
    const Rectangle<float> titleArea (0.0f, 42.0f, (float) W, 64.0f);
    g.setFont (Pedal::font (49.0f, true, -0.05f));
    g.setColour (Colours::black.withAlpha (0.28f));
    g.drawText (title, titleArea.translated (0.0f, 2.5f), Justification::centred, false);
    g.setColour (Pedal::white);
    g.drawText (title, titleArea, Justification::centred, false);

    g.setColour (Pedal::white);
    g.fillRoundedRectangle ((float) W * 0.5f - 70.0f, 113.0f, 140.0f, 2.0f, 1.0f);

    // ---- nazivi parametara (bakar)
    g.setFont (Pedal::font (14.5f));
    g.setColour (Pedal::white);
    for (auto* k : { &speed, &pitch, &time, &length, &random, &blend })
    {
        const auto kb = k->getBounds().toFloat();
        g.drawText (k->label, Rectangle<float> (kb.getX() - 15.0f, kb.getBottom() - 4.0f, kb.getWidth() + 30.0f, 18.0f),
                    Justification::centred, false);
    }

    g.setFont (Pedal::font (12.5f));
    auto under = [&g] (Component& c, const String& text)
    {
        const auto b = c.getBounds().toFloat();
        g.drawText (text, Rectangle<float> (b.getX() - 20.0f, b.getBottom() - 1.0f, b.getWidth() + 40.0f, 16.0f), Justification::centred, false);
    };
    under (direction, "DIRECTION");
    under (killDry,   "MIX MODE");

    // ---- LED-ovi
    const bool isBypassed = proc.apvts.getRawParameterValue (ParamIDs::bypass)->load() > 0.5f;
    const bool isHold     = proc.apvts.getRawParameterValue (ParamIDs::hold)->load() > 0.5f;
    drawLed (g, ledBypass, ! isBypassed);
    drawLed (g, ledHold, isHold);
    drawLed (g, ledMidi, midiLit);

    g.setFont (Pedal::font (11.0f));
    g.setColour (Pedal::white.withAlpha (0.85f));
    g.drawText ("MIDI", Rectangle<float> (ledMidi.x - 30.0f, ledMidi.y + 9.0f, 60.0f, 14.0f), Justification::centred, false);

    g.setFont (Pedal::font (14.5f));
    g.setColour (Pedal::white);
    under (bypassSwitch, "BYPASS");
    under (holdSwitch,   "HOLD");

    // ---- logo + fiftyONE³ na dnu
    drawLogo (g, logoArea);
    drawBrand (g, brandArea);
}

//==============================================================================
void VrijemeEditor::timerCallback()
{
    blink = ((++blinkCounter / 5) % 2) == 0;
    const int learning = proc.getMidiLearnIndex();

    for (auto& [comp, target] : learnTargets)
    {
        const bool hl = learning == target->paramIndex && blink;
        if (hl != target->learnHighlight)
        {
            target->learnHighlight = hl;
            comp->repaint();
        }
    }

    const auto ledArea = [] (Point<float> c) { return Rectangle<float> (40.0f, 40.0f).withCentre (c).toNearestInt(); };

    const bool byp  = proc.apvts.getRawParameterValue (ParamIDs::bypass)->load() > 0.5f;
    const bool hold = proc.apvts.getRawParameterValue (ParamIDs::hold)->load() > 0.5f;
    if (byp != lastBypass)  { lastBypass = byp;  repaint (ledArea (ledBypass)); }
    if (hold != lastHold)   { lastHold = hold;   repaint (ledArea (ledHold)); }

    const auto act = proc.getMidiActivity();
    if (act != lastMidiActivity) { lastMidiActivity = act; midiHoldFrames = 3; }
    const bool lit = midiHoldFrames > 0;
    if (midiHoldFrames > 0) --midiHoldFrames;
    if (lit != midiLit) { midiLit = lit; repaint (ledArea (ledMidi)); }
}
