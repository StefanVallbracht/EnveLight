#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "PatchData.h"

#define NUMBER_SLIDERS 32  // Sliders visible on one page.
#define NUMBER_CHANNELS 512
#define NUMBER_COLORS 9

// Holds the calculated GUI layout and the drawing helpers used by the editor.
class GuiParams
{
public:
    GuiParams()
    {
        numSliderColumns = NUMBER_SLIDERS / numSliderRows;
        width = sliderWidth * numSliderColumns + padding * (numSliderColumns + 1);
        consoleY = titleHeight + padding;
        channelSelectorY = consoleY + consoleHeight + padding;
        sliderLabel1Y = channelSelectorY + sliderLabelHeight;
        sliderRow1Y = sliderLabel1Y + sliderLabelHeight;
        sliderLabel2Y = sliderRow1Y + sliderHeight + padding;
        sliderRow2Y = sliderLabel2Y + sliderLabelHeight;
        footerY = sliderRow2Y + sliderHeight + padding;
        height = footerY + footerHeight;
        consoleWidth = width - connectButtonWidth * 2 - padding * 4;
    }

    // Designer values.
    int padding = 10;
    int titleHeight = 45;
    int consoleHeight = 70;
    int sliderWidth = 32;
    int sliderHeight = 150;
    int sliderLabelHeight = 25;
    int numSliderRows = 2;
    int footerHeight = 30;
    int connectButtonWidth = 110;
    int arrowButtonWidth = 20;

    juce::Font fontH1 { juce::FontOptions { "Caviar Dreams", 40.0f, juce::Font::plain } };
    juce::Font fontH2 { juce::FontOptions { "Caviar Dreams", 25.0f, juce::Font::plain } };
    juce::Font fontH3 { juce::FontOptions { "Caviar Dreams", 20.0f, juce::Font::plain } };
    juce::Font fontH4 { juce::FontOptions { "Caviar Dreams", 13.0f, juce::Font::plain } };
    juce::Font fontConsole { juce::FontOptions { "Terminal", 16.0f, juce::Font::plain } };

    juce::Colour backgroundColour = juce::Colour (50, 50, 50);
    juce::Colour textColour = juce::Colours::white;
    juce::Colour consoleBackgroundColour = juce::Colour (32, 32, 32);
    juce::Colour pluginFaceColours[NUMBER_COLORS] = {
        juce::Colours::darkcyan, juce::Colour (180, 10, 91), juce::Colour (103, 65, 114),
        juce::Colour (1, 50, 67), juce::Colour (68, 108, 179), juce::Colour (30, 130, 76),
        juce::Colour (150, 75, 45), juce::Colour (165, 127, 38), juce::Colour (98, 110, 110)
    };

    // Calculated values.
    int numSliderColumns;
    int width;
    int height;
    int consoleY;
    int channelSelectorY;
    int sliderLabel1Y;
    int sliderRow1Y;
    int sliderLabel2Y;
    int sliderRow2Y;
    int footerY;
    int consoleWidth;

    static juce::Colour colourFromHex (const juce::String& hex)
    {
        if (hex.length() != 6)
            return {};

        const auto red = static_cast<juce::uint8> (hex.substring (0, 2).getHexValue32());
        const auto green = static_cast<juce::uint8> (hex.substring (2, 4).getHexValue32());
        const auto blue = static_cast<juce::uint8> (hex.substring (4, 6).getHexValue32());
        return juce::Colour::fromRGB (red, green, blue);
    }

    int channelAt (juce::Point<int> position, int page) const
    {
        int row = -1;

        if (position.y >= sliderLabel1Y && position.y < sliderRow1Y)
            row = 0;
        else if (position.y >= sliderLabel2Y && position.y < sliderRow2Y)
            row = 1;
        else
            return -1;

        if (position.x < padding)
            return -1;

        const int column = (position.x - padding) / (sliderWidth + padding);
        const int right = padding + column * (sliderWidth + padding) + sliderWidth;

        if (column < 0 || column >= numSliderColumns || position.x > right)
            return -1;

        return (page - 1) * NUMBER_SLIDERS + row * numSliderColumns + column + 1;
    }

