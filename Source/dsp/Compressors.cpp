#include "Compressors.h"

namespace dbc
{
    CharacterDefaults defaultsFor (Character c) noexcept
    {
        switch (c)
        {
            case Character::VCA:       return { 10.0f, 250.0f, 6.0f, 0.5f, 0.3f };
            case Character::OptoSS:    return { 3.0f, 300.0f, 6.0f, 0.0f, 0.2f };
            case Character::OptoTube:  return { 10.0f, 500.0f, 9.0f, 0.0f, 0.1f };
            case Character::FET:       return { 0.4f, 120.0f, 2.0f, 0.3f, 0.9f };
            case Character::TapeSmash: return { 3.0f, 400.0f, 6.0f, 0.2f, 0.5f };
        }
        return { 10.0f, 250.0f, 6.0f, 0.0f, 0.3f };
    }

    CharacterUses usesFor (Character c) noexcept
    {
        switch (c)
        {
            case Character::VCA:       return { true, true, true, true };
            case Character::OptoSS:    return { false, true, true, false };
            case Character::OptoTube:  return { false, true, true, false };
            case Character::FET:       return { true, true, false, false };
            case Character::TapeSmash: return { true, true, true, false };
        }
        return { true, true, true, true };
    }

    //==============================================================================
    void CompressorStage::prepare (double sampleRate) noexcept
    {
        fs = sampleRate;
        fsInv = 1.0 / fs;
        reset();
        setSettings (set);
    }

    void CompressorStage::reset() noexcept
    {
        for (auto& c : ch) c = Chan {};
    }

    void CompressorStage::setSettings (const StageSettings& s) noexcept
    {
        set = s;
        const auto c = s.character;

        effRatio = s.ratio;
        effKnee = s.kneeDb;
        effBlend = s.detBlend;
        effFeedback = s.feedback;

        float attackMs = s.attackMs, releaseMs = s.releaseMs, rmsMs = 10.0f;

        switch (c)
        {
            case Character::VCA:
                rmsMs = 6.0f;
                break;
            case Character::OptoSS:
                effKnee = std::max (effKnee, 4.0f);
                effFeedback = 0.0f;
                rmsMs = 15.0f;
                break;
            case Character::OptoTube:
                effKnee = std::max (effKnee, 8.0f);
                effFeedback = 0.0f;
                rmsMs = 25.0f;
                break;
            case Character::FET:
                effKnee = std::min (effKnee, 3.0f);
                effBlend = std::max (effBlend, 0.75f);
                effFeedback = std::max (effFeedback, 0.25f);
                rmsMs = 2.0f;
                break;
            case Character::TapeSmash:
                effKnee = std::max (effKnee, 5.0f);
                effBlend = 0.5f * effBlend + 0.25f;
                rmsMs = 8.0f;
                break;
        }

        if (s.allButtons)
        {
            effRatio = 30.0f;
            effKnee = 0.0f;
            effBlend = 1.0f;
            effFeedback = 0.5f;
            attackMs = 0.05f;
            releaseMs = std::min (releaseMs, 60.0f);
        }

        effSlope = set.matchFeedback ? matchedSlope (effRatio, effFeedback) : 1.0f / effRatio - 1.0f;

        rmsCoeff = timeCoeff (fs, rmsMs);
        attCoeff = (float) timeCoeff (fs, std::max (attackMs, 0.02f));
        relCoeff = (float) timeCoeff (fs, std::max (releaseMs, 5.0f));

        // Auto release: fast branch follows transients and recovers quickly; slow branch
        // builds up on sustained material and recovers slowly. Output takes the deeper one.
        autoSlowAtt = (float) timeCoeff (fs, std::max (attackMs * 15.0f, 150.0f));
        autoSlowRel = (float) timeCoeff (fs, 1500.0);
        autoFastRel = (float) timeCoeff (fs, 50.0);

        // Opto light cell: two-part release (about half recovers fast, the rest slowly), and the
        // slow part gets slower the longer and harder the cell has been lit.
        const bool tube = c == Character::OptoTube;
        optoAtt = (float) timeCoeff (fs, tube ? 10.0 : 3.0);
        optoFastRel = (float) timeCoeff (fs, tube ? 60.0 : 40.0);
        optoSlowRelBase = (float) (std::max (releaseMs, 50.0f) * (tube ? 3.0f : 2.0f));
        fatigueUp = (float) (fsInv / 4.0);    // ~4 s of heavy GR to fully fatigue
        fatigueDown = (float) (fsInv / 12.0); // ~12 s to recover
        roundCoeff = (float) timeCoeff (fs, 1.5);
    }

