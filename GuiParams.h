#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "ColourUtils.h"
#include "PatchData.h"

#define NUMBER_CHANNELS 512
#define NUMBER_COLORS 15

// Theme, palette and shared drawing helpers for the editor.
class GuiParams
{
public:
    GuiParams() = default;

    // Layout metrics (logical pixels).
    int padding = 12;
    int titleHeight = 58;
    int controlsHeight = 142;
    int footerHeight = 44;
    int stripWidth = 46;
    int stripHeight = 188;
    int gap = 8;
    int groupHeaderHeight = 28;
    int canvasMargin = 16;

    // Theme.
    juce::Colour windowBackground = juce::Colour (0xff200000);
    juce::Colour backgroundColour = juce::Colour (0xff140000);
    juce::Colour textColour = juce::Colours::white;
    juce::Colour mutedTextColour = juce::Colour (0xffB08C8C);
    juce::Colour consoleBackgroundColour = juce::Colour (0xff000000);
    juce::Colour canvasBackgroundColour = juce::Colour (0xff320A0A);
    juce::Colour canvasOutlineColour = juce::Colour (0xff4A1616);
    juce::Colour panelColour = juce::Colour (0xff351010);
    juce::Colour panelOutlineColour = juce::Colour (0xff5A1E1E);

    // Shared button colours: off buttons are dark red, active buttons full red.
    juce::Colour buttonOffColour = juce::Colour (0xff3A0D0D);
    juce::Colour buttonOnColour = juce::Colour (0xff960019);
    juce::Colour buttonTextOffColour = juce::Colour (0xffD8BEBE);
    juce::Colour buttonTextOnColour = juce::Colours::white;

    // Connection status button.
    juce::Colour buttonConnectedColour = juce::Colour (0xff1B5E20);

    juce::Colour pluginFaceColours[NUMBER_COLORS] = {
        juce::Colour (0xffFF0000), juce::Colour (0xffFF8000), juce::Colour (0xffFFFF00),
        juce::Colour (0xff00FF00), juce::Colour (0xff00FF80), juce::Colour (0xff00FFFF),
        juce::Colour (0xff0080FF), juce::Colour (0xff0000FF), juce::Colour (0xff8000FF),
        juce::Colour (0xffFF00FF), juce::Colour (0xffFF0080), juce::Colour (0xffFFFFFF),
        juce::Colour (0xffC0C0C0), juce::Colour (0xff808080), juce::Colour (0xff000000)
    };

    juce::Font fontTitle { juce::FontOptions { 40.0f } };
    juce::Font fontFooter { juce::FontOptions { 19.0f } };
    juce::Font fontH2 { juce::FontOptions { 22.0f, juce::Font::bold } };
    juce::Font fontH3 { juce::FontOptions { 16.0f, juce::Font::bold } };
    juce::Font fontH4 { juce::FontOptions { 12.0f } };
    juce::Font fontBody { juce::FontOptions { 15.0f } };
    juce::Font fontSmall { juce::FontOptions { 11.0f } };
    juce::Font fontConsole { juce::FontOptions { "Consolas", 14.0f, juce::Font::plain } };

    juce::Colour faceColour (int colourId) const
    {
        return pluginFaceColours[juce::jlimit (0, NUMBER_COLORS - 1, colourId)];
    }

    void drawFace (juce::Graphics& g, int colourId, juce::Rectangle<int> area) const
    {
        g.setColour (faceColour (colourId));
        g.fillRoundedRectangle (area.toFloat(), static_cast<float> (padding));
    }

    void drawTitle (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& text) const
    {
        if (text.isEmpty())
            return;

        auto titleFont = fontTitle;
        const auto width = juce::GlyphArrangement::getStringWidth (titleFont, text);

        if (width > static_cast<float> (area.getWidth()) && width > 1.0f)
        {
            const auto scale = static_cast<float> (area.getWidth()) / width;
            titleFont = titleFont.withHeight (titleFont.getHeight() * scale);
        }

        const auto baseline = static_cast<float> (area.getCentreY())
                            + (titleFont.getAscent() - titleFont.getDescent()) * 0.5f;

        const auto hexes = PatchData::getColourHexes();

        // The title cycles through the palette with a fresh random order every
        // time the plugin is loaded.
        static const juce::Array<int> colourOrder = []
        {
            juce::Array<int> order;
            const auto count = PatchData::getColourHexes().size();

            for (int index = 1; index < count; ++index)
                order.add (index);

            auto& random = juce::Random::getSystemRandom();

            for (int index = order.size(); --index > 0;)
                order.swap (index, random.nextInt (index + 1));

            return order;
        }();

        int colourIndex = 0;
        auto x = static_cast<float> (area.getX());

        for (int index = 0; index < text.length(); ++index)
        {
            const auto character = juce::String::charToString (text[index]);
            const auto advance = juce::GlyphArrangement::getStringWidth (titleFont, character);

            if (character != " ")
            {
                juce::GlyphArrangement glyphs;
                glyphs.addLineOfText (titleFont, character, x, baseline);

                juce::Path path;
                glyphs.createPath (path);

                // A 2 point stroke leaves a 1 point outline around the filled
                // glyph, independent of the font size.
                g.setColour (juce::Colours::white);
                g.strokePath (path, juce::PathStrokeType (2.0f,
                                                          juce::PathStrokeType::curved,
                                                          juce::PathStrokeType::rounded));

                auto letterColour = juce::Colours::white;

                if (! colourOrder.isEmpty())
                {
                    // Skip the empty "None" entry at index 0.
                    const auto paletteIndex = colourOrder[colourIndex % colourOrder.size()];
                    letterColour = ColourUtils::fromHex (hexes[paletteIndex],
                                                         juce::Colours::white);
                }

                g.setColour (letterColour);
                g.fillPath (path);

                ++colourIndex;
            }

            x += advance;
        }
    }

