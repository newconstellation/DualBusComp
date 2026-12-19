// Offline DSP tests for Dual Bus. Run: ./DualBusTests  (exit code 0 = all passed)
//
// The headline test is the spec's null test: with gain reduction and saturation
// bypassed, Path A and Path B summed against dry in inverse polarity must leave a
// residual below -120 dBFS at every oversampling setting.

#include <juce_core/juce_core.h>
#include "dsp/Engine.h"

#include <cstdio>
#include <functional>
#include <random>

using namespace dbc;

namespace
{
    int failures = 0;

    void check (bool ok, const juce::String& what)
    {
        std::printf ("  [%s] %s\n", ok ? "PASS" : "FAIL", what.toRawUTF8());
        if (! ok) ++failures;
    }

    constexpr double sr = 48000.0;
    constexpr int maxBlock = 512;

    // Musical-ish test signal: kick-like bursts + two sines + noise, peaking near -3 dBFS.
    float testSignal (int i, int ch, std::mt19937& rng)
    {
        std::uniform_real_distribution<float> u (-1.0f, 1.0f);
        const double t = i / sr;
        const double beat = std::fmod (t, 0.5);
        const float kick = (float) (0.5 * std::exp (-beat * 18.0) * std::sin (2.0 * pi * 55.0 * beat * (1.0 + 2.0 * std::exp (-beat * 40.0))));
        const float tone = (float) (0.15 * std::sin (2.0 * pi * 440.0 * t + ch) + 0.08 * std::sin (2.0 * pi * 3150.0 * t));
        return kick + tone + 0.05f * u (rng);
    }

