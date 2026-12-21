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
        object->setProperty ("notes", info.notes);
        if (info.master)
            object->setProperty ("master", true);
        if (info.ignoreForLiveBackground)
            object->setProperty ("ignoreForLiveBackground", true);
        return object;
    }

    juce::DynamicObject::Ptr makeGroupObject (const PatchData::GroupInfo& info)
    {
        juce::DynamicObject::Ptr object = new juce::DynamicObject();
        object->setProperty ("name", info.name);
        object->setProperty ("order", info.order);
        object->setProperty ("backgroundColour", info.backgroundColour);
        object->setProperty ("liveBackground", info.liveBackground);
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

    // A master's channel solo would isolate only the dimmer and leave the
    // fixture dark. The group's Solo button is the meaningful control here.
    if (normalised.master)
        normalised.solo = false;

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
    info.order = static_cast<int> (groups.size());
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

    if (oldTrimmed.isEmpty() || newTrimmed.isEmpty())
        return false;

    if (oldTrimmed == newTrimmed)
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

        renumberGroups();
        juce::ignoreUnused (existing);
        return true;
    }

    group->name = newTrimmed;

    for (auto& channel : channels)
        if (channel.group == oldTrimmed)
            channel.group = newTrimmed;

    return true;
}

int PatchData::removeGroup (const juce::String& name)
{
    const auto trimmed = name.trim();

    if (trimmed.isEmpty())
        return -1;

    const auto index = getGroupIndex (trimmed);

    if (index < 0)
        return -1;

    for (auto& channel : channels)
        if (channel.group == trimmed)
            channel.group.clear();

    groups.erase (groups.begin() + index);
    renumberGroups();
    return index;
}

void PatchData::touchGroup (const GroupInfo& info)
{
    const auto trimmed = info.name.trim();

    if (trimmed.isEmpty())
        return;

    if (auto* existing = findGroup (trimmed))
    {
        const auto previousOrder = existing->order;
        *existing = info;
        existing->name = trimmed;
        existing->order = info.order >= 0 ? info.order : previousOrder;
        return;
    }

    if (static_cast<int> (groups.size()) >= maxGroups)
        return;

    auto copy = info;
    copy.name = trimmed;
    copy.order = static_cast<int> (groups.size());
    groups.push_back (copy);
}

int PatchData::getGroupIndex (const juce::String& name) const noexcept
{
    const auto trimmed = name.trim();

    for (int index = 0; index < static_cast<int> (groups.size()); ++index)
        if (groups[static_cast<size_t> (index)].name == trimmed)
            return index;

    return -1;
}

bool PatchData::moveGroup (const juce::String& name, int newIndex)
{
    const auto current = getGroupIndex (name);

    if (current < 0 || groups.empty())
        return false;

    const auto target = juce::jlimit (0, static_cast<int> (groups.size()) - 1, newIndex);

    if (target == current)
        return false;

    const auto copy = groups[static_cast<size_t> (current)];
    groups.erase (groups.begin() + current);
    groups.insert (groups.begin() + target, copy);
    renumberGroups();
    return true;
}

void PatchData::pruneEmptyGroups()
{
    std::vector<juce::String> used;

    for (const auto& channel : channels)
        if (channel.group.isNotEmpty()
            && std::find (used.begin(), used.end(), channel.group) == used.end())
            used.push_back (channel.group);

    const auto previousSize = groups.size();

    groups.erase (std::remove_if (groups.begin(), groups.end(),
                                  [&used] (const GroupInfo& info)
                                  {
                                      return std::find (used.begin(), used.end(), info.name)
                                             == used.end();
                                  }),
                  groups.end());

    if (groups.size() != previousSize)
        renumberGroups();
}

void PatchData::renumberGroups()
{
    for (int index = 0; index < static_cast<int> (groups.size()); ++index)
        groups[static_cast<size_t> (index)].order = index;
}

juce::StringArray PatchData::getGroupNames() const
{
    juce::StringArray names;

    for (const auto& group : groups)
        if (group.name.isNotEmpty())
            names.add (group.name);

    return names;
}

juce::StringArray PatchData::getFixtureNames() const
{
    juce::StringArray names;

    for (const auto& info : channels)
        if (info.fixture.isNotEmpty() && ! names.contains (info.fixture, true))
            names.add (info.fixture);

    names.sort (true);
    return names;
}

int PatchData::findAdjacentChannel (int from, int direction, bool onlyPatched) const
{
    if (direction == 0)
        return -1;

    const auto step = direction > 0 ? 1 : -1;

    for (int channel = from + step;
         channel >= 1 && channel <= numChannels;
         channel += step)
    {
        if (! onlyPatched || getChannel (channel).hasMetadata())
            return channel;
    }

    return -1;
}

