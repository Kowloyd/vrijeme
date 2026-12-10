#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "BinaryData.h"

namespace Pedal
{
    // Paleta: morska borovina + bijelo + crno (bakar samo na broju 3)
    inline const juce::Colour teal      { 0xff0a9396 };
    inline const juce::Colour tealDeep  { 0xff06696b };
    inline const juce::Colour white     { 0xffffffff };
    inline const juce::Colour ink       { 0xff0b0b0b };
    inline const juce::Colour copper    { 0xffc8783c };   // samo za eksponent ³ u fiftyONE³

    inline juce::String utf8 (const char* s) { return juce::String::fromUTF8 (s); }

    //==============================================================================
    /** Syne font ugradjen u plugin (Resources/Syne-*.ttf, SIL Open Font License). */
    inline juce::Typeface::Ptr loadEmbedded (const char* originalFilename)
    {
        for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
        {
            if (juce::String (BinaryData::originalFilenames[i]) == originalFilename)
            {
                int size = 0;
                if (const char* data = BinaryData::getNamedResource (BinaryData::namedResourceList[i], size))
                    return juce::Typeface::createSystemTypefaceFor (data, (size_t) size);
            }
        }
        return {};
    }

    inline juce::Typeface::Ptr syneBold()
    {
        static juce::Typeface::Ptr tf = loadEmbedded ("Syne-Bold.ttf");
        return tf;
    }

    inline juce::Typeface::Ptr syneExtraBold()
    {
        static juce::Typeface::Ptr tf = loadEmbedded ("Syne-ExtraBold.ttf");
        return tf;
    }

    /** Zbijena slova: negativni kerning. */
    inline juce::Font font (float height, bool extraBold = false, float kerning = -0.04f)
    {
        auto tf = extraBold ? syneExtraBold() : syneBold();
        if (tf == nullptr)
            return juce::Font (juce::FontOptions (height, juce::Font::bold).withKerningFactor (kerning));
        return juce::Font (juce::FontOptions (tf).withHeight (height).withKerningFactor (kerning));
    }

    //==============================================================================
    class LookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        LookAndFeel()
        {
            if (auto tf = syneBold())
                setDefaultSansSerifTypeface (tf);

            setColour (juce::BubbleComponent::backgroundColourId, ink.withAlpha (0.92f));
            setColour (juce::BubbleComponent::outlineColourId,    white.withAlpha (0.6f));
            setColour (juce::TooltipWindow::textColourId,         white);
            setColour (juce::TooltipWindow::backgroundColourId,   ink.withAlpha (0.92f));
            setColour (juce::TooltipWindow::outlineColourId,      white.withAlpha (0.4f));
            setColour (juce::PopupMenu::backgroundColourId,       juce::Colour (0xff0f1617));
            setColour (juce::PopupMenu::textColourId,             white);
            setColour (juce::PopupMenu::headerTextColourId,       white.withAlpha (0.7f));
            setColour (juce::PopupMenu::highlightedBackgroundColourId, teal);
            setColour (juce::PopupMenu::highlightedTextColourId,  white);
        }

        juce::Font getSliderPopupFont (juce::Slider&) override { return font (15.0f); }
        int getSliderPopupPlacement (juce::Slider&) override   { return juce::BubbleComponent::above; }
        juce::Font getPopupMenuFont() override                 { return font (15.0f); }

        void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                               float startAngle, float endAngle, juce::Slider& s) override
        {
            using namespace juce;
            const auto bounds = Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
            const float r  = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f - 3.0f;
            const auto  c  = bounds.getCentre();
            const float angle = startAngle + pos * (endAngle - startAngle);

            // ---- skala: tamni luk + bijeli luk vrijednosti
            const float arcR = r - 1.5f;
            Path track;
            track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
            g.setColour (Colours::black.withAlpha (0.30f));
            g.strokePath (track, PathStrokeType (3.0f, PathStrokeType::curved, PathStrokeType::rounded));

            const auto& props = s.getProperties();
            const float from = props.contains ("bipolarCentre")
                ? startAngle + (float) s.valueToProportionOfLength ((double) props["bipolarCentre"]) * (endAngle - startAngle)
                : startAngle;
            if (std::abs (angle - from) > 0.001f)
            {
                Path val;
                val.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, jmin (from, angle), jmax (from, angle), true);
                g.setColour (white);
                g.strokePath (val, PathStrokeType (3.0f, PathStrokeType::curved, PathStrokeType::rounded));
            }

            // ---- crni knob
            const float kr = r - 8.0f;
            g.setColour (Colours::black.withAlpha (0.40f));
            g.fillEllipse (c.x - kr + 1.5f, c.y - kr + 4.0f, kr * 2.0f, kr * 2.0f);

            g.setGradientFill (ColourGradient (Colour (0xff2e2e2e), c.x, c.y - kr,
                                               Colour (0xff020202), c.x, c.y + kr, false));
            g.fillEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f);

            g.setColour (Colours::white.withAlpha (0.06f));
            for (int i = 0; i < 36; ++i)
            {
                const float a = (float) i * MathConstants<float>::twoPi / 36.0f;
                const auto p1 = c.getPointOnCircumference (kr * 0.86f, a);
                const auto p2 = c.getPointOnCircumference (kr * 0.99f, a);
                g.drawLine (p1.x, p1.y, p2.x, p2.y, 1.0f);
            }

            const float capR = kr * 0.78f;
            g.setGradientFill (ColourGradient (Colour (0xff3a3a3a), c.x - capR * 0.6f, c.y - capR * 0.8f,
                                               Colour (0xff080808), c.x + capR * 0.5f, c.y + capR, false));
            g.fillEllipse (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f);
            g.setColour (Colours::black);
            g.drawEllipse (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f, 1.0f);

            g.setColour (Colours::white.withAlpha (0.07f));
            g.fillEllipse (c.x - capR * 0.55f, c.y - capR * 0.8f, capR * 1.1f, capR * 0.6f);

            const auto p1 = c.getPointOnCircumference (kr * 0.30f, angle);
            const auto p2 = c.getPointOnCircumference (kr * 0.90f, angle);
            g.setColour (white);
            g.drawLine (p1.x, p1.y, p2.x, p2.y, 2.6f);
        }
    };
}
