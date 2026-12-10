#include "PluginEditor.h"

using namespace panel;

namespace
{
    void drawLegendBar (juce::Graphics& g, juce::Rectangle<int> r, juce::Colour c, const juce::String& text)
    {
        g.setColour (c);
        g.fillRect (r);
        g.setColour (juce::Colour (0xff1a1208));
        g.setFont (panelFont (11.5f));
        g.drawText (text, r.reduced (6, 0), juce::Justification::centredLeft);
    }
}

//==============================================================================
//  STAGE PANEL
//==============================================================================
StagePanel::StagePanel (DatapathProcessor& p, int stageIndex)
    : processor (p), stage (stageIndex),
      topology (*p.parameters.getParameter (DatapathProcessor::pid (stageIndex, "topology")),
                { "SVF", "LDR", "K35" }, colours::orange),
      mode (*p.parameters.getParameter (DatapathProcessor::pid (stageIndex, "mode")),
            { "LP", "BP", "HP" }, colours::amber),
      onSwitch (*p.parameters.getParameter (DatapathProcessor::pid (stageIndex, "on")), "ON", colours::orange)
{
    addAndMakeVisible (topology);
    addAndMakeVisible (mode);
    addAndMakeVisible (onSwitch);
    addAndMakeVisible (dataRegister);
    addAndMakeVisible (meter);

    const char* ids[]    = { "cutoff", "reso", "drive", "level" };
    const char* labels[] = { "CUTOFF", "RESO", "DRIVE", "LEVEL" };

    for (int i = 0; i < 4; ++i)
    {
        auto& k = knobs[i];
        const auto id = DatapathProcessor::pid (stage, ids[i]);
        k.label = labels[i];
        k.param = p.parameters.getParameter (id);
        k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 74, 18);
        k.slider.setPopupDisplayEnabled (false, false, nullptr);
        k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.parameters, id, k.slider);

        if (i == 1)   // resonance: show 0..100 %
        {
            k.slider.textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + " %"; };
            k.slider.valueFromTextFunction = [] (const juce::String& t) { return t.getDoubleValue() / 100.0; };
        }
        else if (i == 0)   // cutoff: 1234 Hz / 12.3 kHz
        {
            k.slider.textFromValueFunction = [] (double v)
            {
                return v >= 1000.0 ? juce::String (v / 1000.0, v >= 10000.0 ? 1 : 2) + " kHz"
                                   : juce::String (juce::roundToInt (v)) + " Hz";
            };
        }
        else
        {
            k.slider.textFromValueFunction = [] (double v) { return juce::String (v, 1) + " dB"; };
        }
        k.slider.updateText();

        // Touching a knob routes it onto the DATA REGISTER lamps.
        k.slider.onDragStart    = [this, i] { selectedKnob = i; };
        k.slider.onValueChange  = [this, i] { if (knobs[i].slider.isMouseButtonDown()) selectedKnob = i; };

        addAndMakeVisible (k.slider);
        addAndMakeVisible (k.selectLamp);
    }

    setSize (width, height);
}

void StagePanel::paint (juce::Graphics& g)
{
    // Legend bars, alternating like the PDP-8/e's colour-coded fields
    drawLegendBar (g, { colA, 0, colAw, legendH }, colours::rust,   "STAGE " + juce::String (stage + 1));
    drawLegendBar (g, { colB, 0, colBw, legendH }, colours::orange, "TOPOLOGY");
    drawLegendBar (g, { colC, 0, colCw, legendH }, colours::amber,  "MODE");
    drawLegendBar (g, { colD, 0, colDw, legendH }, colours::orange, "ON");
    drawLegendBar (g, { colE, 0, colEw, legendH }, colours::amber,  "DATA REGISTER");

    // Stage name block
    g.setColour (colours::silkscreen);
    g.setFont (panelFont (26.0f));
    g.drawText (stage == 0 ? "INPUT" : "OUTPUT", colA, rowY, colAw, 30, juce::Justification::centredLeft);
    g.setFont (panelFont (12.0f, false));
    g.setColour (colours::silkscreen.withAlpha (0.7f));
    g.drawText ("FILTER CARD", colA, rowY + 30, colAw, 16, juce::Justification::centredLeft);
    g.drawText (stage == 0 ? "PRE-CORE" : "POST-CORE", colA, rowY + 46, colAw, 16, juce::Justification::centredLeft);

    g.setColour (colours::silkscreen);
    g.setFont (panelFont (11.0f));
    g.drawText ("SIGNAL", colA, 112, colAw, 14, juce::Justification::centredLeft);
    g.setFont (monoFont (10.0f));
    g.setColour (colours::silkscreen.withAlpha (0.6f));
    g.drawText ("-42", colA, 154, 40, 12, juce::Justification::centredLeft);
    g.drawText ("0dB", colA + colAw - 40, 154, 40, 12, juce::Justification::centredRight);

    // Knob labels
    for (int i = 0; i < 4; ++i)
    {
        const auto lamp = knobs[i].selectLamp.getBounds();
        g.setColour (colours::silkscreen);
        g.setFont (panelFont (12.0f));
        g.drawText (knobs[i].label, lamp.getRight(), lamp.getY(), 70, lamp.getHeight(), juce::Justification::centredLeft);
    }

    // Bit numbers over the register, 11 .. 0
    g.setFont (monoFont (9.0f));
    g.setColour (colours::silkscreen.withAlpha (0.55f));
    const float bw = (float) colEw / 12.0f;
    for (int b = 0; b < 12; ++b)
        g.drawText (juce::String (11 - b), juce::Rectangle<float> (colE + b * bw, (float) legendH + 1, bw, 9),
                    juce::Justification::centred);

    // Divider under the strip
    g.setColour (colours::silkscreen.withAlpha (0.15f));
    g.drawHorizontalLine (height - 4, 0.0f, (float) width);
}

