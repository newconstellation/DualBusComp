#pragma once

#include "Filters.h"
#include <array>

namespace dbc
{
    // ITU-R BS.1770 short-term loudness (LUFS-S, 3 s window, updated every 100 ms).
    // Allocation free after prepare().
    class ShortTermLoudness
    {
    public:
        void prepare (double sampleRate) noexcept;
        void reset() noexcept;

        // Feed one stereo sample. For mono, pass the signal as l and 0 as r (BS.1770 sums channels).
        inline void process (float l, float r) noexcept
        {
            const double kl = hp[0].process (shelf[0].process (l));
            const double kr = hp[1].process (shelf[1].process (r));
            acc += kl * kl + kr * kr;
            if (++count >= hopSamples) pushHop();
        }

        // Latest LUFS-S, or -100 when silent.
        float getLufs() const noexcept { return lufs; }

    private:
        void pushHop() noexcept;

        Biquad shelf[2], hp[2];
        std::array<double, 30> hops {};
        int hopIndex = 0, hopsFilled = 0, count = 0, hopSamples = 4800;
        double acc = 0.0;
        float lufs = -100.0f;
    };
}
