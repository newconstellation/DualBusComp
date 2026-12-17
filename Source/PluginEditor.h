#pragma once

#include "PluginProcessor.h"
#include "ui/MainPanel.h"
#include "ui/AdvancedDrawer.h"

class DualBusEditor : public juce::AudioProcessorEditor,
                      private juce::Timer
{
public:
    explicit DualBusEditor (DualBusProcessor&);
    ~DualBusEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void setDrawerOpen (bool open);
    void setUiScale (float scale);
    void updateSize();

    DualBusProcessor& proc;
    Graphite::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 700 };

    juce::Component content;   // 1280 x (800 + drawer), scaled as a whole
    MainPanel main;
    AdvancedDrawer drawer;

    bool drawerOpen = false;
    float uiScale = 1.0f;
    double lastTick = 0.0;

    static constexpr int baseW = 1280, mainH = 880, drawerH = 448;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DualBusEditor)
};
