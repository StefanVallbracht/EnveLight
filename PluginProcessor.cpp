#include "PluginProcessor.h"
#include "ParameterNames.h"
#include "PluginEditor.h"

#include <memory>
#include <vector>

juce::AudioProcessorValueTreeState::ParameterLayout
EnveLightAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    params.reserve (static_cast<size_t> (UsbDmxPro::dmxChannels + numGroups * 2));

    // Keep the legacy parameter IDs "1".."512" so old sessions still load.
    for (int channel = 1; channel <= UsbDmxPro::dmxChannels; ++channel)
        params.push_back (std::make_unique<ChannelLevelParameter> (channel, patch));

    for (int slot = 1; slot <= numGroups; ++slot)
    {
        params.push_back (std::make_unique<GroupToggleParameter> (slot, true, patch));
        params.push_back (std::make_unique<GroupToggleParameter> (slot, false, patch));
    }

    return { params.begin(), params.end() };
}

EnveLightAudioProcessor::EnveLightAudioProcessor()
    : juce::AudioProcessor (juce::AudioProcessor::BusesProperties()
       #if ! JucePlugin_IsMidiEffect
        #if ! JucePlugin_IsSynth
                            .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        #endif
                            .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
       #endif
                           ),
      patch(),
      parameters (*this, nullptr, "DmxUniverse", createParameterLayout())
{
    for (int channel = 1; channel <= UsbDmxPro::dmxChannels; ++channel)
        channelParams[static_cast<size_t> (channel - 1)] =
            parameters.getRawParameterValue (juce::String (channel));

    for (int slot = 1; slot <= numGroups; ++slot)
    {
        const auto index = static_cast<size_t> (slot - 1);
        groupSoloParams[index] =
            parameters.getRawParameterValue ("g" + juce::String (slot) + "s");
        groupMuteParams[index] =
            parameters.getRawParameterValue ("g" + juce::String (slot) + "m");
    }

    mixControls.channelSolo = &channelSolo;
    mixControls.channelMute = &channelMute;
    mixControls.channelGroupSlot = &channelGroupSlot;
    mixControls.groupSolo = &groupSoloParams;
    mixControls.groupMute = &groupMuteParams;

    parameters.state.addChild (patch.toValueTree(), -1, nullptr);
    usbDmxPro = std::make_unique<UsbDmxPro> (channelParams, mixControls, blackout);
}

EnveLightAudioProcessor::~EnveLightAudioProcessor()
{
    cancelPendingUpdate();
}

const juce::String EnveLightAudioProcessor::getName() const
{
    return "EnveLight";
}

bool EnveLightAudioProcessor::isChannelSolo (int channel) const noexcept
{
    if (channel < 1 || channel > UsbDmxPro::dmxChannels)
        return false;

    return channelSolo[static_cast<size_t> (channel - 1)].load();
}

bool EnveLightAudioProcessor::isChannelMute (int channel) const noexcept
{
    if (channel < 1 || channel > UsbDmxPro::dmxChannels)
        return false;

    return channelMute[static_cast<size_t> (channel - 1)].load();
}

void EnveLightAudioProcessor::setChannelSolo (int channel, bool state)
{
    if (channel < 1 || channel > UsbDmxPro::dmxChannels)
        return;

    auto info = patch.getChannel (channel);
    info.solo = state;
    patch.setChannel (channel, info);
    // setChannel clears solo on a master; keep the atomics in sync with that.
    channelSolo[static_cast<size_t> (channel - 1)]
        .store (patch.getChannel (channel).solo);
}

void EnveLightAudioProcessor::setChannelMute (int channel, bool state)
{
    if (channel < 1 || channel > UsbDmxPro::dmxChannels)
        return;

    auto info = patch.getChannel (channel);
    info.mute = state;
    patch.setChannel (channel, info);
    channelMute[static_cast<size_t> (channel - 1)].store (state);
}

