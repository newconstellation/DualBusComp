#pragma once

#include <cmath>
#include <algorithm>

namespace dbc
{
    inline constexpr double pi = 3.14159265358979323846;

    // RBJ biquad, transposed direct form II, double precision so low cutoffs stay
    // stable at 8x oversampled rates. Allocation free; coefficients may change any time.
    struct Biquad
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
        double z1 = 0, z2 = 0;

        void reset() noexcept { z1 = z2 = 0; }

        void setIdentity() noexcept { b0 = 1; b1 = b2 = a1 = a2 = 0; }

        void setHighPass (double fs, double fc, double q) noexcept
        {
            const double w = 2.0 * pi * std::clamp (fc, 1.0, fs * 0.45) / fs;
            const double c = std::cos (w), alpha = std::sin (w) / (2.0 * q), a0 = 1.0 + alpha;
            b0 = (1.0 + c) * 0.5 / a0; b1 = -(1.0 + c) / a0; b2 = b0;
            a1 = -2.0 * c / a0;        a2 = (1.0 - alpha) / a0;
        }

        void setLowPass (double fs, double fc, double q) noexcept
        {
            const double w = 2.0 * pi * std::clamp (fc, 1.0, fs * 0.45) / fs;
            const double c = std::cos (w), alpha = std::sin (w) / (2.0 * q), a0 = 1.0 + alpha;
            b0 = (1.0 - c) * 0.5 / a0; b1 = (1.0 - c) / a0; b2 = b0;
            a1 = -2.0 * c / a0;        a2 = (1.0 - alpha) / a0;
        }

        void setHighPass1 (double fs, double fc) noexcept
        {
            const double k = std::tan (pi * std::clamp (fc, 1.0, fs * 0.45) / fs);
            const double n = 1.0 / (1.0 + k);
            b0 = n; b1 = -n; b2 = 0; a1 = (k - 1.0) * n; a2 = 0;
        }

        void setLowPass1 (double fs, double fc) noexcept
        {
            const double k = std::tan (pi * std::clamp (fc, 1.0, fs * 0.45) / fs);
            const double n = 1.0 / (1.0 + k);
            b0 = k * n; b1 = k * n; b2 = 0; a1 = (k - 1.0) * n; a2 = 0;
        }

        // High shelf / high pass pair used by ITU-R BS.1770 K-weighting.
        void setRaw (double nb0, double nb1, double nb2, double na1, double na2) noexcept
        {
            b0 = nb0; b1 = nb1; b2 = nb2; a1 = na1; a2 = na2;
        }

        inline double process (double x) noexcept
        {
            const double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
    };

    // Detector-only sidechain filter: HPF (6/12/24 dB/oct) into 12 dB/oct LPF.
    // Minimum phase is fine here: it never reaches the audio.
    struct SidechainFilter
    {
        Biquad hp1, hp2, lp;
        bool hpOn = false, lpOn = false;

        void reset() noexcept { hp1.reset(); hp2.reset(); lp.reset(); }

        void set (double fs, double hpfHz, int slopeIndex, double lpfHz, double hpfOffHz, double lpfOffHz) noexcept
        {
            hpOn = hpfHz > hpfOffHz + 0.5;
            lpOn = lpfHz < lpfOffHz - 1.0;

            if (slopeIndex == 0)      { hp1.setHighPass1 (fs, hpfHz); hp2.setIdentity(); }
            else if (slopeIndex == 1) { hp1.setHighPass (fs, hpfHz, 0.7071); hp2.setIdentity(); }
            else                      { hp1.setHighPass (fs, hpfHz, 0.5412); hp2.setHighPass (fs, hpfHz, 1.3066); }

            lp.setLowPass (fs, lpfHz, 0.7071);
        }

        inline double process (double x) noexcept
        {
            if (hpOn) x = hp2.process (hp1.process (x));
            if (lpOn) x = lp.process (x);
            return x;
        }
    };

    // One-pole smoother for gains (per sample, allocation free).
    struct Smoother
    {
        float current = 0.0f, coeff = 0.0f;

        void prepare (double fs, double timeMs) noexcept
        {
            coeff = (float) std::exp (-1.0 / (fs * timeMs * 0.001));
        }

        void snap (float v) noexcept { current = v; }

        inline float next (float target) noexcept
        {
            current = target + coeff * (current - target);
            return current;
        }
    };

    inline float dbToGain (float db) noexcept { return std::pow (10.0f, db * 0.05f); }

    inline float gainToDb (float g) noexcept { return 20.0f * std::log10 (std::max (g, 1.0e-9f)); }

    inline double timeCoeff (double fs, double ms) noexcept
    {
        return ms <= 0.0 ? 0.0 : std::exp (-1.0 / (fs * ms * 0.001));
    }
}
