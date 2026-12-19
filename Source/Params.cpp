#include "Params.h"

namespace
{
    using namespace juce;
    using Layout = AudioProcessorValueTreeState::ParameterLayout;

    String fmtDb (float v, int)
    {
        if (v <= Params::levelFloorDb + 0.01f)
            return String::fromUTF8 ("-\xe2\x88\x9e dB");
        return (v > 0.04f ? "+" : "") + String (v, 1) + " dB";
    }

    String fmtMs (float v, int)
    {
        if (v >= 1000.0f) return String (v / 1000.0f, 2) + " s";
        if (v >= 100.0f)  return String (roundToInt (v)) + " ms";
        if (v >= 10.0f)   return String (v, 1) + " ms";
        return String (v, 2) + " ms";
    }

    String fmtHz (float v, int)
    {
        if (v >= 1000.0f) return String (v / 1000.0f, 1) + " kHz";
        return String (roundToInt (v)) + " Hz";
    }

    String fmtRatio (float v, int)  { return String (v, 1) + " : 1"; }
    String fmtPct (float v, int)    { return String (roundToInt (v)) + " %"; }
    String fmtX (float v, int)      { return String (v, 1) + "x"; }
    // FB / FF blend, shown as "feedback / feed-forward" percentages.
    String fmtFbFf (float v, int)   { const int ff = roundToInt (v); return String (100 - ff) + " / " + String (ff); }

    NormalisableRange<float> skewed (float lo, float hi, float centre, float step = 0.0f)
    {
        NormalisableRange<float> r (lo, hi, step);
        r.setSkewForCentre (centre);
        return r;
    }

    void addFloat (Layout& l, const char* id, const char* name, NormalisableRange<float> range, float def,
                   String (*fmt) (float, int), const char* label = "", int version = 1)
    {
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, version }, name, range, def,
                   AudioParameterFloatAttributes().withLabel (label).withStringFromValueFunction (fmt)));
    }

    void addChoice (Layout& l, const char* id, const char* name, const StringArray& items, int def)
    {
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def));
    }

    void addBool (Layout& l, const char* id, const char* name, bool def)
    {
        l.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def));
    }

    void addSidechain (Layout& l, const char* hpf, const char* slope, const char* lpf, const char* link,
                       const char* prefix, float hpfDef, float linkDef)
    {
        addFloat (l, hpf, (String (prefix) + " SC HPF").toRawUTF8(), skewed (Params::hpfOffHz, 300.0f, 90.0f), hpfDef, fmtHz, "Hz");
        addChoice (l, slope, (String (prefix) + " SC HPF Slope").toRawUTF8(), Choices::hpfSlope, 1);
        addFloat (l, lpf, (String (prefix) + " SC LPF").toRawUTF8(), skewed (2000.0f, Params::lpfOffHz, 7000.0f), Params::lpfOffHz, fmtHz, "Hz");
        addFloat (l, link, (String (prefix) + " Stereo Link").toRawUTF8(), { 0.0f, 100.0f, 1.0f }, linkDef, fmtPct, "%");
    }
}

