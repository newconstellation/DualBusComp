#include "Engine.h"
#include "Constants.h"

namespace dbc
{
    Character toCharacterA (int i) noexcept
    {
        switch (i) { case 1: return Character::OptoSS; case 2: return Character::OptoTube; default: return Character::VCA; }
    }

    Character toPeakCharacter (int i) noexcept { return i == 1 ? Character::FET : Character::VCA; }

    Character toCharacterB (int i) noexcept { return i == 1 ? Character::FET : Character::TapeSmash; }

    Engine::Engine()
    {
        using OS = juce::dsp::Oversampling<float>;
        for (size_t i = 0; i < oversamplers.size(); ++i)
            oversamplers[i] = std::make_unique<OS> (2, i + 1, OS::filterHalfBandFIREquiripple,
                                                    true /* max quality */, true /* integer latency */);
    }

    Engine::~Engine() = default;

    int Engine::latencyFor (int osIndex) const noexcept
    {
        if (osIndex <= 0) return 0;
        return (int) std::lround (oversamplers[(size_t) (osIndex - 1)]->getLatencyInSamples());
    }

    void Engine::prepare (double sampleRate, int maxBlockSize, int numChannels)
    {
        baseRate = sampleRate;
        maxBlock = std::max (1, maxBlockSize);
        numCh = juce::jlimit (1, 2, numChannels);

        for (auto& os : oversamplers)
            os->initProcessing ((size_t) maxBlock);

        work.setSize (2, maxBlock, false, true, false);
        bypassDelay.setSize (2, 1 << 14, false, true, false);

        inLoud.prepare (baseRate);
        rmsCoeff = std::exp (-1.0 / (0.3 * baseRate));
        outLoud.prepare (baseRate);
        bypassMix.prepare (baseRate, 15.0);
        inTrim.prepare (baseRate, 20.0);

        currentOs = -1;
        configureRate (2);
        reset();
    }

    void Engine::reset() noexcept
    {
        for (auto& os : oversamplers) os->reset();
        bypassDelay.clear();
        delayWrite = 0;
        for (auto& f : scA) f.reset();
        for (auto& f : scB) f.reset();
        aStage1.reset(); aStage2.reset(); bStage.reset();
        aColour1.reset(); aColour2.reset(); bColour.reset();
        for (auto& d : bDriveDc) d.reset();
        for (auto& w : bWarmthSplit) w.reset();
        avgGrA = avgGrB = 0.0f;
        makeupA.snap (0.0f); makeupB.snap (0.0f);
        inLoud.reset(); outLoud.reset();
        for (int c = 0; c < 2; ++c) inMs[c] = outMs[c] = 0.0;
        bypassMix.snap (0.0f);
        inTrim.snap (1.0f);
    }

    void Engine::configureRate (int osIndex) noexcept
    {
        osIndex = juce::jlimit (0, 3, osIndex);
        if (osIndex == currentOs) return;

        currentOs = osIndex;
        osRate = baseRate * (double) (1 << osIndex);

        if (osIndex > 0) oversamplers[(size_t) (osIndex - 1)]->reset();

        aStage1.prepare (osRate); aStage2.prepare (osRate); bStage.prepare (osRate);
        aColour1.prepare (osRate); aColour2.prepare (osRate); bColour.prepare (osRate);
        for (auto& d : bDriveDc) d.prepare (osRate);
        for (auto& w : bWarmthSplit) { w.setLowPass1 (osRate, 5000.0); w.reset(); }
        for (auto& f : scA) f.reset();
        for (auto& f : scB) f.reset();

        for (auto* s : { &gA, &gB, &gD, &outTrim })
            s->prepare (osRate, 20.0);
        makeupA.prepare (osRate, 80.0);
        makeupB.prepare (osRate, 80.0);
        avgCoeff = (float) timeCoeff (osRate, 1500.0);
    }

