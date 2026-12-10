#pragma once

#include <JuceHeader.h>

//==============================================================================
//  The AudioProcessor is the *brain* of the plugin. The DAW talks to it:
//    - "here's the sample rate, get ready"      -> prepareToPlay()
//    - "here's a block of audio, process it"    -> processBlock()
//    - "save / restore your settings"           -> get/setStateInformation()
//
//  It has no idea whether a window is open. The GUI (PluginEditor) is optional
//  and may be created and destroyed many times while audio keeps running.
//==============================================================================
class FirstGainProcessor : public juce::AudioProcessor
{
public:
    FirstGainProcessor();
    ~FirstGainProcessor() override = default;

    //=== Audio lifecycle ======================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;  // keep the double-precision overload visible

    //=== Editor (GUI) =========================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    //=== Info the DAW asks for ================================================
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    //=== Presets / programs (unused for now) ==================================
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    //=== Saving state with the DAW project ====================================
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==========================================================================
    //  The parameter tree. Every knob the DAW can see/automate lives here.
    //  The editor attaches its sliders to these by ID string.
    juce::AudioProcessorValueTreeState parameters;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

private:
    // Raw pointer into the parameter tree — fast to read on the audio thread.
    std::atomic<float>* gainDbParam = nullptr;

    // Smooths gain changes so turning the knob doesn't cause clicks/zipper noise.
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> smoothedGain;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FirstGainProcessor)
};
