#include "PluginProcessor.h"
#include "GroupSlotMap.h"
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
        params.push_back (std::make_unique<ChannelLevelParameter> (channel, patch,
                                                                   hostLabelRefreshGeneration));

    for (int slot = 1; slot <= numGroups; ++slot)
    {
        params.push_back (std::make_unique<GroupToggleParameter> (slot, true, patch,
                                                                  hostLabelRefreshGeneration));
        params.push_back (std::make_unique<GroupToggleParameter> (slot, false, patch,
                                                                  hostLabelRefreshGeneration));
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
    stopTimer();
    cancelPendingUpdate();
}

void EnveLightAudioProcessor::prepareToPlay (double, int)
{
    // Deliberately does not trigger a pending host name refresh: Ableton Live
    // can activate the plugin before session recall has finished, when
    // restartComponent (kParamTitlesChanged) is still ignored.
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

void EnveLightAudioProcessor::reconcileGroupMixStates()
{
    // Group solo/mute are host parameters by slot (g1s/g1m ...). When the group
    // list changes (removal, pruning, reorder, rename), keep each remaining
    // group's state attached to its name and clear slots for new groups and
    // slots beyond the group list. Host automation on slot IDs stays slot-based.
    std::vector<juce::String> newOrder;
    const auto names = patch.getGroupNames();
    newOrder.reserve (static_cast<size_t> (names.size()));

    for (const auto& name : names)
        newOrder.push_back (name);

    if (newOrder == groupMixOrder)
        return;

    std::array<bool, numGroups> oldSolo {};
    std::array<bool, numGroups> oldMute {};

    for (int slot = 0; slot < numGroups; ++slot)
    {
        if (auto* param = groupSoloParams[static_cast<size_t> (slot)])
            oldSolo[static_cast<size_t> (slot)] = param->load() >= 0.5f;

        if (auto* param = groupMuteParams[static_cast<size_t> (slot)])
            oldMute[static_cast<size_t> (slot)] = param->load() >= 0.5f;
    }

    const auto previousSlots = GroupSlotMap::mapPreviousSlots (groupMixOrder, newOrder);

    for (int slot = 0; slot < numGroups; ++slot)
    {
        const auto previous = previousSlots[static_cast<size_t> (slot)];
        const auto solo = previous >= 0
                            ? oldSolo[static_cast<size_t> (previous)]
                            : false;
        const auto mute = previous >= 0
                            ? oldMute[static_cast<size_t> (previous)]
                            : false;

        const auto setParam = [this, slot, solo, mute] (bool isSolo)
        {
            const auto* current = isSolo ? groupSoloParams[static_cast<size_t> (slot)]
                                         : groupMuteParams[static_cast<size_t> (slot)];

            if (current == nullptr || (current->load() >= 0.5f) == (isSolo ? solo : mute))
                return;

            const auto paramId = "g" + juce::String (slot + 1) + (isSolo ? "s" : "m");

            if (auto* param = parameters.getParameter (paramId))
                param->setValueNotifyingHost (
                    param->convertTo0to1 ((isSolo ? solo : mute) ? 1.0f : 0.0f));
        };

        setParam (true);
        setParam (false);
    }

    groupMixOrder = std::move (newOrder);
}

void EnveLightAudioProcessor::resetGroupMixOrder()
{
    // Adopt the loaded group list without touching the state that came with
    // the serialized parameters.
    groupMixOrder.clear();
    const auto names = patch.getGroupNames();
    groupMixOrder.reserve (static_cast<size_t> (names.size()));

    for (const auto& name : names)
        groupMixOrder.push_back (name);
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

void EnveLightAudioProcessor::applyPatchState()
{
    reconcileGroupMixStates();
    refreshGroupMapping();
    syncChannelPerformance();
}

void EnveLightAudioProcessor::patchChanged()
{
    applyPatchState();
    cancelHostNameRefresh();
    triggerAsyncUpdate();
    patchBroadcaster.sendChangeMessage();
}

void EnveLightAudioProcessor::notifyHostParameterInfo()
{
    // Only ask the host to re-read parameter names; don't mark the song dirty.
    updateHostDisplay (juce::AudioProcessor::ChangeDetails()
                           .withParameterInfoChanged (true));
}

void EnveLightAudioProcessor::startHostNameRefresh()
{
    cancelHostNameRefresh();
    startTimer (hostNameRefreshIntervalsMs[0]);
}

void EnveLightAudioProcessor::cancelHostNameRefresh()
{
    stopTimer();
    hostNameRefreshAttempt = 0;
    hostNameRefreshCleanupDue = false;
    hostLabelRefreshGeneration.store (0);
}

void EnveLightAudioProcessor::handleAsyncUpdate()
{
    // Parameter names are derived from the patch; ask the host to re-read them.
    updateHostDisplay (juce::AudioProcessor::ChangeDetails()
                           .withParameterInfoChanged (true)
                           .withNonParameterStateChanged (true));
}

void EnveLightAudioProcessor::timerCallback()
{
    if (hostNameRefreshCleanupDue)
    {
        stopTimer();
        hostNameRefreshCleanupDue = false;
        hostNameRefreshAttempt = 0;
        // Restore the empty unit even if the final retry was ignored by the host.
        hostLabelRefreshGeneration.store (0);
        notifyHostParameterInfo();
        return;
    }

    // Toggle a dummy unit on every parameter so the VST3 wrapper always detects
    // a change and emits kParamTitlesChanged again.
    hostLabelRefreshGeneration.fetch_add (1);
    notifyHostParameterInfo();

    if (++hostNameRefreshAttempt >= maxHostNameRefreshAttempts)
    {
        hostNameRefreshCleanupDue = true;
        startTimer (1000);
    }
    else
    {
        startTimer (hostNameRefreshIntervalsMs[hostNameRefreshAttempt]);
    }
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

    if (usbDmxPro != nullptr)
        parameters.state.setProperty ("usbDeviceKey", usbDmxPro->getSelectedDeviceKey(), nullptr);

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
            // The loaded parameters already belong to the loaded group list.
            resetGroupMixOrder();
            applyPatchState();
            patchBroadcaster.sendChangeMessage();

            // Ableton Live ignores kParamTitlesChanged while recalling a
            // session. Retry the title refresh on a delayed schedule so the
            // wrapper emits kParamTitlesChanged after recall has finished and
            // the host re-reads all patch-derived channel and group names.
            startHostNameRefresh();

            if (usbDmxPro != nullptr)
                usbDmxPro->restoreSelection (
                    parameters.state.getProperty ("usbDeviceKey", {}).toString());
        }
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new EnveLightAudioProcessor();
}