    // Runs the engine over `total` samples with random block sizes. `onBlock` sees each output block.
    void run (Engine& e, const EngineSettings& s, int total, int seed,
              const std::function<void (const juce::AudioBuffer<float>&, int start, int n)>& onBlock,
              const std::function<float (int, int)>& signal = {})
    {
        std::mt19937 rng ((unsigned) seed);
        std::uniform_int_distribution<int> sizes (1, maxBlock);
        juce::AudioBuffer<float> buf (2, maxBlock);
        int pos = 0;
        while (pos < total)
        {
            const int n = std::min (sizes (rng), total - pos);
            buf.setSize (2, n, false, false, true);
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < n; ++i)
                    buf.setSample (c, i, signal ? signal (pos + i, c) : testSignal (pos + i, c, rng));
            e.process (buf, s);
            onBlock (buf, pos, n);
            pos += n;
        }
    }

    EngineSettings heavySettings()
    {
        // Lots of gain reduction and colour everywhere, so the null test proves it is all bypassed.
        EngineSettings s;
        s.aThresh = -30.0f; s.aRatio = 8.0f; s.bThresh = -35.0f; s.bRatio = 20.0f;
        s.bDrive = 12.0f; s.bWarmth = 1.0f; s.softClip = true;
        return s;
    }

    void nullTest()
    {
        std::printf ("Null test (phase check, A + B against dry)\n");

        struct Variant { const char* name; std::function<void (EngineSettings&)> apply; };
        const Variant variants[] = {
            { "Insert, VCA + tape smash", [] (EngineSettings&) {} },
            { "Parallel with dry", [] (EngineSettings& s) { s.parallel = true; s.dryDb = -3.0f; } },
            { "Dual stage opto SS > VCA", [] (EngineSettings& s) { s.aDual = true; s.aChar = Character::OptoSS; } },
            { "Dual stage peak first, FET catcher", [] (EngineSettings& s) { s.aDual = true; s.aPeakFirst = true; s.aChar = Character::OptoTube; s.aPeakChar = Character::FET; } },
            { "B FET all buttons, drive pre", [] (EngineSettings& s) { s.bChar = Character::FET; s.bAllButtons = true; s.bDrivePost = false; } },
            { "B follows A at 5x", [] (EngineSettings& s) { s.bFollowsA = true; s.linkScale = 5.0f; s.linkAmount = 1.0f; } },
            { "Levels +12 / -20 dB", [] (EngineSettings& s) { s.aLevelDb = 12.0f; s.bLevelDb = -20.0f; } },
        };

        for (int os = 0; os <= 3; ++os)
        {
            for (const auto& v : variants)
            {
                Engine e;
                e.prepare (sr, maxBlock, 2);
                auto s = heavySettings();
                v.apply (s);
                s.osIndex = os;
                s.phaseCheck = true;

                float worst = 0.0f;
                e.meters.residual.take();
                run (e, s, (int) sr * 2, 17 + os, [&] (const juce::AudioBuffer<float>& b, int, int n)
                {
                    for (int c = 0; c < 2; ++c)
                        for (int i = 0; i < n; ++i)
                            worst = std::max (worst, std::abs (b.getSample (c, i)));
                });
                const float db = gainToDb (worst);
                check (db < -120.0f, juce::String ((1 << os)) + "x, " + v.name + ": residual " + juce::String (db, 1) + " dBFS");
            }
        }
    }

    void latencyTest()
    {
        std::printf ("Latency report matches the real delay\n");
        for (int os = 0; os <= 3; ++os)
        {
            Engine e;
            e.prepare (sr, maxBlock, 2);
            EngineSettings s;
            s.osIndex = os; s.bOn = false; s.autoGain = 0;
            s.aThresh = 0.0f; s.aKnee = 0.0f;
            const int impulseAt = 1000;
            int peakPos = -1; float peak = 0.0f;
            run (e, s, 8000, 3, [&] (const juce::AudioBuffer<float>& b, int start, int n)
            {
                for (int i = 0; i < n; ++i)
                    if (std::abs (b.getSample (0, i)) > peak) { peak = std::abs (b.getSample (0, i)); peakPos = start + i; }
            }, [&] (int i, int) { return i == impulseAt ? 0.25f : 0.0f; });
            const int measured = peakPos - impulseAt;
            check (measured == e.getLatencySamples(),
                   juce::String ((1 << os)) + "x: reported " + juce::String (e.getLatencySamples()) + ", measured " + juce::String (measured));
        }
    }

    void bypassTest()
    {
        std::printf ("Bypass returns the input, delayed by the reported latency\n");
        Engine e;
        e.prepare (sr, maxBlock, 2);
        EngineSettings s = heavySettings();
        s.bypass = true;
        std::vector<float> in, out;
        run (e, s, 48000, 5, [&] (const juce::AudioBuffer<float>& b, int, int n)
        {
            for (int i = 0; i < n; ++i) out.push_back (b.getSample (0, i));
        }, [&] (int i, int c) { const float v = 0.5f * (float) std::sin (i * 0.031) * (float) std::sin (i * 0.0007); if (c == 0) in.push_back (v); return v; });
        const int lat = e.getLatencySamples();
        float worst = 0.0f;
        for (size_t i = 24000; i < out.size(); ++i)
            worst = std::max (worst, std::abs (out[i] - in[i - (size_t) lat]));
        check (worst < 1.0e-6f, "max difference " + juce::String (gainToDb (worst), 1) + " dBFS");
    }

    float steadyGr (EngineSettings s, float sineDb, MeterValue EngineMeters::* which)
    {
        Engine e;
        e.prepare (sr, maxBlock, 2);
        s.autoGain = 0;
        const float amp = dbToGain (sineDb);
        float last = 0.0f;
        run (e, s, (int) sr * 3, 9, [&] (const juce::AudioBuffer<float>&, int start, int)
        {
            const float v = (e.meters.*which).take (0.0f);
            if (start > sr * 2) last = v;
        }, [&] (int i, int c) { return amp * (float) std::sin (2.0 * pi * 1000.0 * i / sr + c * 0.0); });
        return last;
    }

    void gainReductionTest()
    {
        std::printf ("Static curve and stage behaviour\n");
        EngineSettings s;
        s.bOn = false; s.bFollowsA = false;
        s.aThresh = -20.0f; s.aRatio = 4.0f; s.aKnee = 0.0f; s.aFeedback = 0.0f; s.aDetBlend = 1.0f;
        s.aAttack = 1.0f; s.aRelease = 200.0f; s.aScHpf = 20.0f;
        const float gr = steadyGr (s, -10.0f, &EngineMeters::grA);
        check (std::abs (gr - 7.5f) < 0.6f, "VCA 4:1, 10 dB over threshold: GR " + juce::String (gr, 2) + " dB (expect 7.5)");

        s.aDual = true; s.aChar = Character::OptoSS; s.aPeakOffset = 6.0f; s.aDetBlend = 0.3f;
        // Quiet: only the opto (body) stage should work.
        const float bodyQuiet = steadyGr (s, -18.0f, &EngineMeters::grA1);
        const float peakQuiet = steadyGr (s, -18.0f, &EngineMeters::grA2);
        check (bodyQuiet > 0.3f && peakQuiet < 0.05f,
               "Dual stage, near threshold: body " + juce::String (bodyQuiet, 2) + " dB, catcher " + juce::String (peakQuiet, 2) + " dB");
        // Transients the opto is too slow for: the catcher grabs them.
        {
            Engine e;
            e.prepare (sr, maxBlock, 2);
            auto t = s; t.autoGain = 0;
            float catcher = 0.0f;
            run (e, t, (int) sr * 3, 11, [&] (const juce::AudioBuffer<float>&, int start, int)
            {
                const float v = e.meters.grA2.take (0.0f);
                if (start > sr) catcher = std::max (catcher, v);
            }, [&] (int i, int) {
                const bool spike = (i % 12000) < 240;   // 5 ms hit every 250 ms
                return dbToGain (spike ? -2.0f : -20.0f) * (float) std::sin (2.0 * pi * 200.0 * i / sr);
            });
            check (catcher > 1.0f, "Dual stage, 18 dB transients: catcher " + juce::String (catcher, 2) + " dB");
        }

        // B follows A at 2x with full link: B GR ~= 2 * A GR.
        EngineSettings f;
        f.bFollowsA = true; f.linkScale = 2.0f; f.linkAmount = 1.0f;
        f.aThresh = -20.0f; f.aRatio = 2.0f; f.aKnee = 0.0f; f.aDetBlend = 1.0f; f.aFeedback = 0.0f; f.aScHpf = 20.0f; f.bScHpf = 20.0f;
        const float a = steadyGr (f, -14.0f, &EngineMeters::grA);
        const float b = steadyGr (f, -14.0f, &EngineMeters::grB);
        check (std::abs (b - 2.0f * a) < 0.3f, "B follows A 2x: A " + juce::String (a, 2) + " dB, B " + juce::String (b, 2) + " dB");
    }

    // Path B drive meter: how loud the added harmonics are against the Path B signal.
    void driveMeterTest()
    {
        std::printf ("Path B drive meter\n");
        auto measure = [] (float drive, float warmth, float sineDb)
        {
            EngineSettings s;
            s.bDrive = drive; s.bWarmth = warmth; s.autoGain = 0;
            Engine e;
            e.prepare (sr, maxBlock, 2);
            float last = -200.0f;
            const float amp = dbToGain (sineDb);
            run (e, s, (int) sr * 2, 3, [&] (const juce::AudioBuffer<float>&, int start, int)
            {
                const float v = e.meters.bDrive.take();
                if (start > sr) last = std::max (last, v);
            }, [&] (int i, int c) { return amp * (float) std::sin (2.0 * pi * 220.0 * i / sr + c); });
            return last;
        };
        const float off = measure (0.0f, 0.0f, -18.0f);
        const float def = measure (4.5f, 0.4f, -18.0f);
        const float hot = measure (12.0f, 0.4f, -18.0f);
        const float max = measure (18.0f, 1.0f, -6.0f);
        std::printf ("    drive 0: %.1f dB, default: %.1f dB, 12 dB: %.1f dB, 18 dB hot: %.1f dB\n", off, def, hot, max);
        check (def > off && hot > def && max > hot, "drive meter rises with drive");
    }

    // FB/FF blend is gain matched: steady-state GR is the same at any blend.
    void fbFfGainMatchTest()
    {
        std::printf ("FB/FF blend gain match\n");
        for (float ratio : { 2.0f, 4.0f, 10.0f })
        {
            EngineSettings s;
            s.bOn = false; s.bFollowsA = false;
            s.aThresh = -20.0f; s.aRatio = ratio; s.aKnee = 0.0f; s.aDetBlend = 1.0f;
            s.aAttack = 1.0f; s.aRelease = 200.0f; s.aScHpf = 20.0f;
            float gr[3];
            const float fbs[3] = { 0.0f, 0.5f, 1.0f };
            for (int i = 0; i < 3; ++i) { s.aFeedback = fbs[i]; gr[i] = steadyGr (s, -10.0f, &EngineMeters::grA); }
            const float spread = std::max ({ gr[0], gr[1], gr[2] }) - std::min ({ gr[0], gr[1], gr[2] });
            check (spread < 0.3f, juce::String (ratio, 0) + ":1  FF " + juce::String (gr[0], 2) + " dB, 50/50 " + juce::String (gr[1], 2)
                                  + " dB, FB " + juce::String (gr[2], 2) + " dB");
        }
    }

    // A UI frame with no new audio block must hold the last reading, not drop to zero.
    void meterHoldTest()
    {
        std::printf ("Meter hold between audio blocks\n");
        MeterValue v;
        float last = 0.0f;
        v.pushMax (6.0f);
        const float first = v.takeOrHold (last);
        const float again = v.takeOrHold (last);   // no push in between
        v.pushMax (2.0f);
        const float next = v.takeOrHold (last);
        check (juce::exactlyEqual (first, 6.0f) && juce::exactlyEqual (again, 6.0f) && juce::exactlyEqual (next, 2.0f),
               "held " + juce::String (again, 1) + " dB with no new block, then " + juce::String (next, 1));
        check (juce::exactlyEqual (v.take (0.0f), 0.0f), "take() still returns the floor when stale");
    }

    void stabilityTest()
    {
        std::printf ("Random settings, odd block sizes, sample rates\n");
        std::mt19937 rng (1234);
        std::uniform_real_distribution<float> u (0.0f, 1.0f);
        bool allFinite = true; float worstPeak = 0.0f;
        for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
        {
            for (int trial = 0; trial < 6; ++trial)
            {
                Engine e;
                e.prepare (rate, maxBlock, trial % 3 == 0 ? 1 : 2);
                EngineSettings s;
                s.osIndex = trial % 4;
                s.aDual = u (rng) > 0.5f; s.aPeakFirst = u (rng) > 0.5f;
                s.aChar = toCharacterA ((int) (u (rng) * 2.99f)); s.aPeakChar = toPeakCharacter (u (rng) > 0.5f);
                s.bChar = toCharacterB (u (rng) > 0.5f); s.bAllButtons = u (rng) > 0.7f;
                s.aThresh = -40.0f * u (rng); s.bThresh = -40.0f * u (rng);
                s.aAutoRel = u (rng) > 0.5f; s.bAutoRel = u (rng) > 0.5f;
                s.bDrive = 18.0f * u (rng); s.bWarmth = u (rng); s.parallel = u (rng) > 0.5f;
                s.softClip = u (rng) > 0.5f; s.aScHpf = 20.0f + 280.0f * u (rng); s.aScSlope = trial % 3;
                s.bScLpf = 2000.0f + 18000.0f * u (rng);
                // FB/FF blend at the extremes too, with fast attacks and high ratios.
                s.aFeedback = trial % 4 == 0 ? 1.0f : u (rng); s.aRatio = 1.5f + 8.5f * u (rng); s.aAttack = trial % 4 == 0 ? 0.1f : 0.1f + 29.9f * u (rng);
                run (e, s, (int) rate, trial, [&] (const juce::AudioBuffer<float>& b, int, int n)
                {
                    for (int c = 0; c < b.getNumChannels(); ++c)
                        for (int i = 0; i < n; ++i)
                        {
                            const float v = b.getSample (c, i);
                            if (! std::isfinite (v)) allFinite = false;
                            worstPeak = std::max (worstPeak, std::abs (v));
                        }
                });
            }
        }
        check (allFinite, "no NaN or inf in 24 random runs");
        check (worstPeak < 8.0f, "output stays bounded (peak " + juce::String (gainToDb (worstPeak), 1) + " dBFS)");
    }

    void loudnessTest()
    {
        std::printf ("LUFS-S meter\n");
        for (double rate : { 44100.0, 48000.0, 96000.0 })
        {
            ShortTermLoudness m;
            m.prepare (rate);
            const float amp = dbToGain (-20.0f);
            for (int i = 0; i < (int) (rate * 4); ++i)
            {
                const float v = amp * (float) std::sin (2.0 * pi * 1000.0 * i / rate);
                m.process (v, v);
            }
            // 1 kHz stereo sine at -20 dBFS peak reads about -20 LUFS.
            check (std::abs (m.getLufs() + 20.0f) < 0.25f, juce::String (rate / 1000.0, 1) + " kHz: " + juce::String (m.getLufs(), 2) + " LUFS (expect -20)");
        }
    }
}

int main()
{
    nullTest();
    latencyTest();
    bypassTest();
    gainReductionTest();
    driveMeterTest();
    meterHoldTest();
    fbFfGainMatchTest();
    stabilityTest();
    loudnessTest();
    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL PASSED" : "FAILED", failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
