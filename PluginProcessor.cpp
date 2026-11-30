#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <memory>
#include <vector>

juce::AudioProcessorValueTreeState::ParameterLayout
GarageLightsAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    params.reserve (UsbDmxPro::dmxChannels);

    for (int channel = 1; channel <= UsbDmxPro::dmxChannels; ++channel)
    {
        const juce::String id (channel); // keep the legacy parameter IDs "1".."512"

        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { id, 1 },
            "Channel " + id,
            juce::NormalisableRange<float> (0.0f, 255.0f, 1.0f),
            0.0f,
            juce::AudioParameterFloatAttributes().withLabel ({})));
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
      parameters (*this, nullptr, "DmxUniverse", createParameterLayout())
{
    for (int channel = 1; channel <= UsbDmxPro::dmxChannels; ++channel)
        channelParams[static_cast<size_t> (channel - 1)] =
            parameters.getRawParameterValue (juce::String (channel));

    parameters.state.addChild (patch.toValueTree(), -1, nullptr);
    usbDmxPro = std::make_unique<UsbDmxPro> (channelParams, blackout);
}

GarageLightsAudioProcessor::~GarageLightsAudioProcessor() = default;

const juce::String GarageLightsAudioProcessor::getName() const
{
    return "Garage Lights";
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
    // PatchData is edited directly by the overlay, so refresh its copy in the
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
        }
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new GarageLightsAudioProcessor();
}