AudioProcessorValueTreeState::ParameterLayout Params::createLayout()
{
    using namespace ParamID;
    Layout l;

    // Global
    addBool  (l, bypass, "Bypass", false);
    addFloat (l, inputTrim, "Input", { -18.0f, 18.0f, 0.1f }, 0.0f, fmtDb, "dB");
    addFloat (l, outputTrim, "Output", { -24.0f, 12.0f, 0.1f }, 0.0f, fmtDb, "dB");
    addChoice (l, oversampling, "Oversampling", Choices::oversampling, 2);
    addFloat (l, calibration, "Calibration (0 VU)", { -24.0f, -10.0f, 1.0f }, -18.0f, fmtDb, "dBFS");
    addChoice (l, autoGain, "Auto Gain", Choices::autoGain, 1);
    addBool  (l, softClip, "Soft Clip", false);
    addFloat (l, dryLevel, "Dry Level", { levelFloorDb, 12.0f, 0.1f, 1.58f }, -6.0f, fmtDb, "dB");

    addChoice (l, linkMode, "Detector Link", Choices::linkMode, 1);
    addFloat (l, linkScale, "Link Scale", { 1.0f, 5.0f, 0.1f }, 2.5f, fmtX, "x");
    addFloat (l, linkAmount, "Link Amount", { 0.0f, 100.0f, 1.0f }, 60.0f, fmtPct, "%");

    // Path A
    addBool   (l, aOn, "A On", true);
    addChoice (l, aRouting, "A Routing", Choices::routing, 0);
    addChoice (l, aMode, "A Mode", Choices::aMode, 0);
    addChoice (l, aChar, "A Character", Choices::aChar, 0);
    addChoice (l, aPeakChar, "A Peak Character", Choices::peakChar, 0);
    addChoice (l, aOrder, "A Stage Order", Choices::order, 0);
    addFloat  (l, aThresh, "A Threshold", { -40.0f, 0.0f, 0.1f }, -18.0f, fmtDb, "dB");
    addFloat  (l, aRatio, "A Ratio", skewed (1.5f, 10.0f, 4.0f, 0.1f), 4.0f, fmtRatio);
    addFloat  (l, aAttack, "A Attack", skewed (0.1f, 30.0f, 3.0f), 10.0f, fmtMs, "ms");
    addFloat  (l, aRelease, "A Release", skewed (50.0f, 2000.0f, 300.0f), 250.0f, fmtMs, "ms");
    addBool   (l, aAutoRel, "A Auto Release", false);
    addFloat  (l, aKnee, "A Knee", { 0.0f, 12.0f, 0.1f }, 6.0f, fmtDb, "dB");
    addFloat  (l, aFbFf, "A FB/FF Blend", { 0.0f, 100.0f, 1.0f }, 50.0f, fmtFbFf, "", 2);
    addFloat  (l, aDetBlend, "A Detector Blend", { 0.0f, 100.0f, 1.0f }, 30.0f, fmtPct, "%");
    addFloat  (l, aPeakOffset, "A Peak Offset", { 0.0f, 12.0f, 0.1f }, 6.0f, fmtDb, "dB");
    addFloat  (l, aPeakRatio, "A Peak Ratio", skewed (4.0f, 20.0f, 8.0f, 0.1f), 8.0f, fmtRatio);
    addFloat  (l, aLevel, "A Level", { levelFloorDb, 12.0f, 0.1f, 1.58f }, 0.0f, fmtDb, "dB");
    addSidechain (l, aScHpf, aScHpfSlope, aScLpf, aStereoLink, "A", 90.0f, 100.0f);

    // Path B
    addBool   (l, bOn, "B On", true);
    addChoice (l, bChar, "B Character", Choices::bChar, 0);
    addFloat  (l, bThresh, "B Threshold", { -40.0f, 0.0f, 0.1f }, -22.0f, fmtDb, "dB");
    addFloat  (l, bRatio, "B Ratio", skewed (4.0f, 20.0f, 8.0f, 0.1f), 6.0f, fmtRatio);
    addBool   (l, bAllButtons, "B All Buttons", false);
    addFloat  (l, bAttack, "B Attack", skewed (0.05f, 50.0f, 5.0f), 3.0f, fmtMs, "ms");
    addFloat  (l, bRelease, "B Release", skewed (20.0f, 2000.0f, 300.0f), 400.0f, fmtMs, "ms");
    addBool   (l, bAutoRel, "B Auto Release", false);
    addFloat  (l, bDrive, "B Drive", { 0.0f, 18.0f, 0.1f }, 4.5f, fmtDb, "dB");
    addChoice (l, bDrivePos, "B Drive Position", Choices::drivePos, 1);
    addFloat  (l, bWarmth, "B Warmth", { 0.0f, 100.0f, 1.0f }, 40.0f, fmtPct, "%");
    addFloat  (l, bLevel, "B Level", { levelFloorDb, 12.0f, 0.1f, 1.58f }, -10.0f, fmtDb, "dB");
    addSidechain (l, bScHpf, bScHpfSlope, bScLpf, bStereoLink, "B", 120.0f, 80.0f);

    return l;
}
