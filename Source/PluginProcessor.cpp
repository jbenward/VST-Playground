#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace ParamIDs
{
    // Parameter IDs are stored in DAW projects — don't rename them once you
    // ship, or old sessions lose their settings.
    inline constexpr auto gain = "gain";
}

//==============================================================================
FirstGainProcessor::FirstGainProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    gainDbParam = parameters.getRawParameterValue (ParamIDs::gain);
}

juce::AudioProcessorValueTreeState::ParameterLayout FirstGainProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    // A gain knob from -48 dB to +12 dB, defaulting to 0 dB (no change).
    // The skew makes the knob feel more natural around the useful range.
    juce::NormalisableRange<float> range (-48.0f, 12.0f, 0.1f);
    range.setSkewForCentre (-6.0f);

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { ParamIDs::gain, 1 },  // ID + version
        "Gain",                                   // name shown in the DAW
        range,
        0.0f,                                     // default
        juce::AudioParameterFloatAttributes().withLabel ("dB")));

    return layout;
}

//==============================================================================
void FirstGainProcessor::prepareToPlay (double sampleRate, int /*samplesPerBlock*/)
{
    // Called before playback starts (and whenever sample rate / block size
    // change). Allocate memory and reset state HERE, never in processBlock.
    smoothedGain.reset (sampleRate, 0.05);  // 50 ms ramp
    smoothedGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (gainDbParam->load()));
}

bool FirstGainProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // Accept mono or stereo, as long as input and output match.
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return out == layouts.getMainInputChannelSet();
}

//==============================================================================
//  THE AUDIO CALLBACK.
//  This runs on a real-time thread, hundreds of times per second. Golden rules:
//    - no memory allocation (no new, no growing vectors/strings)
//    - no locks, no file or network I/O, no printing
//    - finish fast; if you're late the user hears a click or dropout
//==============================================================================
void FirstGainProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;  // avoids a CPU slowdown with tiny floats

    const auto numChannels = buffer.getNumChannels();
    const auto numSamples  = buffer.getNumSamples();

    // Read the knob once per block, convert dB -> linear multiplier.
    smoothedGain.setTargetValue (juce::Decibels::decibelsToGain (gainDbParam->load()));

    // For each sample: get the (smoothed) gain, multiply every channel by it.
    for (int sample = 0; sample < numSamples; ++sample)
    {
        const auto g = smoothedGain.getNextValue();
        for (int ch = 0; ch < numChannels; ++ch)
            buffer.getWritePointer (ch)[sample] *= g;
    }
}

//==============================================================================
juce::AudioProcessorEditor* FirstGainProcessor::createEditor()
{
    return new FirstGainEditor (*this);
}

//==============================================================================
//  The DAW calls these when saving/loading a project. We serialise the whole
//  parameter tree to XML — so every parameter you add later is saved for free.
void FirstGainProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = parameters.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void FirstGainProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (parameters.state.getType()))
            parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
//  JUCE's plugin wrappers call this to create an instance of your plugin.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new FirstGainProcessor();
}