void StagePanel::resized()
{
    topology.setBounds (colB, rowY, colBw, 140);
    mode.setBounds (colC, rowY, colCw, 140);
    onSwitch.setBounds (colD, rowY, colDw, 140);
    meter.setBounds (colA - 4, 126, colAw + 8, 26);
    dataRegister.setBounds (colE, rowY, colEw, 30);

    const int kw = colEw / 4;
    for (int i = 0; i < 4; ++i)
    {
        auto col = juce::Rectangle<int> (colE + i * kw, rowY + 34, kw, height - rowY - 34);
        knobs[i].slider.setBounds (col.removeFromTop (110).reduced (4, 0));
        auto labelRow = col.removeFromTop (22);
        knobs[i].selectLamp.setBounds (labelRow.getX() + 4, labelRow.getY(), 18, 20);
    }
}

void StagePanel::refresh()
{
    meter.setLevel (processor.meters.stagePeak[stage].exchange (0.0f));

    if (auto* p = knobs[selectedKnob].param)
        dataRegister.setValue ((juce::uint32) juce::roundToInt (p->getValue() * 4095.0f));

    for (int i = 0; i < 4; ++i)
        knobs[i].selectLamp.setBrightness (i == selectedKnob ? 1.0f : 0.0f);

    onSwitch.refresh();
}

//==============================================================================
//  EDITOR (the whole console)
//==============================================================================
DatapathEditor::DatapathEditor (DatapathProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    setLookAndFeel (&lookAndFeel);
    addAndMakeVisible (stage1);
    addAndMakeVisible (stage2);
    for (auto& l : pathLamps) addAndMakeVisible (l);
    addAndMakeVisible (runLamp);

    setSize (1000, 650);
    startTimerHz (30);
}

DatapathEditor::~DatapathEditor()
{
    setLookAndFeel (nullptr);
}

void DatapathEditor::paint (juce::Graphics& g)
{
    // Cream bezel around a black anodised face plate
    auto bounds = getLocalBounds().toFloat();
    juce::ColourGradient bezel (colours::bezel, bounds.getTopLeft(), colours::bezelShade, bounds.getBottomLeft(), false);
    g.setGradientFill (bezel);
    g.fillRect (bounds);

    const auto faceRect = bounds.reduced (16.0f);
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (faceRect.translated (0, 2), 8.0f);
    g.setColour (colours::face);
    g.fillRoundedRectangle (faceRect, 8.0f);

    paintTitle (g);
    paintSignalPath (g);

    // Corner screws
    for (auto pt : { faceRect.getTopLeft().translated (12, 12), faceRect.getTopRight().translated (-12, 12),
                     faceRect.getBottomLeft().translated (12, -12), faceRect.getBottomRight().translated (-12, -12) })
    {
        auto s = juce::Rectangle<float> (9, 9).withCentre (pt);
        g.setColour (juce::Colour (0xff3a3b3f));
        g.fillEllipse (s);
        g.setColour (juce::Colour (0xff0d0d0e));
        g.drawLine (s.getX() + 2, s.getCentreY(), s.getRight() - 2, s.getCentreY(), 1.2f);
    }
}

void DatapathEditor::paintTitle (juce::Graphics& g)
{
    const juce::Rectangle<int> stripe (40, 36, 920, 46);
    g.setColour (colours::orange);
    g.fillRect (stripe);
    g.setColour (colours::ochre);
    g.fillRect (stripe.getX(), stripe.getBottom(), stripe.getWidth(), 13);

    // Name in individually boxed letters
    const juce::String name = "datapath";
    g.setFont (panelFont (28.0f, false));
    int x = stripe.getX() + 14;
    for (int i = 0; i < name.length(); ++i)
    {
        const juce::Rectangle<int> box (x, stripe.getY() + 6, 27, 34);
        g.setColour (juce::Colours::white.withAlpha (0.92f));
        g.drawRect (box, 2);
        g.drawText (name.substring (i, i + 1), box.translated (0, -2), juce::Justification::centred);
        x += 30;
    }
    g.setFont (panelFont (34.0f, false));
    g.drawText ("8", x + 8, stripe.getY() + 4, 40, 38, juce::Justification::centredLeft);

    g.setFont (panelFont (13.0f));
    g.drawText ("SOUND PROCESSING UNIT", stripe.withTrimmedRight (16), juce::Justification::centredRight);

    g.setColour (juce::Colour (0xff2a1d08));
    g.setFont (panelFont (10.5f));
    g.drawText ("configurable delay  /  sound mangling system  /  panel rev A",
                stripe.getX() + 14, stripe.getBottom(), 600, 13, juce::Justification::centredLeft);
}

