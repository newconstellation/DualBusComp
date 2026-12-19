#pragma once

#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <array>
#include <memory>

#include "Compressors.h"
#include "Loudness.h"

namespace dbc
{
    // Everything the engine needs for one block, in natural units. The processor fills
    // this from parameter atomics; the tests fill it directly.
    struct EngineSettings
    {
        // Global
        bool  bypass = false;
        float inputTrimDb = 0.0f, outputTrimDb = 0.0f;
        int   osIndex = 2;              // 0 = 1x, 1 = 2x, 2 = 4x, 3 = 8x
        float calibrationDb = -18.0f;   // dBFS that reads 0 VU
        int   autoGain = 1;             // 0 off, 1 on, 2 frozen
        bool  softClip = false;
        bool  parallel = false;         // Path A routing: false = Insert, true = Parallel
        float dryDb = -6.0f;

        // Linking
        bool  bFollowsA = true;
        float linkScale = 2.5f, linkAmount = 0.6f;

        // Path A
        bool  aOn = true, aDual = false, aPeakFirst = false;
        Character aChar = Character::VCA, aPeakChar = Character::VCA;
        float aThresh = -18.0f, aRatio = 4.0f, aAttack = 10.0f, aRelease = 250.0f, aKnee = 6.0f;
        bool  aAutoRel = false;
        float aFeedback = 0.5f, aDetBlend = 0.3f, aPeakOffset = 6.0f, aPeakRatio = 8.0f;
        float aLevelDb = 0.0f;
        float aScHpf = 90.0f, aScLpf = 20000.0f, aStereoLink = 1.0f;
        int   aScSlope = 1;

        // Path B
        bool  bOn = true, bAllButtons = false, bAutoRel = false, bDrivePost = true;
        Character bChar = Character::TapeSmash;
        float bThresh = -22.0f, bRatio = 6.0f, bAttack = 3.0f, bRelease = 400.0f;
        float bDrive = 4.5f, bWarmth = 0.4f, bLevelDb = -10.0f;
        float bScHpf = 120.0f, bScLpf = 20000.0f, bStereoLink = 0.8f;
        int   bScSlope = 1;

        // Momentary (not saved with the session)
        bool  phaseCheck = false;
        int   listen = 0;               // 0 off, 1 Path A sidechain, 2 Path B sidechain
    };

    // Lock-free meter value: the audio thread pushes maxima, the UI takes and resets.
    struct MeterValue
    {
        // "stale" marks a value the UI has already read and the audio thread has not
        // refreshed since (the UI timer can run faster than the host's audio blocks).
        static constexpr float stale = -1.0e9f;
        std::atomic<float> v { stale };
        void pushMax (float x) noexcept
        {
            float cur = v.load (std::memory_order_relaxed);
            while (x > cur && ! v.compare_exchange_weak (cur, x, std::memory_order_relaxed)) {}
        }
        float take (float floor = -200.0f) noexcept
        {
            const float x = v.exchange (stale, std::memory_order_relaxed);
            return x > stale * 0.5f ? x : floor;
        }
        // Latest value, or `last` again when no audio block has arrived since the previous read.
        float takeOrHold (float& last) noexcept
        {
            const float x = v.exchange (stale, std::memory_order_relaxed);
            if (x > stale * 0.5f) last = x;
            return last;
        }
        void store (float x) noexcept { v.store (x, std::memory_order_relaxed); }
        float load() const noexcept { return v.load (std::memory_order_relaxed); }
    };

    struct EngineMeters
    {
        MeterValue inPeak[2], outPeak[2];           // dBFS
        MeterValue inRms[2], outRms[2];             // dBFS, 300 ms RMS (latest)
        MeterValue grA, grA1, grA2, grB;
        MeterValue aOut[2], bOut[2];                // each path's level after its fader, dBFS            // dB of reduction, positive
        MeterValue bDrive;                          // Path B added harmonics vs Path B signal, dB (drive + warmth)
        MeterValue residual;                        // dBFS, phase check only
        MeterValue inLufs, outLufs;                 // latest LUFS-S
        MeterValue makeupA, makeupB;                // current auto-gain makeup, dB
        MeterValue clip;                            // dB the clipper took off (positive)
    };

    class Engine
    {
    public:
        Engine();
        ~Engine();

        void prepare (double sampleRate, int maxBlockSize, int numChannels);
        void reset() noexcept;

        // Processes in place. Supports 1 or 2 channels and any block size up to maxBlockSize.
        void process (juce::AudioBuffer<float>& buffer, const EngineSettings& s) noexcept;

        int latencyFor (int osIndex) const noexcept;
        int getLatencySamples() const noexcept { return latencyFor (currentOs); }
        int getCurrentOsIndex() const noexcept { return currentOs; }

        // Freezes auto-gain at its current value (the UI calls this when switching to Frozen).
        float getMakeupA() const noexcept { return makeupA.current; }
        float getMakeupB() const noexcept { return makeupB.current; }

        EngineMeters meters;

    private:
        void configureRate (int osIndex) noexcept;
        void updateStages (const EngineSettings& s) noexcept;
        void processOversampled (juce::dsp::AudioBlock<float>& block, const EngineSettings& s) noexcept;

        double baseRate = 48000.0, osRate = 192000.0;
        int maxBlock = 0, numCh = 2, currentOs = -1;

        std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, 3> oversamplers; // 2x, 4x, 8x
        juce::AudioBuffer<float> work;

        // Bypass: delayed input, crossfaded so bypass is click free and latency stays constant.
        juce::AudioBuffer<float> bypassDelay;
        int delayWrite = 0;
        Smoother bypassMix, inTrim;

        // Sidechains
        SidechainFilter scA[2], scB[2];

        // Path A
        CompressorStage aStage1, aStage2;
        CharacterColour aColour1, aColour2;

        // Path B
        CompressorStage bStage;
        CharacterColour bColour;
        ResidueDcBlock bDriveDc[2];
        Biquad bWarmthSplit[2];

        // Output
        Smoother gA, gB, gD, outTrim, makeupA, makeupB;
        float avgGrA = 0.0f, avgGrB = 0.0f, avgCoeff = 0.0f;

        ShortTermLoudness inLoud, outLoud;
        double inMs[2] {}, outMs[2] {}, rmsCoeff = 0.0;   // running mean square for the RMS meters
    };

    Character toCharacterA (int index) noexcept;     // aChar choice -> Character
    Character toPeakCharacter (int index) noexcept;  // aPeakChar choice -> Character
    Character toCharacterB (int index) noexcept;     // bChar choice -> Character
}
