#pragma once

#include "PluginProcessor.h"

//==============================================================================
//  The editor is the plugin's window. It only *displays and edits* parameters;
//  it never touches audio directly. The SliderAttachment keeps the knob and
//  the parameter in sync both ways (including DAW automation).
//==============================================================================
class FirstGainEditor : public juce::AudioProcessorEditor
{
public:
    explicit FirstGainEditor (FirstGainProcessor&);
    ~FirstGainEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    FirstGainProcessor& processor;

    juce::Slider gainKnob;
    juce::Label  gainLabel;

    using Attachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    std::unique_ptr<Attachment> gainAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FirstGainEditor)
};
