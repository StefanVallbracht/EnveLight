#include "PatchData.h"

namespace
{
    constexpr const char* patchTreeType = "Patch";
    constexpr const char* channelTreeType = "Channel";

    juce::DynamicObject::Ptr makeChannelObject (int channel, const PatchData::ChannelInfo& info)
    {
        juce::DynamicObject::Ptr object = new juce::DynamicObject();
        object->setProperty ("channel", channel);
        object->setProperty ("label", info.label);
        object->setProperty ("fixture", info.fixture);
        object->setProperty ("group", info.group);
        object->setProperty ("colour", info.colour);
        object->setProperty ("notes", info.notes);
        return object;
    }
}

PatchData::PatchData() = default;

const PatchData::ChannelInfo& PatchData::getChannel (int channel) const noexcept
{
    static const ChannelInfo empty {};

    if (channel < 1 || channel > numChannels)
        return empty;

    return channels[static_cast<size_t> (channel - 1)];
}

void PatchData::setChannel (int channel, const ChannelInfo& info)
{
    if (channel < 1 || channel > numChannels)
        return;

    channels[static_cast<size_t> (channel - 1)] = info;
}

void PatchData::clearChannel (int channel)
{
    if (channel < 1 || channel > numChannels)
        return;

    channels[static_cast<size_t> (channel - 1)] = ChannelInfo {};
}

void PatchData::clearAll()
{
    channels.fill (ChannelInfo {});
}

juce::ValueTree PatchData::toValueTree() const
{
    juce::ValueTree tree (patchTreeType);

    for (int channel = 1; channel <= numChannels; ++channel)
    {
        const auto& info = getChannel (channel);

        if (info.isEmpty())
            continue;

        juce::ValueTree child (channelTreeType);
        child.setProperty ("number", channel, nullptr);
        child.setProperty ("label", info.label, nullptr);
        child.setProperty ("fixture", info.fixture, nullptr);
        child.setProperty ("group", info.group, nullptr);
        child.setProperty ("colour", info.colour, nullptr);
        child.setProperty ("notes", info.notes, nullptr);
        tree.addChild (child, -1, nullptr);
    }

    return tree;
}

void PatchData::fromValueTree (const juce::ValueTree& tree)
{
    clearAll();

    if (! tree.isValid() || tree.getType() != juce::Identifier (patchTreeType))
        return;

    for (const auto& child : tree)
    {
        if (child.getType() != juce::Identifier (channelTreeType))
            continue;

        const int channel = child.getProperty ("number", 0);

        if (channel < 1 || channel > numChannels)
            continue;

        ChannelInfo info;
        info.label = child.getProperty ("label", {}).toString();
        info.fixture = child.getProperty ("fixture", {}).toString();
        info.group = child.getProperty ("group", {}).toString();
        info.colour = child.getProperty ("colour", {}).toString();
        info.notes = child.getProperty ("notes", {}).toString();
        setChannel (channel, info);
    }
}

juce::String PatchData::toJson() const
{
    juce::DynamicObject::Ptr root = new juce::DynamicObject();
    root->setProperty ("format", "garage-lights-patch");
    root->setProperty ("version", 1);

    juce::Array<juce::var> channelArray;

    for (int channel = 1; channel <= numChannels; ++channel)
    {
        const auto& info = getChannel (channel);

        if (info.isEmpty())
            continue;

        channelArray.add (juce::var (makeChannelObject (channel, info).get()));
    }

    root->setProperty ("channels", juce::var (channelArray));
    return juce::JSON::toString (juce::var (root.get()), true);
}

bool PatchData::fromJson (const juce::String& json)
{
    const auto parsed = juce::JSON::parse (json);

    if (! parsed.isObject())
        return false;

    const auto* root = parsed.getDynamicObject();

    if (root == nullptr || root->getProperty ("format").toString() != "garage-lights-patch")
        return false;

    const auto* channelArray = root->getProperty ("channels").getArray();

    if (channelArray == nullptr)
        return false;

    PatchData imported;

    for (const auto& entry : *channelArray)
    {
        const auto* object = entry.getDynamicObject();

        if (object == nullptr)
            continue;

        const int channel = object->getProperty ("channel").toString().getIntValue();

        if (channel < 1 || channel > numChannels)
            continue;

        ChannelInfo info;
        info.label = object->getProperty ("label").toString();
        info.fixture = object->getProperty ("fixture").toString();
        info.group = object->getProperty ("group").toString();
        info.colour = object->getProperty ("colour").toString();
        info.notes = object->getProperty ("notes").toString();
        imported.setChannel (channel, info);
    }

    *this = imported;
    return true;
}

juce::StringArray PatchData::getColourNames()
{
    return { "None", "Cyan", "Pink", "Purple", "Deep teal", "Blue",
             "Green", "Orange", "Gold", "Grey" };
}

juce::StringArray PatchData::getColourHexes()
{
    return { "", "008B8B", "B40A5B", "674172", "013243", "446CB3",
             "1E824C", "964B2D", "A57F26", "626E6E" };
}
