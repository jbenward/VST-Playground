#pragma once

#include <JuceHeader.h>

//==============================================================================
//  Front-panel hardware, drawn in code (no image files), in the spirit of the
//  DEC PDP-8/e and the Altair / IMSAI 8080 consoles.
//
//    Led              a red indicator lamp with a soft glow (brightness 0..1)
//    PaddleSwitch     a PDP-8/e style rocker paddle (up = 0, down = 1)
//    ChoiceSwitchBank a row of paddles + lamps acting as radio buttons for a
//                     choice parameter (topology, mode)
//    ToggleUnit       one paddle + lamp for an on/off parameter
//    LedRegister      a row of lamps showing a number in binary, grouped in
//                     threes like an octal front panel
//    LedMeter         a lamp bar graph for signal level
//    PanelLookAndFeel chrome knobs and amber value readouts
//==============================================================================
namespace panel
{
namespace colours
{
    const juce::Colour bezel      { 0xffd8d1c0 };
    const juce::Colour bezelShade { 0xffa59d89 };
    const juce::Colour face       { 0xff16171a };
    const juce::Colour silkscreen { 0xffece5d3 };
    const juce::Colour orange     { 0xffd2532a };
    const juce::Colour amber      { 0xffe2a53c };
    const juce::Colour rust       { 0xffa8371c };
    const juce::Colour ochre      { 0xffc9a24a };
    const juce::Colour ledOn      { 0xffff3b22 };
    const juce::Colour ledOff     { 0xff3d0e09 };
    const juce::Colour readout    { 0xffffb54a };
}

inline juce::Font panelFont (float size, bool bold = true)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
}

inline juce::Font monoFont (float size)
{
    return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), size, juce::Font::bold));
}

//==============================================================================
class Led : public juce::Component
{
public:
    Led() { setInterceptsMouseClicks (false, false); }

    void setBrightness (float b)
    {
        b = juce::jlimit (0.0f, 1.0f, b);
        if (std::abs (b - brightness) > 0.004f) { brightness = b; repaint(); }
    }

    void paint (juce::Graphics& g) override
    {
        const auto area = getLocalBounds().toFloat();
        const float d = juce::jmin (area.getWidth(), area.getHeight()) * 0.56f;
        const auto c = area.getCentre();
        const auto lens = juce::Rectangle<float> (d, d).withCentre (c);

        if (brightness > 0.02f)   // glow spilling onto the panel
        {
            const float r = d * 0.95f;
            juce::ColourGradient glow (colours::ledOn.withAlpha (0.55f * brightness), c,
                                       colours::ledOn.withAlpha (0.0f), c.translated (r, 0), true);
            g.setGradientFill (glow);
            g.fillEllipse (juce::Rectangle<float> (r * 2, r * 2).withCentre (c));
        }

        g.setColour (juce::Colour (0xff050505));          // bezel ring
        g.fillEllipse (lens.expanded (2.0f));
        g.setColour (juce::Colour (0xff2a2a2a));
        g.drawEllipse (lens.expanded (2.0f), 0.8f);

        const auto lit = colours::ledOff.interpolatedWith (colours::ledOn, brightness);
        juce::ColourGradient body (lit.brighter (0.25f + 0.4f * brightness), c.translated (-d * 0.15f, -d * 0.2f),
                                   lit.darker (0.6f), c.translated (d * 0.5f, d * 0.5f), true);
        g.setGradientFill (body);
        g.fillEllipse (lens);

        g.setColour (juce::Colours::white.withAlpha (0.18f + 0.35f * brightness));   // specular
        g.fillEllipse (juce::Rectangle<float> (d * 0.32f, d * 0.22f).withCentre (c.translated (-d * 0.14f, -d * 0.22f)));
    }

private:
    float brightness = 0.0f;
};

