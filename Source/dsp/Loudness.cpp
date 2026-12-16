#include "Loudness.h"

namespace dbc
{
    void ShortTermLoudness::prepare (double fs) noexcept
    {
        // K-weighting for any sample rate (same derivation as libebur128).
        {
            const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
            const double K = std::tan (pi * f0 / fs);
            const double Vh = std::pow (10.0, G / 20.0);
            const double Vb = std::pow (Vh, 0.4996667741545416);
            const double a0 = 1.0 + K / Q + K * K;
            for (auto& s : shelf)
                s.setRaw ((Vh + Vb * K / Q + K * K) / a0, 2.0 * (K * K - Vh) / a0, (Vh - Vb * K / Q + K * K) / a0,
                          2.0 * (K * K - 1.0) / a0, (1.0 - K / Q + K * K) / a0);
        }
        {
            const double f0 = 38.13547087602444, Q = 0.5003270373238773;
            const double K = std::tan (pi * f0 / fs);
            const double a0 = 1.0 + K / Q + K * K;
            for (auto& h : hp)
                h.setRaw (1.0, -2.0, 1.0, 2.0 * (K * K - 1.0) / a0, (1.0 - K / Q + K * K) / a0);
        }
        hopSamples = std::max (1, (int) std::lround (fs * 0.1));
        reset();
    }

    void ShortTermLoudness::reset() noexcept
    {
        for (auto& s : shelf) s.reset();
        for (auto& h : hp) h.reset();
        hops.fill (0.0);
        hopIndex = hopsFilled = count = 0;
        acc = 0.0;
        lufs = -100.0f;
    }

    void ShortTermLoudness::pushHop() noexcept
    {
        hops[(size_t) hopIndex] = acc / (double) hopSamples;
        hopIndex = (hopIndex + 1) % (int) hops.size();
        hopsFilled = std::min (hopsFilled + 1, (int) hops.size());
        acc = 0.0;
        count = 0;

        double sum = 0.0;
        for (int i = 0; i < hopsFilled; ++i) sum += hops[(size_t) i];
        const double ms = sum / (double) hopsFilled;
        lufs = ms > 1.0e-12 ? (float) (-0.691 + 10.0 * std::log10 (ms)) : -100.0f;
    }
}
