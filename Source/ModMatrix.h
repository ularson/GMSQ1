#pragma once

#include "Parameters.h"

/** Simple N-slot modulation matrix.

    Each slot routes one source (value in roughly -1..1 or 0..1) to one
    destination, scaled by a bipolar amount (-1..1). Several slots can feed the
    same destination; their contributions are summed in `out`.
    The voice then interprets each destination's summed value in its own units
    (semitones, octaves, linear gain...).
*/
struct ModMatrix
{
    struct Slot
    {
        int   source = SrcNone;
        int   dest   = DstNone;
        float amount = 0.0f;
    };

    std::array<Slot,  kNumSlots> slots {};
    std::array<float, NumDests>  out   {};

    void process (const std::array<float, NumSources>& sources) noexcept
    {
        out.fill (0.0f);

        for (const auto& s : slots)
        {
            if (s.source > SrcNone && s.source < NumSources
                && s.dest > DstNone && s.dest < NumDests)
            {
                out[(size_t) s.dest] += sources[(size_t) s.source] * s.amount;
            }
        }
    }

    float get (int dest) const noexcept { return out[(size_t) dest]; }
};
