#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "dsp/Constants.h"

// Parameter IDs are permanent: saved sessions and automation reference them.
// Never rename or reuse an ID. Add new parameters with a higher version hint.
namespace ParamID
{
    // Global
    inline constexpr const char* bypass       = "bypass";
    inline constexpr const char* inputTrim    = "inputTrim";
    inline constexpr const char* outputTrim   = "outputTrim";
    inline constexpr const char* oversampling = "oversampling";
    inline constexpr const char* calibration  = "calibration";
    inline constexpr const char* autoGain     = "autoGain";
    inline constexpr const char* softClip     = "softClip";
    inline constexpr const char* dryLevel     = "dryLevel";

    // Detector linking between paths
    inline constexpr const char* linkMode     = "linkMode";
    inline constexpr const char* linkScale    = "linkScale";
    inline constexpr const char* linkAmount   = "linkAmount";

    // Path A
    inline constexpr const char* aOn          = "aOn";
    inline constexpr const char* aRouting     = "aRouting";
    inline constexpr const char* aMode        = "aMode";
    inline constexpr const char* aChar        = "aChar";
    inline constexpr const char* aPeakChar    = "aPeakChar";
    inline constexpr const char* aOrder       = "aOrder";
    inline constexpr const char* aThresh      = "aThresh";
    inline constexpr const char* aRatio       = "aRatio";
    inline constexpr const char* aAttack      = "aAttack";
    inline constexpr const char* aRelease     = "aRelease";
    inline constexpr const char* aAutoRel     = "aAutoRel";
    inline constexpr const char* aKnee        = "aKnee";
    inline constexpr const char* aFbFf        = "aFbFf";       // 0 = pure feedback, 50 = 50/50, 100 = pure feed-forward
    inline constexpr const char* legacyAFeedback = "aFeedback"; // replaced by aFbFf (0..100 % feedback); only read to migrate old sessions
    inline constexpr const char* aDetBlend    = "aDetBlend";
    inline constexpr const char* aPeakOffset  = "aPeakOffset";
    inline constexpr const char* aPeakRatio   = "aPeakRatio";
    inline constexpr const char* aLevel       = "aLevel";
    inline constexpr const char* aScHpf       = "aScHpf";
    inline constexpr const char* aScHpfSlope  = "aScHpfSlope";
    inline constexpr const char* aScLpf       = "aScLpf";
    inline constexpr const char* aStereoLink  = "aStereoLink";

    // Path B
    inline constexpr const char* bOn          = "bOn";
    inline constexpr const char* bChar        = "bChar";
    inline constexpr const char* bThresh      = "bThresh";
    inline constexpr const char* bRatio       = "bRatio";
    inline constexpr const char* bAllButtons  = "bAllButtons";
    inline constexpr const char* bAttack      = "bAttack";
    inline constexpr const char* bRelease     = "bRelease";
    inline constexpr const char* bAutoRel     = "bAutoRel";
    inline constexpr const char* bDrive       = "bDrive";
    inline constexpr const char* bDrivePos    = "bDrivePos";
    inline constexpr const char* bWarmth      = "bWarmth";
    inline constexpr const char* bLevel       = "bLevel";
    inline constexpr const char* bScHpf       = "bScHpf";
    inline constexpr const char* bScHpfSlope  = "bScHpfSlope";
    inline constexpr const char* bScLpf       = "bScLpf";
    inline constexpr const char* bStereoLink  = "bStereoLink";
}

namespace Choices
{
    // Order of every list is permanent once sessions exist. Append only.
    inline const juce::StringArray oversampling { "1x", "2x", "4x", "8x" };
    inline const juce::StringArray autoGain     { "Off", "On", "Frozen" };
    inline const juce::StringArray linkMode     { "Independent", "B follows A" };
    inline const juce::StringArray routing      { "Insert", "Parallel" };
    inline const juce::StringArray aMode        { "Single", "Dual stage" };
    inline const juce::StringArray aChar        { "VCA", "Opto Solid-state", "Opto Tube" };
    inline const juce::StringArray peakChar     { "VCA", "FET" };
    inline const juce::StringArray order        { "Opto first", "Peak first" };
    inline const juce::StringArray bChar        { "Tape/tube smash", "FET" };
    inline const juce::StringArray drivePos     { "Pre", "Post" };
    inline const juce::StringArray hpfSlope     { "6 dB/oct", "12 dB/oct", "24 dB/oct" };
}

namespace Params
{
    juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    using dbc::levelFloorDb;
    using dbc::hpfOffHz;
    using dbc::lpfOffHz;
}
