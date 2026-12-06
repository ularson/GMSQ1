#pragma once

#include <juce_core/juce_core.h>
#include <atomic>
#include <cmath>
#include <cstdint>
#include "Wavetable.h"

//==============================================================================
/** Oscillator.

    A waves (Sine ... Noise): computed live, PolyBLEP anti-aliased.
    B waves (Sine B ... Noise B): analog-flavoured band-limited wavetables
    (see Wavetable.h). Pulse B is built from two phase-shifted Saw B reads,
    Noise B is pink-ish noise.

    - `phaseOffset` (in cycles) lets another oscillator phase-modulate this one (FM)
    - `hasWrapped()` / `wrapFraction()` on a master and `nextSynced()` on a slave
      give hard sync with sub-sample accurate reset and a band-limited step.
*/
class Oscillator
{
public:
    enum Wave
    {
        Sine = 0, Saw, Square, Triangle, Pulse, Noise,
        SineB, SawB, SquareB, TriangleB, PulseB, NoiseB
    };

    Oscillator() : tables (&WaveTables::get()), noiseState (nextNoiseSeed()) {}

    void reset (double startPhase = 0.0) noexcept
    {
        phase = startPhase;
        wrapped = false;
        pendingCorrection = 0.0f;
    }

    void setFrequency (float freqHz, double sampleRate) noexcept
    {
        inc = juce::jlimit (0.0, 0.49, (double) freqHz / sampleRate);
        tableLevel = tables->levelForFrequency ((float) (inc * sampleRate), sampleRate);
    }

    /** True if the phase accumulator wrapped during the last call to next(). */
    bool hasWrapped() const noexcept { return wrapped; }

    /** After a wrap: how long ago (in samples, 0..1) the wrap happened, measured at the
        sample that follows it. Lets a slave oscillator reset with sub-sample accuracy. */
    float wrapFraction() const noexcept
    {
        return inc > 0.0 ? (float) juce::jlimit (0.0, 1.0, phase / inc) : 0.0f;
    }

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
            case Saw:
                v = 2.0f * t - 1.0f;
                v -= polyBlep (t, dt);
                break;

            case Square:
                v = pulse (t, dt, 0.5f);
                break;

            case Pulse:
                v = pulse (t, dt, pulseWidth) - (2.0f * pulseWidth - 1.0f);   // remove DC
                break;

            case Noise:   v = whiteNoise(); break;
            case NoiseB:  v = pinkNoise();  break;

            default:      // Sine, Triangle and every wavetable shape
                v = rawValue (wave, t, pulseWidth);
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

    /** Like next(), but hard-synced to a master oscillator.

        syncNow      true when the master wrapped during this sample
        wrapFrac     master.wrapFraction()
        amount       0 = no sync, 1 = full hard sync (phase back to 0)

        The reset happens at the master's exact (sub-sample) wrap time, and the
        resulting step in the waveform is band-limited with a 2-sample polyBLEP
        residual, so a swept slave stays clean instead of aliasing. */
    float nextSynced (int wave, float pulseWidth, float phaseOffset,
                      bool syncNow, float wrapFrac, float amount) noexcept
    {
        float v = next (wave, pulseWidth, phaseOffset);   // sample n, phase is now at n+1

        v += pendingCorrection;                           // tail of a step from the previous sample
        pendingCorrection = 0.0f;

        if (syncNow && amount > 0.0f && wave != Noise && wave != NoiseB)
        {
            const float d = juce::jlimit (0.0f, 1.0f, wrapFrac);

            // slave phase at the instant the master wrapped (d samples before n+1)
            double pInst = phase - inc * (double) d;
            if (pInst < 0.0) pInst += 1.0;

            const double pNew = pInst * (1.0 - (double) amount);

            const float jump = rawValue (wave, wrap01 ((float) pNew + phaseOffset), pulseWidth)
                             - rawValue (wave, wrap01 ((float) pInst + phaseOffset), pulseWidth);

            v += 0.5f * jump * d * d;                                  // before the step
            pendingCorrection = -0.5f * jump * (1.0f - d) * (1.0f - d); // after the step

            phase = pNew + inc * (double) d;
            if (phase >= 1.0) phase -= 1.0;
        }

        return v;
    }

private:
    static float wrap01 (float x) noexcept { return x - std::floor (x); }

