#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <cmath>
#include <algorithm>
#include <vector>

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

        auto stringWidth = [&titleFont] (const juce::String& value)
        {
            return juce::GlyphArrangement::getStringWidth (titleFont, value);
        };

        // A half space between the letters, but not around the word space.
        auto tracking = stringWidth (" ") * 0.5f;
        auto totalWidth = 0.0f;
        int gapCount = 0;

        for (int index = 0; index < text.length(); ++index)
        {
            totalWidth += stringWidth (juce::String::charToString (text[index]));

            if (index + 1 < text.length()
                && text[index] != ' ' && text[index + 1] != ' ')
            {
                ++gapCount;
            }
        }

        totalWidth += tracking * static_cast<float> (gapCount);

        const auto availableWidth = static_cast<float> (area.getWidth());

        if (totalWidth > availableWidth && totalWidth > 1.0f)
        {
            const auto scale = availableWidth / totalWidth;
            titleFont = titleFont.withHeight (titleFont.getHeight() * scale);
            tracking *= scale;

            // Re-measure with the reduced font so the centring below uses the
            // real width instead of the scaled estimate.
            totalWidth = 0.0f;

            for (int index = 0; index < text.length(); ++index)
            {
                totalWidth += stringWidth (juce::String::charToString (text[index]));

                if (index + 1 < text.length()
                    && text[index] != ' ' && text[index + 1] != ' ')
                {
                    totalWidth += tracking;
                }
            }
        }

        // Keep the wordmark centred in the title area, also when the window is
        // wider than the text itself.
        const auto contentX = static_cast<float> (area.getX())
                            + juce::jmax (0.0f, availableWidth - totalWidth) * 0.5f;

        const auto lineScale = titleFont.getHeight()
                             / juce::jmax (1.0f, fontTitle.getHeight());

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

        struct Glyph
        {
            juce::String character;
            float x = 0.0f;
            float advance = 0.0f;
            juce::Colour colour = juce::Colours::white;
            juce::Path path;
        };

        juce::Array<Glyph> glyphs;
        int colourIndex = 0;
        auto x = contentX;

        for (int index = 0; index < text.length(); ++index)
        {
            Glyph glyph;
            glyph.character = juce::String::charToString (text[index]);
            glyph.x = x;
            glyph.advance = stringWidth (glyph.character);

            if (glyph.character != " ")
            {
                juce::GlyphArrangement arrangement;
                arrangement.addLineOfText (titleFont, glyph.character, x, baseline);
                arrangement.createPath (glyph.path);

                if (! colourOrder.isEmpty())
                {
                    // Skip the empty "None" entry at index 0.
                    const auto paletteIndex = colourOrder[colourIndex % colourOrder.size()];
                    glyph.colour = ColourUtils::fromHex (hexes[paletteIndex],
                                                         juce::Colours::white);
                }

                ++colourIndex;
            }

            glyphs.add (glyph);

            x += glyph.advance;

            if (index + 1 < text.length()
                && text[index] != ' ' && text[index + 1] != ' ')
            {
                x += tracking;
            }
        }

        const Glyph* gGlyph = nullptr;
        const Glyph* eGlyph = nullptr;

        for (const auto& glyph : glyphs)
        {
            if (glyph.character == "g" && gGlyph == nullptr)
                gGlyph = &glyph;
        }

        // The underline grows towards the first e, so find it to the left of
        // the g.
        if (gGlyph != nullptr)
        {
            for (const auto& glyph : glyphs)
            {
                if (glyph.character == "e" && glyph.x < gGlyph->x)
                {
                    eGlyph = &glyph;
                    break;
                }
            }
        }

        for (const auto& glyph : glyphs)
        {
            if (glyph.character == " ")
                continue;

            // A 2 point stroke leaves a 1 point outline around the filled
            // glyph, independent of the font size.
            g.setColour (juce::Colours::white);
            g.strokePath (glyph.path, juce::PathStrokeType (2.0f,
                                                             juce::PathStrokeType::curved,
                                                             juce::PathStrokeType::rounded));

            g.setColour (glyph.colour);
            g.fillPath (glyph.path);
        }

        // The descender of the g is continued as a straight line that runs left
        // to the first e - as if the letter were that long. No curved swash and
        // no contour across the transition.
        if (gGlyph != nullptr && eGlyph != nullptr
            && ! gGlyph->path.isEmpty() && ! eGlyph->path.isEmpty())
        {
            const auto gBounds = gGlyph->path.getBounds();
            const auto eBounds = eGlyph->path.getBounds();
            const auto bottomY = gBounds.getBottom();

            juce::Array<juce::Line<float>> segments;

            juce::PathFlatteningIterator iterator (gGlyph->path);

            while (iterator.next())
                segments.add ({ iterator.x1, iterator.y1, iterator.x2, iterator.y2 });

            // Centre of the flat bottom of the descender: the straight line
            // plugs in there, so its colour covers the glyph outline.
            auto bottomLeft = 1.0e9f;
            auto bottomRight = -1.0e9f;

            for (const auto& segment : segments)
            {
                for (const auto y : { segment.getStartY(), segment.getEndY() })
                {
                    if (y >= bottomY - 0.75f * lineScale)
                    {
                        bottomLeft = juce::jmin (bottomLeft,
                                                 juce::jmin (segment.getStartX(),
                                                             segment.getEndX()));
                        bottomRight = juce::jmax (bottomRight,
                                                  juce::jmax (segment.getStartX(),
                                                              segment.getEndX()));
                    }
                }
            }

            const auto joinX = (bottomRight > bottomLeft)
                                 ? (bottomLeft + bottomRight) * 0.5f
                                 : gBounds.getCentreX();

            // Vertical slice through that point: the lowest two crossings are
            // the bottom stroke, giving its position and thickness.
            std::vector<float> crossings;

            for (const auto& segment : segments)
            {
                const auto x1 = segment.getStartX();
                const auto x2 = segment.getEndX();

                if (joinX < juce::jmin (x1, x2) - 0.01f
                    || joinX > juce::jmax (x1, x2) + 0.01f)
                {
                    continue;
                }

                const auto dx = x2 - x1;

                if (std::abs (dx) < 1.0e-4f)
                {
                    crossings.push_back (segment.getStartY());
                    crossings.push_back (segment.getEndY());
                }
                else
                {
                    const auto amount = (joinX - x1) / dx;
                    crossings.push_back (segment.getStartY()
                                         + (segment.getEndY() - segment.getStartY())
                                               * amount);
                }
            }

            std::sort (crossings.begin(), crossings.end());

            auto bottomEdge = bottomY;
            auto strokeThickness = 0.09f * titleFont.getHeight();

            if (! crossings.empty())
            {
                bottomEdge = crossings.back();

                for (auto index = static_cast<int> (crossings.size()) - 2;
                     index >= 0; --index)
                {
                    if (crossings[static_cast<size_t> (index)] < bottomEdge - 0.5f)
                    {
                        strokeThickness = bottomEdge - crossings[static_cast<size_t> (index)];
                        break;
                    }
                }
            }

            if (strokeThickness < lineScale)
                strokeThickness = 0.09f * titleFont.getHeight();

            const auto startX = eBounds.getX();
            const auto length = joinX - startX;

            if (length > 4.0f * lineScale)
            {
                const auto fadeLength = juce::jmin (length * 0.5f,
                                                    juce::jmax (eBounds.getWidth(),
                                                                16.0f * lineScale));
                const auto fadeEndX = startX + fadeLength;

                auto makeUnderlineGradient = [startX, fadeEndX] (juce::Colour colour)
                {
                    return juce::ColourGradient (colour.withAlpha (0.0f), startX, 0.0f,
                                                 colour.withAlpha (1.0f), fadeEndX, 0.0f,
                                                 false);
                };

                const auto coreTop = bottomEdge - strokeThickness;
                const auto coreBottom = bottomEdge;
                const auto outline = lineScale;
                const auto bandEndX = joinX - 1.5f * lineScale;

                // Open outline: top and bottom bands only, so no white cap is
                // left at the start or across the transition to the g.
                if (bandEndX > startX)
                {
                    juce::Path outlinePath;
                    outlinePath.addRectangle (juce::Rectangle<float> (
                        startX, coreTop - outline, bandEndX - startX, outline));
                    outlinePath.addRectangle (juce::Rectangle<float> (
                        startX, coreBottom, bandEndX - startX, outline));

                    g.setGradientFill (makeUnderlineGradient (juce::Colours::white));
                    g.fillPath (outlinePath);
                }

                g.setGradientFill (makeUnderlineGradient (gGlyph->colour));
                g.fillRect (juce::Rectangle<float> (startX, coreTop,
                                                    joinX - startX, strokeThickness));
            }
        }

        int tIndex = -1;

        for (int index = 0; index < glyphs.size(); ++index)
        {
            if (glyphs[index].character == "t")
            {
                tIndex = index;
                break;
            }
        }

        // Extend the right half of the crossbar into a short flourish that
        // fades out before the following glyph.
        if (tIndex >= 0 && ! glyphs.getReference (tIndex).path.isEmpty())
        {
            const auto& tGlyph = glyphs.getReference (tIndex);
            const auto tBounds = tGlyph.path.getBounds();

            juce::Array<juce::Line<float>> segments;
            auto glyphTop = 1.0e9f;

            juce::PathFlatteningIterator iterator (tGlyph.path);

            while (iterator.next())
            {
                segments.add ({ iterator.x1, iterator.y1, iterator.x2, iterator.y2 });
                glyphTop = juce::jmin (glyphTop, juce::jmin (iterator.y1, iterator.y2));
            }

            // Horizontal extent of the glyph at a given height.
            auto extentAtY = [&segments] (float y, float& minX, float& maxX)
            {
                minX = 1.0e9f;
                maxX = -1.0e9f;
                bool found = false;

                for (const auto& segment : segments)
                {
                    const auto y1 = segment.getStartY();
                    const auto y2 = segment.getEndY();
                    const auto lo = juce::jmin (y1, y2);
                    const auto hi = juce::jmax (y1, y2);

                    if (y < lo || y > hi)
                        continue;

                    const auto x1 = segment.getStartX();
                    const auto x2 = segment.getEndX();

                    if (hi - lo < 1.0e-4f)
                    {
                        minX = juce::jmin (minX, juce::jmin (x1, x2));
                        maxX = juce::jmax (maxX, juce::jmax (x1, x2));
                    }
                    else
                    {
                        const auto amount = (y - y1) / (y2 - y1);
                        const auto x = x1 + (x2 - x1) * amount;
                        minX = juce::jmin (minX, x);
                        maxX = juce::jmax (maxX, x);
                    }

                    found = true;
                }

                return found;
            };

            // The crossbar is the widest horizontal stroke in the upper part of
            // the glyph (below it only the narrow stem and the bottom terminal).
            const auto upperLimitY = baseline - 0.30f * titleFont.getHeight();
            auto crossbarCentreY = upperLimitY;
            auto widest = -1.0f;

            for (auto y = glyphTop; y <= upperLimitY; y += 0.5f)
            {
                float minX = 0.0f, maxX = 0.0f;

                if (extentAtY (y, minX, maxX) && maxX - minX > widest)
                {
                    widest = maxX - minX;
                    crossbarCentreY = y;
                }
            }

            float tipX = 0.0f, crossbarLeft = 0.0f;

            if (! extentAtY (crossbarCentreY, crossbarLeft, tipX) || widest <= 0.0f)
                return;

            // Walk up and down while the right edge stays at the tip; that span
            // is the actual height of the crossbar.
            auto crossbarTop = crossbarCentreY;
            auto crossbarBottom = crossbarCentreY;

            for (auto y = crossbarCentreY; y > glyphTop; y -= 0.5f)
            {
                float minX = 0.0f, maxX = 0.0f;

                if (! extentAtY (y - 0.5f, minX, maxX) || maxX < tipX - 0.5f * lineScale)
                    break;

                crossbarTop = y - 0.5f;
            }

            for (auto y = crossbarCentreY; y < upperLimitY; y += 0.5f)
            {
                float minX = 0.0f, maxX = 0.0f;

                if (! extentAtY (y + 0.5f, minX, maxX) || maxX < tipX - 0.5f * lineScale)
                    break;

                crossbarBottom = y + 0.5f;
            }

            auto crossbarHeight = crossbarBottom - crossbarTop;

            if (crossbarHeight < 1.5f * lineScale)
                crossbarHeight = 0.09f * titleFont.getHeight();

            // Centre the extension on the crossbar span, not on the row where
            // the widest extent was found (that row sits at the top edge).
            crossbarCentreY = crossbarTop + crossbarHeight * 0.5f;

            const auto probeY = crossbarCentreY
                              + (baseline - crossbarCentreY) * 0.5f;

            auto stemLeft = 1.0e9f;
            auto stemRight = -1.0e9f;

            for (const auto& segment : segments)
            {
                const auto y1 = segment.getStartY();
                const auto y2 = segment.getEndY();

                if ((y1 <= probeY && y2 >= probeY)
                    || (y2 <= probeY && y1 >= probeY))
                {
                    const auto deltaY = y2 - y1;

                    if (std::abs (deltaY) > 1.0e-4f)
                    {
                        const auto amount = (probeY - y1) / deltaY;

                        if (amount >= 0.0f && amount <= 1.0f)
                        {
                            const auto intersectionX = segment.getStartX()
                                                     + (segment.getEndX() - segment.getStartX()) * amount;
                            stemLeft = juce::jmin (stemLeft, intersectionX);
                            stemRight = juce::jmax (stemRight, intersectionX);
                        }
                    }
                }
            }

            auto stemCentreX = (stemRight > stemLeft)
                                 ? (stemLeft + stemRight) * 0.5f
                                 : tBounds.getX() + tBounds.getWidth() * 0.4f;

            auto rightPartLength = tipX - stemCentreX;

            if (rightPartLength <= 0.0f)
                rightPartLength = tBounds.getWidth() * 0.5f;

            auto nextGlyphX = 1.0e9f;

            for (int index = tIndex + 1; index < glyphs.size(); ++index)
            {
                if (glyphs[index].character != " ")
                {
                    nextGlyphX = glyphs[index].x;
                    break;
                }
            }

            auto endX = tipX + rightPartLength;
            // Start well inside the crossbar tip so the coloured core covers
            // the glyph's outline (including its anti-aliased edge) and the two
            // strokes blend without a white seam.
            const auto startX = tipX - 3.0f * lineScale;

            if (nextGlyphX < 1.0e8f)
                endX = juce::jmin (endX, nextGlyphX - 2.0f * lineScale);

            if (endX > startX + lineScale && crossbarHeight > 0.0f)
            {
                const auto coreTop = crossbarCentreY - crossbarHeight * 0.5f;
                const auto coreBottom = crossbarCentreY + crossbarHeight * 0.5f;
                const auto outline = lineScale;
                const auto outerTop = coreTop - outline;

                // The letter is built from overlapping contours, so the white
                // outline of the stem shows as a seam inside the crossbar.
                // Fill that part with the letter colour again before the
                // crossbar is extended. The top and bottom contours are left
                // untouched.
                const auto seamLeft = juce::jmin (stemRight - lineScale, tipX);

                g.setColour (tGlyph.colour);
                g.fillRect (juce::Rectangle<float> (seamLeft, coreTop - lineScale,
                                                    tipX - seamLeft,
                                                    crossbarHeight + lineScale));

                // Open C-shaped outline: top and bottom bands only, so no
                // white line is drawn across the transition to the letter.
                juce::Path outlinePath;
                outlinePath.addRectangle (juce::Rectangle<float> (
                    startX, outerTop, endX - startX, outline));
                outlinePath.addRectangle (juce::Rectangle<float> (
                    startX, coreBottom, endX - startX, outline));

                auto makeExtensionGradient = [startX, endX] (juce::Colour colour)
                {
                    juce::ColourGradient gradient (colour.withAlpha (1.0f), startX, 0.0f,
                                                   colour.withAlpha (0.0f), endX, 0.0f,
                                                   false);
                    gradient.addColour (0.5, colour.withAlpha (1.0f));
                    return gradient;
                };

                g.setGradientFill (makeExtensionGradient (juce::Colours::white));
                g.fillPath (outlinePath);

                g.setGradientFill (makeExtensionGradient (tGlyph.colour));
                g.fillRect (juce::Rectangle<float> (startX, coreTop,
                                                    endX - startX, crossbarHeight));
            }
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

    void drawTooltip (juce::Graphics& g, const juce::String& text,
                      int width, int height) override
    {
        const auto bounds = juce::Rectangle<float> (static_cast<float> (width),
                                                    static_cast<float> (height))
                                .reduced (0.5f);

        g.setColour (juce::Colour (0xff2A0A0A));
        g.fillRoundedRectangle (bounds, 4.0f);

        g.setColour (juce::Colour (0xff960019));
        g.drawRoundedRectangle (bounds, 4.0f, 1.0f);

        g.setColour (juce::Colour (0xffE6C4C4));
        g.setFont (juce::FontOptions { 14.0f });
        g.drawFittedText (text, juce::Rectangle<int> (width, height).reduced (8, 5),
                          juce::Justification::centredLeft, 3);
    }

    // The bubble that JUCE shows while a slider is dragged uses the same box as
    // the tooltip, without an arrow.
    void drawBubble (juce::Graphics& g, juce::BubbleComponent&,
                     const juce::Point<float>&,
                     const juce::Rectangle<float>& body) override
    {
        const auto bounds = body.reduced (0.5f);

        g.setColour (juce::Colour (0xff2A0A0A));
        g.fillRoundedRectangle (bounds, 4.0f);

        g.setColour (juce::Colour (0xff960019));
        g.drawRoundedRectangle (bounds, 4.0f, 1.0f);
    }

    juce::Font getSliderPopupFont (juce::Slider&) override
    {
        return juce::Font (juce::FontOptions { 14.0f });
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
