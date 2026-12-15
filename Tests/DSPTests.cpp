// Offline checks for the VoxWave Master DSP blocks. Exit code 0 = all passed.

#include "../Source/DSP/MasterCompressor.h"
#include "../Source/DSP/MasterEQ.h"
#include "../Source/DSP/MultibandSplitter.h"
#include "../Source/DSP/SoftClipper.h"
#include "../Source/DSP/StereoWidener.h"

#include <cstdio>
#include <vector>

namespace
{
    constexpr double sr = 48000.0;
    int failures = 0;

    void check (bool ok, const char* what, double value)
    {
        std::printf ("%s  %-58s %10.4f\n", ok ? "PASS" : "FAIL", what, value);
        failures += ok ? 0 : 1;
    }

    std::vector<float> sine (float freq, float amplitude, int n)
    {
        std::vector<float> v ((size_t) n);
        for (int i = 0; i < n; ++i)
            v[(size_t) i] = amplitude * (float) std::sin (juce::MathConstants<double>::twoPi * freq * i / sr);
        return v;
    }

    float peak (const std::vector<float>& v, int from)
    {
        float p = 0.0f;
        for (size_t i = (size_t) from; i < v.size(); ++i)
            p = juce::jmax (p, std::abs (v[i]));
        return p;
    }

    float rms (const std::vector<float>& v, int from)
    {
        double s = 0.0;
        for (size_t i = (size_t) from; i < v.size(); ++i)
            s += (double) v[i] * v[i];
        return (float) std::sqrt (s / (double) (v.size() - (size_t) from));
    }

    void testSplitterSumsFlat()
    {
        for (const auto freq : { 40.0f, 120.0f, 1000.0f, 4500.0f, 12000.0f })
        {
            MultibandSplitter splitter;
            splitter.prepare (sr, 48000);
            const auto n = 48000;
            auto in = sine (freq, 0.5f, n);
            std::vector<float> a ((size_t) n), b ((size_t) n), c ((size_t) n), sum ((size_t) n);
            splitter.process (0, in.data(), { a.data(), b.data(), c.data() }, n);
            for (size_t i = 0; i < sum.size(); ++i)
                sum[i] = a[i] + b[i] + c[i];

            const auto db = juce::Decibels::gainToDecibels (rms (sum, n / 2) / rms (in, n / 2));
            char label[96];
            std::snprintf (label, sizeof (label), "splitter sum flat at %.0f Hz (dB deviation)", freq);
            check (std::abs (db) < 0.05f, label, db);
        }
    }

    void testClipperCeiling()
    {
        SoftClipper clipper;
        clipper.prepare (sr);
        clipper.setCeiling (-3.0f);
        clipper.setEnabled (true);
        clipper.reset();

        float maxOut = 0.0f, maxErrBelowKnee = 0.0f;
        for (int i = -4000; i <= 4000; ++i)
        {
            clipper.advance();
            const auto x = (float) i / 1000.0f; // -4..+4
            const auto y = clipper.process (x);
            maxOut = juce::jmax (maxOut, std::abs (y));
            if (std::abs (x) < juce::Decibels::decibelsToGain (-6.0f))
                maxErrBelowKnee = juce::jmax (maxErrBelowKnee, std::abs (y - x));
        }

        check (maxOut <= juce::Decibels::decibelsToGain (-3.0f) + 1.0e-6f, "clipper output <= -3 dB ceiling (peak dBFS)", juce::Decibels::gainToDecibels (maxOut));
        check (maxErrBelowKnee == 0.0f, "clipper transparent below knee (max error)", maxErrBelowKnee);

        // continuity at the knee
        clipper.advance();
        const auto t = juce::Decibels::decibelsToGain (-6.0f);
        const auto jump = std::abs (clipper.process (t + 1.0e-4f) - clipper.process (t - 1.0e-4f));
        check (jump < 3.0e-4f, "clipper continuous at knee (jump)", jump);

        SoftClipper off;
        off.prepare (sr);
        off.setEnabled (false);
        off.reset();
        off.advance();
        check (off.process (2.0f) == 2.0f, "clipper off is bypass", off.process (2.0f));
    }

