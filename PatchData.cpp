#include "PatchData.h"

#include <algorithm>

namespace
{
    constexpr const char* patchTreeType = "Patch";
    constexpr const char* channelTreeType = "Channel";
    constexpr const char* groupTreeType = "Group";

    juce::DynamicObject::Ptr makeChannelObject (int channel, const PatchData::ChannelInfo& info)
    {
        juce::DynamicObject::Ptr object = new juce::DynamicObject();
        object->setProperty ("channel", channel);
        object->setProperty ("label", info.label);
        object->setProperty ("fixture", info.fixture);
        object->setProperty ("group", info.group);
        object->setProperty ("colour", info.colour);
        object->setProperty ("outlineColour", info.outlineColour);
        object->setProperty ("notes", info.notes);
        return object;
    }

    juce::DynamicObject::Ptr makeGroupObject (const PatchData::GroupInfo& info)
    {
        juce::DynamicObject::Ptr object = new juce::DynamicObject();
        object->setProperty ("name", info.name);
        object->setProperty ("x", info.x);
        object->setProperty ("y", info.y);
        object->setProperty ("backgroundColour", info.backgroundColour);
        object->setProperty ("collapsed", info.collapsed);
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

    auto normalised = info;
    normalised.group = info.group.trim();

    if (normalised.group.isNotEmpty())
    {
        ensureGroup (normalised.group);

        if (findGroup (normalised.group) == nullptr)
            normalised.group.clear();
    }

    channels[static_cast<size_t> (channel - 1)] = normalised;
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
    groups.clear();
}

PatchData::GroupInfo* PatchData::findGroup (const juce::String& name) noexcept
{
    const auto trimmed = name.trim();

    for (auto& group : groups)
        if (group.name == trimmed)
            return &group;

    return nullptr;
}

const PatchData::GroupInfo* PatchData::findGroup (const juce::String& name) const noexcept
{
    const auto trimmed = name.trim();

    for (const auto& group : groups)
        if (group.name == trimmed)
            return &group;

    return nullptr;
}

PatchData::GroupInfo* PatchData::createGroup (const juce::String& name)
{
    const auto trimmed = name.trim();

    if (trimmed.isEmpty())
        return nullptr;

    if (auto* existing = findGroup (trimmed))
        return existing;

    if (static_cast<int> (groups.size()) >= maxGroups)
        return nullptr;

    GroupInfo info;
    info.name = trimmed;
    groups.push_back (info);
    return &groups.back();
}

void PatchData::ensureGroup (const juce::String& name)
{
    if (name.isNotEmpty() && findGroup (name) == nullptr
        && static_cast<int> (groups.size()) < maxGroups)
        createGroup (name);
}

bool PatchData::renameGroup (const juce::String& oldName, const juce::String& newName)
{
    const auto oldTrimmed = oldName.trim();
    const auto newTrimmed = newName.trim();

    if (oldTrimmed.isEmpty() || newTrimmed.isEmpty() || oldTrimmed == newTrimmed)
        return findGroup (oldTrimmed) != nullptr;

    auto* group = findGroup (oldTrimmed);

    if (group == nullptr)
        return false;

    // Renaming onto an existing group merges both.
    if (auto* existing = findGroup (newTrimmed))
    {
        groups.erase (std::remove_if (groups.begin(), groups.end(),
                                      [&oldTrimmed] (const GroupInfo& info)
                                      {
                                          return info.name == oldTrimmed;
                                      }),
                      groups.end());

        for (auto& channel : channels)
            if (channel.group == oldTrimmed)
                channel.group = newTrimmed;

        juce::ignoreUnused (existing);
        return true;
    }

    group->name = newTrimmed;

    for (auto& channel : channels)
        if (channel.group == oldTrimmed)
            channel.group = newTrimmed;

    return true;
}

void PatchData::touchGroup (const GroupInfo& info)
{
    const auto trimmed = info.name.trim();

    if (trimmed.isEmpty())
        return;

    if (auto* existing = findGroup (trimmed))
    {
        *existing = info;
        existing->name = trimmed;
        return;
    }

    if (static_cast<int> (groups.size()) >= maxGroups)
        return;

    auto copy = info;
    copy.name = trimmed;
    groups.push_back (copy);
}

juce::StringArray PatchData::getGroupNames() const
{
    juce::StringArray names;

    for (const auto& group : groups)
        if (group.name.isNotEmpty())
            names.add (group.name);

    return names;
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
        child.setProperty ("outlineColour", info.outlineColour, nullptr);
        child.setProperty ("notes", info.notes, nullptr);
        child.setProperty ("solo", info.solo, nullptr);
        child.setProperty ("mute", info.mute, nullptr);
        tree.addChild (child, -1, nullptr);
    }

