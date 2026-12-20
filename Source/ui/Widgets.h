#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "GraphiteLookAndFeel.h"

namespace Graphite
{
    //==============================================================================
    // Black hardware knob with a lit arc (126 x 130).
    class Knob : public juce::Slider
    {
    public:
        Knob (juce::String label, juce::String minText, juce::String maxText, juce::Colour colour);
        void paint (juce::Graphics&) override;

        void setLabel (const juce::String& l, const juce::String& lo, const juce::String& hi);
        std::function<juce::String()> valueOverride;   // e.g. "AUTO" when auto release is on
        std::optional<double> detent;                  // value the knob snaps to when dragged near it

        double snapValue (double v, juce::Slider::DragMode mode) override
        {
            if (detent && mode != juce::Slider::notDragging
                && std::abs (v - *detent) < 0.03 * (getMaximum() - getMinimum()))
                return *detent;
            return v;
        }

    protected:
        void drawTexts (juce::Graphics&, float alpha, float minMaxY);
        juce::String label, minText, maxText;
        juce::Colour colour;
    };

    //==============================================================================
    // Long-throw fader with a coloured cap (90 x 236).
    class Fader : public juce::Slider
    {
    public:
        Fader (juce::String name, int capStyle, juce::Colour valueColour);
        void paint (juce::Graphics&) override;

    private:
        juce::String name;
        int capStyle;
        juce::Colour valueColour;
    };

    //==============================================================================
    // Small value box: drag up/down to change, double-click to reset.
    class DragBox : public juce::Slider
    {
    public:
        DragBox (juce::String key, juce::Colour valueColour, bool boxed = true);
        void paint (juce::Graphics&) override;
        void setValueColour (juce::Colour c) { valueColour = c; repaint(); }

    private:
        juce::String key;
        juce::Colour valueColour;
        bool boxed;
    };

    //==============================================================================
    // Hardware push button ("hb" style) with optional lamp.
    class HwButton : public juce::Button
    {
    public:
        enum Lamp { noLamp = -1, lampBlue = 1, lampAmber = 2 };

        HwButton (const juce::String& text, int lampColourWhenOn = noLamp, bool showSelected = false);
        void paintButton (juce::Graphics&, bool highlighted, bool down) override;

        float fontSize = 15.5f;
        bool chevron = false, chevronUp = false;
        bool flat = false;   // lamp + text only (path ON switches)
        std::function<bool()> lampOverride;   // when set, decides the lamp state instead of the toggle

    private:
        int lampColour;
        bool showSelected;
    };

    //==============================================================================
    // Segmented switch in a dark trough. Binds to a choice or bool parameter.
    class SegSwitch : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        SegSwitch (juce::StringArray labels, bool amber = false, bool withLamps = false);
        void attach (juce::RangedAudioParameter& param);
        void setIndex (int i, bool notify);
        int getIndex() const noexcept { return index; }
        void setAmber (bool a) { amber = a; repaint(); }

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        std::function<void (int)> onChange;
        float fontSize = 12.0f;

    private:
        juce::StringArray labels;
        int index = 0;
        bool amber, withLamps;
        std::unique_ptr<juce::ParameterAttachment> attachment;
    };

    //==============================================================================
    // Drop-down ("dd" style): shows text, opens a menu built by the owner.
    class DropDown : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        DropDown();
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;

        std::function<juce::String()> getText;
        std::function<void (DropDown&)> showMenu;
        float fontSize = 15.0f;
        bool leftChevron = false;   // preset browser style ("<  Mix Bus   v")
        std::function<void()> onPrev;
    };

    //==============================================================================
    // Cream VU-style gain-reduction meter (356 x 120 including bezel).
    class VuMeter : public juce::Component
    {
    public:
        explicit VuMeter (juce::String name);
        void paint (juce::Graphics&) override;
        void setGr (float grDb, float dtSeconds);   // grDb positive = reduction
        juce::String subText;                        // replaces "dB" (dual-stage split)

    private:
        static float posOf (float db);
        juce::String name;
        float needleDb = 0.0f;
    };

    //==============================================================================
    // Input / output meter: glowing gradient bars (fill = RMS, faint fill = peak),
    // a red peak-hold line, a centre dB scale and PEAK / RMS readouts. 134 x 231.
    class GlowMeter : public juce::Component
    {
    public:
        explicit GlowMeter (juce::String name);
        void paint (juce::Graphics&) override;
        void setLevels (float peakL, float peakR, float rmsL, float rmsR, float dtSeconds);
        static float frac (float db);   // 0 at -60 dB, 1 at 0 dB

    private:
        juce::String name;
        float peak[2] { -100.0f, -100.0f }, rms[2] { -100.0f, -100.0f };
        float hold[2] { -100.0f, -100.0f }, holdAge[2] { 0.0f, 0.0f };
    };

    //==============================================================================
    // Scrolling gain-reduction history for Path A and Path B.
    class GrGraph : public juce::Component
    {
    public:
        GrGraph();
        void paint (juce::Graphics&) override;
        // Positive dB of reduction, called once per UI frame. dt is that frame's real length:
        // each point keeps its own timestamp, so timer jitter never rescales the time axis.
        void push (float grA, float grB, float dt);
        bool showA = true, showB = true;

    private:
        static constexpr int historyLen = 600;
        std::array<float, historyLen> histA {}, histB {}, histDt {};
        int write = 0, filled = 0;
    };
}