    void Engine::updateStages (const EngineSettings& s) noexcept
    {
        // Sidechain filters
        for (auto& f : scA) f.set (osRate, s.aScHpf, s.aScSlope, s.aScLpf, dbc::hpfOffHz, dbc::lpfOffHz);
        for (auto& f : scB) f.set (osRate, s.bScHpf, s.bScSlope, s.bScLpf, dbc::hpfOffHz, dbc::lpfOffHz);

        // Path A
        StageSettings a;
        a.character = s.aChar;
        a.threshDb = s.aThresh;
        a.ratio = s.aRatio;
        a.kneeDb = s.aKnee;
        a.attackMs = s.aAttack;
        a.releaseMs = s.aRelease;
        a.autoRelease = s.aAutoRel;
        a.feedback = s.aFeedback;
        a.detBlend = s.aDetBlend;
        a.stereoLink = s.aStereoLink;

        if (! s.aDual)
        {
            aStage1.setSettings (a);
        }
        else
        {
            // Dual stage: the detector blend splits the work. Towards RMS the body stage
            // works harder; towards peak the catcher takes more.
            const float b = s.aDetBlend;
            StageSettings body = a;
            body.detBlend = 0.15f;
            body.threshDb = s.aThresh + 6.0f * b;
            aStage1.setSettings (body);

            StageSettings peak;
            peak.character = s.aPeakChar;
            peak.threshDb = s.aThresh + s.aPeakOffset + 3.0f - 6.0f * b;
            peak.ratio = s.aPeakRatio;
            peak.kneeDb = 1.5f;
            peak.attackMs = s.aPeakChar == Character::FET ? 0.3f : 1.0f;
            peak.releaseMs = s.aPeakChar == Character::FET ? 80.0f : 100.0f;
            peak.detBlend = 1.0f;
            peak.feedback = s.aPeakChar == Character::FET ? 0.3f : 0.0f;
            peak.stereoLink = s.aStereoLink;
            aStage2.setSettings (peak);
        }

        // Path B
        StageSettings b;
        b.character = s.bChar;
        b.threshDb = s.bThresh;
        b.ratio = s.bRatio;
        b.kneeDb = s.bChar == Character::FET ? 1.0f : 6.0f;
        b.attackMs = s.bAttack;
        b.releaseMs = s.bRelease;
        b.autoRelease = s.bAutoRel;
        b.feedback = s.bChar == Character::FET ? 0.3f : 0.2f;
        b.detBlend = s.bChar == Character::FET ? 0.9f : 0.5f;
        b.stereoLink = s.bStereoLink;
        b.allButtons = s.bAllButtons;
        bStage.setSettings (b);
    }

