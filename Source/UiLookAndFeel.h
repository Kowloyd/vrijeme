/*
    VRIJEME…  —  vizuelni identitet
    Petrol (light) #526C82 kao dominantna boja, crna, tamni grafit, aluminijumski detalji,
    diskretne linije boje kasmira. Montserrat (Regular / SemiBold / ExtraBold), ugradjen.
*/
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "BinaryData.h"

namespace Ui
{
    // ---------------- paleta ----------------
    inline const juce::Colour petrol      { 0xff526c82 };
    inline const juce::Colour petrolDark  { 0xff3e5366 };
    inline const juce::Colour petrolDeep  { 0xff2b3b49 };
    inline const juce::Colour graphite    { 0xff1d2125 };
    inline const juce::Colour black       { 0xff0a0b0c };
    inline const juce::Colour cashmere    { 0xffd6c3a8 };
    inline const juce::Colour aluLight    { 0xffe6e9ec };
    inline const juce::Colour aluMid      { 0xffaab0b6 };
    inline const juce::Colour aluDark     { 0xff5d646b };
    inline const juce::Colour ledOn       { 0xfff3e6cf };   // toplo bijelo
    inline const juce::Colour copper      { 0xffc8783c };   // samo eksponent ³ u fiftyONE³

    inline juce::String utf8 (const char* s) { return juce::String::fromUTF8 (s); }

    // ---------------- fontovi ----------------
    enum class Weight { Regular, SemiBold, ExtraBold };

    inline juce::Typeface::Ptr loadEmbedded (const char* originalFilename)
    {
        for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
            if (juce::String (BinaryData::originalFilenames[i]) == originalFilename)
            {
                int size = 0;
                if (const char* data = BinaryData::getNamedResource (BinaryData::namedResourceList[i], size))
                    return juce::Typeface::createSystemTypefaceFor (data, (size_t) size);
            }
        return {};
    }

    inline juce::Typeface::Ptr typeface (Weight w)
    {
        static juce::Typeface::Ptr reg  = loadEmbedded ("Montserrat-Regular.ttf");
        static juce::Typeface::Ptr semi = loadEmbedded ("Montserrat-SemiBold.ttf");
        static juce::Typeface::Ptr xb   = loadEmbedded ("Montserrat-ExtraBold.ttf");
        return w == Weight::Regular ? reg : w == Weight::SemiBold ? semi : xb;
    }

    inline juce::Font font (float height, Weight w = Weight::SemiBold, float kerning = 0.0f)
    {
        if (auto tf = typeface (w))
            return juce::Font (juce::FontOptions (tf).withHeight (height).withKerningFactor (kerning));
        return juce::Font (juce::FontOptions (height, w == Weight::Regular ? juce::Font::plain : juce::Font::bold)
                               .withKerningFactor (kerning));
    }

