#pragma once

#include "PluginProcessor.h"
#include "PanelComponents.h"

//==============================================================================
//  One horizontal strip of the console: everything for one filter stage.
//
//   ┌STAGE 1─┐┌TOPOLOGY──────┐┌MODE─────────┐┌ON┐┌DATA REGISTER───────────────┐
//   │ INPUT  ││ ●    ●    ●  ││ ●    ●    ● ││● ││ ● ● ●  ● ● ●  ● ● ●  ● ● ● │
//   │ FILTER ││ ▮    ▮    ▮  ││ ▮    ▮    ▮ ││▮ ││  (◎)    (◎)    (◎)    (◎)  │
//   │ ●●●●●● ││ SVF  LDR  K35││ LP   BP   HP││ON││ CUTOFF  RESO  DRIVE  LEVEL │
//   └────────┘└──────────────┘└─────────────┘└──┘└────────────────────────────┘
//
//  The DATA REGISTER shows the last knob you touched as a 12-bit binary
//  number, the way the old consoles showed the contents of memory.
//==============================================================================
class StagePanel : public juce::Component
{
public:
    StagePanel (DatapathProcessor&, int stageIndex);

    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();   // called ~30x per second by the editor's timer

    static constexpr int width = 920, height = 215;

private:
    DatapathProcessor& processor;
    const int stage;

    panel::ChoiceSwitchBank topology, mode;
    panel::ToggleUnit onSwitch;
    panel::LedRegister dataRegister { 12 };
    panel::LedMeter meter { 8 };

    struct KnobUnit
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        panel::Led selectLamp;
        juce::String label;
        juce::RangedAudioParameter* param = nullptr;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };
    KnobUnit knobs[4];
    int selectedKnob = 0;

    // Column layout (x positions inside the strip)
    static constexpr int colA = 0,   colAw = 150;   // stage name + signal meter
    static constexpr int colB = 165, colBw = 150;   // topology
    static constexpr int colC = 330, colCw = 150;   // mode
    static constexpr int colD = 495, colDw = 60;    // on
    static constexpr int colE = 575, colEw = 345;   // data register + knobs
    static constexpr int legendH = 18, rowY = 28;
};

//==============================================================================
class DatapathEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit DatapathEditor (DatapathProcessor&);
    ~DatapathEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void paintTitle (juce::Graphics&);
    void paintSignalPath (juce::Graphics&);

    DatapathProcessor& processor;
    panel::PanelLookAndFeel lookAndFeel;
    juce::TooltipWindow tooltips { this, 600 };

    StagePanel stage1 { processor, 0 }, stage2 { processor, 1 };
    panel::Led pathLamps[3], runLamp;
    juce::Rectangle<int> pathBoxes[3];

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DatapathEditor)
};