    for (const auto& group : groups)
    {
        if (group.name.isEmpty())
            continue;

        juce::ValueTree child (groupTreeType);
        child.setProperty ("name", group.name, nullptr);
        child.setProperty ("x", group.x, nullptr);
        child.setProperty ("y", group.y, nullptr);
        child.setProperty ("backgroundColour", group.backgroundColour, nullptr);
        child.setProperty ("collapsed", group.collapsed, nullptr);
        tree.addChild (child, -1, nullptr);
    }

    return tree;
}

void PatchData::fromValueTree (const juce::ValueTree& tree)
{
    clearAll();

    if (! tree.isValid() || tree.getType() != juce::Identifier (patchTreeType))
        return;

    // Groups first, so their positions/colours survive the channel pass.
    for (const auto& child : tree)
    {
        if (child.getType() != juce::Identifier (groupTreeType))
            continue;

        GroupInfo info;
        info.name = child.getProperty ("name", {}).toString().trim();
        info.x = static_cast<int> (child.getProperty ("x", -1));
        info.y = static_cast<int> (child.getProperty ("y", -1));
        info.backgroundColour = child.getProperty ("backgroundColour", {}).toString();
        info.collapsed = static_cast<bool> (child.getProperty ("collapsed", false));

        if (info.name.isNotEmpty())
            touchGroup (info);
    }

    for (const auto& child : tree)
    {
        if (child.getType() != juce::Identifier (channelTreeType))
            continue;

        const int channel = static_cast<int> (child.getProperty ("number", 0));

        if (channel < 1 || channel > numChannels)
            continue;

        ChannelInfo info;
        info.label = child.getProperty ("label", {}).toString();
        info.fixture = child.getProperty ("fixture", {}).toString();
        info.group = child.getProperty ("group", {}).toString();
        info.colour = child.getProperty ("colour", {}).toString();
        info.outlineColour = child.getProperty ("outlineColour", {}).toString();
        info.notes = child.getProperty ("notes", {}).toString();
        info.solo = static_cast<bool> (child.getProperty ("solo", false));
        info.mute = static_cast<bool> (child.getProperty ("mute", false));
        setChannel (channel, info);
    }
}

juce::String PatchData::toJson() const
{
    juce::DynamicObject::Ptr root = new juce::DynamicObject();
    root->setProperty ("format", "envelight-patch");
    root->setProperty ("version", 2);

    juce::Array<juce::var> channelArray;

    for (int channel = 1; channel <= numChannels; ++channel)
    {
        const auto& info = getChannel (channel);

        // Performance solo/mute never leave the plugin state.
        if (! info.hasMetadata())
            continue;

        channelArray.add (juce::var (makeChannelObject (channel, info).get()));
    }

    juce::Array<juce::var> groupArray;

    for (const auto& group : groups)
    {
        if (group.name.isEmpty())
            continue;

        groupArray.add (juce::var (makeGroupObject (group).get()));
    }

    root->setProperty ("channels", juce::var (channelArray));
    root->setProperty ("groups", juce::var (groupArray));
    return juce::JSON::toString (juce::var (root.get()), true);
}

bool PatchData::fromJson (const juce::String& json)
{
    const auto parsed = juce::JSON::parse (json);

    if (! parsed.isObject())
        return false;

    const auto* root = parsed.getDynamicObject();

    const auto format = root != nullptr ? root->getProperty ("format").toString() : juce::String();

    // Files written before the EnveLight rename use the legacy marker and
    // remain importable.
    if (root == nullptr
        || (format != "envelight-patch" && format != "garage-lights-patch"))
        return false;

    const auto* channelArray = root->getProperty ("channels").getArray();

    if (channelArray == nullptr)
        return false;

    PatchData imported;

    if (const auto* groupArray = root->getProperty ("groups").getArray())
    {
        for (const auto& entry : *groupArray)
        {
            const auto* object = entry.getDynamicObject();

            if (object == nullptr)
                continue;

            GroupInfo info;
            info.name = object->getProperty ("name").toString().trim();
            info.x = static_cast<int> (object->getProperty ("x"));
            info.y = static_cast<int> (object->getProperty ("y"));
            info.backgroundColour = object->getProperty ("backgroundColour").toString();
            info.collapsed = static_cast<bool> (object->getProperty ("collapsed"));

            if (info.name.isNotEmpty())
                imported.touchGroup (info);
        }
    }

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
        info.outlineColour = object->getProperty ("outlineColour").toString();
        info.notes = object->getProperty ("notes").toString();

        // Older files may use the pre-1.1 "colour" field; it is still the
        // title colour, so nothing needs migrating beyond the new outline slot.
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

juce::String PatchData::normaliseColourHex (const juce::String& hex)
{
    auto value = hex.trim();

    if (value.startsWithChar ('#'))
        value = value.substring (1);

    value = value.toUpperCase();

    const bool rightLength = value.length() == 6 || value.length() == 8;

    if (! rightLength || ! value.containsOnly ("0123456789ABCDEF"))
        return {};

    return value;
}

bool PatchData::isValidColourHex (const juce::String& hex)
{
    return normaliseColourHex (hex).isNotEmpty();
}