    float CompressorStage::matchedSlope (float ratio, float feedback) noexcept
    {
        // Detector level = input + fb * gr, and gr = slope * (level - thresh), so in steady
        // state gr = slope / (1 - slope * fb) * over. Solving for the slope that gives the
        // feed-forward result s = 1/ratio - 1:  slope = s / (1 + s * fb).
        // Limited to -10 so the feedback loop stays stable at the fastest attack times.
        const float s = 1.0f / ratio - 1.0f;
        const float fb = std::clamp (feedback, 0.0f, 1.0f);
        return std::max (-10.0f, s / std::max (1.0e-3f, 1.0f + s * fb));
    }

    float CompressorStage::staticCurve (float levelDb, float threshDb, float ratio, float kneeDb) noexcept
    {
        return staticCurveSlope (levelDb, threshDb, 1.0f / ratio - 1.0f, kneeDb);
    }

    float CompressorStage::staticCurveSlope (float levelDb, float threshDb, float slope, float kneeDb) noexcept
    {
        const float over = levelDb - threshDb;

        if (kneeDb > 0.0f)
        {
            if (2.0f * over < -kneeDb) return 0.0f;
            if (2.0f * std::abs (over) <= kneeDb)
            {
                const float t = over + kneeDb * 0.5f;
                return slope * t * t / (2.0f * kneeDb);
            }
        }
        return over > 0.0f ? slope * over : 0.0f;
    }

    float CompressorStage::detectDb (Chan& c, float x, float upstreamGr) noexcept
    {
        const double x2 = (double) x * (double) x;
        c.ms = x2 + rmsCoeff * (c.ms - x2);
        // RMS scaled by sqrt(2) so a sine reads the same on both detectors.
        const float rms = (float) std::sqrt (2.0 * c.ms);
        const float level = rms + effBlend * (std::abs (x) - rms);
        const float ffDb = gainToDb (level) + upstreamGr;
        // Feedback topology: the detector sees the stage's own (previous) output.
        return ffDb + effFeedback * c.gr;
    }

    float CompressorStage::smooth (Chan& c, float target) noexcept
    {
        const auto chr = set.character;

        if (isOpto (chr))
        {
            // Two-cell opto model.
            if (target < c.grFast) c.grFast = target + optoAtt * (c.grFast - target);
            else                   c.grFast = target + optoFastRel * (c.grFast - target);

            const float slowMs = optoSlowRelBase * (1.0f + 3.0f * c.fatigue);
            const float slowRel = (float) std::exp (-1.0 / (fs * slowMs * 0.001));
            if (target < c.grSlow) c.grSlow = target + optoAtt * (c.grSlow - target);
            else                   c.grSlow = target + slowRel * (c.grSlow - target);

            const float depth = std::min (-c.grSlow / 6.0f, 1.0f);
            c.fatigue = std::clamp (c.fatigue + depth * fatigueUp - fatigueDown, 0.0f, 1.0f);

            c.gr = 0.5f * (c.grFast + c.grSlow);
            return c.gr;
        }

        float out;
        if (set.autoRelease && ! set.allButtons)
        {
            if (target < c.grFast) c.grFast = target + attCoeff * (c.grFast - target);
            else                   c.grFast = target + autoFastRel * (c.grFast - target);

            if (target < c.grSlow) c.grSlow = target + autoSlowAtt * (c.grSlow - target);
            else                   c.grSlow = target + autoSlowRel * (c.grSlow - target);

            out = std::min (c.grFast, c.grSlow);
        }
        else
        {
            if (target < c.grFast) c.grFast = target + attCoeff * (c.grFast - target);
            else                   c.grFast = target + relCoeff * (c.grFast - target);
            out = c.grFast;
        }

        if (set.character == Character::TapeSmash)
        {
            // Rounds the corners of the gain envelope (tape-like transient rounding).
            c.round = out + roundCoeff * (c.round - out);
            out = c.round;
        }

        c.gr = out;
        return out;
    }

    void CompressorStage::process (float scL, float scR, float upstreamGrL, float upstreamGrR,
                                   float& grL, float& grR) noexcept
    {
        const float lvL = detectDb (ch[0], scL, upstreamGrL);
        const float lvR = detectDb (ch[1], scR, upstreamGrR);

        const float tL = staticCurveSlope (lvL, set.threshDb, effSlope, effKnee);
        const float tR = staticCurveSlope (lvR, set.threshDb, effSlope, effKnee);
        const float tLinked = std::min (tL, tR); // linked: the louder side drives both

        const float link = set.stereoLink;
        grL = smooth (ch[0], tL + link * (tLinked - tL));
        grR = smooth (ch[1], tR + link * (tLinked - tR));
    }
}
