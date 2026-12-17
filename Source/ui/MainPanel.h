#pragma once

#include "Widgets.h"
#include "Hardware.h"

class DualBusProcessor;

// The always-visible 1280 x 800 page: header, Path A, centre graph, Path B, levels.
class MainPanel : public juce::Component
{
public:
    explicit MainPanel (DualBusProcessor&);
    ~MainPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    // Called by the editor at the UI frame rate.
    void refresh (float dtSeconds);

    std::function<void()> onToggleDrawer;
    struct KnobSpec { const char* id; const char* label; const char* lo; const char* hi; };
    Graphite::HwButton advButton { "Advanced", Graphite::HwButton::noLamp, true };

private:
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;

    struct PathUi
    {
        bool isA;
        juce::Colour colour;
        std::unique_ptr<juce::Component> meter;
        Graphite::SteelVu* steel = nullptr;   // Path A
        Graphite::TubeVuMeter* tube = nullptr;    // Path B
        std::unique_ptr<Graphite::HwButton> onButton;
        std::unique_ptr<Graphite::DropDown> mode;
        std::unique_ptr<Graphite::SegSwitch> routing;   // Path A only
        std::array<std::unique_ptr<Graphite::Knob>, 6> knobs;
        std::array<std::unique_ptr<SliderAtt>, 6> knobAtt;
        std::array<const char*, 6> boundIds {};
        std::unique_ptr<ButtonAtt> onAtt;
        int x = 0;
    };

    void buildPath (PathUi&, bool isA);
    void bindKnobs (PathUi&, const std::array<KnobSpec, 6>&);
    void updatePathBindings();
    void showPathMenu (PathUi&, Graphite::DropDown&);
    void applyCharacterDefaults (bool pathA, int characterIndex);
    void setParam (const char* id, float naturalValue);
    float param (const char* id) const;
    juce::String pathModeText (bool isA) const;

    DualBusProcessor& proc;
    juce::AudioProcessorValueTreeState& apvts;

    // Header
    Graphite::DropDown presetBox, osBox;
    Graphite::HwButton abButton { "A/B", Graphite::HwButton::noLamp, true };
    Graphite::HwButton matchButton { "Match" };
    Graphite::HwButton phaseButton { "Phase Check", Graphite::HwButton::lampBlue };

    struct PowerButton : juce::Button
    {
        PowerButton() : juce::Button ("Power") {}
        void paintButton (juce::Graphics&, bool, bool) override;
    } powerButton;
    std::unique_ptr<ButtonAtt> powerAtt;

    PathUi pathA, pathB;
    int lastAMode = -1;

    // Centre
    Graphite::GrGraph grGraph;
    Graphite::DropDown linkBox;
    Graphite::DragBox scaleBox { "SCALE", Graphite::Col::textHi, false };
    Graphite::DragBox amountBox { "AMOUNT", Graphite::Col::textHi, false };
    std::unique_ptr<SliderAtt> scaleAtt, amountAtt;

    // Levels
    Graphite::GlowMeter inMeter { "INPUT" }, outMeter { "OUTPUT" };
    Graphite::Fader inFader { "INPUT", 0, Graphite::Col::textHi };
    Graphite::Fader dryFader { "DRY", 0, Graphite::Col::textHi };
    Graphite::FaderModule aFader { "PATH  A", Graphite::Col::a };
    Graphite::FaderModule bFader { "PATH  B", Graphite::Col::b };
    Graphite::Fader outFader { "OUTPUT", 0, Graphite::Col::textHi };
    std::array<std::unique_ptr<SliderAtt>, 5> faderAtt;

    Graphite::HwButton autoGainButton { "AUTO GAIN", Graphite::HwButton::lampBlue };
    Graphite::HwButton softClipButton { "SOFT CLIP", Graphite::HwButton::lampAmber };
    std::unique_ptr<ButtonAtt> softClipAtt;

    // Readouts
    juce::String readKey[3] { "VS BYPASS", "OUT LUFS", "PEAK" }, readVal[3];
    float peakHold = -100.0f, peakHoldAge = 0.0f, firePhase = 0.0f;
    // Last values read from the engine meters, held on UI frames where no audio block arrived.
    struct Held
    {
        float grA = 0, grB = 0, grA1 = 0, grA2 = 0, drive = -200, residual = -200;
        float aOut[2] { -200, -200 }, bOut[2] { -200, -200 }, inPk[2] { -200, -200 }, outPk[2] { -200, -200 };
        float grShownA = 0, grShownB = 0;   // GR history display after its release ballistics
    } held;
    Graphite::BackgroundCache bg;
    void renderBackground (juce::Graphics&);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainPanel)
};