    void Engine::process (juce::AudioBuffer<float>& buffer, const EngineSettings& s) noexcept
    {
        const int n = std::min (buffer.getNumSamples(), maxBlock);
        const int hostCh = std::min (buffer.getNumChannels(), 2);
        if (n <= 0 || hostCh <= 0) return;

        if (s.osIndex != currentOs)
            configureRate (s.osIndex);

        updateStages (s);

        // Copy in (mono is processed as dual mono) and meter the raw input.
        for (int c = 0; c < 2; ++c)
            work.copyFrom (c, 0, buffer, std::min (c, hostCh - 1), 0, n);

        const float* inL = work.getReadPointer (0);
        const float* inR = work.getReadPointer (1);
        float pk[2] = { 0.0f, 0.0f };
        for (int i = 0; i < n; ++i)
        {
            pk[0] = std::max (pk[0], std::abs (inL[i]));
            pk[1] = std::max (pk[1], std::abs (inR[i]));
            inMs[0] = (double) inL[i] * inL[i] + rmsCoeff * (inMs[0] - (double) inL[i] * inL[i]);
            inMs[1] = (double) inR[i] * inR[i] + rmsCoeff * (inMs[1] - (double) inR[i] * inR[i]);
            inLoud.process (inL[i], hostCh > 1 ? inR[i] : 0.0f);
        }
        meters.inPeak[0].pushMax (gainToDb (pk[0]));
        meters.inPeak[1].pushMax (gainToDb (hostCh > 1 ? pk[1] : pk[0]));
        meters.inRms[0].store (gainToDb ((float) std::sqrt (inMs[0])));
        meters.inRms[1].store (gainToDb ((float) std::sqrt (hostCh > 1 ? inMs[1] : inMs[0])));
        meters.inLufs.store (inLoud.getLufs());

        // Store the raw input for bypass.
        const int dMask = bypassDelay.getNumSamples() - 1;
        {
            int w = delayWrite;
            for (int i = 0; i < n; ++i, w = (w + 1) & dMask)
            {
                bypassDelay.setSample (0, w, inL[i]);
                bypassDelay.setSample (1, w, inR[i]);
            }
        }

        // Input trim at the base rate.
        {
            const float target = dbToGain (s.inputTrimDb);
            auto* l = work.getWritePointer (0);
            auto* r = work.getWritePointer (1);
            for (int i = 0; i < n; ++i)
            {
                const float g = inTrim.next (target);
                l[i] *= g; r[i] *= g;
            }
        }

        // Oversample once; dry, A and B all run on the same upsampled signal and are
        // summed before the single downsampler, so every path sees identical filters.
        juce::dsp::AudioBlock<float> base (work.getArrayOfWritePointers(), 2, (size_t) n);
        if (currentOs > 0)
        {
            auto& os = *oversamplers[(size_t) (currentOs - 1)];
            auto up = os.processSamplesUp (juce::dsp::AudioBlock<const float> (base));
            processOversampled (up, s);
            os.processSamplesDown (base);
        }
        else
        {
            processOversampled (base, s);
        }

        // Bypass crossfade against the input delayed by the same latency.
        const int lat = getLatencySamples();
        {
            auto* l = work.getWritePointer (0);
            auto* r = work.getWritePointer (1);
            const float target = s.bypass ? 1.0f : 0.0f;
            int rd = (delayWrite - lat) & dMask;
            for (int i = 0; i < n; ++i, rd = (rd + 1) & dMask)
            {
                float m = bypassMix.next (target);
                if (std::abs (m - target) < 1.0e-4f) bypassMix.snap (m = target);
                if (m >= 1.0f)
                {
                    l[i] = bypassDelay.getSample (0, rd);
                    r[i] = bypassDelay.getSample (1, rd);
                }
                else if (m > 0.0f)
                {
                    l[i] += m * (bypassDelay.getSample (0, rd) - l[i]);
                    r[i] += m * (bypassDelay.getSample (1, rd) - r[i]);
                }
            }
            delayWrite = (delayWrite + n) & dMask;
        }

        // Output metering and copy out.
        pk[0] = pk[1] = 0.0f;
        const float* oL = work.getReadPointer (0);
        const float* oR = work.getReadPointer (1);
        for (int i = 0; i < n; ++i)
        {
            pk[0] = std::max (pk[0], std::abs (oL[i]));
            pk[1] = std::max (pk[1], std::abs (oR[i]));
            outMs[0] = (double) oL[i] * oL[i] + rmsCoeff * (outMs[0] - (double) oL[i] * oL[i]);
            outMs[1] = (double) oR[i] * oR[i] + rmsCoeff * (outMs[1] - (double) oR[i] * oR[i]);
            outLoud.process (oL[i], hostCh > 1 ? oR[i] : 0.0f);
        }
        meters.outPeak[0].pushMax (gainToDb (pk[0]));
        meters.outPeak[1].pushMax (gainToDb (hostCh > 1 ? pk[1] : pk[0]));
        meters.outRms[0].store (gainToDb ((float) std::sqrt (outMs[0])));
        meters.outRms[1].store (gainToDb ((float) std::sqrt (hostCh > 1 ? outMs[1] : outMs[0])));
        meters.outLufs.store (outLoud.getLufs());

        for (int c = 0; c < hostCh; ++c)
            buffer.copyFrom (c, 0, work, c, 0, n);
    }

