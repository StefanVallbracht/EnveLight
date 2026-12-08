#include "PluginProcessor.h"
#include "ParameterNames.h"
#include "PluginEditor.h"

#include <memory>
#include <vector>

juce::AudioProcessorValueTreeState::ParameterLayout
GarageLightsAudioProcessor::createParameterLayout()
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

GarageLightsAudioProcessor::GarageLightsAudioProcessor()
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

GarageLightsAudioProcessor::~GarageLightsAudioProcessor()
{
    cancelPendingUpdate();
}

const juce::String GarageLightsAudioProcessor::getName() const
{
    return "Garage Lights";
}

bool GarageLightsAudioProcessor::isChannelSolo (int channel) const noexcept
{
    if (channel < 1 || channel > UsbDmxPro::dmxChannels)
        return false;

    return channelSolo[static_cast<size_t> (channel - 1)].load();
}

bool GarageLightsAudioProcessor::isChannelMute (int channel) const noexcept
{
    if (channel < 1 || channel > UsbDmxPro::dmxChannels)
        return false;

    return channelMute[static_cast<size_t> (channel - 1)].load();
}

void GarageLightsAudioProcessor::setChannelSolo (int channel, bool state)
{
    if (channel < 1 || channel > UsbDmxPro::dmxChannels)
        return;

    auto info = patch.getChannel (channel);
    info.solo = state;
    patch.setChannel (channel, info);
    channelSolo[static_cast<size_t> (channel - 1)].store (state);
}

void GarageLightsAudioProcessor::setChannelMute (int channel, bool state)
{
    if (channel < 1 || channel > UsbDmxPro::dmxChannels)
        return;

    auto info = patch.getChannel (channel);
    info.mute = state;
    patch.setChannel (channel, info);
    channelMute[static_cast<size_t> (channel - 1)].store (state);
}

void GarageLightsAudioProcessor::refreshGroupMapping()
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

void GarageLightsAudioProcessor::syncChannelPerformance()
{
    for (int channel = 1; channel <= UsbDmxPro::dmxChannels; ++channel)
    {
        const auto& info = patch.getChannel (channel);
        channelSolo[static_cast<size_t> (channel - 1)].store (info.solo);
        channelMute[static_cast<size_t> (channel - 1)].store (info.mute);
    }
}

void GarageLightsAudioProcessor::patchChanged()
{
    refreshGroupMapping();
    syncChannelPerformance();
    triggerAsyncUpdate();
    patchBroadcaster.sendChangeMessage();
}

void GarageLightsAudioProcessor::handleAsyncUpdate()
{
    // Parameter names are derived from the patch; ask the host to re-read them.
    updateHostDisplay (juce::AudioProcessor::ChangeDetails()
                           .withParameterInfoChanged (true)
                           .withNonParameterStateChanged (true));
}

#ifndef JucePlugin_PreferredChannelConfigurations
bool GarageLightsAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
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

void GarageLightsAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                               juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages);
    buffer.clear();
}

juce::AudioProcessorEditor* GarageLightsAudioProcessor::createEditor()
{
    return new GarageLightsAudioProcessorEditor (*this, parameters);
}

void GarageLightsAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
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

void GarageLightsAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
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
    return new GarageLightsAudioProcessor();
}