    void testDrive()
    {
        const auto n = 192000;

        {
            MasterCompressor comp;
            comp.prepare (sr, n);
            auto l = sine (100.0f, 0.9f, n), r = l;
            comp.process (l.data(), r.data(), n, 0.0f);
            check (std::abs (peak (l, n / 2) - 0.9f) < 1.0e-5f, "drive 0 % leaves signal untouched (peak)", peak (l, n / 2));
        }

        // Music-like material: three partials with a 2 Hz level swing of ~12 dB
        std::vector<float> in ((size_t) n);
        for (int i = 0; i < n; ++i)
        {
            const auto t = (double) i / sr;
            const auto envelope = 0.25 + 0.75 * std::pow (0.5 + 0.5 * std::sin (juce::MathConstants<double>::twoPi * 2.0 * t), 2.0);
            const auto w = juce::MathConstants<double>::twoPi * t;
            in[(size_t) i] = (float) (0.3 * envelope * (std::sin (w * 110.0) + 0.7 * std::sin (w * 440.0 + 0.3) + 0.5 * std::sin (w * 1730.0 + 1.1)));
        }

        MasterCompressor comp;
        comp.prepare (sr, n);
        auto l = in, r = in;
        comp.process (l.data(), r.data(), n, 0.8f);

        const auto crestIn  = juce::Decibels::gainToDecibels (peak (in, n / 2) / rms (in, n / 2));
        const auto crestOut = juce::Decibels::gainToDecibels (peak (l, n / 2) / rms (l, n / 2));
        const auto rmsGain = juce::Decibels::gainToDecibels (rms (l, n / 2) / rms (in, n / 2));
        const auto peakGain = juce::Decibels::gainToDecibels (peak (l, n / 2) / peak (in, n / 2));
        check (crestOut < crestIn - 1.0f, "drive 80 % lowers crest factor by > 1 dB (dB)", crestIn - crestOut);
        check (rmsGain > 1.0f, "drive 80 % raises RMS by > 1 dB (dB)", rmsGain);
        check (peakGain < 0.5f, "drive 80 % keeps the peak level (dB change)", peakGain);
        check (comp.getMakeUpDb() > 1.0f, "drive 80 % applies make-up gain (dB)", comp.getMakeUpDb());

        // Full loudness path: DRIVE 100 % + push into the clipper at a -1 dB ceiling
        for (const auto drive : { 0.5f, 1.0f })
        {
            MasterCompressor c;
            c.prepare (sr, n);
            SoftClipper clipper;
            clipper.prepare (sr);
            clipper.setCeiling (-1.0f);
            clipper.setEnabled (true);
            clipper.reset();

            auto x = in, y = in;
            c.process (x.data(), y.data(), n, drive);
            const auto push = juce::Decibels::decibelsToGain (MasterCompressor::pushDb (drive));
            for (auto& v : x)
            {
                clipper.advance();
                v = clipper.process (MasterCompressor::saturate (v * push, drive * 0.3f));
            }

            // Same input normalised to the same -1 dB peak, as a fair "just turn it up" reference
            const auto reference = rms (in, n / 2) * juce::Decibels::decibelsToGain (-1.0f) / peak (in, n / 2);
            const auto gain = juce::Decibels::gainToDecibels (rms (x, n / 2) / reference);
            char label[96];
            std::snprintf (label, sizeof (label), "drive %.0f %% + clip: louder than peak-normalised input (dB)", drive * 100.0f);
            check (gain > (drive > 0.9f ? 6.0f : 2.5f), label, gain);
            std::snprintf (label, sizeof (label), "drive %.0f %% + clip: peak <= -1 dB ceiling (dBFS)", drive * 100.0f);
            check (peak (x, 0) <= juce::Decibels::decibelsToGain (-1.0f) + 1.0e-5f, label, juce::Decibels::gainToDecibels (peak (x, 0)));
        }
    }

    void testEqAndWidth()
    {
        const auto n = 48000;
        MasterEQ eq;
        eq.prepare (sr, n);
        auto l = sine (1000.0f, 0.5f, n), r = l;
        float* io[2] = { l.data(), r.data() };
        eq.process (io, 2, n);
        check (std::abs (peak (l, n / 2) - 0.5f) < 1.0e-5f, "EQ flat is identity (peak)", peak (l, n / 2));

        MasterEQ boost;
        boost.prepare (sr, n);
        boost.setGainDb (MasterEQ::hiMid, 6.0f);
        auto l2 = sine (3000.0f, 0.25f, n), r2 = l2;
        float* io2[2] = { l2.data(), r2.data() };
        boost.process (io2, 2, n);
        const auto gain = juce::Decibels::gainToDecibels (peak (l2, n / 2) / 0.25f);
        check (std::abs (gain - 6.0f) < 0.1f, "EQ HI-MID +6 dB at 3 kHz (dB)", gain);

        StereoWidener widener;
        widener.prepare (sr);
        widener.setWidth (0.0f);
        widener.reset();
        auto wl = sine (500.0f, 0.5f, 1000);
        std::vector<float> wr (wl.size(), 0.0f);
        widener.process (wl.data(), wr.data(), (int) wl.size());
        float diff = 0.0f;
        for (size_t i = 0; i < wl.size(); ++i)
            diff = juce::jmax (diff, std::abs (wl[i] - wr[i]));
        check (diff < 1.0e-6f, "width 0 % is mono (max L-R)", diff);
    }
}

int main()
{
    testSplitterSumsFlat();
    testClipperCeiling();
    testDrive();
    testEqAndWidth();

    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL PASSED" : "FAILED", failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
