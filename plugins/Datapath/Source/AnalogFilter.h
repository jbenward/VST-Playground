#pragma once

#include <JuceHeader.h>

//==============================================================================
//  AnalogFilter: one "filter card" with a switchable circuit topology.
//
//      in ──► [DRIVE] ──► [ filter circuit ] ──► [LEVEL] ──► mix ──► out
//                              ▲                              ▲
//                     SVF | LADDER | K35             dry (bypass crossfade)
//
//  TOPOLOGIES (all "zero-delay feedback" / TPT models, which behave like the
//  analog circuits they're based on, even with fast knob sweeps):
//
//   SVF    State-variable filter (Oberheim SEM / Steiner style). 12 dB/oct.
//          Clean, smooth, musical resonance. A soft clipper on its input
//          gives it some warmth when you push DRIVE.
//   LADDER Transistor ladder (Moog style). 24 dB/oct. Saturates inside the
//          loop, so heavy DRIVE gets thick and the bass thins out as
//          resonance rises, just like the real thing.
//   K35    Korg-35 (MS-20 style), with the saturator inside the feedback
//          loop. Aggressive and screamy at high resonance, and it will
//          self-oscillate. Low-pass is 12 dB/oct; high-pass is a gentle
//          6 dB/oct at low resonance and sharpens as resonance rises, just
//          like the real MS-20 circuit.
//
//  Switching topology or mode does a ~5 ms fade-out / swap / fade-in so the
//  change never clicks, even with audio running through it.
//==============================================================================
namespace dp
{
enum class Topology { SVF = 0, Ladder, K35 };
enum class Mode     { LowPass = 0, BandPass, HighPass };

struct FilterSettings
{
    bool     enabled  = true;
    Topology topology = Topology::SVF;
    Mode     mode     = Mode::LowPass;
    float    cutoffHz = 1000.0f;
    float    resonance = 0.0f;   // 0..1
    float    driveDb  = 0.0f;    // gain INTO the circuit (pushes the saturation)
    float    levelDb  = 0.0f;    // gain OUT of the stage
};

//------------------------------------------------------------------------------
//  One-pole TPT section: the building block of the Korg-35.
//  (Vadim Zavalishin, "The Art of VA Filter Design"; Will Pirkle's K35 layout.)
struct OnePoleTPT
{
    float G = 0.0f, beta = 0.0f, z = 0.0f;

    float lowpass (float x) noexcept
    {
        const float v = (x - z) * G;
        const float y = v + z;
        z = y + v;
        return y;
    }
    float highpass (float x) noexcept { return x - lowpass (x); }
    float feedback() const noexcept   { return beta * z; }
    void reset() noexcept             { z = 0.0f; }
};

//------------------------------------------------------------------------------
//  Korg-35 filter, one channel. K (0..2) is the loop gain; ~2 = self-oscillation.
class Korg35
{
public:
    void setCoefficients (float g, float k, Mode m) noexcept
    {
        mode = m;
        K = k;
        const float G = g / (1.0f + g);
        alpha0 = 1.0f / (1.0f - K * G + K * G * G);

        for (auto* s : { &a, &b, &c, &bp })
            s->G = G;

        if (mode == Mode::HighPass)
        {
            b.beta = -G / (1.0f + g);       // hpf2
            c.beta = 1.0f / (1.0f + g);     // lpf1
        }
        else
        {
            b.beta = (K - K * G) / (1.0f + g);  // lpf2
            c.beta = -1.0f / (1.0f + g);        // hpf1
        }
    }

    float process (float x) noexcept
    {
        if (mode == Mode::HighPass)
        {
            const float y1  = a.highpass (x);
            const float s35 = b.feedback() + c.feedback();
            const float u   = std::tanh (alpha0 * (y1 + s35));   // the MS-20's diode clipper
            const float y   = K * u;
            c.lowpass (b.highpass (y));
            return y / K;
        }

        const float y1  = a.lowpass (x);
        const float s35 = b.feedback() + c.feedback();
        const float u   = std::tanh (alpha0 * (y1 + s35));
        const float y   = K * b.lowpass (u);
        c.highpass (y);
        const float out = y / K;

        // K35 has no native band-pass: take the resonant low-pass and
        // high-pass it at the same frequency, leaving the resonant peak.
        return mode == Mode::BandPass ? 2.0f * bp.highpass (out) : out;
    }