//==============================================================================
class PaddleSwitch : public juce::Button
{
public:
    explicit PaddleSwitch (juce::Colour c) : juce::Button ({}), colour (c)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void paintButton (juce::Graphics& g, bool hover, bool pressed) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.0f);

        g.setColour (juce::Colour (0xff09090a));    // slot in the panel
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (juce::Colour (0xff2b2b2e));
        g.drawRoundedRectangle (r, 3.0f, 1.0f);

        const bool down = getToggleState();
        auto base = colour;
        if (hover)   base = base.brighter (0.12f);
        if (pressed) base = base.darker (0.1f);

        auto p = r.reduced (3.0f, 3.0f);
        const float h = p.getHeight();

        // Up: the paddle stands tall and we see mostly its front face.
        // Down: it's tipped toward you, so the lit top surface dominates.
        const float topH   = down ? h * 0.46f : h * 0.14f;
        const float frontH = down ? h * 0.30f : h * 0.62f;
        const float y0     = down ? p.getY() + h * 0.22f : p.getY();

        auto topFace = juce::Rectangle<float> (p.getX(), y0, p.getWidth(), topH);
        juce::ColourGradient topGrad (base.brighter (0.45f), topFace.getTopLeft(),
                                      base.brighter (0.1f), topFace.getBottomLeft(), false);
        g.setGradientFill (topGrad);
        g.fillRoundedRectangle (topFace, 2.0f);

        juce::Path front;   // front face narrows slightly toward the panel
        const float fy = topFace.getBottom();
        const float inset = p.getWidth() * 0.06f;
        front.startNewSubPath (p.getX(), fy);
        front.lineTo (p.getRight(), fy);
        front.lineTo (p.getRight() - inset, fy + frontH);
        front.lineTo (p.getX() + inset, fy + frontH);
        front.closeSubPath();
        juce::ColourGradient frontGrad (base, { p.getX(), fy }, base.darker (0.45f), { p.getX(), fy + frontH }, false);
        g.setGradientFill (frontGrad);
        g.fillPath (front);

        g.setColour (juce::Colours::black.withAlpha (0.55f));   // shadow under the paddle
        g.fillRect (p.getX() + inset, fy + frontH, p.getWidth() - 2 * inset, 3.0f);

        g.setColour (juce::Colours::white.withAlpha (0.25f));   // edge highlight
        g.drawLine (topFace.getX() + 2, topFace.getY() + 1, topFace.getRight() - 2, topFace.getY() + 1, 1.0f);
    }

private:
    juce::Colour colour;
};

//==============================================================================
class ChoiceSwitchBank : public juce::Component
{
public:
    ChoiceSwitchBank (juce::RangedAudioParameter& param, juce::StringArray labelsToUse, juce::Colour c)
        : labels (std::move (labelsToUse)),
          attachment (param, [this] (float v) { setSelected (juce::roundToInt (v)); })
    {
        for (int i = 0; i < labels.size(); ++i)
        {
            auto* s = switches.add (new PaddleSwitch (c));
            s->setTooltip (param.getName (64) + ": " + labels[i]);
            s->onClick = [this, i] { attachment.setValueAsCompleteGesture ((float) i); };
            addAndMakeVisible (s);
            addAndMakeVisible (leds.add (new Led()));
        }
        attachment.sendInitialUpdate();
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (colours::silkscreen);
        g.setFont (panelFont (12.0f));
        for (int i = 0; i < labels.size(); ++i)
            g.drawText (labels[i], switches[i]->getBounds().withY (labelY).withHeight (16),
                        juce::Justification::centred);
    }

    void resized() override
    {
        const int n = switches.size();
        const int w = getWidth() / n;
        for (int i = 0; i < n; ++i)
        {
            auto col = juce::Rectangle<int> (i * w, 0, w, getHeight());
            leds[i]->setBounds (col.removeFromTop (24));
            col.removeFromTop (8);
            switches[i]->setBounds (col.removeFromTop (paddleHeight).reduced (4, 0));
            labelY = col.getY() + 4;
        }
    }

    static constexpr int paddleHeight = 78;

private:
    void setSelected (int index)
    {
        for (int i = 0; i < switches.size(); ++i)
        {
            switches[i]->setToggleState (i == index, juce::dontSendNotification);
            leds[i]->setBrightness (i == index ? 1.0f : 0.0f);
        }
    }

    juce::StringArray labels;
    juce::OwnedArray<PaddleSwitch> switches;
    juce::OwnedArray<Led> leds;
    juce::ParameterAttachment attachment;
    int labelY = 0;
};

