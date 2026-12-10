//==============================================================================
//  Automated checks for the AnalogFilter engine.
//  Runs as a plain console program (no DAW needed) and in CI on every push.
//
//      cmake --build build --target DatapathTests
//      ctest --test-dir build --output-on-failure
//==============================================================================
#include <JuceHeader.h>
#include "../Source/AnalogFilter.h"

namespace
{
constexpr double sr = 48000.0;
constexpr int block = 256;
int failures = 0;

void check (bool ok, const juce::String& what)
{
    std::cout << (ok ? "  [ OK ] " : "  [FAIL] ") << what << "\n";
    if (! ok) ++failures;
}

const char* topoName (dp::Topology t) { return t == dp::Topology::SVF ? "SVF" : t == dp::Topology::Ladder ? "LDR" : "K35"; }
const char* modeName (dp::Mode m)     { return m == dp::Mode::LowPass ? "LP" : m == dp::Mode::BandPass ? "BP" : "HP"; }

//  Feed a sine through a fresh filter, return output RMS / input RMS in dB.
float sineGainDb (dp::FilterSettings s, float freq)
{
    dp::AnalogFilter f;
    f.prepare ({ sr, (juce::uint32) block, 2 });
    juce::AudioBuffer<float> buf (2, block);
    double phase = 0.0, inSq = 0.0, outSq = 0.0;
    const int totalBlocks = (int) (sr * 0.5) / block;   // 0.5 s

    for (int b = 0; b < totalBlocks; ++b)
    {
        for (int i = 0; i < block; ++i)
        {
            const float x = 0.1f * (float) std::sin (phase);   // quiet: measure the linear response
            phase += juce::MathConstants<double>::twoPi * freq / sr;
            buf.setSample (0, i, x);
            buf.setSample (1, i, x);
            if (b >= totalBlocks / 2) inSq += x * x;
        }
        juce::dsp::AudioBlock<float> ab (buf);
        f.process (ab, s);
        if (b >= totalBlocks / 2)   // measure after settling
            for (int i = 0; i < block; ++i)
                outSq += buf.getSample (0, i) * buf.getSample (0, i);
    }
    return juce::Decibels::gainToDecibels ((float) std::sqrt (outSq / inSq), -200.0f);
}
} // namespace

