#include "PluginEditor.h"

FirstGainEditor::FirstGainEditor (FirstGainProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    // Configure the knob.
    gainKnob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    gainKnob.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 90, 22);
    gainKnob.setTextValueSuffix (" dB");
    gainKnob.setColour (juce::Slider::rotarySliderFillColourId, juce::Colour (0xffff8a3d));
    addAndMakeVisible (gainKnob);

    gainLabel.setText ("GAIN", juce::dontSendNotification);
    gainLabel.setJustificationType (juce::Justification::centred);
    gainLabel.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    addAndMakeVisible (gainLabel);

    // Connect knob <-> "gain" parameter. Must be created AFTER the slider is set up.
    gainAttachment = std::make_unique<Attachment> (processor.parameters, "gain", gainKnob);

    setSize (260, 300);   // window size in pixels — set last, it triggers resized()
}

void FirstGainEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff1e1f24));

    g.setColour (juce::Colours::white.withAlpha (0.6f));
    g.setFont (juce::FontOptions (13.0f));
    g.drawText ("First Gain  v" JucePlugin_VersionString,
                getLocalBounds().removeFromBottom (24), juce::Justification::centred);
}

void FirstGainEditor::resized()
{
    // Lay out child components. Called whenever the window changes size.
    auto area = getLocalBounds().reduced (20);
    gainLabel.setBounds (area.removeFromTop (24));
    area.removeFromBottom (20);
    gainKnob.setBounds (area);
}
