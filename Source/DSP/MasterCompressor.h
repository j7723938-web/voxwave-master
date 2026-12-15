#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

/** Feed-forward, stereo-linked compressor with a soft knee. Gain smoothing
    runs in the dB domain (attack while the reduction grows, release while it
    shrinks). Used for the three internal band compressors and as the core of
    MasterCompressor. */
class Compressor
{
public:
    struct Settings
    {
        float thresholdDb = 0.0f;
        float ratio       = 2.0f;
        float attackMs    = 10.0f;
        float releaseMs   = 100.0f;
        float kneeDb      = 6.0f;
    };

    void prepare (double sampleRate);
    void reset() noexcept { reductionDb = 0.0f; }
    void setTimes (float attackMs, float releaseMs) noexcept;

    /** Returns the gain reduction in dB (>= 0) for the given detector level. */
    float computeReductionDb (float detectorLevel, float thresholdDb, float ratio, float kneeDb) noexcept;

    /** Compresses the stereo pair (right may be nullptr) in place. Returns the
        largest gain reduction of the block in dB. */
    float process (float* left, float* right, int numSamples, const Settings&) noexcept;

private:
    double sampleRate = 44100.0;
    float attackCoeff = 0.0f, releaseCoeff = 0.0f, setAttackMs = -1.0f, setReleaseMs = -1.0f;
    float reductionDb = 0.0f;
};

/** The DRIVE stage: wide-band glue compressor (4:1, 10 ms / 100 ms) whose
    threshold falls from 0 to -30 dBFS as drive goes from 0 to 100 %, with an
    automatic make-up gain, plus a
    gentle tanh saturation (applied by the processor inside the oversampled
    section via saturate()).

    Make-up: slow peak followers (instant attack, 2 s release) track the input
    and the compressed signal; the make-up is their difference, smoothed (300 ms up,
    1.5 s down) and frozen near silence. The compressor therefore gives
    back what it took off the peaks: the peak level stays about the same while
    the body, and with it RMS/LUFS, comes up. It is capped at the gain the
    static curve can remove at the current threshold.
*/
class MasterCompressor
{
public:
    static constexpr float ratio = 4.0f;
    static constexpr float attackMs = 10.0f, releaseMs = 100.0f;
    static constexpr float maxThresholdDropDb = 30.0f;

    void prepare (double sampleRate, int maxBlockSize);
    void reset();

    /** drive: 0..1. Processes in place; right may be nullptr. */
    void process (float* left, float* right, int numSamples, float drive) noexcept;

    /** Largest gain reduction of the last block (dB, >= 0). */
    float getBlockGainReduction() const noexcept { return blockReductionDb; }
    float getMakeUpDb() const noexcept { return makeUpDb; }

    /** Extra gain that DRIVE pushes into the soft clipper while CLIP is on:
        0 dB at 0 %, 2 dB at 25 %, 5 dB at 50 %, 7.5 dB at 70 %, 12 dB at 100 %. The clipper's
        ceiling holds the peaks, so this is where the audible loudness comes from. */
    static constexpr float maxPushDb = 12.0f;
    static float pushDb (float drive) noexcept
    {
        const auto d = juce::jlimit (0.0f, 1.0f, drive);
        return maxPushDb * std::pow (d, 1.3f);
    }

    /** Dezent saturation: (1 - a) x + a tanh(x), with a = drive * 0.3.
        Unity gain for small signals. */
    static float saturate (float x, float amount) noexcept
    {
        return x + amount * (std::tanh (x) - x);
    }

private:
    Compressor core;
    juce::SmoothedValue<float> smoothedDrive;
    double sampleRate = 44100.0;

    float inputPeak = 0.0f, compressedPeak = 0.0f, peakReleaseCoeff = 0.0f;
    float makeUpRiseCoeff = 0.0f, makeUpFallCoeff = 0.0f, makeUpDb = 0.0f;
    float blockReductionDb = 0.0f;
};