int main()
{
    juce::ScopedJuceInitialiser_GUI init;   // sets up JUCE's internals (message manager etc.)

    const dp::Topology topologies[] = { dp::Topology::SVF, dp::Topology::Ladder, dp::Topology::K35 };
    const dp::Mode modes[] = { dp::Mode::LowPass, dp::Mode::BandPass, dp::Mode::HighPass };

    //--------------------------------------------------------------------------
    std::cout << "Frequency response (cutoff 1 kHz, low resonance)\n";
    for (auto t : topologies)
        for (auto m : modes)
        {
            dp::FilterSettings s;
            s.topology = t; s.mode = m; s.cutoffHz = 1000.0f; s.resonance = 0.1f;
            const float lo = sineGainDb (s, 100.0f), mid = sineGainDb (s, 1000.0f), hi = sineGainDb (s, 10000.0f);
            const juce::String tag = juce::String (topoName (t)) + " " + modeName (m)
                                   + juce::String::formatted ("  100Hz %+6.1f dB | 1kHz %+6.1f dB | 10kHz %+6.1f dB", lo, mid, hi);

            if (m == dp::Mode::LowPass)  check (lo > -3.0f && hi < lo - 18.0f, tag);
            if (m == dp::Mode::HighPass) check (hi > -3.0f && lo < hi - 18.0f, tag);
            if (m == dp::Mode::BandPass) check (mid > lo + 6.0f && mid > hi + 6.0f, tag);
        }

    //--------------------------------------------------------------------------
    std::cout << "Stability: full resonance + full drive + loud noise + fast cutoff sweeps\n";
    for (auto t : topologies)
        for (auto m : modes)
        {
            dp::AnalogFilter f;
            f.prepare ({ sr, (juce::uint32) block, 2 });
            juce::AudioBuffer<float> buf (2, block);
            juce::Random rng (42);
            float peak = 0.0f;
            bool finite = true;

            for (int b = 0; b < 400; ++b)
            {
                for (int ch = 0; ch < 2; ++ch)
                    for (int i = 0; i < block; ++i)
                        buf.setSample (ch, i, rng.nextFloat() * 2.0f - 1.0f);

                dp::FilterSettings s;
                s.topology = t; s.mode = m; s.resonance = 1.0f; s.driveDb = 24.0f;
                s.cutoffHz = (b / 20) % 2 == 0 ? 30.0f : 18000.0f;   // slam the cutoff back and forth

                juce::dsp::AudioBlock<float> ab (buf);
                f.process (ab, s);
                for (int ch = 0; ch < 2; ++ch)
                    for (int i = 0; i < block; ++i)
                    {
                        const float y = buf.getSample (ch, i);
                        finite = finite && std::isfinite (y);
                        peak = juce::jmax (peak, std::abs (y));
                    }
            }
            check (finite && peak < 40.0f,
                   juce::String (topoName (t)) + " " + modeName (m) + juce::String::formatted ("  peak %.2f", peak));
        }

    //--------------------------------------------------------------------------
    std::cout << "Bypass (ON switch off) passes audio untouched\n";
    {
        dp::AnalogFilter f;
        f.prepare ({ sr, (juce::uint32) block, 2 });
        dp::FilterSettings s;
        s.enabled = false; s.topology = dp::Topology::K35; s.resonance = 1.0f; s.driveDb = 24.0f;
        juce::AudioBuffer<float> buf (2, block), ref (2, block);
        juce::Random rng (7);
        float maxErr = 0.0f;
        for (int b = 0; b < 50; ++b)
        {
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < block; ++i)
                    buf.setSample (ch, i, rng.nextFloat() - 0.5f);
            ref.makeCopyOf (buf);
            juce::dsp::AudioBlock<float> ab (buf);
            f.process (ab, s);
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < block; ++i)
                    maxErr = juce::jmax (maxErr, std::abs (buf.getSample (ch, i) - ref.getSample (ch, i)));
        }
        check (maxErr <= 0.0f, juce::String::formatted ("max difference %g", maxErr));
    }

    //--------------------------------------------------------------------------
    std::cout << "Click-free switching: flip topology/mode every 100 ms on a 110 Hz sine\n";
    {
        dp::AnalogFilter f;
        f.prepare ({ sr, (juce::uint32) block, 2 });
        juce::AudioBuffer<float> buf (2, block);
        double phase = 0.0;
        float prev = 0.0f, maxStep = 0.0f;
        int counter = 0;
        for (int b = 0; b < 600; ++b)
        {
            for (int i = 0; i < block; ++i)
            {
                const float x = 0.5f * (float) std::sin (phase);
                phase += juce::MathConstants<double>::twoPi * 110.0 / sr;
                buf.setSample (0, i, x);
                buf.setSample (1, i, x);
            }
            if (b % 19 == 0) ++counter;
            dp::FilterSettings s;
            s.topology = topologies[counter % 3];
            s.mode = (counter / 3) % 2 == 0 ? dp::Mode::LowPass : dp::Mode::HighPass;
            s.cutoffHz = s.mode == dp::Mode::LowPass ? 8000.0f : 30.0f;   // both let 110 Hz through
            s.resonance = 0.1f;

            juce::dsp::AudioBlock<float> ab (buf);
            f.process (ab, s);
            for (int i = 0; i < block; ++i)
            {
                const float y = buf.getSample (0, i);
                if (b > 10) maxStep = juce::jmax (maxStep, std::abs (y - prev));
                prev = y;
            }
        }
        // A 0.5-amplitude 110 Hz sine moves at most ~0.0072 per sample; a click would be far bigger.
        check (maxStep < 0.05f, juce::String::formatted ("largest sample-to-sample jump %.4f", maxStep));
    }

    std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\nSOME TESTS FAILED\n");
    return failures == 0 ? 0 : 1;
}