    void drawFooter (juce::Graphics& g, juce::Rectangle<int> area) const
    {
        g.setColour (textColour.withAlpha (0.92f));
        g.setFont (fontFooter);
        g.drawFittedText ("based on Garage Lights by Saling To Mars - extended by airman",
                          area, juce::Justification::centredRight, 1);
    }

    void drawConsoleText (juce::Graphics& g, juce::Rectangle<int> area,
                          const juce::String& text) const
    {
        g.setColour (juce::Colour (0xffE6C4C4));
        g.setFont (fontConsole);
        g.drawFittedText (text, area.reduced (12, 8), juce::Justification::centred, 2);
    }
};

class MyLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawButtonBackground (juce::Graphics& g, juce::Button& button,
                               const juce::Colour& backgroundColour,
                               bool shouldDrawButtonAsHighlighted,
                               bool shouldDrawButtonAsDown) override
    {
        auto colour = backgroundColour;

        if (shouldDrawButtonAsDown)
            colour = colour.brighter (0.35f);
        else if (shouldDrawButtonAsHighlighted)
            colour = colour.brighter (0.15f);

        const auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (colour);
        g.fillRoundedRectangle (bounds, 4.0f);

        g.setColour (colour.darker (0.35f));
        g.drawRoundedRectangle (bounds, 4.0f, 1.0f);
    }

    void drawButtonText (juce::Graphics& g, juce::TextButton& button,
                         bool /*shouldDrawButtonAsHighlighted*/,
                         bool /*shouldDrawButtonAsDown*/) override
    {
        const auto colour = button.findColour (button.getToggleState()
                                                 ? juce::TextButton::textColourOnId
                                                 : juce::TextButton::textColourOffId);

        auto font = juce::Font (juce::FontOptions { juce::jmax (11.0f,
                                                                static_cast<float> (button.getHeight()) * 0.52f),
                                                    juce::Font::plain });
        const auto area = button.getLocalBounds().reduced (8, 2);
        const auto text = button.getButtonText();
        const auto textWidth = juce::GlyphArrangement::getStringWidth (font, text);

        if (textWidth > static_cast<float> (area.getWidth()) && textWidth > 1.0f)
            font = font.withHeight (font.getHeight() * static_cast<float> (area.getWidth()) / textWidth);

        g.setColour (colour);
        g.setFont (font);
        g.drawFittedText (text, area, juce::Justification::centred, 1);
    }

    // Brightness bars: black track, channel colour with alpha proportional to
    // the value, so 0 is black and 255 is the full colour.
    void drawLinearSlider (juce::Graphics& g,
                           int x, int y, int width, int height,
                           float sliderPos, float minSliderPos, float maxSliderPos,
                           juce::Slider::SliderStyle style,
                           juce::Slider& slider) override
    {
        juce::ignoreUnused (minSliderPos, maxSliderPos);

        if (style != juce::Slider::LinearBarVertical
            && style != juce::Slider::LinearBar)
        {
            juce::LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, sliderPos,
                                                    0.0f, 0.0f, style, slider);
            return;
        }

        const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat();
        const auto corner = juce::jmin (3.0f, bounds.getWidth() * 0.5f, bounds.getHeight() * 0.5f);

        g.setColour (slider.findColour (juce::Slider::backgroundColourId));
        g.fillRoundedRectangle (bounds, corner);

        const auto base = slider.findColour (juce::Slider::trackColourId);
        const auto proportion = static_cast<float> (
            juce::jlimit (0.0, 1.0, slider.valueToProportionOfLength (slider.getValue())));

        if (proportion <= 0.0f)
            return;

        auto fill = bounds;

        if (style == juce::Slider::LinearBarVertical)
            fill = bounds.withTop (bounds.getBottom() - bounds.getHeight() * proportion);
        else
            fill = bounds.withWidth (bounds.getWidth() * proportion);

        g.setColour (base.withAlpha (base.getFloatAlpha() * proportion));
        g.fillRect (fill.getIntersection (bounds));
    }
};