void EnveLightAudioProcessor::shiftGroupStatesAfterRemoval (int removedIndex)
{
    if (removedIndex < 0 || removedIndex >= numGroups)
        return;

    // Group solo/mute are host parameters by slot (g1s/g1m ...). When a group is
    // removed the following groups move up one slot, so move the current values
    // with them and clear the freed slot. This prevents a spontaneous state jump.
    // Existing host automation on slot IDs is still slot-based by design.
    auto moveParam = [this] (int fromSlot, int toSlot, bool solo)
    {
        const auto paramId = "g" + juce::String (toSlot) + (solo ? "s" : "m");
        const auto value = solo ? groupSoloParams[static_cast<size_t> (fromSlot - 1)]->load()
                                : groupMuteParams[static_cast<size_t> (fromSlot - 1)]->load();

        if (auto* param = parameters.getParameter (paramId))
            param->setValueNotifyingHost (param->convertTo0to1 (value));
    };

    const auto lastUsedSlot = juce::jmin (numGroups, static_cast<int> (patch.getGroups().size()) + 1);

    for (int slot = removedIndex + 1; slot < lastUsedSlot; ++slot)
    {
        moveParam (slot + 1, slot, true);
        moveParam (slot + 1, slot, false);
    }

    if (lastUsedSlot >= 1 && lastUsedSlot <= numGroups)
    {
        for (const bool solo : { true, false })
        {
            const auto paramId = "g" + juce::String (lastUsedSlot) + (solo ? "s" : "m");

            if (auto* param = parameters.getParameter (paramId))
                param->setValueNotifyingHost (0.0f);
        }
    }
}

void EnveLightAudioProcessor::resetGroupMixStates()
{
    for (int slot = 1; slot <= numGroups; ++slot)
    {
        for (const bool solo : { true, false })
        {
            const auto paramId = "g" + juce::String (slot) + (solo ? "s" : "m");

            if (auto* param = parameters.getParameter (paramId))
                param->setValueNotifyingHost (0.0f);
        }
    }
}

void EnveLightAudioProcessor::resetChannelLevels()
{
    for (int channel = 1; channel <= UsbDmxPro::dmxChannels; ++channel)
    {
        if (auto* param = parameters.getParameter (juce::String (channel)))
            param->setValueNotifyingHost (param->convertTo0to1 (0.0f));
    }
}

void EnveLightAudioProcessor::refreshGroupMapping()
{
    for (auto& slot : channelGroupSlot)
        slot.store (0);

    const auto& groups = patch.getGroups();
    const auto groupCount = juce::jmin (numGroups, static_cast<int> (groups.size()));

    for (int slot = 1; slot <= groupCount; ++slot)
    {
        const auto& name = groups[static_cast<size_t> (slot - 1)].name;

        if (name.isEmpty())
            continue;

        for (int channel = 1; channel <= UsbDmxPro::dmxChannels; ++channel)
            if (patch.getChannel (channel).group == name)
                channelGroupSlot[static_cast<size_t> (channel - 1)]
                    .store (static_cast<juce::uint8> (slot));
    }
}

void EnveLightAudioProcessor::syncChannelPerformance()
{
    for (int channel = 1; channel <= UsbDmxPro::dmxChannels; ++channel)
    {
        const auto& info = patch.getChannel (channel);
        channelSolo[static_cast<size_t> (channel - 1)].store (info.solo);
        channelMute[static_cast<size_t> (channel - 1)].store (info.mute);
    }
}

void EnveLightAudioProcessor::patchChanged()
{
    refreshGroupMapping();
    syncChannelPerformance();
    triggerAsyncUpdate();
    patchBroadcaster.sendChangeMessage();
}

void EnveLightAudioProcessor::handleAsyncUpdate()
{
    // Parameter names are derived from the patch; ask the host to re-read them.
    updateHostDisplay (juce::AudioProcessor::ChangeDetails()
                           .withParameterInfoChanged (true)
                           .withNonParameterStateChanged (true));
}

#ifndef JucePlugin_PreferredChannelConfigurations
bool EnveLightAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
   #if JucePlugin_IsMidiEffect
    juce::ignoreUnused (layouts);
    return true;
   #else
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
     && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

   #if ! JucePlugin_IsSynth
    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;
   #endif

    return true;
   #endif
}
#endif

void EnveLightAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                               juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages);
    buffer.clear();
}

juce::AudioProcessorEditor* EnveLightAudioProcessor::createEditor()
{
    return new EnveLightAudioProcessorEditor (*this, parameters);
}

void EnveLightAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    // PatchData is edited directly by the editor, so refresh its copy in the
    // ValueTree before the host serialises the plugin state.
    auto existingPatch = parameters.state.getChildWithName ("Patch");

    if (existingPatch.isValid())
        parameters.state.removeChild (existingPatch, nullptr);

    parameters.state.addChild (patch.toValueTree(), -1, nullptr);

    auto state = parameters.copyState();

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void EnveLightAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xmlState = getXmlFromBinary (data, sizeInBytes))
    {
        if (xmlState->hasTagName (parameters.state.getType()))
        {
            parameters.replaceState (juce::ValueTree::fromXml (*xmlState));
            patch.fromValueTree (parameters.state.getChildWithName ("Patch"));
            patchChanged();
        }
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new EnveLightAudioProcessor();
}