    /** Non-band-limited-by-BLEP value of a wave at phase t (wavetables are band-limited already). */
    float rawValue (int wave, float t, float pw) const noexcept
    {
        switch (wave)
        {
            case Sine:      return std::sin (juce::MathConstants<float>::twoPi * t);
            case Saw:       return 2.0f * t - 1.0f;
            case Square:    return t < 0.5f ? 1.0f : -1.0f;
            case Triangle:  return 4.0f * std::abs (t - 0.5f) - 1.0f;
            case Pulse:     return (t < pw ? 1.0f : -1.0f) - (2.0f * pw - 1.0f);

            case SineB:     return WaveTables::read (tables->table (WaveTables::Sine,     tableLevel), t);
            case SawB:      return WaveTables::read (tables->table (WaveTables::Saw,      tableLevel), t);
            case SquareB:   return WaveTables::read (tables->table (WaveTables::Square,   tableLevel), t);
            case TriangleB: return WaveTables::read (tables->table (WaveTables::Triangle, tableLevel), t);

            case PulseB:
            {
                // difference of two Saw B reads: zero-DC pulse that inherits the analog saw shape
                const float* saw = tables->table (WaveTables::Saw, tableLevel);
                return WaveTables::read (saw, wrap01 (t - pw)) - WaveTables::read (saw, t);
            }

            default:        return 0.0f;
        }
    }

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

    /** Pink-ish noise (Paul Kellet filter), like the noise source of an analog synth. */
    float pinkNoise() noexcept
    {
        const float w = whiteNoise();
        b0 = 0.99886f * b0 + w * 0.0555179f;
        b1 = 0.99332f * b1 + w * 0.0750759f;
        b2 = 0.96900f * b2 + w * 0.1538520f;
        b3 = 0.86650f * b3 + w * 0.3104856f;
        b4 = 0.55000f * b4 + w * 0.5329522f;
        b5 = -0.7616f * b5 - w * 0.0168980f;
        const float pink = b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362f;
        b6 = w * 0.115926f;
        return pink * 0.15f;
    }

    static uint32_t nextNoiseSeed() noexcept
    {
        static std::atomic<uint32_t> counter { 0x12345678u };
        return counter.fetch_add (0x9E3779B9u) | 1u;
    }

    const WaveTables* tables;
    double phase = 0.0;
    double inc   = 0.0;
    bool   wrapped = false;
    int    tableLevel = 0;
    float  pendingCorrection = 0.0f;
    uint32_t noiseState;
    float b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
};

//==============================================================================
/** Low frequency oscillator, bipolar output (-1..1). */
class Lfo
{
public:
    enum Shape { Sine = 0, Triangle, Saw, Square, SampleHold, Random };

    void reset (double startPhase = 0.0) noexcept
    {
        phase     = startPhase;
        prevValue = rng.nextFloat() * 2.0f - 1.0f;
        shValue   = rng.nextFloat() * 2.0f - 1.0f;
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
            case Random:    // smooth random: glides to a new random target every cycle
                v = prevValue + (shValue - prevValue) * (t * t * (3.0f - 2.0f * t));
                break;
            case SampleHold:
            default:        v = shValue;                                          break;
        }

        phase += inc;
        if (phase >= 1.0)
        {
            phase -= 1.0;
            prevValue = shValue;
            shValue   = rng.nextFloat() * 2.0f - 1.0f;
        }
        return v;
    }

private:
    double phase = 0.0;
    double inc   = 0.0;
    float  shValue = 0.0f, prevValue = 0.0f;
    juce::Random rng;
};