//==============================================================================
class ToggleUnit : public juce::Component
{
public:
    ToggleUnit (juce::RangedAudioParameter& param, juce::String labelText, juce::Colour c)
        : paddle (c), label (std::move (labelText))
    {
        paddle.setClickingTogglesState (true);
        paddle.setTooltip (param.getName (64));
        paddle.onStateChange = [this] { refresh(); };
        addAndMakeVisible (paddle);
        addAndMakeVisible (lamp);
        attachment = std::make_unique<juce::ButtonParameterAttachment> (param, paddle);
        refresh();
    }

    void refresh() { lamp.setBrightness (paddle.getToggleState() ? 1.0f : 0.0f); }

    void paint (juce::Graphics& g) override
    {
        g.setColour (colours::silkscreen);
        g.setFont (panelFont (12.0f));
        g.drawText (label, paddle.getBounds().withY (paddle.getBottom() + 4).withHeight (16),
                    juce::Justification::centred);
    }

    void resized() override
    {
        auto col = getLocalBounds();
        lamp.setBounds (col.removeFromTop (24));
        col.removeFromTop (8);
        paddle.setBounds (col.removeFromTop (ChoiceSwitchBank::paddleHeight).reduced (4, 0));
    }

private:
    PaddleSwitch paddle;
    Led lamp;
    juce::String label;
    std::unique_ptr<juce::ButtonParameterAttachment> attachment;
};

//==============================================================================
class LedRegister : public juce::Component
{
public:
    explicit LedRegister (int numBits) : bits (numBits)
    {
        for (int i = 0; i < bits; ++i)
            addAndMakeVisible (leds.add (new Led()));
    }

    void setValue (juce::uint32 v)
    {
        for (int i = 0; i < bits; ++i)   // leftmost lamp = most significant bit
            leds[i]->setBrightness (((v >> (bits - 1 - i)) & 1u) ? 1.0f : 0.0f);
    }

    void paint (juce::Graphics& g) override
    {
        // Octal grouping brackets under the lamps, IMSAI style.
        g.setColour (colours::silkscreen.withAlpha (0.85f));
        const int y = 27;
        for (int grp = 0; grp < bits; grp += 3)
        {
            const auto first = leds[grp]->getBounds();
            const auto last  = leds[juce::jmin (grp + 2, bits - 1)]->getBounds();
            const float x0 = (float) first.getX() + 3, x1 = (float) last.getRight() - 3;
            g.drawLine (x0, (float) y, x1, (float) y, 1.2f);
            g.drawLine (x0, (float) y - 4, x0, (float) y, 1.2f);
            g.drawLine (x1, (float) y - 4, x1, (float) y, 1.2f);
        }
    }

    void resized() override
    {
        const float w = (float) getWidth() / (float) bits;
        for (int i = 0; i < bits; ++i)
            leds[i]->setBounds (juce::roundToInt (i * w), 0, juce::roundToInt (w), 24);
    }

private:
    int bits;
    juce::OwnedArray<Led> leds;
};

//==============================================================================
class LedMeter : public juce::Component
{
public:
    explicit LedMeter (int numLeds = 8) : count (numLeds)
    {
        for (int i = 0; i < count; ++i)
            addAndMakeVisible (leds.add (new Led()));
    }

    //  Feed the latest peak (linear gain). Each lamp = 6 dB, top lamp = 0 dBFS.
    void setLevel (float peak)
    {
        const float db = juce::Decibels::gainToDecibels (peak, -100.0f);
        display = juce::jmax (db, display - 1.5f);   // gentle fall-back
        for (int i = 0; i < count; ++i)
        {
            const float threshold = -6.0f * (float) (count - 1 - i);
            leds[i]->setBrightness (juce::jlimit (0.0f, 1.0f, (display - threshold + 6.0f) / 6.0f));
        }
    }

    void resized() override
    {
        const float w = (float) getWidth() / (float) count;
        for (int i = 0; i < count; ++i)
            leds[i]->setBounds (juce::roundToInt (i * w), 0, juce::roundToInt (w), getHeight());
    }

private:
    int count;
    float display = -100.0f;
    juce::OwnedArray<Led> leds;
};

