#pragma once

#include <juce_core/juce_core.h>
#include <atomic>
#include <cmath>
#include <cstdint>

//==============================================================================
/** Band-limited (PolyBLEP) oscillator: Sine, Saw, Square, Triangle, Pulse, Noise.

    - Pulse has variable width (and is DC-corrected).
    - Noise is white noise (per-oscillator xorshift generator).
    - `phaseOffset` (in cycles) lets another oscillator phase-modulate this one (FM).
    - hasWrapped() / syncReset() allow hard sync from a master oscillator.
*/
class Oscillator
{
public:
    enum Wave { Sine = 0, Saw, Square, Triangle, Pulse, Noise };

    Oscillator() : noiseState (nextNoiseSeed()) {}

    void reset (double startPhase = 0.0) noexcept { phase = startPhase; wrapped = false; }

    void setFrequency (float freqHz, double sampleRate) noexcept
    {
        inc = juce::jlimit (0.0, 0.49, (double) freqHz / sampleRate);
    }

    /** True if the phase accumulator wrapped during the last call to next(). */
    bool hasWrapped() const noexcept { return wrapped; }

    /** Pulls the phase towards 0. amount 1 = full hard sync, 0 = no effect. */
    void syncReset (float amount) noexcept { phase *= (double) (1.0f - amount); }

    float next (int wave, float pulseWidth = 0.5f, float phaseOffset = 0.0f) noexcept
    {
        float t = (float) phase;
        if (phaseOffset != 0.0f)
        {
            t += phaseOffset;
            t -= std::floor (t);
        }

        const float dt = (float) inc;
        float v = 0.0f;

        switch (wave)
        {
            case Sine:
                v = std::sin (juce::MathConstants<float>::twoPi * t);
                break;

            case Saw:
                v = 2.0f * t - 1.0f;
                v -= polyBlep (t, dt);
                break;

            case Square:
                v = pulse (t, dt, 0.5f);
                break;

            case Triangle:
                v = 4.0f * std::abs (t - 0.5f) - 1.0f;
                break;

            case Pulse:
                v = pulse (t, dt, pulseWidth) - (2.0f * pulseWidth - 1.0f);   // remove DC
                break;

            case Noise:
            default:
                v = whiteNoise();
                break;
        }

        phase += inc;
        wrapped = false;
        if (phase >= 1.0)
        {
            phase -= 1.0;
            wrapped = true;
        }
        return v;
    }

private:
    static float polyBlep (float t, float dt) noexcept
    {
        if (t < dt)
        {
            t /= dt;
            return t + t - t * t - 1.0f;
        }
        if (t > 1.0f - dt)
        {
            t = (t - 1.0f) / dt;
            return t * t + t + t + 1.0f;
        }
        return 0.0f;
    }

    static float pulse (float t, float dt, float width) noexcept
    {
        float v = t < width ? 1.0f : -1.0f;
        v += polyBlep (t, dt);

        float t2 = t + (1.0f - width);
        if (t2 >= 1.0f) t2 -= 1.0f;
        v -= polyBlep (t2, dt);
        return v;
    }

    float whiteNoise() noexcept
    {
        noiseState ^= noiseState << 13;
        noiseState ^= noiseState >> 17;
        noiseState ^= noiseState << 5;
        return (float) (int32_t) noiseState * (1.0f / 2147483648.0f);
    }

    static uint32_t nextNoiseSeed() noexcept
    {
        static std::atomic<uint32_t> counter { 0x12345678u };
        return counter.fetch_add (0x9E3779B9u) | 1u;
    }

    double phase = 0.0;
    double inc   = 0.0;
    bool   wrapped = false;
    uint32_t noiseState;
};

//==============================================================================
/** Low frequency oscillator, bipolar output (-1..1). */
class Lfo
{
public:
    enum Shape { Sine = 0, Triangle, Saw, Square, SampleHold };

    void reset() noexcept
    {
        phase   = 0.0;
        shValue = rng.nextFloat() * 2.0f - 1.0f;
    }

    void setRate (float hz, double sampleRate) noexcept
    {
        inc = juce::jlimit (0.0, 0.5, (double) hz / sampleRate);
    }

    float next (int shape) noexcept
    {
        const float t = (float) phase;
        float v = 0.0f;

        switch (shape)
        {
            case Sine:      v = std::sin (juce::MathConstants<float>::twoPi * t); break;
            case Triangle:  v = 4.0f * std::abs (t - 0.5f) - 1.0f;                break;
            case Saw:       v = 2.0f * t - 1.0f;                                  break;
            case Square:    v = t < 0.5f ? 1.0f : -1.0f;                          break;
            case SampleHold:
            default:        v = shValue;                                          break;
        }

        phase += inc;
        if (phase >= 1.0)
        {
            phase -= 1.0;
            shValue = rng.nextFloat() * 2.0f - 1.0f;
        }
        return v;
    }

private:
    double phase = 0.0;
    double inc   = 0.0;
    float  shValue = 0.0f;
    juce::Random rng;
};
