#include "PluginEditor.h"

DualBusEditor::DualBusEditor (DualBusProcessor& p)
    : AudioProcessorEditor (&p), proc (p), main (p), drawer (p)
{
    setLookAndFeel (&lnf);
    juce::LookAndFeel::setDefaultLookAndFeel (&lnf);

    content.addAndMakeVisible (main);
    content.addChildComponent (drawer);
    addAndMakeVisible (content);

    main.onToggleDrawer = [this] { setDrawerOpen (! drawerOpen); };
    drawer.onScaleChange = [this] (float s) { setUiScale (s); };

    uiScale = juce::jlimit (0.5f, 2.0f, (float) proc.uiState().getProperty ("scale", 1.0f));
    drawerOpen = (bool) proc.uiState().getProperty ("drawer", false);
    drawer.setVisible (drawerOpen);
    main.advButton.setToggleState (drawerOpen, juce::dontSendNotification);
    main.advButton.chevronUp = drawerOpen;

    updateSize();
    lastTick = juce::Time::getMillisecondCounterHiRes();
    startTimerHz (60);
}

DualBusEditor::~DualBusEditor()
{
    stopTimer();
    juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void DualBusEditor::setDrawerOpen (bool open)
{
    drawerOpen = open;
    proc.uiState().setProperty ("drawer", open, nullptr);
    drawer.setVisible (open);
    main.advButton.setToggleState (open, juce::dontSendNotification);
    main.advButton.chevronUp = open;
    main.advButton.repaint();
    updateSize();
}

void DualBusEditor::setUiScale (float s)
{
    uiScale = s;
    proc.uiState().setProperty ("scale", s, nullptr);
    updateSize();
}

void DualBusEditor::updateSize()
{
    const int h = mainH + (drawerOpen ? drawerH : 0);
    content.setBounds (0, 0, baseW, h);
    main.setBounds (0, 0, baseW, mainH);
    drawer.setBounds (0, mainH, baseW, drawerH);
    content.setTransform (juce::AffineTransform::scale (uiScale));
    setSize (juce::roundToInt (baseW * uiScale), juce::roundToInt (h * uiScale));
}

void DualBusEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff0d0e10));
}

void DualBusEditor::resized() {}

void DualBusEditor::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    const float dt = (float) juce::jlimit (0.001, 0.2, (now - lastTick) * 0.001);
    lastTick = now;
    main.refresh (dt);
    if (drawerOpen) drawer.refresh();
}
