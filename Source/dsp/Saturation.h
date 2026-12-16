#pragma once

#include "Filters.h"

namespace dbc
{
    // Every nonlinearity in the plugin is applied as   y = x + hp(f(x) - x).
    // The linear part of the signal passes untouched, so no colour stage adds phase
    // shift to the audio against the dry path. Only the distortion residue is
    // DC-blocked (asymmetric curves create DC).
    struct ResidueDcBlock
    {
        Biquad hp;
        void prepare (double fs) noexcept { hp.setHighPass1 (fs, 8.0); hp.reset(); }
        void reset() noexcept { hp.reset(); }
        inline float apply (float x, float shaped) noexcept { return x + (float) hp.process ((double) shaped - (double) x); }
    };

    // Unity small-signal gain, asymmetric tube/transformer-like curve (adds 2nd and 3rd harmonics).
    inline float asymSat (float u, float bias) noexcept
    {
        const float tb = std::tanh (bias);
        const float norm = 1.0f / (1.0f - tb * tb);
        return (std::tanh (u + bias) - tb) * norm;
    }

    // Symmetric soft clip with unity small-signal gain.
    inline float softSat (float u) noexcept { return std::tanh (u); }

    // Smooth clipper for the output stage: linear below the knee, saturates to the ceiling.
    inline float softClip (float x, float ceiling) noexcept
    {
        const float knee = 0.6f * ceiling;
        const float a = std::abs (x);
        if (a <= knee) return x;
        const float range = ceiling - knee;
        const float over = (a - knee) / range;
        const float y = knee + range * std::tanh (over);
        return std::copysign (y, x);
    }

    // Converts a sample to "calibrated" units where 1.0 sits headroomDb above 0 VU.
    // With 0 VU = -18 dBFS and 18 dB headroom, 1.0 = 0 dBFS, so colour stages react the
    // same at any mix level once calibration is set.
    inline float calibrationScale (float calibDbfs, float headroomDb = 18.0f) noexcept
    {
        return dbToGain (-(calibDbfs + headroomDb));
    }
}