    void Engine::processOversampled (juce::dsp::AudioBlock<float>& block, const EngineSettings& s) noexcept
    {
        const int n = (int) block.getNumSamples();
        float* L = block.getChannelPointer (0);
        float* R = block.getChannelPointer (1);

        const bool check = s.phaseCheck;
        const float cal = calibrationScale (s.calibrationDb);

        const float tA = s.aOn ? dbToGain (s.aLevelDb) * (s.aLevelDb <= dbc::levelFloorDb + 0.01f ? 0.0f : 1.0f) : 0.0f;
        const float tB = s.bOn ? dbToGain (s.bLevelDb) * (s.bLevelDb <= dbc::levelFloorDb + 0.01f ? 0.0f : 1.0f) : 0.0f;
        const float tD = s.parallel && s.dryDb > dbc::levelFloorDb + 0.01f ? dbToGain (s.dryDb) : 0.0f;
        const float tOut = dbToGain (s.outputTrimDb);
        const float driveK = cal * dbToGain (s.bDrive);
        const float warmthK = cal * (1.0f + 5.0f * s.bWarmth);
        const float ceiling = dbToGain (-0.3f);

        float pkA[2] = { 0.0f, 0.0f }, pkB[2] = { 0.0f, 0.0f };
        float maxGrAL = 0.0f, maxGrAR = 0.0f, maxGrA = 0.0f, maxGrA1 = 0.0f, maxGrA2 = 0.0f, maxGrB = 0.0f, maxRes = 0.0f, maxClip = 0.0f;
        double satEnergy = 0.0, bEnergy = 0.0;   // for the Path B drive meter

        for (int i = 0; i < n; ++i)
        {
            const float xL = L[i], xR = R[i];

            // --- Sidechains (detector only) ---
            const float aSL = (float) scA[0].process (xL), aSR = (float) scA[1].process (xR);
            const float bSL = (float) scB[0].process (xL), bSR = (float) scB[1].process (xR);

            if (s.listen != 0)
            {
                L[i] = s.listen == 1 ? aSL : bSL;
                R[i] = s.listen == 1 ? aSR : bSR;
                continue;
            }

            // --- Path A gain reduction ---
            float a1L = 0, a1R = 0, a2L = 0, a2R = 0;
            if (! s.aDual)
            {
                aStage1.process (aSL, aSR, 0.0f, 0.0f, a1L, a1R);
            }
            else if (! s.aPeakFirst)
            {
                aStage1.process (aSL, aSR, 0.0f, 0.0f, a1L, a1R);
                aStage2.process (aSL, aSR, a1L, a1R, a2L, a2R);
            }
            else
            {
                aStage2.process (aSL, aSR, 0.0f, 0.0f, a2L, a2R);
                aStage1.process (aSL, aSR, a2L, a2R, a1L, a1R);
            }
            float grAL = a1L + a2L, grAR = a1R + a2R;

            // --- Path B gain reduction (optionally following A) ---
            float grBL = 0, grBR = 0;
            bStage.process (bSL, bSR, 0.0f, 0.0f, grBL, grBR);
            if (s.bFollowsA)
            {
                grBL += s.linkAmount * (grAL * s.linkScale - grBL);
                grBR += s.linkAmount * (grAR * s.linkScale - grBR);
            }

            if (check)
            {
                grAL = grAR = grBL = grBR = 0.0f;
                a1L = a1R = a2L = a2R = 0.0f;
            }

            maxGrA = std::max (maxGrA, -std::min (grAL, grAR));
            maxGrAL = std::max (maxGrAL, -grAL);
            maxGrAR = std::max (maxGrAR, -grAR);
            maxGrA1 = std::max (maxGrA1, -std::min (a1L, a1R));
            maxGrA2 = std::max (maxGrA2, -std::min (a2L, a2R));
            maxGrB = std::max (maxGrB, -std::min (grBL, grBR));

            // --- Auto-gain: makeup tracks each path's average gain reduction ---
            const float meanA = 0.5f * (grAL + grAR), meanB = 0.5f * (grBL + grBR);
            avgGrA = meanA + avgCoeff * (avgGrA - meanA);
            avgGrB = meanB + avgCoeff * (avgGrB - meanB);
            float mkA, mkB;
            if (check || s.autoGain == 0) { mkA = makeupA.next (0.0f); mkB = makeupB.next (0.0f); }
            else if (s.autoGain == 1)     { mkA = makeupA.next (-avgGrA); mkB = makeupB.next (-avgGrB); }
            else                          { mkA = makeupA.current; mkB = makeupB.current; }

            // --- Render Path A ---
            float yAL = xL * dbToGain (grAL + mkA);
            float yAR = xR * dbToGain (grAR + mkA);
            if (! check)
            {
                yAL = aColour1.process (0, s.aChar, yAL, cal, a1L);
                yAR = aColour1.process (1, s.aChar, yAR, cal, a1R);
                if (s.aDual && s.aPeakChar == Character::FET)
                {
                    yAL = aColour2.process (0, Character::FET, yAL, cal, a2L);
                    yAR = aColour2.process (1, Character::FET, yAR, cal, a2R);
                }
            }

            // --- Render Path B ---
            float yBL = xL, yBR = xR;
            auto drive = [&] (int c, float v) noexcept
            {
                const float out = bDriveDc[c].apply (v, asymSat (v * driveK, 0.18f) / driveK);
                satEnergy += (double) ((out - v) * (out - v));
                return out;
            };
            if (! check && ! s.bDrivePost) { yBL = drive (0, yBL); yBR = drive (1, yBR); }
            yBL *= dbToGain (grBL + mkB);
            yBR *= dbToGain (grBR + mkB);
            if (! check)
            {
                if (s.bDrivePost) { yBL = drive (0, yBL); yBR = drive (1, yBR); }

                if (s.bWarmth > 0.0f)
                {
                    // HF soft clip on the top end only. lp + hf == input exactly, so at
                    // zero drive this is transparent and adds no phase shift.
                    const float hL = yBL - (float) bWarmthSplit[0].process (yBL);
                    const float hR = yBR - (float) bWarmthSplit[1].process (yBR);
                    const float wL = s.bWarmth * (softSat (hL * warmthK) / warmthK - hL);
                    const float wR = s.bWarmth * (softSat (hR * warmthK) / warmthK - hR);
                    yBL += wL;
                    yBR += wR;
                    satEnergy += (double) (wL * wL + wR * wR);
                }

                if (s.bChar == Character::FET)
                {
                    yBL = bColour.process (0, Character::FET, yBL, cal, grBL);
                    yBR = bColour.process (1, Character::FET, yBR, cal, grBR);
                }
                bEnergy += (double) (yBL * yBL + yBR * yBR);
            }

            // --- Sum ---
            const float ga = gA.next (tA), gb = gB.next (tB), gd = gD.next (tD);
            float oL, oR;
            if (check)
            {
                // Null test: A and B against dry in inverse polarity. Anything left is a
                // phase or timing difference between the paths.
                oL = ga * yAL + gb * yBL - (ga + gb) * xL;
                oR = ga * yAR + gb * yBR - (ga + gb) * xR;
                maxRes = std::max (maxRes, std::max (std::abs (oL), std::abs (oR)));
            }
            else
            {
                pkA[0] = std::max (pkA[0], std::abs (ga * yAL)); pkA[1] = std::max (pkA[1], std::abs (ga * yAR));
                pkB[0] = std::max (pkB[0], std::abs (gb * yBL)); pkB[1] = std::max (pkB[1], std::abs (gb * yBR));
                const float ot = outTrim.next (tOut);
                oL = (gd * xL + ga * yAL + gb * yBL) * ot;
                oR = (gd * xR + ga * yAR + gb * yBR) * ot;
                if (s.softClip)
                {
                    const float cL = softClip (oL, ceiling), cR = softClip (oR, ceiling);
                    maxClip = std::max (maxClip, std::max (std::abs (oL) - std::abs (cL), std::abs (oR) - std::abs (cR)));
                    oL = cL; oR = cR;
                }
            }

            L[i] = oL;
            R[i] = oR;
        }

        meters.grA.pushMax (maxGrA);
        for (int c = 0; c < 2; ++c)
        {
            meters.aOut[c].pushMax (gainToDb (pkA[c]));
            meters.bOut[c].pushMax (gainToDb (pkB[c]));
        }
        meters.grAL.pushMax (maxGrAL);
        meters.grAR.pushMax (maxGrAR);
        meters.grA1.pushMax (maxGrA1);
        meters.grA2.pushMax (maxGrA2);
        meters.grB.pushMax (maxGrB);
        if (! check && s.bOn && bEnergy > 1.0e-12)
            meters.bDrive.pushMax (juce::jlimit (-120.0f, 20.0f, (float) (10.0 * std::log10 (satEnergy / bEnergy + 1.0e-12))));
        if (check) meters.residual.pushMax (gainToDb (maxRes));
        meters.clip.pushMax (maxClip > 0.0f ? gainToDb (ceiling) - gainToDb (ceiling - maxClip) : 0.0f);
        meters.makeupA.store (makeupA.current);
        meters.makeupB.store (makeupB.current);
    }
}
