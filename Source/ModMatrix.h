#pragma once

#include "Parameters.h"

/** Table-style modulation matrix.

    One amount (-1..1, shown as -100..100 %) for every (destination, source) pair.
    A destination's modulation is the sum of  source value x amount  over all sources;
    the voice then interprets each destination's total in its own units
    (semitones, octaves, linear gain...).
*/
struct ModMatrix
{
    std::array<std::array<float, NumSources>, NumDests> amount {};
    std::array<float, NumDests> out {};

    void process (const std::array<float, NumSources>& sources) noexcept
    {
        for (int d = 0; d < NumDests; ++d)
        {
            float sum = 0.0f;
            for (int s = 0; s < NumSources; ++s)
                sum += sources[(size_t) s] * amount[(size_t) d][(size_t) s];

            out[(size_t) d] = sum;
        }
    }

    float get (int dest) const noexcept { return out[(size_t) dest]; }
};