    void drawBackground (juce::Graphics& g, int colourId) const
    {
        g.fillAll (backgroundColour);

        const auto face = pluginFaceColours[juce::jlimit (0, NUMBER_COLORS - 1, colourId)];

        g.setColour (face);
        g.fillRoundedRectangle (0.0f, static_cast<float> (titleHeight),
                                static_cast<float> (width),
                                static_cast<float> (height - titleHeight - footerHeight),
                                static_cast<float> (padding));

        g.setColour (consoleBackgroundColour);
        g.fillRoundedRectangle (static_cast<float> (padding * 2 + connectButtonWidth),
                                static_cast<float> (consoleY),
                                static_cast<float> (consoleWidth),
                                static_cast<float> (consoleHeight),
                                static_cast<float> (padding));

        g.setColour (textColour);
        g.drawLine (30.0f, static_cast<float> (channelSelectorY + sliderLabelHeight / 2),
                    static_cast<float> (width - 30),
                    static_cast<float> (channelSelectorY + sliderLabelHeight / 2));

        g.setColour (face);
        g.fillRect (width / 3, channelSelectorY, width / 3, sliderLabelHeight);
        g.setColour (textColour);
    }

    void drawStaticText (juce::Graphics& g) const
    {
        g.setColour (textColour);
        g.setFont (fontH1);
        g.drawFittedText ("  Garage Lights", padding, 0, width - padding * 2,
                          titleHeight, juce::Justification::centredLeft, 1);

        g.setFont (fontH2);
        g.drawFittedText ("Created By Saling To Mars", padding, footerY,
                          width - padding * 2, footerHeight,
                          juce::Justification::centredRight, 1);

        g.drawFittedText ("Channels", 0, channelSelectorY, width,
                          sliderLabelHeight, juce::Justification::centred, 1);
    }

    void drawConsoleText (juce::Graphics& g, const juce::String& text) const
    {
        g.setFont (fontConsole);
        g.drawFittedText (text, padding * 2 + connectButtonWidth, consoleY,
                          consoleWidth, consoleHeight, juce::Justification::centred, 1);
    }

    void drawChannelLabels (juce::Graphics& g, int page, const PatchData& patch) const
    {
        const int startingChannel = (page - 1) * NUMBER_SLIDERS + 1;

        for (int row = 0; row < numSliderRows; ++row)
        {
            const int y = (row == 0) ? sliderLabel1Y : sliderLabel2Y;

            for (int column = 0; column < numSliderColumns; ++column)
            {
                const int channel = startingChannel + row * numSliderColumns + column;
                const int x = padding * (column + 1) + sliderWidth * column;
                const auto info = patch.getChannel (channel);
                const bool customised = ! info.label.isEmpty();

                auto labelColour = textColour;

                if (customised && info.colour.isNotEmpty())
                    labelColour = colourFromHex (info.colour);

                g.setColour (labelColour);
                g.setFont (customised ? fontH4 : fontH3);
                g.drawFittedText (customised ? info.label : juce::String (channel),
                                  x, y, sliderWidth, sliderLabelHeight,
                                  juce::Justification::centred, 1);

                g.setColour (customised && info.colour.isNotEmpty()
                                 ? colourFromHex (info.colour).withAlpha (0.22f)
                                 : juce::Colours::white.withAlpha (0.2f));
                g.fillRect (x, y + sliderLabelHeight, sliderWidth, sliderHeight);
            }
        }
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

        if (shouldDrawButtonAsHighlighted)
            colour = juce::Colour (150, 150, 150);

        if (shouldDrawButtonAsDown)
            colour = juce::Colours::black;

        g.setColour (colour);
        g.fillRect (button.getLocalBounds());
    }

    void drawButtonText (juce::Graphics& g, juce::TextButton& button,
                         bool /*shouldDrawButtonAsHighlighted*/,
                         bool /*shouldDrawButtonAsDown*/) override
    {
        g.setColour (juce::Colours::white);
        g.setFont (juce::FontOptions { "Terminal", 16.0f, juce::Font::plain });
        g.drawFittedText (button.getButtonText(), button.getLocalBounds(),
                          juce::Justification::centred, 2);
    }
};
