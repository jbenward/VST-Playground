#pragma once

#include <JuceHeader.h>
#include "AnalogFilter.h"

//==============================================================================
//  DATAPATH-8: signal path, revision A
//
//    IN ──► [ STAGE 1: input filter ] ──► [ CORE ] ──► [ STAGE 2: output filter ] ──► OUT
//
//  The CORE slot is a pass-through for now. The configurable delay /
//  mangling engine goes there in the next iteration.
//==============================================================================
class DatapathProcessor : public juce::AudioProcessor
{
public:
    DatapathProcessor();
    ~DatapathProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==========================================================================
    juce::AudioProcessorValueTreeState parameters;
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    //  Values the GUI reads for its lights. Written on the audio thread,
    //  read on the UI thread: std::atomic makes that safe with no locks.
    struct Meters
    {
        std::atomic<float> stagePeak[2] { 0.0f, 0.0f };   // peak after each stage
        std::atomic<juce::uint32> lastProcessMs { 0 };     // drives the RUN light
    } meters;

    //  Parameter-ID helper: stage 0 = "in_", stage 1 = "out_".
    static juce::String pid (int stage, const char* name)
    {
        return juce::String (stage == 0 ? "in_" : "out_") + name;
    }

private:
    struct StageParams
    {
        std::atomic<float>* on = nullptr;
        std::atomic<float>* topology = nullptr;
        std::atomic<float>* mode = nullptr;
        std::atomic<float>* cutoff = nullptr;
        std::atomic<float>* reso = nullptr;
        std::atomic<float>* drive = nullptr;
        std::atomic<float>* level = nullptr;

        dp::FilterSettings read() const;
    };

    StageParams stageParams[2];
    dp::AnalogFilter stages[2];

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DatapathProcessor)
};