void DatapathEditor::paintSignalPath (juce::Graphics& g)
{
    const int y = 128;   // centre line of the signal path diagram
    g.setColour (colours::silkscreen);
    g.setFont (panelFont (11.0f));
    g.drawText ("SIGNAL PATH", 40, y - 26, 120, 12, juce::Justification::centredLeft);

    g.setFont (panelFont (14.0f));
    g.drawText ("IN", 40, y - 9, 30, 18, juce::Justification::centredLeft);
    g.drawText ("OUT", 790, y - 9, 40, 18, juce::Justification::centredLeft);

    const char* titles[] = { "STAGE 1  FILTER", "CORE", "STAGE 2  FILTER" };
    const char* subs[]   = { "INPUT CARD", "EMPTY  -  REV B", "OUTPUT CARD" };

    int lineStart = 66;
    for (int i = 0; i < 3; ++i)
    {
        const auto& box = pathBoxes[i];

        // connecting wire + arrow head
        g.setColour (colours::silkscreen.withAlpha (0.8f));
        g.drawLine ((float) lineStart, (float) y, (float) box.getX() - 2, (float) y, 1.5f);
        juce::Path arrow;
        arrow.addTriangle ((float) box.getX() - 2, (float) y, (float) box.getX() - 9, (float) y - 4,
                           (float) box.getX() - 9, (float) y + 4);
        g.fillPath (arrow);

        if (i == 1)   // the empty CORE slot is drawn dashed
        {
            const float dashes[] = { 5.0f, 4.0f };
            juce::Path outline;
            outline.addRectangle (box.toFloat());
            juce::Path dashed;
            juce::PathStrokeType (1.2f).createDashedStroke (dashed, outline, dashes, 2);
            g.setColour (colours::silkscreen.withAlpha (0.55f));
            g.fillPath (dashed);
        }
        else
        {
            g.setColour (colours::silkscreen.withAlpha (0.85f));
            g.drawRect (box, 1);
        }

        auto text = box.withTrimmedLeft (30);
        g.setColour (colours::silkscreen.withAlpha (i == 1 ? 0.55f : 1.0f));
        g.setFont (panelFont (12.0f));
        g.drawText (titles[i], text.removeFromTop (box.getHeight() / 2).withTrimmedTop (3), juce::Justification::centredLeft);
        g.setFont (panelFont (9.5f, false));
        g.drawText (subs[i], text.withTrimmedBottom (3), juce::Justification::centredLeft);

        lineStart = box.getRight();
    }

    g.setColour (colours::silkscreen.withAlpha (0.8f));
    g.drawLine ((float) lineStart, (float) y, 784.0f, (float) y, 1.5f);

    g.setColour (colours::silkscreen);
    g.setFont (panelFont (12.0f));
    g.drawText ("RUN", runLamp.getRight() + 2, runLamp.getY(), 40, runLamp.getHeight(), juce::Justification::centredLeft);
}

void DatapathEditor::resized()
{
    const int y = 128;
    pathBoxes[0] = { 100, y - 19, 170, 38 };
    pathBoxes[1] = { 330, y - 19, 170, 38 };
    pathBoxes[2] = { 560, y - 19, 170, 38 };
    for (int i = 0; i < 3; ++i)
        pathLamps[i].setBounds (pathBoxes[i].getX() + 4, y - 11, 22, 22);

    runLamp.setBounds (880, y - 12, 24, 24);

    stage1.setBounds (40, 172, StagePanel::width, StagePanel::height);
    stage2.setBounds (40, 404, StagePanel::width, StagePanel::height);
}

void DatapathEditor::timerCallback()
{
    stage1.refresh();
    stage2.refresh();

    auto isOn = [this] (int s)
    {
        return processor.parameters.getRawParameterValue (DatapathProcessor::pid (s, "on"))->load() > 0.5f;
    };
    pathLamps[0].setBrightness (isOn (0) ? 1.0f : 0.0f);
    pathLamps[1].setBrightness (0.0f);   // CORE slot empty this revision
    pathLamps[2].setBrightness (isOn (1) ? 1.0f : 0.0f);

    const auto sinceAudio = juce::Time::getMillisecondCounter() - processor.meters.lastProcessMs.load();
    runLamp.setBrightness (sinceAudio < 250 ? 1.0f : 0.0f);
}
