#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
DatapathProcessor::DatapathProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "DATAPATH", createParameterLayout())
{
    for (int s = 0; s < 2; ++s)
    {
        auto& p = stageParams[s];
        p.on       = parameters.getRawParameterValue (pid (s, "on"));
        p.topology = parameters.getRawParameterValue (pid (s, "topology"));
        p.mode     = parameters.getRawParameterValue (pid (s, "mode"));
        p.cutoff   = parameters.getRawParameterValue (pid (s, "cutoff"));
        p.reso     = parameters.getRawParameterValue (pid (s, "reso"));
        p.drive    = parameters.getRawParameterValue (pid (s, "drive"));
        p.level    = parameters.getRawParameterValue (pid (s, "level"));
    }
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout DatapathProcessor::createParameterLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    const StringArray topologies { "SVF", "Ladder", "K35" };
    const StringArray modes      { "Low-pass", "Band-pass", "High-pass" };

    for (int s = 0; s < 2; ++s)
    {
        const String name = s == 0 ? "In " : "Out ";
        auto group = std::make_unique<AudioProcessorParameterGroup> (
            s == 0 ? "stage1" : "stage2", s == 0 ? "Input filter" : "Output filter", " | ");

        // Defaults: input is a gentle high-pass at 20 Hz and output a low-pass
        // at 20 kHz, so the plugin starts out essentially transparent.
        NormalisableRange<float> hzRange (20.0f, 20000.0f);
        hzRange.setSkewForCentre (632.0f);   // geometric middle of 20..20k: feels like a real frequency dial

        group->addChild (
            std::make_unique<AudioParameterBool> (ParameterID { pid (s, "on"), 1 }, name + "On", true),
            std::make_unique<AudioParameterChoice> (ParameterID { pid (s, "topology"), 1 }, name + "Topology", topologies, 0),
            std::make_unique<AudioParameterChoice> (ParameterID { pid (s, "mode"), 1 }, name + "Mode", modes, s == 0 ? 2 : 0),
            std::make_unique<AudioParameterFloat> (ParameterID { pid (s, "cutoff"), 1 }, name + "Cutoff", hzRange,
                                                   s == 0 ? 20.0f : 20000.0f,
                                                   AudioParameterFloatAttributes().withLabel ("Hz")),
            std::make_unique<AudioParameterFloat> (ParameterID { pid (s, "reso"), 1 }, name + "Resonance",
                                                   NormalisableRange<float> (0.0f, 1.0f), 0.1f),
            std::make_unique<AudioParameterFloat> (ParameterID { pid (s, "drive"), 1 }, name + "Drive",
                                                   NormalisableRange<float> (0.0f, 24.0f, 0.1f), 0.0f,
                                                   AudioParameterFloatAttributes().withLabel ("dB")),
            std::make_unique<AudioParameterFloat> (ParameterID { pid (s, "level"), 1 }, name + "Level",
                                                   NormalisableRange<float> (-36.0f, 12.0f, 0.1f), 0.0f,
                                                   AudioParameterFloatAttributes().withLabel ("dB")));

        layout.add (std::move (group));
    }

    return layout;
}

dp::FilterSettings DatapathProcessor::StageParams::read() const
{
    dp::FilterSettings s;
    s.enabled   = on->load() > 0.5f;
    s.topology  = (dp::Topology) juce::roundToInt (topology->load());
    s.mode      = (dp::Mode) juce::roundToInt (mode->load());
    s.cutoffHz  = cutoff->load();
    s.resonance = reso->load();
    s.driveDb   = drive->load();
    s.levelDb   = level->load();
    return s;
}

//==============================================================================
void DatapathProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) samplesPerBlock,
                                        (juce::uint32) getTotalNumOutputChannels() };
    for (auto& stage : stages)
        stage.prepare (spec);
}

bool DatapathProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return out == layouts.getMainInputChannelSet();
}

//==============================================================================
void DatapathProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    juce::dsp::AudioBlock<float> block (buffer);

    auto runStage = [&] (int s)
    {
        stages[s].process (block, stageParams[s].read());
        meters.stagePeak[s].store (juce::jmax (meters.stagePeak[s].load(),
                                               buffer.getMagnitude (0, buffer.getNumSamples())));
    };

    runStage (0);   // STAGE 1: input filter

    // CORE: the delay / mangling engine goes here in the next iteration.

    runStage (1);   // STAGE 2: output filter

    meters.lastProcessMs.store (juce::Time::getMillisecondCounter());
}

//==============================================================================
juce::AudioProcessorEditor* DatapathProcessor::createEditor()
{
    return new DatapathEditor (*this);
}

void DatapathProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = parameters.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void DatapathProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (parameters.state.getType()))
            parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DatapathProcessor();
}