    // ---------------- zajednicki crtezi ----------------
    /** Crni "stakleni" displej u grafitnom okviru. */
    inline void drawDisplay (juce::Graphics& g, juce::Rectangle<float> r, float radius = 6.0f)
    {
        g.setColour (juce::Colours::white.withAlpha (0.10f));                       // svjetlija donja ivica (udubljenje)
        g.fillRoundedRectangle (r.translated (0.0f, 1.0f), radius);
        g.setColour (graphite);
        g.fillRoundedRectangle (r, radius);
        auto inner = r.reduced (2.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff050607), inner.getX(), inner.getY(),
                                                 juce::Colour (0xff15191c), inner.getX(), inner.getBottom(), false));
        g.fillRoundedRectangle (inner, radius - 1.5f);
        g.setColour (juce::Colours::white.withAlpha (0.04f));                       // odsjaj stakla
        g.fillRoundedRectangle (inner.withHeight (inner.getHeight() * 0.45f), radius - 1.5f);
    }

    /** Ugravirana linija: tamni petrol + kasmir odsjaj. */
    inline void drawRule (juce::Graphics& g, float x1, float y1, float x2, float y2)
    {
        g.setColour (petrolDeep.withAlpha (0.9f));
        g.drawLine (x1, y1, x2, y2, 1.0f);
        g.setColour (cashmere.withAlpha (0.55f));
        if (y1 == y2) g.drawLine (x1, y1 + 1.0f, x2, y2 + 1.0f, 1.0f);
        else          g.drawLine (x1 + 1.0f, y1, x2 + 1.0f, y2, 1.0f);
    }

    inline void drawLed (juce::Graphics& g, juce::Point<float> c, bool on, float r = 4.5f)
    {
        if (on)
        {
            g.setGradientFill (juce::ColourGradient (ledOn.withAlpha (0.55f), c.x, c.y,
                                                     ledOn.withAlpha (0.0f), c.x + r * 3.2f, c.y, true));
            g.fillEllipse (c.x - r * 3.2f, c.y - r * 3.2f, r * 6.4f, r * 6.4f);
            g.setGradientFill (juce::ColourGradient (juce::Colours::white, c.x - 1.0f, c.y - 1.0f, ledOn, c.x + r, c.y + r, true));
        }
        else
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3f44), c.x - 1.0f, c.y - 1.0f, juce::Colour (0xff111315), c.x + r, c.y + r, true));
        }
        g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
        g.setColour (black.withAlpha (0.8f));
        g.drawEllipse (c.x - r - 0.8f, c.y - r - 0.8f, r * 2.0f + 1.6f, r * 2.0f + 1.6f, 1.2f);
    }

    //==============================================================================
    class LookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        LookAndFeel()
        {
            if (auto tf = typeface (Weight::SemiBold))
                setDefaultSansSerifTypeface (tf);

            setColour (juce::PopupMenu::backgroundColourId,            graphite);
            setColour (juce::PopupMenu::textColourId,                  aluLight);
            setColour (juce::PopupMenu::headerTextColourId,            cashmere);
            setColour (juce::PopupMenu::highlightedBackgroundColourId, petrol);
            setColour (juce::PopupMenu::highlightedTextColourId,       juce::Colours::white);
            setColour (juce::ComboBox::textColourId,                   cashmere);
            setColour (juce::ComboBox::arrowColourId,                  cashmere);
            setColour (juce::TextEditor::backgroundColourId,           black);
            setColour (juce::TextEditor::textColourId,                 cashmere);
            setColour (juce::TextEditor::highlightColourId,            petrol);
            setColour (juce::TextEditor::outlineColourId,              aluDark);
            setColour (juce::TextEditor::focusedOutlineColourId,       cashmere);
            setColour (juce::CaretComponent::caretColourId,            cashmere);
            setColour (juce::AlertWindow::backgroundColourId,          petrolDark);
            setColour (juce::AlertWindow::textColourId,                juce::Colours::white);
            setColour (juce::AlertWindow::outlineColourId,             cashmere);
            setColour (juce::TextButton::textColourOffId,              black);
        }

        // ---------------- knob: crni, kao na pedali ----------------
        void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                               float startAngle, float endAngle, juce::Slider& s) override
        {
            using namespace juce;
            const auto bounds = Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
            const float R = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
            const auto c = bounds.getCentre();
            const float angle = startAngle + pos * (endAngle - startAngle);
            const bool small = R < 50.0f;

            // skala: crne crtice (duze na krajevima i u sredini)
            const int ticks = small ? 11 : 21;
            for (int i = 0; i < ticks; ++i)
            {
                const float t = (float) i / (float) (ticks - 1);
                const float a = startAngle + t * (endAngle - startAngle);
                const bool major = i == 0 || i == ticks - 1 || i == ticks / 2;
                const auto p1 = c.getPointOnCircumference (R - (major ? 7.0f : 4.5f), a);
                const auto p2 = c.getPointOnCircumference (R - 1.0f, a);
                g.setColour (black.withAlpha (major ? 0.95f : 0.65f));
                g.drawLine (p1.x, p1.y, p2.x, p2.y, major ? 1.8f : 1.1f);
            }

            // tanki kasmir luk vrijednosti (od nule za bipolarne)
            const auto& props = s.getProperties();
            const float from = props.contains ("bipolarCentre")
                ? startAngle + (float) s.valueToProportionOfLength ((double) props["bipolarCentre"]) * (endAngle - startAngle)
                : startAngle;
            const float arcR = R - 10.0f;
            if (std::abs (angle - from) > 0.002f)
            {
                Path arc;
                arc.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, jmin (from, angle), jmax (from, angle), true);
                g.setColour (cashmere);
                g.strokePath (arc, PathStrokeType (small ? 1.6f : 2.0f, PathStrokeType::curved, PathStrokeType::rounded));
            }

            // tijelo knoba
            const float kr = R - (small ? 14.0f : 16.0f);
            g.setColour (black.withAlpha (0.35f));                                     // sjenka
            g.fillEllipse (c.x - kr + 1.0f, c.y - kr + (small ? 3.0f : 5.0f), kr * 2.0f, kr * 2.0f);

            g.setGradientFill (ColourGradient (Colour (0xff2a2d30), c.x, c.y - kr, Colour (0xff030304), c.x, c.y + kr, false));
            g.fillEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f);                  // suknja

            g.setColour (Colours::white.withAlpha (0.05f));                            // fino nazubljenje
            const int teeth = small ? 36 : 60;
            for (int i = 0; i < teeth; ++i)
            {
                const float a = (float) i * MathConstants<float>::twoPi / (float) teeth;
                const auto p1 = c.getPointOnCircumference (kr * 0.84f, a);
                const auto p2 = c.getPointOnCircumference (kr * 0.985f, a);
                g.drawLine (p1.x, p1.y, p2.x, p2.y, 1.0f);
            }

            const float capR = kr * 0.76f;                                             // kapa
            g.setGradientFill (ColourGradient (Colour (0xff34383c), c.x - capR * 0.5f, c.y - capR,
                                               Colour (0xff070809), c.x + capR * 0.4f, c.y + capR, false));
            g.fillEllipse (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f);
            g.setColour (black);
            g.drawEllipse (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f, 1.0f);
            g.setColour (Colours::white.withAlpha (0.06f));
            g.fillEllipse (c.x - capR * 0.6f, c.y - capR * 0.85f, capR * 1.2f, capR * 0.55f);

            // bijeli pokazivac + tacka na suknji
            const auto p1 = c.getPointOnCircumference (capR * 0.25f, angle);
            const auto p2 = c.getPointOnCircumference (capR * 0.92f, angle);
            g.setColour (Colours::white);
            g.drawLine (p1.x, p1.y, p2.x, p2.y, small ? 2.0f : 2.6f);
            const auto dot = c.getPointOnCircumference (kr * 0.92f, angle);
            g.fillEllipse (dot.x - 1.6f, dot.y - 1.6f, 3.2f, 3.2f);
        }

        // ---------------- aluminijumske tipke (SAVE, SAVE AS ...) ----------------
        juce::Font getTextButtonFont (juce::TextButton&, int h) override
        {
            return font (juce::jlimit (10.0f, 13.0f, (float) h * 0.42f), Weight::SemiBold, 0.04f);
        }

        void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
        {
            auto r = b.getLocalBounds().toFloat().reduced (1.0f);
            const bool lit = b.getClickingTogglesState() && b.getToggleState();
            g.setColour (black.withAlpha (0.45f));
            g.fillRoundedRectangle (r.translated (0.0f, 1.5f), 4.0f);
            g.setGradientFill (juce::ColourGradient (down ? aluMid : aluLight, r.getX(), r.getY(),
                                                     down ? aluDark : aluMid, r.getX(), r.getBottom(), false));
            g.fillRoundedRectangle (r, 4.0f);
            g.setColour (juce::Colours::white.withAlpha (over ? 0.6f : 0.35f));
            g.drawLine (r.getX() + 4.0f, r.getY() + 1.0f, r.getRight() - 4.0f, r.getY() + 1.0f, 1.0f);
            g.setColour (black.withAlpha (0.55f));
            g.drawRoundedRectangle (r, 4.0f, 1.0f);
            if (lit)
            {
                g.setColour (black);
                g.fillRoundedRectangle (r.getX() + 6.0f, r.getBottom() - 5.0f, r.getWidth() - 12.0f, 2.0f, 1.0f);
            }
        }

        void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool down) override
        {
            g.setFont (getTextButtonFont (b, b.getHeight()));
            g.setColour (b.isEnabled() ? black : black.withAlpha (0.35f));
            g.drawText (b.getButtonText(), b.getLocalBounds().translated (0, down ? 1 : 0).reduced (3, 0),
                        juce::Justification::centred, false);
        }

        // ---------------- male padajuce liste (MIDI kanal, ZOOM) ----------------
        juce::Font getComboBoxFont (juce::ComboBox&) override  { return font (12.5f, Weight::SemiBold); }

        void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&) override
        {
            drawDisplay (g, juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h), 4.0f);
            const float ax = (float) w - 12.0f, ay = (float) h * 0.5f;
            juce::Path arrow;
            arrow.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
            g.setColour (cashmere);
            g.fillPath (arrow);
        }

        void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
        {
            label.setBounds (6, 1, box.getWidth() - 22, box.getHeight() - 2);
            label.setFont (getComboBoxFont (box));
            label.setJustificationType (juce::Justification::centredLeft);
        }

        // ---------------- meniji i dijalozi ----------------
        juce::Font getPopupMenuFont() override                 { return font (14.0f, Weight::SemiBold); }
        juce::Font getAlertWindowTitleFont() override          { return font (17.0f, Weight::ExtraBold); }
        juce::Font getAlertWindowMessageFont() override        { return font (14.0f, Weight::Regular); }
        juce::Font getAlertWindowFont() override               { return font (13.0f, Weight::SemiBold); }
    };
}
