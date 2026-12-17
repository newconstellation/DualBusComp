#pragma once

#include "Widgets.h"

// Hardware-style meters and knobs from J Rock's reference images (2026-12-17):
//   Path A: brushed-steel L/R VU pair, steel knobs with a blue LED segment ring.
//   Path B: black and brass tube GR meter with glowing tubes, steel knobs in a
//           bronze bezel with an animated fire ring.
namespace Graphite
{
    // Caches a static background so the per-frame repaint only draws what moves.
    class BackgroundCache
    {
    public:
        template <typename Fn>
        void draw (juce::Graphics& g, juce::Rectangle<int> area, Fn&& render)
        {
            const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
            if (image.isNull() || ! juce::approximatelyEqual (scale, cachedScale) || area.getWidth() != cachedW || area.getHeight() != cachedH)
            {
                cachedScale = scale; cachedW = area.getWidth(); cachedH = area.getHeight();
                image = juce::Image (juce::Image::ARGB, juce::roundToInt (cachedW * scale), juce::roundToInt (cachedH * scale), true);
                juce::Graphics ig (image);
                ig.addTransform (juce::AffineTransform::scale (scale));
                render (ig);
            }
            g.drawImage (image, area.toFloat());
        }
        void invalidate() { image = {}; }

    private:
        juce::Image image;
        float cachedScale = 0.0f;
        int cachedW = 0, cachedH = 0;
    };

    //==============================================================================
    // Path A: one VU meter (gain reduction) in a brushed-steel plate. 379 x 206.
    class SteelVu : public juce::Component
    {
    public:
        SteelVu();
        void paint (juce::Graphics&) override;
        void setGr (float grDb, float dt);             // positive dB of reduction
        juce::String engraving;                        // small text on the plate (dual-stage split)

    private:
        void renderBackground (juce::Graphics&);
        BackgroundCache bg;
        float needle = 0.0f;
        juce::String lastEngraving;
    };

    //==============================================================================
    // Path B: tube meter. The needle shows gain reduction, the bar shows the drive being
    // added (harmonics vs signal, dB), and the tubes glow while saturation is engaged. 379 x 206.
    class TubeVuMeter : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        TubeVuMeter();
        void paint (juce::Graphics&) override;
        void update (float grDb, float driveDb, float tubeTarget, float dt);   // tubeTarget 0..1

    private:
        void renderBackground (juce::Graphics&);
        void drawTube (juce::Graphics&, juce::Rectangle<float> window, float glow);
        BackgroundCache bg;
        float needle = 0.0f, barLevel = 0.0f, tubes = 0.0f, flicker = 0.0f;
        juce::Random rng;
    };

    //==============================================================================
    // Dark brushed graphite plate with a faint warm edge glow and corner screws
    // (the fader module reference's background), used for the main panels.
    void drawGraphitePlate (juce::Graphics&, juce::Rectangle<float> r, float radius, bool screws, int seed);

    //==============================================================================
    // Path level fader module: stereo path level on the left, the path's gain reduction
    // on the right, lit centre line in the path colour. 160 x 236.
    class FaderModule : public juce::Slider
    {
    public:
        FaderModule (juce::String title, juce::Colour colour);
        void paint (juce::Graphics&) override;
        void setMeters (float levelL, float levelR, float grDb, float dt);

    private:
        void renderBackground (juce::Graphics&);
        float yForDb (float db) const;
        BackgroundCache bg;
        juce::String title;
        juce::Colour colour;
        float lvl[2] { -100.0f, -100.0f }, gr = 0.0f;
    };

    //==============================================================================
    // Path A knob: brushed-steel cap, knurled skirt, blue LED segment ring.
    class LedKnob : public Knob
    {
    public:
        LedKnob (juce::String label, juce::String minText, juce::String maxText, juce::Colour colour);
        void paint (juce::Graphics&) override;

    private:
        juce::Image cap;
        float capScale = 0.0f;
    };

    //==============================================================================
    // Path B knob: steel cap in a bronze bezel with an animated fire ring.
    class FireKnob : public Knob
    {
    public:
        FireKnob (juce::String label, juce::String minText, juce::String maxText, juce::Colour colour);
        void paint (juce::Graphics&) override;
        void setPhase (float p) { phase = p; }

    private:
        juce::Image cap;
        float capScale = 0.0f, phase = 0.0f;
    };
}
