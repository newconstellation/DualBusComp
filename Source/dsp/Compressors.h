#pragma once

#include "Filters.h"
#include "Saturation.h"

namespace dbc
{
    enum class Character
    {
        VCA,        // API 2500 / SSL bus style: clean, punchy, feedforward/feedback blend
        OptoSS,     // LA-3A style: opto cell, solid-state gain stage
        OptoTube,   // LA-2A style: slower, smoother opto, tube colour
        FET,        // 1176 style: fast, bright, adds harmonics
        TapeSmash   // Fatso style: tape/tube smash with rounded transients
    };

    inline bool isOpto (Character c) noexcept { return c == Character::OptoSS || c == Character::OptoTube; }

    struct StageSettings
    {
        Character character = Character::VCA;
        float threshDb   = -18.0f;
        float ratio      = 4.0f;
        float kneeDb     = 6.0f;
        float attackMs   = 10.0f;
        float releaseMs  = 250.0f;
        bool  autoRelease = false;
        float feedback   = 0.0f;   // 0 = feedforward, 1 = feedback
        bool  matchFeedback = false;   // keep the steady-state GR of pure feed-forward at any feedback amount
        float detBlend   = 0.3f;   // 0 = RMS, 1 = peak
        float stereoLink = 1.0f;   // 0..1
        bool  allButtons = false;
    };

    // Character defaults the UI applies when the user switches character.
    struct CharacterDefaults { float attackMs, releaseMs, kneeDb, feedback, detBlend; };
    CharacterDefaults defaultsFor (Character c) noexcept;

    // Which knobs a character actually uses. Unused ones are greyed out, never hidden.
    struct CharacterUses { bool attack, release, knee, feedback; };
    CharacterUses usesFor (Character c) noexcept;

    //==============================================================================
    // One gain-reduction stage: detector, static curve and character ballistics.
    // Works in dB. It never touches audio; the path applies the returned gain.
    class CompressorStage
    {
    public:
        void prepare (double sampleRate) noexcept;
        void reset() noexcept;

        // Call once per block (cheap). Safe on the audio thread.
        void setSettings (const StageSettings& s) noexcept;

        // scL/scR: filtered sidechain samples. upstreamGr*: gain reduction (dB, <= 0) already applied
        // to this stage's input by an earlier serial stage, so the detector sees the post-stage level.
        // Writes this stage's smoothed gain reduction (dB, <= 0) per channel.
        void process (float scL, float scR, float upstreamGrL, float upstreamGrR,
                      float& grL, float& grR) noexcept;

        static float staticCurve (float levelDb, float threshDb, float ratio, float kneeDb) noexcept;
        // Same curve, given the slope above the knee (dB of GR per dB over; 1/ratio - 1).
        static float staticCurveSlope (float levelDb, float threshDb, float slope, float kneeDb) noexcept;
        // Slope that, with the detector fed `feedback` x the stage's own GR, gives the same
        // steady-state GR as `ratio` in pure feed-forward.
        static float matchedSlope (float ratio, float feedback) noexcept;

    private:
        struct Chan
        {
            double ms = 0.0;             // RMS state
            float gr = 0.0f;             // smoothed GR (dB)
            float grSlow = 0.0f;         // auto-release slow branch / opto slow cell
            float grFast = 0.0f;         // opto fast cell
            float round = 0.0f;          // tape transient rounding
            float fatigue = 0.0f;        // opto memory (0..1)
        };

        float detectDb (Chan& c, float x, float upstreamGr) noexcept;
        float smooth (Chan& c, float target) noexcept;

        double fs = 48000.0;
        StageSettings set;
        Chan ch[2];

        // Coefficients (per block)
        double rmsCoeff = 0.0;
        float attCoeff = 0.0f, relCoeff = 0.0f;
        float autoSlowAtt = 0.0f, autoSlowRel = 0.0f, autoFastRel = 0.0f;
        float optoAtt = 0.0f, optoFastRel = 0.0f, optoSlowRelBase = 0.0f;
        float fatigueUp = 0.0f, fatigueDown = 0.0f, roundCoeff = 0.0f;
        float effRatio = 4.0f, effKnee = 6.0f, effBlend = 0.3f, effFeedback = 0.0f, effSlope = -0.75f;
        double fsInv = 1.0 / 48000.0;
    };

    //==============================================================================
    // Static colour of each character, applied to the audio after gain.
    // All colour is applied as residue (see Saturation.h), so it adds no phase shift.
    class CharacterColour
    {
    public:
        void prepare (double fs) noexcept { dc[0].prepare (fs); dc[1].prepare (fs); }
        void reset() noexcept { dc[0].reset(); dc[1].reset(); }

        // grDb is the stage's current GR; FET distortion rises with gain reduction.
        inline float process (int chan, Character c, float x, float calScale, float grDb) noexcept
        {
            float amount = 0.0f, bias = 0.0f;
            switch (c)
            {
                case Character::OptoTube:  amount = 0.55f; bias = 0.22f; break;
                case Character::OptoSS:    amount = 0.30f; bias = 0.06f; break;
                case Character::FET:       amount = 0.35f + 0.06f * std::min (-grDb, 12.0f); bias = 0.03f; break;
                case Character::VCA:       amount = 0.12f; bias = 0.0f; break;
                case Character::TapeSmash: return x; // Path B has its own drive stage
            }
            const float k = amount * calScale;
            if (k <= 0.0f) return x;
            const float shaped = asymSat (x * k, bias) / k;
            return dc[chan].apply (x, shaped);
        }

    private:
        ResidueDcBlock dc[2];
    };
}
