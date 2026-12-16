#pragma once

#include "Widgets.h"

class DualBusProcessor;

// The advanced drawer (1280 x 448) under the main page: graphical sidechain,
// key input (phase 2) and tone/quality settings.
class AdvancedDrawer : public juce::Component
{
public:
    explicit AdvancedDrawer (DualBusProcessor&);
    ~AdvancedDrawer() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();

    std::function<void (float)> onScaleChange;

    class FilterGraph;

private:
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;

    void selectPath (int index);
    float param (const char* id) const;
    void setParam (const char* id, float v);
    juce::String chainText (int slot) const;

    DualBusProcessor& proc;
    juce::AudioProcessorValueTreeState& apvts;
    int scPath = 0;   // 0 = Path A, 1 = Path B

    Graphite::SegSwitch pathSwitch { { "PATH A", "PATH B" }, false, true };
    Graphite::SegSwitch slopeSwitch { { "6", "12", "24" } };
    Graphite::HwButton listenButton { "Listen", Graphite::HwButton::lampBlue };
    std::unique_ptr<FilterGraph> graph;
    Graphite::DragBox linkBox { "STEREO LINK", Graphite::Col::a, false };
    Graphite::DragBox detBox { "DETECTOR", Graphite::Col::a, true };
    std::unique_ptr<SliderAtt> linkAtt, detAtt;

    Graphite::DropDown osBox, autoGainBox, sizeBox;
    Graphite::DragBox calBox { "CAL", Graphite::Col::readout, false };
    std::unique_ptr<SliderAtt> calAtt;

    juce::String chain[5];
    int latencySamples = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AdvancedDrawer)
};