//==============================================================================
class PanelLookAndFeel : public juce::LookAndFeel_V4
{
public:
    PanelLookAndFeel()
    {
        setColour (juce::Slider::textBoxTextColourId, colours::readout);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colour (0xff070707));
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colour (0xff34343a));
        setColour (juce::Slider::textBoxHighlightColourId, colours::orange.withAlpha (0.5f));
        setColour (juce::TextEditor::textColourId, colours::readout);
        setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xff0b0b0c));
        setColour (juce::TooltipWindow::textColourId, colours::readout);
        setColour (juce::TooltipWindow::outlineColourId, colours::orange);
    }

    juce::Font getLabelFont (juce::Label&) override { return monoFont (13.0f); }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override
    {
        const auto area = juce::Rectangle<int> (x, y, w, h).toFloat();
        const float size = juce::jmin (area.getWidth(), area.getHeight());
        const auto c = area.getCentre();
        const float rOuter = size * 0.5f - 2.0f;
        const float rKnob  = rOuter - 9.0f;
        const float angle  = startAngle + pos * (endAngle - startAngle);

        // Silkscreen scale: 11 ticks, the lit arc shows the current value.
        for (int i = 0; i <= 10; ++i)
        {
            const float a = startAngle + (float) i / 10.0f * (endAngle - startAngle);
            const float len = (i % 5 == 0) ? 6.0f : 3.5f;
            const auto p0 = c.getPointOnCircumference (rOuter - len, a);
            const auto p1 = c.getPointOnCircumference (rOuter, a);
            g.setColour (colours::silkscreen.withAlpha (0.8f));
            g.drawLine ({ p0, p1 }, 1.4f);
        }
        juce::Path arc;
        arc.addCentredArc (c.x, c.y, rOuter - 7.5f, rOuter - 7.5f, 0.0f, startAngle, angle, true);
        g.setColour (colours::orange.withAlpha (0.85f));
        g.strokePath (arc, juce::PathStrokeType (2.0f));

        // Knob skirt with knurled edge
        const auto knob = juce::Rectangle<float> (rKnob * 2, rKnob * 2).withCentre (c);
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.fillEllipse (knob.translated (0, 2.5f).expanded (1.5f));
        juce::ColourGradient skirt (juce::Colour (0xff4a4b50), knob.getTopLeft(),
                                    juce::Colour (0xff121214), knob.getBottomRight(), false);
        g.setGradientFill (skirt);
        g.fillEllipse (knob);
        g.setColour (juce::Colour (0xff6a6b70).withAlpha (0.7f));
        for (int i = 0; i < 36; ++i)
        {
            const float a = (float) i / 36.0f * juce::MathConstants<float>::twoPi;
            g.drawLine ({ c.getPointOnCircumference (rKnob - 3.0f, a), c.getPointOnCircumference (rKnob - 0.5f, a) }, 0.8f);
        }

        // Brushed chrome cap
        const auto cap = knob.reduced (rKnob * 0.22f);
        juce::ColourGradient chrome (juce::Colour (0xffe9e9ea), cap.getTopLeft(),
                                     juce::Colour (0xff6f7075), cap.getBottomRight(), false);
        chrome.addColour (0.45, juce::Colour (0xffb7b8bb));
        chrome.addColour (0.55, juce::Colour (0xff8d8e92));
        g.setGradientFill (chrome);
        g.fillEllipse (cap);
        g.setColour (juce::Colours::black.withAlpha (0.4f));
        g.drawEllipse (cap, 1.0f);

        // Pointer line
        g.setColour (juce::Colour (0xff111111));
        g.drawLine ({ c.getPointOnCircumference (rKnob * 0.25f, angle),
                      c.getPointOnCircumference (rKnob - 3.0f, angle) }, 3.0f);
        g.setColour (colours::orange);
        g.drawLine ({ c.getPointOnCircumference (rKnob * 0.78f, angle),
                      c.getPointOnCircumference (rKnob - 3.0f, angle) }, 3.0f);
    }
};
} // namespace panel