    void reset() noexcept { a.reset(); b.reset(); c.reset(); bp.reset(); }

private:
    OnePoleTPT a, b, c, bp;
    float K = 0.01f, alpha0 = 1.0f;
    Mode mode = Mode::LowPass;
};

//==============================================================================
class AnalogFilter
{
public:
    static constexpr int maxChannels = 2;

    void prepare (const juce::dsp::ProcessSpec& spec)
    {
        sampleRate = spec.sampleRate;
        numChannels = (int) juce::jmin<juce::uint32> (spec.numChannels, maxChannels);

        juce::dsp::ProcessSpec s = spec;
        s.numChannels = (juce::uint32) numChannels;
        svf.prepare (s);
        ladder.prepare (s);

        dry.setSize (numChannels, (int) spec.maximumBlockSize);

        cutoff.reset (sampleRate, 0.03);
        reso.reset   (sampleRate, 0.03);
        drive.reset  (sampleRate, 0.03);
        level.reset  (sampleRate, 0.03);
        wetMix.reset (sampleRate, 0.01);
        swapGain.reset (sampleRate, 0.005);
        initialised = false;
    }

    void reset()
    {
        svf.reset();
        ladder.reset();
        for (auto& k : k35) k.reset();
    }

    //  Process the block in place. Call from the audio thread only.
    void process (juce::dsp::AudioBlock<float> block, const FilterSettings& s)
    {
        const int chans = juce::jmin ((int) block.getNumChannels(), numChannels);
        const int numSamples = (int) block.getNumSamples();
        jassert (numSamples <= dry.getNumSamples());

        setTargets (s);

        for (int ch = 0; ch < chans; ++ch)
            dry.copyFrom (ch, 0, block.getChannelPointer ((size_t) ch), numSamples);

        // Work in small slices so cutoff/resonance sweeps stay smooth without
        // recalculating coefficients on every single sample.
        for (int start = 0; start < numSamples; start += sliceSize)
        {
            const int n = juce::jmin (sliceSize, numSamples - start);

            handleTopologySwap();

            updateCoefficients (cutoff.skip (n), reso.skip (n));

            const float d0 = drive.getCurrentValue(),    d1 = drive.skip (n);
            const float l0 = level.getCurrentValue(),    l1 = level.skip (n);
            const float m0 = wetMix.getCurrentValue(),   m1 = wetMix.skip (n);
            const float s0 = swapGain.getCurrentValue(), s1 = swapGain.skip (n);

            const bool fullyBypassed = (m0 <= 0.0f && m1 <= 0.0f);
            if (fullyBypassed)
                continue;   // block already holds the dry signal

            // 1. DRIVE
            for (int ch = 0; ch < chans; ++ch)
            {
                auto* x = block.getChannelPointer ((size_t) ch) + start;
                for (int i = 0; i < n; ++i)
                    x[i] *= ramp (d0, d1, i, n);
            }

            // 2. The filter circuit
            switch (active.topology)
            {
                case Topology::SVF:
                    for (int ch = 0; ch < chans; ++ch)
                    {
                        auto* x = block.getChannelPointer ((size_t) ch) + start;
                        for (int i = 0; i < n; ++i)
                            x[i] = svf.processSample (ch, std::tanh (x[i]));
                    }
                    break;

                case Topology::Ladder:
                {
                    auto slice = block.getSubBlock ((size_t) start, (size_t) n)
                                      .getSubsetChannelBlock (0, (size_t) chans);
                    ladder.process (juce::dsp::ProcessContextReplacing<float> (slice));
                    break;
                }

                case Topology::K35:
                    for (int ch = 0; ch < chans; ++ch)
                    {
                        auto* x = block.getChannelPointer ((size_t) ch) + start;
                        for (int i = 0; i < n; ++i)
                            x[i] = k35[ch].process (x[i]);
                    }
                    break;
            }

            // 3. LEVEL, swap fade, and dry/wet crossfade for the ON switch
            for (int ch = 0; ch < chans; ++ch)
            {
                auto* x = block.getChannelPointer ((size_t) ch) + start;
                const auto* d = dry.getReadPointer (ch, start);
                for (int i = 0; i < n; ++i)
                {
                    const float m = ramp (m0, m1, i, n);
                    const float wet = x[i] * ramp (l0, l1, i, n) * ramp (s0, s1, i, n);
                    x[i] = d[i] * (1.0f - m) + wet * m;
                }
            }
        }
    }

private:
    static constexpr int sliceSize = 32;

