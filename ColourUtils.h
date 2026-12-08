#pragma once

#include <juce_graphics/juce_graphics.h>

#include "PatchData.h"

// Colour conversion and contrast helpers shared by the editor components.
namespace ColourUtils
{
    inline juce::Colour fromHex (const juce::String& hex, juce::Colour fallback = {})
    {
        const auto normalised = PatchData::normaliseColourHex (hex);

        if (normalised.isEmpty())
            return fallback;

        const auto red   = static_cast<juce::uint8> (normalised.substring (0, 2).getHexValue32());
        const auto green = static_cast<juce::uint8> (normalised.substring (2, 4).getHexValue32());
        const auto blue  = static_cast<juce::uint8> (normalised.substring (4, 6).getHexValue32());
        const auto alpha = normalised.length() == 8
                             ? static_cast<juce::uint8> (normalised.substring (6, 8).getHexValue32())
                             : static_cast<juce::uint8> (0xff);

        return juce::Colour::fromRGBA (red, green, blue, alpha);
    }

    inline juce::String toHex (juce::Colour colour)
    {
        auto hex = juce::String::toHexString (static_cast<int> (colour.getRed())).paddedLeft ('0', 2)
                 + juce::String::toHexString (static_cast<int> (colour.getGreen())).paddedLeft ('0', 2)
                 + juce::String::toHexString (static_cast<int> (colour.getBlue())).paddedLeft ('0', 2);

        if (colour.getAlpha() != 0xff)
            hex += juce::String::toHexString (static_cast<int> (colour.getAlpha()))
                        .paddedLeft ('0', 2);

        return hex.toUpperCase();
    }

    inline float linearisedChannel (juce::uint8 value)
    {
        const auto channel = static_cast<float> (value) / 255.0f;
        return channel <= 0.04045f ? channel / 12.92f
                                   : std::pow ((channel + 0.055f) / 1.055f, 2.4f);
    }

    inline float relativeLuminance (juce::Colour colour)
    {
        return 0.2126f * linearisedChannel (colour.getRed())
             + 0.7152f * linearisedChannel (colour.getGreen())
             + 0.0722f * linearisedChannel (colour.getBlue());
    }

    inline float contrastRatio (juce::Colour first, juce::Colour second)
    {
        const auto a = relativeLuminance (first) + 0.05f;
        const auto b = relativeLuminance (second) + 0.05f;
        return juce::jmax (a, b) / juce::jmin (a, b);
    }

    // Dark text on light backgrounds, light text on dark backgrounds.
    inline juce::Colour readableTextColour (juce::Colour background)
    {
        return relativeLuminance (background) > 0.42f
                 ? juce::Colour (0xff101010)
                 : juce::Colour (0xfff7f7f7);
    }

    // Falls back to the default colour when the chosen colour would disappear
    // against its background. The large title glyphs use a 3:1 threshold.
    inline juce::Colour ensureReadable (juce::Colour foreground,
                                        juce::Colour background,
                                        juce::Colour fallback = juce::Colours::white,
                                        float minimumRatio = 3.0f)
    {
        return contrastRatio (foreground, background) < minimumRatio ? fallback : foreground;
    }
}