std::vector<int> PatchData::parseChannelList (const juce::String& text)
{
    // Drop whitespace around dashes so "12 - 19" reads like "12-19".
    juce::String compact;

    for (int index = 0; index < text.length(); ++index)
    {
        const auto character = text[index];

        if (character == ' ' || character == '\t')
        {
            const auto previous = index > 0 ? text[index - 1] : juce::juce_wchar (0);
            const auto next = index + 1 < text.length() ? text[index + 1]
                                                        : juce::juce_wchar (0);

            if (previous == '-' || next == '-')
                continue;
        }

        compact += character;
    }

    const auto parseNumber = [] (const juce::String& token, int& value)
    {
        const auto trimmed = token.trim();

        if (trimmed.isEmpty() || trimmed.length() > 3
            || ! trimmed.containsOnly ("0123456789"))
            return false;

        value = trimmed.getIntValue();
        return value >= 1 && value <= numChannels;
    };

    std::vector<int> channels;

    for (const auto& rawToken : juce::StringArray::fromTokens (compact, ",;", ""))
    {
        const auto token = rawToken.trim();

        if (token.isEmpty())
            continue;

        if (token.containsChar ('-'))
        {
            const auto parts = juce::StringArray::fromTokens (token, "-", "");

            if (parts.size() != 2)
                return {};

            auto first = 0;
            auto last = 0;

            if (! parseNumber (parts[0], first) || ! parseNumber (parts[1], last)
                || last < first)
                return {};

            for (int current = first; current <= last; ++current)
                channels.push_back (current);
        }
        else
        {
            auto single = 0;

            if (! parseNumber (token, single))
                return {};

            channels.push_back (single);
        }
    }

    std::sort (channels.begin(), channels.end());
    channels.erase (std::unique (channels.begin(), channels.end()), channels.end());
    return channels;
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
        child.setProperty ("master", info.master, nullptr);
        child.setProperty ("ignoreForLiveBackground", info.ignoreForLiveBackground, nullptr);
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
        child.setProperty ("order", group.order, nullptr);
        child.setProperty ("backgroundColour", group.backgroundColour, nullptr);
        child.setProperty ("liveBackground", group.liveBackground, nullptr);
        tree.addChild (child, -1, nullptr);
    }

    return tree;
}

void PatchData::fromValueTree (const juce::ValueTree& tree)
{
    clearAll();

    if (! tree.isValid() || tree.getType() != juce::Identifier (patchTreeType))
        return;

    // Groups first, so their order/colours survive the channel pass.
    int fallbackOrder = 0;

    for (const auto& child : tree)
    {
        if (child.getType() != juce::Identifier (groupTreeType))
            continue;

        GroupInfo info;
        info.name = child.getProperty ("name", {}).toString().trim();
        info.order = static_cast<int> (child.getProperty ("order", fallbackOrder));
        info.backgroundColour = child.getProperty ("backgroundColour", {}).toString();
        info.liveBackground = static_cast<bool> (child.getProperty ("liveBackground", true));

        if (info.name.isNotEmpty())
        {
            touchGroup (info);
            ++fallbackOrder;
        }
    }

    std::stable_sort (groups.begin(), groups.end(),
                      [] (const GroupInfo& first, const GroupInfo& second)
                      {
                          return first.order < second.order;
                      });
    renumberGroups();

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
        info.notes = child.getProperty ("notes", {}).toString();
        info.master = static_cast<bool> (child.getProperty ("master", false));
        info.ignoreForLiveBackground =
            static_cast<bool> (child.getProperty ("ignoreForLiveBackground", false));
        info.solo = static_cast<bool> (child.getProperty ("solo", false));
        info.mute = static_cast<bool> (child.getProperty ("mute", false));
        setChannel (channel, info);
    }

    pruneEmptyGroups();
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

    if (root == nullptr || format != "envelight-patch")
        return false;

    const auto* channelArray = root->getProperty ("channels").getArray();

    if (channelArray == nullptr)
        return false;

    PatchData imported;

    if (const auto* groupArray = root->getProperty ("groups").getArray())
    {
        int fallbackOrder = 0;

        for (const auto& entry : *groupArray)
        {
            const auto* object = entry.getDynamicObject();

            if (object == nullptr)
                continue;

            GroupInfo info;
            info.name = object->getProperty ("name").toString().trim();
            const auto orderProperty = object->getProperty ("order");

            if (! orderProperty.isVoid())
                info.order = static_cast<int> (orderProperty);

            info.backgroundColour = object->getProperty ("backgroundColour").toString();

            const auto liveProperty = object->getProperty ("liveBackground");

            if (! liveProperty.isVoid())
                info.liveBackground = static_cast<bool> (liveProperty);

            if (info.name.isNotEmpty())
            {
                if (info.order < 0)
                    info.order = fallbackOrder;

                imported.touchGroup (info);
                ++fallbackOrder;
            }
        }

        std::stable_sort (imported.groups.begin(), imported.groups.end(),
                          [] (const GroupInfo& first, const GroupInfo& second)
                          {
                              return first.order < second.order;
                          });
        imported.renumberGroups();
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
        info.notes = object->getProperty ("notes").toString();
        info.master = static_cast<bool> (object->getProperty ("master"));
        info.ignoreForLiveBackground =
            static_cast<bool> (object->getProperty ("ignoreForLiveBackground"));

        imported.setChannel (channel, info);
    }

    imported.pruneEmptyGroups();

    *this = imported;
    return true;
}

juce::StringArray PatchData::getColourNames()
{
    return { "None", "Red", "Green", "Blue", "White", "Grey", "Light Grey",
             "Azure", "Cyan", "Magenta", "Orange", "Pink", "Spring",
             "Violet", "Yellow" };
}

juce::StringArray PatchData::getColourHexes()
{
    return { "", "FF0000", "00FF00", "0000FF", "FFFFFF", "808080", "C0C0C0",
             "0080FF", "00FFFF", "FF00FF", "FF8000", "FF0080", "00FF80",
             "8000FF", "FFFF00" };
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