    static float ramp (float a, float b, int i, int n) noexcept
    {
        return a + (b - a) * ((float) i / (float) n);
    }

    void setTargets (const FilterSettings& s)
    {
        const float maxHz = (float) sampleRate * 0.45f;
        const float hz = juce::jlimit (20.0f, maxHz, s.cutoffHz);
        const float dg = juce::Decibels::decibelsToGain (s.driveDb);
        const float lg = juce::Decibels::decibelsToGain (s.levelDb, -60.0f);
        const float mix = s.enabled ? 1.0f : 0.0f;

        if (! initialised)
        {
            cutoff.setCurrentAndTargetValue (hz);
            reso.setCurrentAndTargetValue (s.resonance);
            drive.setCurrentAndTargetValue (dg);
            level.setCurrentAndTargetValue (lg);
            wetMix.setCurrentAndTargetValue (mix);
            swapGain.setCurrentAndTargetValue (1.0f);
            active.topology = s.topology;
            active.mode = s.mode;
            applyMode();
            reset();
            initialised = true;
        }

        cutoff.setTargetValue (hz);
        reso.setTargetValue (s.resonance);
        drive.setTargetValue (dg);
        level.setTargetValue (lg);
        wetMix.setTargetValue (mix);
        pending.topology = s.topology;
        pending.mode = s.mode;
    }

    //  Topology/mode change: fade out, swap circuits (fresh state), fade in.
    void handleTopologySwap()
    {
        const bool changeWanted = pending.topology != active.topology || pending.mode != active.mode;

        if (changeWanted)
        {
            if (swapGain.getCurrentValue() <= 0.0f)
            {
                active = pending;
                applyMode();
                reset();
                swapGain.setTargetValue (1.0f);
            }
            else
            {
                swapGain.setTargetValue (0.0f);
            }
        }
    }

    void applyMode()
    {
        using SVFType = juce::dsp::StateVariableTPTFilterType;
        using LadderMode = juce::dsp::LadderFilterMode;

        switch (active.mode)
        {
            case Mode::LowPass:  svf.setType (SVFType::lowpass);  ladder.setMode (LadderMode::LPF24); break;
            case Mode::BandPass: svf.setType (SVFType::bandpass); ladder.setMode (LadderMode::BPF24); break;
            case Mode::HighPass: svf.setType (SVFType::highpass); ladder.setMode (LadderMode::HPF24); break;
        }
    }

    void updateCoefficients (float hz, float r)
    {
        switch (active.topology)
        {
            case Topology::SVF:
                svf.setCutoffFrequency (hz);
                // resonance 0..1 -> Q 0.5..20 (exponential feels even across the knob)
                svf.setResonance (0.5f * std::pow (40.0f, r));
                break;

            case Topology::Ladder:
                ladder.setCutoffFrequencyHz (hz);
                ladder.setResonance (juce::jlimit (0.0f, 0.98f, r));
                break;

            case Topology::K35:
            {
                const float g = std::tan (juce::MathConstants<float>::pi * hz / (float) sampleRate);
                const float k = 0.01f + r * 1.97f;   // 1.98 ~ edge of self-oscillation
                for (auto& f : k35)
                    f.setCoefficients (g, k, active.mode);
                break;
            }
        }
    }

    struct Circuit { Topology topology = Topology::SVF; Mode mode = Mode::LowPass; };

    double sampleRate = 44100.0;
    int numChannels = 2;
    bool initialised = false;
    Circuit active, pending;

    juce::dsp::StateVariableTPTFilter<float> svf;
    juce::dsp::LadderFilter<float> ladder;
    Korg35 k35[maxChannels];

    juce::AudioBuffer<float> dry;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> cutoff { 1000.0f };
    juce::SmoothedValue<float> reso, drive { 1.0f }, level { 1.0f }, wetMix { 1.0f }, swapGain { 1.0f };
};
} // namespace dp
