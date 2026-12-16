#include "Presets.h"
#include "Params.h"

namespace Presets
{
    using namespace ParamID;

    const std::vector<Preset>& factory()
    {
        // Starting points from the spec, to be tuned by ear on real sessions.
        static const std::vector<Preset> list {
            { "2500 + Fatso Mix Bus", {
                { aMode, 0 }, { aChar, 0 }, { aRouting, 0 },
                { aThresh, -16.0f }, { aRatio, 3.0f }, { aAttack, 10.0f }, { aRelease, 300.0f }, { aAutoRel, 1 },
                { aKnee, 6.0f }, { aFeedback, 30.0f }, { aDetBlend, 30.0f },
                { aScHpf, 60.0f }, { aScHpfSlope, 0 }, { aStereoLink, 100.0f },
                { bChar, 0 }, { bThresh, -24.0f }, { bRatio, 8.0f }, { bAttack, 3.0f }, { bRelease, 250.0f },
                { bDrive, 3.0f }, { bDrivePos, 1 }, { bWarmth, 50.0f }, { bLevel, -10.0f },
                { bScHpf, 60.0f }, { bStereoLink, 100.0f },
                { linkMode, 1 }, { linkScale, 2.5f }, { linkAmount, 60.0f },
                { autoGain, 1 }, { softClip, 0 } } },

            { "LA-3A Guitar Bus", {
                { aMode, 1 }, { aChar, 1 }, { aPeakChar, 0 }, { aOrder, 0 }, { aRouting, 0 },
                { aThresh, -22.0f }, { aRatio, 3.0f }, { aRelease, 300.0f }, { aKnee, 6.0f },
                { aDetBlend, 30.0f }, { aPeakOffset, 6.0f }, { aPeakRatio, 8.0f },
                { aScHpf, 100.0f }, { aScHpfSlope, 1 }, { aStereoLink, 75.0f },
                { bOn, 1 }, { bChar, 0 }, { bThresh, -26.0f }, { bRatio, 4.0f }, { bAttack, 10.0f }, { bRelease, 300.0f },
                { bDrive, 2.0f }, { bWarmth, 20.0f }, { bLevel, -18.0f },
                { bScHpf, 100.0f }, { bStereoLink, 75.0f },
                { linkMode, 0 }, { autoGain, 1 } } },

            { "LA-2A Lead Vocal", {
                { aMode, 1 }, { aChar, 2 }, { aPeakChar, 1 }, { aOrder, 0 },
                { aThresh, -24.0f }, { aRatio, 2.5f }, { aRelease, 500.0f }, { aKnee, 9.0f },
                { aDetBlend, 20.0f }, { aPeakOffset, 7.0f }, { aPeakRatio, 10.0f },
                { aScHpf, 120.0f }, { aStereoLink, 100.0f },
                { bOn, 1 }, { bChar, 0 }, { bThresh, -28.0f }, { bRatio, 6.0f }, { bAttack, 5.0f }, { bRelease, 300.0f },
                { bDrive, 1.5f }, { bWarmth, 50.0f }, { bLevel, -16.0f }, { bScHpf, 150.0f },
                { linkMode, 0 }, { autoGain, 1 } } },

            { "Drum Smash (All Buttons)", {
                { aMode, 0 }, { aChar, 0 }, { aThresh, -14.0f }, { aRatio, 4.0f }, { aAttack, 3.0f },
                { aRelease, 150.0f }, { aKnee, 3.0f }, { aFeedback, 10.0f },
                { bChar, 1 }, { bAllButtons, 1 }, { bThresh, -26.0f }, { bRelease, 60.0f },
                { bDrive, 6.0f }, { bWarmth, 40.0f }, { bLevel, -12.0f }, { bScHpf, 110.0f }, { bScHpfSlope, 2 },
                { linkMode, 0 }, { softClip, 1 }, { autoGain, 1 } } },

            { "Init", {} },
        };
        return list;
    }

    void apply (juce::AudioProcessorValueTreeState& apvts, const Preset& p)
    {
        // Momentary and global trims are left alone so a preset never jumps the level.
        static const juce::StringArray keep { bypass, inputTrim, outputTrim, oversampling, calibration };

        for (auto* param : apvts.processor.getParameters())
        {
            auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (param);
            if (ranged == nullptr || keep.contains (ranged->getParameterID())) continue;

            float target = ranged->getDefaultValue();
            for (const auto& v : p.values)
                if (ranged->getParameterID() == v.id)
                    target = ranged->convertTo0to1 (v.value);

            ranged->beginChangeGesture();
            ranged->setValueNotifyingHost (target);
            ranged->endChangeGesture();
        }
    }
}
