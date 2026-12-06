#pragma once

#include <juce_core/juce_core.h>
#include <array>
#include <cmath>
#include <vector>

/** Band-limited single-cycle wavetables with a "vintage analog" flavour,
    used by the "B" waveforms (Sine B, Saw B, Square B, Triangle B, Pulse B).

    These are NOT circuit models of a Minimoog or Prophet 5. They are hand-shaped
    cycles that copy the typical traits of those oscillators:
      - Saw:      slightly bowed ramp (capacitor-charge curvature) and a reset
                  edge with a finite fall time instead of an instant drop
      - Square:   rounded edges and a little "droop" across each half (AC coupling)
      - Triangle: softly rounded peaks (waveshaper / transistor compression)
      - Sine:     a triangle run through a tanh shaper, like analog sine cores,
                  so it carries a few percent of odd harmonics

    Every shape is stored as a mip-map of band-limited tables (about 1/2 octave
    apart), so there's no aliasing across the keyboard. Tweak analogShape() to
    change the character. Tables are built once, on first use.
*/
class WaveTables
{
public:
    static constexpr int kSize         = 2048;   // samples per cycle
    static constexpr int kLevels       = 18;     // mip levels
    static constexpr int kMaxHarmonics = 512;    // harmonics in level 0

    enum Shape { Sine = 0, Saw, Square, Triangle, NumShapes };

    static const WaveTables& get()
    {
        static const WaveTables instance;
        return instance;
    }

    /** Picks the richest level whose top harmonic stays below Nyquist. */
    int levelForFrequency (float freqHz, double sampleRate) const noexcept
    {
        const float allowed = (float) (0.5 * sampleRate) / juce::jmax (1.0f, freqHz);

        for (int k = 0; k < kLevels; ++k)
            if ((float) harmonics[(size_t) k] <= allowed)
                return k;

        return kLevels - 1;
    }

    const float* table (int shape, int level) const noexcept
    {
        return data[(size_t) shape][(size_t) level].data();
    }

    /** Linear-interpolated read, t in [0, 1). */
    static float read (const float* tbl, float t) noexcept
    {
        const float pos  = t * (float) kSize;
        const int   i    = (int) pos;
        const float frac = pos - (float) i;
        const int   i0   = i & (kSize - 1);
        return tbl[i0] + frac * (tbl[i0 + 1] - tbl[i0]);
    }

private:
    static constexpr int kAnalysis = 8192;   // resolution used to analyse the shapes

    WaveTables()
    {
        for (int k = 0; k < kLevels; ++k)
            harmonics[(size_t) k] = juce::jmax (1, (int) std::floor ((double) kMaxHarmonics
                                                                      / std::pow (std::sqrt (2.0), k)));

        std::vector<float> sinT ((size_t) kAnalysis);
        for (int i = 0; i < kAnalysis; ++i)
            sinT[(size_t) i] = (float) std::sin (juce::MathConstants<double>::twoPi * i / kAnalysis);

        auto sinAt = [&sinT] (int idx) { return sinT[(size_t) (idx & (kAnalysis - 1))]; };
        auto cosAt = [&sinAt] (int idx) { return sinAt (idx + kAnalysis / 4); };

        for (int shape = 0; shape < NumShapes; ++shape)
        {
            // 1. the analog-flavoured time-domain cycle
            std::vector<float> y ((size_t) kAnalysis);
            for (int j = 0; j < kAnalysis; ++j)
                y[(size_t) j] = analogShape (shape, (float) j / (float) kAnalysis);

            if (shape == Saw)    smooth (y, (int) (0.012f * kAnalysis));   // finite fall time
            if (shape == Square) smooth (y, (int) (0.020f * kAnalysis));   // rounded edges

            // 2. its Fourier series
            std::array<float, kMaxHarmonics + 1> a {}, b {};
            for (int h = 1; h <= kMaxHarmonics; ++h)
            {
                double sa = 0.0, sb = 0.0;
                for (int j = 0; j < kAnalysis; ++j)
                {
                    const int idx = h * j;
                    sa += (double) y[(size_t) j] * cosAt (idx);
                    sb += (double) y[(size_t) j] * sinAt (idx);
                }
                a[(size_t) h] = (float) (2.0 * sa / kAnalysis);
                b[(size_t) h] = (float) (2.0 * sb / kAnalysis);
            }

            // 3. one band-limited table per mip level
            for (int k = 0; k < kLevels; ++k)
            {
                auto& tbl = data[(size_t) shape][(size_t) k];
                tbl.assign ((size_t) kSize + 1, 0.0f);

                const int H = harmonics[(size_t) k];
                for (int i = 0; i < kSize; ++i)
                {
                    float sum = 0.0f;
                    for (int h = 1; h <= H; ++h)
                    {
                        const int idx = h * i * (kAnalysis / kSize);
                        sum += a[(size_t) h] * cosAt (idx) + b[(size_t) h] * sinAt (idx);
                    }
                    tbl[(size_t) i] = sum;
                }
            }

            // 4. normalise every level by the same factor (peak of the richest level = 1)
            float peak = 0.0f;
            for (int i = 0; i < kSize; ++i)
                peak = juce::jmax (peak, std::abs (data[(size_t) shape][0][(size_t) i]));

            const float gain = peak > 0.0f ? 1.0f / peak : 1.0f;
            for (auto& tbl : data[(size_t) shape])
            {
                for (auto& v : tbl) v *= gain;
                tbl[(size_t) kSize] = tbl[0];   // guard sample for interpolation
            }
        }
    }

    /** Triangle that starts at 0 and rises (phase-aligned with a sine). */
    static float triFromZero (float t) noexcept
    {
        if (t < 0.25f) return 4.0f * t;
        if (t < 0.75f) return 2.0f - 4.0f * t;
        return 4.0f * t - 4.0f;
    }

    static float analogShape (int shape, float t) noexcept
    {
        switch (shape)
        {
            case Sine:
                return std::tanh (1.8f * triFromZero (t) + 0.03f);

            case Saw:
            {
                const float r = 2.0f * t - 1.0f;
                return r + 0.10f * (1.0f - r * r);          // bowed ramp
            }

            case Square:
            {
                const float droop = 0.08f;                  // AC-coupling tilt
                return t < 0.5f ? 1.0f - droop * (t / 0.5f)
                                : -1.0f + droop * ((t - 0.5f) / 0.5f);
            }

            case Triangle:
            default:
                return std::tanh (1.15f * (4.0f * std::abs (t - 0.5f) - 1.0f + 0.04f));
        }
    }

    /** Circular moving average (turns instant edges into short ramps). */
    static void smooth (std::vector<float>& y, int width)
    {
        const int n = (int) y.size();
        width = juce::jmax (1, width);
        std::vector<float> out ((size_t) n);

        double sum = 0.0;
        for (int k = -width / 2; k < width - width / 2; ++k)
            sum += y[(size_t) ((k + n) % n)];

        for (int i = 0; i < n; ++i)
        {
            out[(size_t) i] = (float) (sum / width);
            sum += y[(size_t) ((i + width - width / 2) % n)];
            sum -= y[(size_t) ((i - width / 2 + n) % n)];
        }

        y = std::move (out);
    }

    std::array<int, kLevels> harmonics {};
    std::array<std::array<std::vector<float>, kLevels>, NumShapes> data;
};
