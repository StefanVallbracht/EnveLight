#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "ColourUtils.h"
#include "PatchData.h"

#define NUMBER_CHANNELS 512
#define NUMBER_COLORS 9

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
    juce::Colour windowBackground = juce::Colour (0xff2e2e2e);
    juce::Colour backgroundColour = juce::Colour (0xff0e0e0e);
    juce::Colour textColour = juce::Colours::white;
    juce::Colour mutedTextColour = juce::Colour (0xff9aa8a8);
    juce::Colour consoleBackgroundColour = juce::Colour (0xff1d1d1d);
    juce::Colour canvasBackgroundColour = juce::Colour (0xff5c6868);
    juce::Colour canvasOutlineColour = juce::Colour (0xff39413f);
    juce::Colour panelColour = juce::Colour (0xff353535);
    juce::Colour panelOutlineColour = juce::Colour (0xff4a4a4a);

    juce::Colour pluginFaceColours[NUMBER_COLORS] = {
        juce::Colours::darkcyan, juce::Colour (180, 10, 91), juce::Colour (103, 65, 114),
        juce::Colour (1, 50, 67), juce::Colour (68, 108, 179), juce::Colour (30, 130, 76),
        juce::Colour (150, 75, 45), juce::Colour (165, 127, 38), juce::Colour (98, 110, 110)
    };

    juce::Font fontTitle { juce::FontOptions { 40.0f } };
    juce::Font fontFooter { juce::FontOptions { 19.0f } };
    juce::Font fontH2 { juce::FontOptions { 22.0f, juce::Font::bold } };
    juce::Font fontH3 { juce::FontOptions { 16.0f, juce::Font::bold } };
    juce::Font fontH4 { juce::FontOptions { 12.0f } };
    juce::Font fontBody { juce::FontOptions { 15.0f } };
    juce::Font fontSmall { juce::FontOptions { 11.0f } };
    juce::Font fontConsole { juce::FontOptions { "Consolas", 15.0f, juce::Font::plain } };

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

                if (hexes.size() > 1)
                {
                    // Skip the empty "None" entry at index 0.
                    letterColour = ColourUtils::fromHex (hexes[(colourIndex % (hexes.size() - 1)) + 1],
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
        g.setColour (juce::Colour (0xffcfe4e4));
        g.setFont (fontConsole);
        g.drawFittedText (text, area.reduced (12, 8), juce::Justification::centred, 3);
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

        g.setColour (colour);
        g.setFont (juce::FontOptions { juce::jmax (11.0f, static_cast<float> (button.getHeight()) * 0.52f),
                                       juce::Font::plain });
        g.drawFittedText (button.getButtonText(), button.getLocalBounds().reduced (4, 1),
                          juce::Justification::centred, 2);
    }
};
