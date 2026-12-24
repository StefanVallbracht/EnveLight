#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <cmath>
#include <algorithm>
#include <cstdint>
#include <random>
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

    struct TitleGlyph
    {
        juce::String character;
        juce::Path path;
        juce::Rectangle<float> bounds;
        juce::Rectangle<float> hitBounds;
        juce::Colour baseColour = juce::Colours::white;
        juce::Colour displayColour = juce::Colours::white;
        juce::Colour fromColour = juce::Colours::white;
        juce::Colour toColour = juce::Colours::white;
        double animStartMs = 0.0;
        bool animating = false;
    };

    struct TitleLayout
    {
        juce::String text;
        juce::Rectangle<int> area;
        float fontHeight = 0.0f;
        const juce::Typeface* baseTypeface = nullptr;
        juce::Font font { juce::FontOptions { 40.0f } };
        std::vector<TitleGlyph> glyphs;
        bool valid() const noexcept { return ! glyphs.empty(); }
    };

    juce::Colour faceColour (int colourId) const
    {
        return pluginFaceColours[juce::jlimit (0, NUMBER_COLORS - 1, colourId)];
    }

    void drawFace (juce::Graphics& g, int colourId, juce::Rectangle<int> area) const
    {
        g.setColour (faceColour (colourId));
        g.fillRoundedRectangle (area.toFloat(), static_cast<float> (padding));
    }

    void ensureTitleLayout (TitleLayout& layout, juce::Rectangle<int> area,
                            const juce::String& text) const
    {
        if (layout.text == text && layout.area == area && layout.valid()
            && layout.baseTypeface == fontTitle.getTypefacePtr())
            return;

        auto previous = layout;
        layout = {};
        layout.text = text;
        layout.area = area;

        if (text.isEmpty() || area.isEmpty())
            return;

        auto titleFont = fontTitle;

        auto stringWidth = [&titleFont] (const juce::String& value)
        {
            return juce::GlyphArrangement::getStringWidth (titleFont, value);
        };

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

            totalWidth = 0.0f;
            gapCount = 0;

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
        }

        const auto hexes = PatchData::getColourHexes();
        juce::Array<int> colourOrder;
        for (int index = 1; index < static_cast<int> (hexes.size()); ++index)
            colourOrder.add (index);

        auto& rng = juce::Random::getSystemRandom();
        for (int index = colourOrder.size() - 1; index > 0; --index)
            colourOrder.swap (index, rng.nextInt (index + 1));

        const auto contentX = static_cast<float> (area.getCentreX()) - totalWidth * 0.5f;
        const auto baseline = static_cast<float> (area.getCentreY())
                              + titleFont.getAscent() * 0.45f;

        layout.font = titleFont;
        layout.fontHeight = titleFont.getHeight();
        layout.baseTypeface = fontTitle.getTypefacePtr();

        auto colourIndex = 0;
        auto x = contentX;

        for (int index = 0; index < text.length(); ++index)
        {
            TitleGlyph glyph;
            glyph.character = juce::String::charToString (text[index]);
            const auto advance = stringWidth (glyph.character);

            if (glyph.character != " ")
            {
                juce::GlyphArrangement arrangement;
                arrangement.addLineOfText (titleFont, glyph.character, x, baseline);
                arrangement.createPath (glyph.path);
                glyph.bounds = glyph.path.getBounds();

                // Hover uses a generous invisible box per letter instead of the
                // thin glyph outline: the full character cell plus half the
                // tracking on each side, and vertical padding around the ink.
                const auto halfTracking = tracking * 0.5f;
                const auto padY = titleFont.getHeight() * 0.25f;
                const auto cell = juce::Rectangle<float> (
                    x - halfTracking,
                    glyph.bounds.getY() - padY,
                    advance + tracking,
                    glyph.bounds.getHeight() + padY * 2.0f);

                glyph.hitBounds = cell
                                      .getUnion (glyph.bounds.expanded (halfTracking, padY))
                                      .getIntersection (area.toFloat());

                if (! colourOrder.isEmpty())
                {
                    const auto paletteIndex = colourOrder[colourIndex % colourOrder.size()];
                    glyph.baseColour = ColourUtils::fromHex (hexes[static_cast<size_t> (paletteIndex)],
                                                             juce::Colours::white);
                }

                glyph.displayColour = glyph.baseColour;
                glyph.fromColour = glyph.baseColour;
                glyph.toColour = glyph.baseColour;

                if (index < static_cast<int> (previous.glyphs.size()))
                {
                    const auto& oldGlyph = previous.glyphs[static_cast<size_t> (index)];
                    if (oldGlyph.character == glyph.character)
                    {
                        glyph.baseColour = oldGlyph.baseColour;
                        glyph.displayColour = oldGlyph.displayColour;
                        glyph.fromColour = oldGlyph.fromColour;
                        glyph.toColour = oldGlyph.toColour;
                        glyph.animStartMs = oldGlyph.animStartMs;
                        glyph.animating = oldGlyph.animating;
                    }
                }

                ++colourIndex;
            }

            layout.glyphs.push_back (std::move (glyph));

            x += advance;

            if (index + 1 < text.length()
                && text[index] != ' ' && text[index + 1] != ' ')
            {
                x += tracking;
            }
        }
    }
    int hitTestTitleGlyph (const TitleLayout& layout, juce::Point<float> point) const
    {
        for (int index = 0; index < static_cast<int> (layout.glyphs.size()); ++index)
        {
            const auto& glyph = layout.glyphs[static_cast<size_t> (index)];

            if (glyph.character == " " || glyph.path.isEmpty())
                continue;

            if (glyph.hitBounds.contains (point))
                return index;
        }

        return -1;
    }

    juce::Colour pickDifferentTitleColour (juce::Colour current) const
    {
        const auto hexes = PatchData::getColourHexes();
        juce::Array<juce::Colour> palette;

        for (int index = 1; index < static_cast<int> (hexes.size()); ++index)
        {
            const auto c = ColourUtils::fromHex (hexes[static_cast<size_t> (index)],
                                                 juce::Colours::white);
            if (c != current)
                palette.add (c);
        }

        if (palette.isEmpty())
            return current;

        auto& rng = juce::Random::getSystemRandom();
        return palette[rng.nextInt (palette.size())];
    }

    bool startTitleGlyphHover (TitleLayout& layout, int glyphIndex, double nowMs) const
    {
        if (glyphIndex < 0 || glyphIndex >= static_cast<int> (layout.glyphs.size()))
            return false;

        auto& glyph = layout.glyphs[static_cast<size_t> (glyphIndex)];
        if (glyph.character == " " || glyph.path.isEmpty())
            return false;

        glyph.fromColour = glyph.displayColour;
        glyph.toColour = pickDifferentTitleColour (glyph.displayColour);
        glyph.animStartMs = nowMs;
        glyph.animating = true;
        return true;
    }

    bool updateTitleAnimations (TitleLayout& layout, double nowMs) const
    {
        bool anyAnimating = false;

        for (auto& glyph : layout.glyphs)
        {
            if (! glyph.animating)
                continue;

            const auto t = juce::jlimit (0.0, 1.0, (nowMs - glyph.animStartMs) / 500.0);
            glyph.displayColour = glyph.fromColour.interpolatedWith (glyph.toColour,
                                                                     static_cast<float> (t));

            if (t >= 1.0)
            {
                glyph.displayColour = glyph.toColour;
                glyph.animating = false;
            }
            else
            {
                anyAnimating = true;
            }
        }

        return anyAnimating;
    }

    // Horizontal decorative rules flanking the title/footer text, extending past
    // both window edges: white core, #960019 outline outside the core, white glow.
    void drawDecorativeLines (juce::Graphics& g, juce::Rectangle<float> area,
                              float textLeft, float textRight, float centreY,
                              float lineHeight, float outlineWidth, float textGap,
                              int glowRadius, float alpha) const
    {
        constexpr float overhang = 40.0f;
        const auto halfHeight = lineHeight * 0.5f;

        auto drawSegment = [&] (float x1, float x2)
        {
            if (x2 - x1 <= 0.0f)
                return;

            const auto core = juce::Rectangle<float> (x1, centreY - halfHeight,
                                                      x2 - x1, lineHeight);
            const auto outer = core.expanded (outlineWidth, outlineWidth);

            juce::Path outerPath;
            outerPath.addRectangle (outer);
            juce::DropShadow (juce::Colours::white.withAlpha (0.65f * alpha),
                              glowRadius, {}).drawForPath (g, outerPath);

            juce::Path ring;
            ring.setUsingNonZeroWinding (false);
            ring.addRectangle (outer);
            ring.addRectangle (core);
            g.setColour (juce::Colour (0xff960019).withAlpha (alpha));
            g.fillPath (ring);

            g.setColour (juce::Colours::white.withAlpha (alpha));
            g.fillRect (core);
        };

        drawSegment (area.getX() - overhang, textLeft - textGap);
        drawSegment (textRight + textGap, area.getRight() + overhang);
    }

    void drawTitle (juce::Graphics& g, const TitleLayout& layout) const
    {
        if (! layout.valid())
            return;

        const auto area = layout.area.toFloat();
        const auto vp = juce::Point<float> (area.getCentreX(), area.getY() + area.getHeight() * 0.10f);
        const auto scaleRef = juce::jmax (1.0f, layout.fontHeight);
        const auto steps = 18;

        // Height follows the horizontal crossbar of the first "e"; gap is 1.5 spaces.
        float textLeft = area.getRight();
        float textRight = area.getX();
        for (const auto& glyph : layout.glyphs)
        {
            if (glyph.character == " " || glyph.path.isEmpty())
                continue;
            textLeft = juce::jmin (textLeft, glyph.bounds.getX());
            textRight = juce::jmax (textRight, glyph.bounds.getRight());
        }

        const auto& firstE = layout.glyphs.size() > 1 ? layout.glyphs[1] : layout.glyphs.front();
        const auto lineHeight = layout.fontHeight * (4.0f / 46.0f);
        const auto spaceWidth = juce::GlyphArrangement::getStringWidth (layout.font, " ");
        drawDecorativeLines (g, area, textLeft, textRight,
                             firstE.bounds.getCentreY(),
                             lineHeight, lineHeight * 0.5f,
                             spaceWidth * 1.5f,
                             juce::jmax (2, juce::roundToInt (4.0f * (layout.fontHeight / 46.0f))),
                             0.75f);

        for (int i = steps; i >= 1; --i)
        {
            const auto t = static_cast<float> (i) / static_cast<float> (steps);
            auto fade = 1.0f;
            const auto fadeStart = 0.50f;
            if (t > (1.0f - fadeStart))
            {
                fade = 1.0f - ((t - (1.0f - fadeStart)) / fadeStart);
                fade = std::pow (juce::jmax (0.0f, fade), 1.2f);
            }

            const auto opacity = 0.075f * (1.0f - t * 0.65f) * fade;
            if (opacity <= 0.001f)
                continue;

            for (const auto& glyph : layout.glyphs)
            {
                if (glyph.character == " " || glyph.path.isEmpty())
                    continue;

                const auto bounds = glyph.bounds;
                const auto cx = bounds.getCentreX();
                const auto cy = bounds.getCentreY();
                const auto ox = (vp.x - cx) * 0.006f * static_cast<float> (i);
                const auto oy = (vp.y - cy) * 0.020f * static_cast<float> (i);
                const auto s = 1.06f + 0.014f * static_cast<float> (i);

                auto transform = juce::AffineTransform::translation (-cx, -cy)
                                     .scaled (s)
                                     .translated (cx + ox, cy + oy);

                g.setColour (glyph.displayColour.withMultipliedAlpha (opacity));
                g.fillPath (glyph.path, transform);
            }
        }

        for (const auto& glyph : layout.glyphs)
        {
            if (glyph.character == " " || glyph.path.isEmpty())
                continue;

            juce::DropShadow shadow (glyph.displayColour.withAlpha (0.65f),
                                     juce::roundToInt (juce::jmax (2.0f, scaleRef * 0.05f)),
                                     {});
            shadow.drawForPath (g, glyph.path);
        }

        for (const auto& glyph : layout.glyphs)
        {
            if (glyph.character == " " || glyph.path.isEmpty())
                continue;

            g.setColour (juce::Colours::white);
            g.strokePath (glyph.path, juce::PathStrokeType (2.0f,
                                                             juce::PathStrokeType::curved,
                                                             juce::PathStrokeType::rounded));

            g.setColour (glyph.displayColour);
            g.fillPath (glyph.path);
        }
    }

    void drawTitle (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& text) const
    {
        TitleLayout layout;
        ensureTitleLayout (layout, area, text);
        drawTitle (g, layout);
    }
    struct FooterPart
    {
        juce::String text;
        juce::String url;
        float x = 0.0f;
        float width = 0.0f;
    };

    struct FooterLink
    {
        juce::Rectangle<float> bounds;
        juce::String url;
    };

    juce::Array<FooterPart> layoutFooter (juce::Rectangle<int> area) const
    {
        const juce::String texts[] = {
            "based on Garage Lights by ",
            "Saling To Mars",
            " - extended by ",
            "airman"
        };
        const juce::String urls[] = {
            {},
            "https://sailingtomars.com/",
            {},
            "https://www.airman.de/en/"
        };

        juce::Array<FooterPart> parts;
        auto total = 0.0f;

        for (int i = 0; i < 4; ++i)
        {
            const auto width = juce::GlyphArrangement::getStringWidth (fontFooter, texts[i]);
            parts.add ({ texts[i], urls[i], 0.0f, width });
            total += width;
        }

        auto x = static_cast<float> (area.getCentreX()) - total * 0.5f;
        for (auto& part : parts)
        {
            part.x = x;
            x += part.width;
        }

        return parts;
    }

    juce::Array<FooterLink> getFooterLinks (juce::Rectangle<int> area) const
    {
        juce::Array<FooterLink> links;

        for (const auto& part : layoutFooter (area))
        {
            if (part.url.isEmpty())
                continue;

            links.add ({ juce::Rectangle<float> (part.x - 3.0f,
                                                 static_cast<float> (area.getY()),
                                                 part.width + 6.0f,
                                                 static_cast<float> (area.getHeight())),
                         part.url });
        }

        return links;
    }

    void drawFooter (juce::Graphics& g, juce::Rectangle<int> area,
                     int hoveredLink = -1) const
    {
        const auto parts = layoutFooter (area);
        const auto scale = fontFooter.getHeight() / 19.0f;
        const auto spaceWidth = juce::GlyphArrangement::getStringWidth (fontFooter, " ");

        drawDecorativeLines (g, area.toFloat(), parts[0].x,
                             parts[3].x + parts[3].width,
                             static_cast<float> (area.getCentreY()),
                             2.0f * scale, 1.0f * scale,
                             spaceWidth * 3.0f,
                             juce::jmax (1, juce::roundToInt (2.0f * scale)),
                             0.5f);

        const auto baseline = static_cast<float> (area.getCentreY())
                              + (fontFooter.getAscent() - fontFooter.getDescent()) * 0.5f;
        int linkIndex = -1;

        for (const auto& part : parts)
        {
            if (! part.url.isEmpty())
                ++linkIndex;

            const bool hovered = ! part.url.isEmpty() && linkIndex == hoveredLink;

            juce::GlyphArrangement glyphs;
            glyphs.addLineOfText (fontFooter, part.text, part.x, baseline);

            if (hovered)
            {
                juce::Path textPath;
                glyphs.createPath (textPath);
                juce::DropShadow (juce::Colours::white.withAlpha (0.55f),
                                  juce::jmax (2, juce::roundToInt (3.0f * scale)),
                                  {}).drawForPath (g, textPath);
            }

            g.setColour (hovered ? juce::Colours::white : textColour.withAlpha (0.92f));
            glyphs.draw (g);
        }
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
