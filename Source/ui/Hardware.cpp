#include "Hardware.h"

namespace Graphite
{
    namespace
    {
        constexpr float degToRad = juce::MathConstants<float>::pi / 180.0f;

        juce::Point<float> polar (juce::Point<float> c, float r, float deg)
        {
            return { c.x + r * std::sin (deg * degToRad), c.y - r * std::cos (deg * degToRad) };
        }

        juce::String minus (juce::String s) { return s.replace ("-", juce::String::fromUTF8 ("\xe2\x88\x92")); }

        // VU scale position (0 = -20, 1 = +3), shared by both meters.
        float vuFrac (float db)
        {
            static const float t[][2] = { { -20, 0.0f }, { -10, 0.2f }, { -7, 0.32f }, { -5, 0.42f }, { -3, 0.56f },
                                          { -2, 0.64f }, { -1, 0.72f }, { 0, 0.80f }, { 1, 0.87f }, { 2, 0.935f }, { 3, 1.0f } };
            if (db <= -20.0f) return juce::jmax (-0.03f, (db + 20.0f) * 0.01f);
            for (int i = 1; i < 11; ++i)
                if (db <= t[i][0])
                    return t[i - 1][1] + (t[i][1] - t[i - 1][1]) * (db - t[i - 1][0]) / (t[i][0] - t[i - 1][0]);
            return 1.0f;
        }

        const float vuLabels[] = { -20, -10, -7, -5, -3, -2, -1, 0, 1, 2, 3 };

        juce::String vuText (float v)
        {
            if (juce::exactlyEqual (v, 0.0f)) return "0";
            return minus ((v > 0 ? "+" : "") + juce::String ((int) v));
        }

        // Needle ballistics: about 300 ms VU integration.
        float vuStep (float current, float target, float dt)
        {
            return current + (target - current) * (1.0f - std::exp (-dt / 0.065f));
        }

        void brushed (juce::Graphics& g, juce::Rectangle<float> r, float radius, juce::Colour light, juce::Colour dark, int seed)
        {
            juce::ColourGradient grad (light, r.getX(), r.getY(), dark, r.getX(), r.getBottom(), false);
            grad.addColour (0.35, light.interpolatedWith (dark, 0.35f));
            grad.addColour (0.55, light.interpolatedWith (dark, 0.15f));
            g.setGradientFill (grad);
            g.fillRoundedRectangle (r, radius);

            g.saveState();
            juce::Path clip;
            clip.addRoundedRectangle (r, radius);
            g.reduceClipRegion (clip);
            juce::Random rng (seed);
            for (float y = r.getY(); y < r.getBottom(); y += 0.75f)
            {
                const float a = rng.nextFloat();
                g.setColour (a > 0.5f ? juce::Colours::white.withAlpha (0.05f * (a - 0.5f) * 2.0f)
                                      : juce::Colours::black.withAlpha (0.07f * (0.5f - a) * 2.0f));
                const float x0 = r.getX() + rng.nextFloat() * r.getWidth() * 0.3f;
                g.fillRect (x0, y, r.getWidth() * (0.5f + rng.nextFloat() * 0.5f), 0.6f);
            }
            g.restoreState();
        }

        void screw (juce::Graphics& g, juce::Point<float> c, float r, bool brass, bool phillips, float slotDeg)
        {
            g.setColour (juce::Colours::black.withAlpha (0.6f));
            g.fillEllipse (juce::Rectangle<float> (r * 2 + 2, r * 2 + 2).withCentre (c.translated (0, 0.8f)));
            const auto hi = brass ? juce::Colour (0xfff3d48f) : juce::Colour (0xffd9dde0);
            const auto mid = brass ? juce::Colour (0xffb08433) : juce::Colour (0xff7d8287);
            const auto lo = brass ? juce::Colour (0xff4a3210) : juce::Colour (0xff2a2d30);
            juce::ColourGradient grad (hi, c.x - r * 0.5f, c.y - r * 0.6f, lo, c.x + r, c.y + r, true);
            grad.addColour (0.5, mid);
            g.setGradientFill (grad);
            g.fillEllipse (juce::Rectangle<float> (r * 2, r * 2).withCentre (c));
            g.setColour (lo.withAlpha (0.9f));
            g.drawEllipse (juce::Rectangle<float> (r * 2, r * 2).withCentre (c), 0.6f);

            auto slot = [&] (float deg)
            {
                const auto a = polar (c, r * 0.8f, deg), b = polar (c, r * 0.8f, deg + 180.0f);
                g.setColour (lo);
                g.drawLine ({ a, b }, r * 0.32f);
                g.setColour (hi.withAlpha (0.35f));
                g.drawLine ({ a.translated (0.4f, 0.6f), b.translated (0.4f, 0.6f) }, 0.5f);
            };
            slot (slotDeg);
            if (phillips) slot (slotDeg + 90.0f);
        }

        // Brushed conic cap, rendered once per size and pixel scale.
        juce::Image makeCap (float radius, float scale, juce::Colour tint)
        {
            const int px = juce::roundToInt (radius * 2.0f * scale) + 2;
            juce::Image img (juce::Image::ARGB, px, px, true);
            juce::Graphics g (img);
            const juce::Point<float> c (px * 0.5f, px * 0.5f);
            const float r = radius * scale;
            juce::Random rng (11);
            const int wedges = 360;
            for (int i = 0; i < wedges; ++i)
            {
                const float a0 = (float) i / wedges * juce::MathConstants<float>::twoPi;
                const float a1 = (float) (i + 1.25f) / wedges * juce::MathConstants<float>::twoPi;
                const float b = 0.40f + 0.20f * std::cos (2.0f * a0 + 0.7f) + 0.07f * std::cos (6.0f * a0 + 1.3f)
                              + 0.05f * (rng.nextFloat() - 0.5f);
                juce::Path p;
                p.startNewSubPath (c);
                p.lineTo (c.x + r * std::sin (a0), c.y - r * std::cos (a0));
                p.lineTo (c.x + r * std::sin (a1), c.y - r * std::cos (a1));
                p.closeSubPath();
                g.setColour (tint.withBrightness (juce::jlimit (0.05f, 0.95f, b)));
                g.fillPath (p);
            }
            juce::ColourGradient vig (juce::Colours::transparentBlack, c.x, c.y, juce::Colours::black.withAlpha (0.45f), c.x + r, c.y, true);
            vig.addColour (0.75, juce::Colours::transparentBlack);
            g.setGradientFill (vig);
            g.fillEllipse (juce::Rectangle<float> (r * 2, r * 2).withCentre (c));
            juce::Path mask;
            mask.addEllipse (juce::Rectangle<float> (r * 2, r * 2).withCentre (c));
            juce::Image out (juce::Image::ARGB, px, px, true);
            juce::Graphics og (out);
            og.reduceClipRegion (mask);
            og.drawImageAt (img, 0, 0);
            return out;
        }

        void knurl (juce::Graphics& g, juce::Point<float> c, float r0, float r1, juce::Colour base)
        {
            g.setColour (base.darker (0.7f));
            g.fillEllipse (juce::Rectangle<float> (r1 * 2, r1 * 2).withCentre (c));
            const int n = 90;
            for (int i = 0; i < n; ++i)
            {
                const float d = 360.0f * (float) i / n;
                g.setColour (base.withAlpha (0.55f));
                g.drawLine ({ polar (c, r0, d), polar (c, r1, d + 4.0f) }, 0.7f);
                g.setColour (juce::Colours::black.withAlpha (0.6f));
                g.drawLine ({ polar (c, r0, d + 2.0f), polar (c, r1, d - 2.0f) }, 0.7f);
            }
            juce::ColourGradient sheen (juce::Colours::white.withAlpha (0.18f), c.x - r1, c.y - r1,
                                        juce::Colours::black.withAlpha (0.35f), c.x + r1, c.y + r1, false);
            g.setGradientFill (sheen);
            juce::Path ring;
            ring.addEllipse (juce::Rectangle<float> (r1 * 2, r1 * 2).withCentre (c));
            ring.addEllipse (juce::Rectangle<float> (r0 * 2, r0 * 2).withCentre (c));
            ring.setUsingNonZeroWinding (false);
            g.fillPath (ring);
        }

        void drawCap (juce::Graphics& g, juce::Image& cache, float& cacheScale, juce::Point<float> c, float r, juce::Colour tint, juce::Colour rimHi)
        {
            const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
            if (cache.isNull() || ! juce::approximatelyEqual (scale, cacheScale))
            {
                cache = makeCap (r, scale, tint);
                cacheScale = scale;
            }
            const float d = (float) cache.getWidth() / scale;
            g.drawImage (cache, juce::Rectangle<float> (d, d).withCentre (c));
            juce::ColourGradient rim (rimHi, c.x - r, c.y - r, rimHi.darker (2.5f), c.x + r, c.y + r, false);
            rim.addColour (0.5, rimHi.darker (1.2f));
            g.setGradientFill (rim);
            g.drawEllipse (juce::Rectangle<float> (r * 2, r * 2).withCentre (c), 1.3f);
        }

        void glowLine (juce::Graphics& g, juce::Line<float> l, juce::Colour c, float w)
        {
            g.setColour (c.withAlpha (0.25f));
            g.drawLine (l, w * 3.0f);
            g.setColour (c.withAlpha (0.5f));
            g.drawLine (l, w * 1.8f);
            g.setColour (c.brighter (0.6f));
            g.drawLine (l, w);
        }
    }

    //==============================================================================
    // Path A: steel VU pair
    namespace SteelGeom
    {
        const juce::Rectangle<float> plate (14, 3, 352, 200);
        constexpr float winW = 154, winH = 146, winY = 27;
        inline juce::Rectangle<float> window (int i) { return { 30.0f + (float) i * (winW + 12.0f), winY, winW, winH }; }
        inline juce::Rectangle<float> face (int i) { return window (i).reduced (5.0f); }
        inline juce::Point<float> pivot (int i) { auto f = face (i); return { f.getCentreX(), f.getY() + 112.0f }; }
        constexpr float R = 72.0f, span = 46.0f;
        inline float angleOf (float db) { return -span + 2.0f * span * vuFrac (db); }
    }

    SteelVuPair::SteelVuPair() { setOpaque (false); }

    void SteelVuPair::setGr (float grL, float grR, float dt)
    {
        const float before[2] = { needle[0], needle[1] };
        needle[0] = vuStep (needle[0], -juce::jlimit (0.0f, 24.0f, grL), dt);
        needle[1] = vuStep (needle[1], -juce::jlimit (0.0f, 24.0f, grR), dt);
        if (std::abs (needle[0] - before[0]) > 0.004f || std::abs (needle[1] - before[1]) > 0.004f || engraving != lastEngraving)
        {
            lastEngraving = engraving;
            repaint();
        }
    }

    void SteelVuPair::renderBackground (juce::Graphics& g)
    {
        using namespace SteelGeom;
        // Plate with dark edge and brushed face.
        g.setColour (juce::Colours::black.withAlpha (0.7f));
        g.fillRoundedRectangle (plate.translated (0, 3).expanded (1), 9.0f);
        g.setColour (juce::Colour (0xff1b1c1e));
        g.fillRoundedRectangle (plate, 9.0f);
        brushed (g, plate.reduced (2.0f), 7.5f, juce::Colour (0xff9da2a6), juce::Colour (0xff55595d), 3);
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.drawRoundedRectangle (plate.reduced (2.5f), 7.0f, 0.8f);

        for (auto p : { juce::Point<float> (plate.getX() + 12, plate.getY() + 12), juce::Point<float> (plate.getRight() - 12, plate.getY() + 12),
                        juce::Point<float> (plate.getX() + 12, plate.getBottom() - 12), juce::Point<float> (plate.getRight() - 12, plate.getBottom() - 12) })
            screw (g, p, 5.0f, false, true, 35.0f);

        for (int i = 0; i < 2; ++i)
        {
            const auto w = window (i), f = face (i);
            // Recessed bezel
            g.setColour (juce::Colours::white.withAlpha (0.25f));
            g.drawRoundedRectangle (w.expanded (1.5f).translated (0, 1), 11.0f, 1.0f);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff0b0c0d), 0, w.getY(), juce::Colour (0xff3a3d40), 0, w.getBottom(), false));
            g.fillRoundedRectangle (w, 10.0f);
            g.setColour (juce::Colours::black);
            g.fillRoundedRectangle (f.expanded (1.0f), 8.0f);

            // Warm cream face with lamp glow from the top.
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff7e2b6), f.getCentreX(), f.getY() + 30, juce::Colour (0xffd9b97f), f.getX(), f.getBottom(), true));
            g.fillRoundedRectangle (f, 7.0f);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xccffd27a), f.getCentreX(), f.getY(), juce::Colour (0x00ffd27a), f.getCentreX(), f.getY() + 26, false));
            g.fillRoundedRectangle (f.withHeight (30), 7.0f);
            g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.0f), f.getCentreX(), f.getCentreY(), juce::Colours::black.withAlpha (0.25f), f.getX(), f.getY(), true));
            g.fillRoundedRectangle (f, 7.0f);

            // Scale
            const auto c = pivot (i);
            const auto ink = juce::Colour (0xff201812);
            juce::Path arc;
            arc.addCentredArc (c.x, c.y, R, R, 0.0f, angleOf (-20) * degToRad, angleOf (3) * degToRad, true);
            g.setColour (ink);
            g.strokePath (arc, juce::PathStrokeType (1.1f));
            juce::Path red;
            red.addCentredArc (c.x, c.y, R - 2.2f, R - 2.2f, 0.0f, angleOf (0) * degToRad, angleOf (3) * degToRad, true);
            g.setColour (juce::Colour (0xffb3261b));
            g.strokePath (red, juce::PathStrokeType (3.2f));

            // Minor ticks every 1 dB from -10, every 2.5 dB below.
            for (float db = -20.0f; db <= 3.01f; db += (db < -10.0f ? 2.5f : 0.5f))
            {
                const bool major = std::find (std::begin (vuLabels), std::end (vuLabels), db) != std::end (vuLabels);
                const bool half = ! major && std::abs (db - std::round (db)) > 0.1f;
                if (half && db < -3.0f) continue;
                const float len = major ? 7.0f : half ? 2.5f : 4.0f;
                g.setColour (db > 0.0f ? juce::Colour (0xffa0231a) : ink);
                g.drawLine ({ polar (c, R, angleOf (db)), polar (c, R - len, angleOf (db)) }, major ? 1.2f : 0.8f);
            }
            g.setFont (font (9.5f, Weight::medium));
            // The smaller steel faces only have room for a subset of the numbers.
            for (float v : { -20.0f, -10.0f, -7.0f, -5.0f, -3.0f, -1.0f, 0.0f, 3.0f })
            {
                const auto p = polar (c, R + 9.0f, angleOf (v));
                g.setColour (v > 0 ? juce::Colour (0xffa0231a) : ink);
                g.drawText (vuText (v), juce::Rectangle<float> (24, 12).withCentre (p), juce::Justification::centred);
            }
            g.setColour (ink);
            g.setFont (font (17.0f, Weight::serif));
            g.drawText ("VU", juce::Rectangle<float> (60, 20).withCentre ({ c.x, f.getY() + 68.0f }), juce::Justification::centred);
            g.setFont (font (15.0f, Weight::serif));
            g.drawText (i == 0 ? "L" : "R", juce::Rectangle<float> (f.getX() + 10, f.getY() + 90, 20, 18), juce::Justification::centred);
        }
    }

    void SteelVuPair::paint (juce::Graphics& g)
    {
        using namespace SteelGeom;
        bg.draw (g, getLocalBounds(), [this] (juce::Graphics& ig) { renderBackground (ig); });

        for (int i = 0; i < 2; ++i)
        {
            const auto f = face (i);
            const auto c = pivot (i);
            g.saveState();
            juce::Path clip;
            clip.addRoundedRectangle (f, 7.0f);
            g.reduceClipRegion (clip);

            // Needle with a soft shadow.
            const float a = angleOf (needle[i]);
            g.setColour (juce::Colours::black.withAlpha (0.18f));
            g.drawLine ({ c.translated (2, 2), polar (c, R + 3.0f, a).translated (2, 2) }, 1.6f);
            g.setColour (juce::Colour (0xff15110d));
            g.drawLine ({ c, polar (c, R + 3.0f, a) }, 1.5f);

            // Pivot cap
            juce::ColourGradient cap (juce::Colour (0xffd3c7b3), c.x - 4, c.y - 6, juce::Colour (0xff1c1712), c.x + 6, c.y + 6, true);
            g.setGradientFill (cap);
            g.fillEllipse (juce::Rectangle<float> (26, 18).withCentre (c));
            g.setColour (juce::Colour (0xff0e0b08));
            g.fillEllipse (juce::Rectangle<float> (13, 9).withCentre (c.translated (0, 0.5f)));
            g.setColour (juce::Colour (0xffb9b09f));
            g.fillEllipse (juce::Rectangle<float> (5, 4).withCentre (c));

            // Steel chin across the bottom of the window.
            juce::Path chin;
            chin.startNewSubPath (f.getX(), f.getBottom());
            chin.lineTo (f.getX(), f.getY() + 124.0f);
            chin.quadraticTo (c.x, f.getY() + 108.0f, f.getRight(), f.getY() + 124.0f);
            chin.lineTo (f.getRight(), f.getBottom());
            chin.closeSubPath();
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff8d9296), 0, f.getY() + 112, juce::Colour (0xff3c3f42), 0, f.getBottom(), false));
            g.fillPath (chin);
            g.setColour (juce::Colours::white.withAlpha (0.45f));
            juce::Path edge;
            edge.startNewSubPath (f.getX(), f.getY() + 124.0f);
            edge.quadraticTo (c.x, f.getY() + 108.0f, f.getRight(), f.getY() + 124.0f);
            g.strokePath (edge, juce::PathStrokeType (0.9f));

            // Glass reflection
            g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.16f), f.getX(), f.getY(), juce::Colours::white.withAlpha (0.0f), f.getX() + 40, f.getY() + 60, false));
            g.fillRoundedRectangle (f, 7.0f);
            g.restoreState();

            screw (g, { c.x, window (i).getBottom() - 1.0f }, 5.5f, false, false, 60.0f);
        }

        if (engraving.isNotEmpty())
        {
            const juce::Rectangle<float> r (plate.getX() + 30, plate.getBottom() - 21, plate.getWidth() - 60, 14);
            g.setFont (font (10.5f, Weight::semibold, 0.12f));
            g.setColour (juce::Colours::white.withAlpha (0.35f));
            g.drawText (engraving, r.translated (0, 0.8f), juce::Justification::centred);
            g.setColour (juce::Colour (0xff26292c));
            g.drawText (engraving, r, juce::Justification::centred);
        }
    }

    //==============================================================================
    // Path B: tube GR meter
    namespace TubeGeom
    {
        const juce::Rectangle<float> frame (14, 3, 352, 200);
        constexpr float dialL = 66, dialR = 314, dialTop = 16, dialSideBottom = 126, humpY = 108;
        const juce::Point<float> scaleCentre (190.0f, 208.0f);
        constexpr float scaleR = 164.0f, scaleSpan = 37.6f;
        const juce::Point<float> pivot (190.0f, 116.0f);
        const juce::Rectangle<float> tubeL (28, 22, 24, 50), tubeR (328, 22, 24, 50);
        const juce::Rectangle<float> bar (92, 158, 196, 13);

        inline float scaleAngle (float db) { return -scaleSpan + 2.0f * scaleSpan * vuFrac (db); }

        inline juce::Path dialPath()
        {
            juce::Path p;
            p.startNewSubPath (dialL, dialSideBottom);
            p.lineTo (dialL, 70);
            p.cubicTo (dialL, 30, 120, dialTop, 190, dialTop);
            p.cubicTo (260, dialTop, dialR, 30, dialR, 70);
            p.lineTo (dialR, dialSideBottom);
            p.lineTo (dialR - 22, dialSideBottom);
            p.cubicTo (270, dialSideBottom, 250, humpY, 190, humpY);
            p.cubicTo (130, humpY, 110, dialSideBottom, dialL + 22, dialSideBottom);
            p.closeSubPath();
            return p;
        }

        inline juce::Path tubeWindow (juce::Rectangle<float> r)
        {
            juce::Path p;
            p.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), r.getWidth() * 0.5f, r.getWidth() * 0.5f, true, true, false, false);
            return p;
        }

        // GR bar positions for 0, -1, -3, -6, -10, -15, -20 dB.
        inline float barFrac (float gr)
        {
            static const float t[][2] = { { 0, 0 }, { 1, .159f }, { 3, .323f }, { 6, .49f }, { 10, .66f }, { 15, .838f }, { 20, 1 } };
            gr = juce::jlimit (0.0f, 20.0f, gr);
            for (int i = 1; i < 7; ++i)
                if (gr <= t[i][0])
                    return t[i - 1][1] + (t[i][1] - t[i - 1][1]) * (gr - t[i - 1][0]) / (t[i][0] - t[i - 1][0]);
            return 1.0f;
        }
    }

    TubeVuMeter::TubeVuMeter() : rng (5) { setOpaque (false); }

    void TubeVuMeter::update (float grDb, float tubeTarget, float dt)
    {
        const float n0 = needle, b0 = barLevel, t0 = tubes;
        needle = vuStep (needle, -juce::jlimit (0.0f, 24.0f, grDb), dt);
        const float target = juce::jlimit (0.0f, 20.0f, grDb);
        barLevel += (target - barLevel) * (1.0f - std::exp (-dt / (target > barLevel ? 0.01f : 0.25f)));
        // Tubes warm up and cool down slowly, with a faint flicker while lit.
        tubes += (tubeTarget - tubes) * (1.0f - std::exp (-dt / (tubeTarget > tubes ? 0.35f : 0.6f)));
        flicker = 0.9f * flicker + 0.1f * (rng.nextFloat() - 0.5f);
        if (std::abs (needle - n0) > 0.004f || std::abs (barLevel - b0) > 0.01f || std::abs (tubes - t0) > 0.002f || tubes > 0.02f)
            repaint();
    }

    void TubeVuMeter::renderBackground (juce::Graphics& g)
    {
        using namespace TubeGeom;
        const auto gold = juce::Colour (0xffd8b46a);

        // Brass outer frame and black lacquered body.
        g.setColour (juce::Colours::black.withAlpha (0.7f));
        g.fillRoundedRectangle (frame.translated (0, 3).expanded (1), 11.0f);
        {
            juce::ColourGradient brass (juce::Colour (0xfff0d48e), frame.getX(), frame.getY(), juce::Colour (0xff6b4b1c), frame.getRight(), frame.getBottom(), false);
            brass.addColour (0.3, juce::Colour (0xffa7802f));
            brass.addColour (0.6, juce::Colour (0xffe2c17a));
            g.setGradientFill (brass);
            g.fillRoundedRectangle (frame, 11.0f);
        }
        const auto body = frame.reduced (3.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff221d18), body.getCentreX(), body.getY(), juce::Colour (0xff0b0907), body.getCentreX(), body.getBottom(), false));
        g.fillRoundedRectangle (body, 9.0f);
        for (auto spot : { juce::Point<float> (body.getX() + 40, body.getBottom() - 30), juce::Point<float> (body.getRight() - 40, body.getBottom() - 30) })
        {
            g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.05f), spot.x, spot.y, juce::Colours::transparentWhite, spot.x + 30, spot.y, true));
            g.fillEllipse (juce::Rectangle<float> (60, 50).withCentre (spot));
        }
        g.setColour (gold.withAlpha (0.35f));
        g.drawRoundedRectangle (body.reduced (3.0f), 7.0f, 0.8f);

        for (auto p : { juce::Point<float> (frame.getX() + 11, frame.getY() + 11), juce::Point<float> (frame.getRight() - 11, frame.getY() + 11),
                        juce::Point<float> (frame.getX() + 11, frame.getBottom() - 11), juce::Point<float> (frame.getRight() - 11, frame.getBottom() - 11) })
            screw (g, p, 4.5f, true, false, 40.0f);

        // Tube windows (the tubes themselves are drawn live).
        for (auto w : { tubeL, tubeR })
        {
            auto win = tubeWindow (w);
            g.setColour (juce::Colour (0xff050403));
            g.fillPath (win);
            g.setColour (gold.withAlpha (0.55f));
            g.strokePath (win, juce::PathStrokeType (1.0f));
        }

        // Dial: brass rim, warm cream face.
        const auto dial = dialPath();
        g.setColour (juce::Colours::black.withAlpha (0.7f));
        g.strokePath (dial, juce::PathStrokeType (6.0f));
        {
            juce::ColourGradient rim (juce::Colour (0xfff3d898), dialL, dialTop, juce::Colour (0xff7a5520), dialR, dialSideBottom, false);
            rim.addColour (0.5, juce::Colour (0xffb8913f));
            g.setGradientFill (rim);
            g.strokePath (dial, juce::PathStrokeType (3.2f));
        }
        g.saveState();
        g.reduceClipRegion (dial);
        {
            juce::ColourGradient face (juce::Colour (0xfffdeecb), 190, 40, juce::Colour (0xffd9a95c), dialL, dialSideBottom, true);
            face.addColour (0.6, juce::Colour (0xfff1d39b));
            g.setGradientFill (face);
            g.fillRect (frame);
            for (auto spot : { juce::Point<float> (110, 112), juce::Point<float> (270, 112), juce::Point<float> (190, 22) })
            {
                g.setGradientFill (juce::ColourGradient (juce::Colour (0x88ffd27a), spot.x, spot.y, juce::Colour (0x00ffd27a), spot.x + 40, spot.y, true));
                g.fillEllipse (juce::Rectangle<float> (80, 40).withCentre (spot));
            }
            g.setColour (juce::Colours::black.withAlpha (0.25f));
            g.strokePath (dial, juce::PathStrokeType (5.0f));
        }

        // Scale
        const auto ink = juce::Colour (0xff221810);
        const auto c = scaleCentre;
        juce::Path arc;
        arc.addCentredArc (c.x, c.y, scaleR, scaleR, 0.0f, scaleAngle (-20) * degToRad, scaleAngle (0) * degToRad, true);
        g.setColour (ink);
        g.strokePath (arc, juce::PathStrokeType (1.4f));
        juce::Path red;
        red.addCentredArc (c.x, c.y, scaleR - 3.0f, scaleR - 3.0f, 0.0f, scaleAngle (0) * degToRad, scaleAngle (3) * degToRad, true);
        g.setColour (juce::Colour (0xffb2321f));
        g.strokePath (red, juce::PathStrokeType (6.0f));
        for (float db = -20.0f; db <= 3.01f; db += (db < -10.0f ? 2.5f : 0.5f))
        {
            const bool major = std::find (std::begin (vuLabels), std::end (vuLabels), db) != std::end (vuLabels);
            const bool half = ! major && std::abs (db - std::round (db)) > 0.1f;
            if (half && db < -3.0f) continue;
            const float len = major ? 8.0f : half ? 3.0f : 5.0f;
            g.setColour (db > 0.0f ? juce::Colour (0xff5a150c) : ink);
            g.drawLine ({ polar (c, scaleR + (db > 0 ? 0.0f : 0.5f), scaleAngle (db)), polar (c, scaleR - len, scaleAngle (db)) }, major ? 1.6f : 1.0f);
        }
        g.setFont (font (13.5f, Weight::serif));
        for (float v : vuLabels)
        {
            const auto p = polar (c, scaleR + 10.0f, scaleAngle (v));
            g.setColour (v > 0 ? juce::Colour (0xffa8281a) : ink);
            g.drawText (vuText (v), juce::Rectangle<float> (26, 14).withCentre (p), juce::Justification::centred);
        }
        g.setColour (ink);
        g.setFont (font (15.0f, Weight::serif, 0.35f));
        g.drawText ("G R", juce::Rectangle<float> (100, 18).withCentre ({ 190, 70 }), juce::Justification::centred);
        g.setColour (ink.withAlpha (0.8f));
        g.drawLine (150, 83, 185, 83, 0.7f);
        g.drawLine (195, 83, 230, 83, 0.7f);
        juce::Path diamond;
        diamond.addRectangle (-2.2f, -2.2f, 4.4f, 4.4f);
        diamond.applyTransform (juce::AffineTransform::rotation (juce::MathConstants<float>::pi * 0.25f).translated (190, 83));
        g.fillPath (diamond);
        g.setFont (font (12.5f, Weight::serif).italicised());
        g.drawText ("dB", juce::Rectangle<float> (40, 14).withCentre ({ 190, 95 }), juce::Justification::centred);
        g.restoreState();

        // Bottom section: brass screw, "GAIN REDUCTION", bar track and scale.
        screw (g, { 190, 136 }, 6.0f, true, false, 50.0f);
        g.setColour (gold);
        g.setFont (font (12.0f, Weight::serif, 0.3f));
        g.drawText ("GAIN REDUCTION", juce::Rectangle<float> (180, 14).withCentre ({ 190, 150 }), juce::Justification::centred);
        g.setColour (gold.withAlpha (0.5f));
        g.drawLine (78, 150.5f, 108, 150.5f, 0.7f);
        g.drawLine (272, 150.5f, 302, 150.5f, 0.7f);

        g.setColour (juce::Colour (0xff050403));
        g.fillRoundedRectangle (bar.expanded (3.0f), 7.0f);
        g.setColour (gold.withAlpha (0.4f));
        g.drawRoundedRectangle (bar.expanded (3.0f), 7.0f, 0.8f);

        const std::pair<float, const char*> marks[] = { { 0, "0" }, { 1, "-1" }, { 3, "-3" }, { 6, "-6" }, { 10, "-10" }, { 15, "-15" }, { 20, "-20" } };
        g.setFont (font (11.5f, Weight::serif));
        for (auto& [gr, t] : marks)
        {
            const float x = bar.getX() + 4.0f + (bar.getWidth() - 8.0f) * barFrac (gr);
            g.setColour (gold.withAlpha (0.8f));
            g.drawLine (x, bar.getBottom() + 5, x, bar.getBottom() + 9, 0.8f);
            g.setColour (gold);
            g.drawText (minus (t), juce::Rectangle<float> (30, 12).withCentre ({ x, bar.getBottom() + 16 }), juce::Justification::centred);
        }
    }

    void TubeVuMeter::drawTube (juce::Graphics& g, juce::Rectangle<float> w, float glow)
    {
        auto win = TubeGeom::tubeWindow (w);
        g.saveState();
        g.reduceClipRegion (win);

        const float cx = w.getCentreX();
        const juce::Rectangle<float> bulb (cx - 8.0f, w.getY() + 5.0f, 16.0f, w.getHeight() - 5.0f);

        if (glow > 0.01f)
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffff8a1e).withAlpha (0.55f * glow), cx, w.getY() + 30,
                                                     juce::Colour (0x00ff8a1e), cx, w.getY() - 4, true));
            g.fillRect (w);
        }

        // Glass envelope
        juce::Path glass;
        glass.addRoundedRectangle (bulb.getX(), bulb.getY(), bulb.getWidth(), bulb.getHeight() + 6, 7.5f, 7.5f, true, true, false, false);
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.fillPath (glass);
        g.setColour (juce::Colours::white.withAlpha (0.28f));
        g.strokePath (glass, juce::PathStrokeType (0.8f));
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.drawLine (bulb.getX() + 3.0f, bulb.getY() + 8.0f, bulb.getX() + 3.0f, bulb.getBottom() - 6.0f, 1.1f);
        g.setColour (juce::Colours::white.withAlpha (0.4f));
        g.drawLine (cx, bulb.getY() - 3.0f, cx, bulb.getY() + 1.0f, 1.0f);   // tip

        // Plates and getter
        const juce::Rectangle<float> plates (cx - 5.0f, bulb.getY() + 16.0f, 10.0f, 18.0f);
        g.setColour (juce::Colour (0xff3a3632));
        g.fillRect (plates);
        g.setColour (juce::Colour (0xff6b655d));
        g.drawRect (plates, 0.6f);
        g.setColour (juce::Colour (0xff8c8378).withAlpha (0.6f));
        g.drawLine (cx - 6.0f, bulb.getY() + 12.0f, cx + 6.0f, bulb.getY() + 12.0f, 1.0f);

        // Filaments
        const auto fil = juce::Colour (0xffff9a33).interpolatedWith (juce::Colour (0xfffff0c8), glow * 0.4f);
        for (int i = -1; i <= 1; ++i)
        {
            const float x = cx + (float) i * 2.8f;
            if (glow > 0.01f)
            {
                g.setColour (fil.withAlpha (0.35f * glow));
                g.drawLine (x, plates.getY() + 2, x, plates.getBottom() - 2, 4.0f);
            }
            g.setColour (glow > 0.01f ? fil.withAlpha (0.4f + 0.6f * glow) : juce::Colour (0xff4a3a2a));
            g.drawLine (x, plates.getY() + 2, x, plates.getBottom() - 2, 1.1f);
        }
        if (glow > 0.01f)
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffffb04a).withAlpha (0.45f * glow), cx, plates.getCentreY(),
                                                     juce::Colour (0x00ffb04a), cx + 13, plates.getCentreY(), true));
            g.fillEllipse (juce::Rectangle<float> (26, 30).withCentre (plates.getCentre()));
        }
        g.restoreState();
    }

    void TubeVuMeter::paint (juce::Graphics& g)
    {
        using namespace TubeGeom;
        bg.draw (g, getLocalBounds(), [this] (juce::Graphics& ig) { renderBackground (ig); });

        const float glow = juce::jlimit (0.0f, 1.0f, tubes * (1.0f + 0.12f * flicker));
        drawTube (g, tubeL, glow);
        drawTube (g, tubeR, glow);

        // Needle (pivots behind the hump; points through the scale).
        g.saveState();
        g.reduceClipRegion (dialPath());
        const auto target = polar (scaleCentre, scaleR + 3.0f, scaleAngle (needle));
        const auto dir = (target - pivot) / pivot.getDistanceFrom (target);
        const auto tip = target + dir * 2.0f;
        g.setColour (juce::Colours::black.withAlpha (0.2f));
        g.drawLine ({ pivot.translated (2.5f, 2.0f), tip.translated (2.5f, 2.0f) }, 2.0f);
        g.setColour (juce::Colour (0xff17110c));
        g.drawLine ({ pivot, tip }, 2.0f);
        // Glass sheen
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.14f), dialL, dialTop, juce::Colours::white.withAlpha (0.0f), dialL + 90, dialTop + 70, false));
        g.fillRect (frame);
        g.restoreState();

        // Gain reduction bar
        const int segs = 24;
        const float gap = 1.2f, segW = (bar.getWidth() - gap * (segs - 1)) / segs;
        const float lit = barFrac (barLevel);
        for (int i = 0; i < segs; ++i)
        {
            const auto s = juce::Rectangle<float> (bar.getX() + (float) i * (segW + gap), bar.getY(), segW, bar.getHeight());
            const bool on = ((float) i + 0.5f) / segs <= lit;
            if (on)
            {
                g.setColour (juce::Colour (0xffff9a1e).withAlpha (0.3f));
                g.fillRoundedRectangle (s.expanded (1.5f), 2.0f);
                g.setGradientFill (juce::ColourGradient (juce::Colour (0xffffd27a), s.getX(), s.getY(), juce::Colour (0xfff08a14), s.getX(), s.getBottom(), false));
            }
            else
            {
                g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2c2824), s.getX(), s.getY(), juce::Colour (0xff171411), s.getX(), s.getBottom(), false));
            }
            g.fillRoundedRectangle (s, 1.0f);
        }
    }

    //==============================================================================
    LedKnob::LedKnob (juce::String l, juce::String lo, juce::String hi, juce::Colour c)
        : Knob (std::move (l), std::move (lo), std::move (hi), c) {}

    void LedKnob::paint (juce::Graphics& g)
    {
        const float alpha = isEnabled() ? 1.0f : 0.35f;
        const juce::Point<float> c { getWidth() * 0.5f, 42.0f };
        const float prop = (float) valueToProportionOfLength (getValue());

        g.beginTransparencyLayer (alpha);

        // Outer scale ticks
        for (int i = 0; i <= 40; ++i)
        {
            const float d = -135.0f + 270.0f * (float) i / 40.0f;
            const bool major = i % 5 == 0;
            g.setColour (juce::Colour (major ? 0xffc9ced3 : 0xff6d737a));
            g.drawLine ({ polar (c, major ? 37.0f : 38.5f, d), polar (c, 41.0f, d) }, major ? 1.3f : 0.8f);
        }

        // LED segment ring
        g.setColour (juce::Colour (0xff040506));
        g.fillEllipse (juce::Rectangle<float> (72, 72).withCentre (c));
        const int segs = 32;
        for (int i = 0; i < segs; ++i)
        {
            const float f = ((float) i + 0.5f) / segs;
            const float d = -135.0f + 270.0f * f;
            const bool on = f <= prop + 0.5f / segs && prop > 0.001f;
            juce::Path seg;
            seg.addRoundedRectangle (-2.1f, -35.0f, 4.2f, 5.8f, 0.8f);
            seg.applyTransform (juce::AffineTransform::rotation (d * degToRad).translated (c));
            if (on)
            {
                g.setColour (colour.withAlpha (0.28f));
                g.strokePath (seg, juce::PathStrokeType (3.5f));
                g.setColour (colour.brighter (0.35f));
                g.fillPath (seg);
            }
            else
            {
                g.setColour (juce::Colour (0xff0d1b26));
                g.fillPath (seg);
            }
        }

        // Knurled skirt and brushed cap
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.fillEllipse (juce::Rectangle<float> (56, 56).withCentre (c.translated (0, 2)));
        knurl (g, c, 21.5f, 27.0f, juce::Colour (0xff8a9096));
        drawCap (g, cap, capScale, c, 21.0f, juce::Colour (0xff8f969c), juce::Colour (0xfff2f4f6));

        // Glowing indicator
        const float d = -135.0f + 270.0f * prop;
        glowLine (g, { polar (c, 9.0f, d), polar (c, 18.0f, d) }, colour, 2.0f);

        g.endTransparencyLayer();
        drawTexts (g, alpha, 74.0f);
    }

    //==============================================================================
    FireKnob::FireKnob (juce::String l, juce::String lo, juce::String hi, juce::Colour c)
        : Knob (std::move (l), std::move (lo), std::move (hi), c) {}

    void FireKnob::paint (juce::Graphics& g)
    {
        const float alpha = isEnabled() ? 1.0f : 0.35f;
        const juce::Point<float> c { getWidth() * 0.5f, 42.0f };
        const float prop = (float) valueToProportionOfLength (getValue());

        g.beginTransparencyLayer (alpha);

        // Bronze bezel and dark face
        {
            const float r = 42.0f;
            juce::ColourGradient bronze (juce::Colour (0xffe9b98a), c.x - r, c.y - r, juce::Colour (0xff3a2616), c.x + r, c.y + r, false);
            bronze.addColour (0.45, juce::Colour (0xff8a5a34));
            bronze.addColour (0.7, juce::Colour (0xffc58f5f));
            g.setGradientFill (bronze);
            g.fillEllipse (juce::Rectangle<float> (r * 2, r * 2).withCentre (c));
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1c130d), c.x, c.y - 10, juce::Colour (0xff080504), c.x, c.y + 40, true));
            g.fillEllipse (juce::Rectangle<float> (78, 78).withCentre (c));
        }

        // Scale ticks
        for (int i = 0; i <= 40; ++i)
        {
            const float d = -135.0f + 270.0f * (float) i / 40.0f;
            const bool major = i % 5 == 0;
            g.setColour (juce::Colour (0xfff0bf94).withAlpha (major ? 0.9f : 0.45f));
            g.drawLine ({ polar (c, major ? 33.5f : 35.0f, d), polar (c, 37.5f, d) }, major ? 1.3f : 0.7f);
        }

        // Fire ring up to the value
        if (prop > 0.002f)
        {
            const float a0 = -135.0f, a1 = -135.0f + 270.0f * prop;
            juce::Path band;
            band.addCentredArc (c.x, c.y, 28.5f, 28.5f, 0.0f, a0 * degToRad, a1 * degToRad, true);
            g.setColour (juce::Colour (0xffff5a00).withAlpha (0.16f));
            g.strokePath (band, juce::PathStrokeType (9.0f));

            struct Strand { float cycles, speed, amp, width; juce::uint32 col; float off; };
            const Strand strands[] = { { 9.0f, 1.3f, 2.6f, 1.5f, 0xffff6a10, 0.0f }, { 12.0f, -1.7f, 2.2f, 1.2f, 0xffff9a2e, 1.7f },
                                       { 7.0f, 2.1f, 1.8f, 1.0f, 0xffffc861, 3.1f }, { 15.0f, -0.9f, 1.5f, 0.8f, 0xffffe2a0, 4.4f } };
            for (const auto& s : strands)
            {
                juce::Path p;
                const int steps = juce::jmax (8, (int) (90.0f * prop));
                for (int i = 0; i <= steps; ++i)
                {
                    const float d = a0 + (a1 - a0) * (float) i / steps;
                    const float t = d * degToRad;
                    const float fade = juce::jmin (1.0f, (float) i / 4.0f) * juce::jmin (1.0f, (float) (steps - i) / 4.0f + 0.3f);
                    const float r = 28.5f + fade * s.amp * std::sin (s.cycles * t + phase * s.speed * 4.0f + s.off);
                    const auto pt = polar (c, r, d);
                    if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
                }
                g.setColour (juce::Colour (s.col).withAlpha (0.25f));
                g.strokePath (p, juce::PathStrokeType (s.width * 3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                g.setColour (juce::Colour (s.col));
                g.strokePath (p, juce::PathStrokeType (s.width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
        }

        // Gap, knurl and cap
        g.setColour (juce::Colour (0xff0a0706));
        g.fillEllipse (juce::Rectangle<float> (50, 50).withCentre (c));
        g.setColour (juce::Colour (0xff8a5a34).withAlpha (0.7f));
        g.drawEllipse (juce::Rectangle<float> (50, 50).withCentre (c), 0.8f);
        knurl (g, c, 19.0f, 23.5f, juce::Colour (0xffa07850));
        drawCap (g, cap, capScale, c, 18.5f, juce::Colour (0xff9a8e84), juce::Colour (0xfff6e7d6));

        const float d = -135.0f + 270.0f * prop;
        glowLine (g, { polar (c, 8.0f, d), polar (c, 16.0f, d) }, colour, 2.0f);

        g.endTransparencyLayer();
        drawTexts (g, alpha, 76.0f);
    }
}

namespace Graphite
{
    //==============================================================================
    void drawGraphitePlate (juce::Graphics& g, juce::Rectangle<float> r, float radius, bool screws, int seed)
    {
        // Warm edge glow
        for (int i = 4; i >= 1; --i)
        {
            g.setColour (juce::Colour (0xffff8a2a).withAlpha (0.035f * (float) (5 - i)));
            g.drawRoundedRectangle (r.expanded ((float) i), radius + (float) i, 1.6f);
        }
        juce::ColourGradient rim (juce::Colour (0xffc98a52), r.getX(), r.getY(), juce::Colour (0xff4a2f1b), r.getRight(), r.getBottom(), false);
        rim.addColour (0.5, juce::Colour (0xff7a5233));
        g.setGradientFill (rim);
        g.fillRoundedRectangle (r, radius);

        const auto inner = r.reduced (1.5f);
        brushed (g, inner, radius - 1.0f, juce::Colour (0xff2c2d30), juce::Colour (0xff17181a), seed);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawRoundedRectangle (inner.reduced (1.0f), radius - 2.0f, 0.8f);

        if (screws)
            for (auto p : { inner.getTopLeft() + juce::Point<float> (13, 13), inner.getTopRight() + juce::Point<float> (-13, 13),
                            inner.getBottomLeft() + juce::Point<float> (13, -13), inner.getBottomRight() + juce::Point<float> (-13, -13) })
            {
                g.setColour (juce::Colours::black.withAlpha (0.5f));
                g.fillEllipse (juce::Rectangle<float> (13, 13).withCentre (p));
                screw (g, p, 5.0f, false, false, 0.0f);
                g.setColour (juce::Colour (0xff1a1b1d));
                g.fillEllipse (juce::Rectangle<float> (4, 4).withCentre (p));
            }
    }

    //==============================================================================
    namespace FaderGeom
    {
        constexpr float trackTop = 40.0f, trackLen = 140.0f;   // cap centre travel
        const juce::Rectangle<float> slot (73, 30, 14, 162);
        const juce::Rectangle<float> leftLadder (14, 34, 18, 154), rightLadder (128, 34, 18, 154);
        const juce::Rectangle<float> display (46, 206, 68, 22);
        const float marks[] = { 12, 6, 0, -6, -12, -18, -24, -30, -40, -60 };
    }

    FaderModule::FaderModule (juce::String t, juce::Colour c) : title (std::move (t)), colour (c)
    {
        setSliderStyle (juce::Slider::LinearVertical);
        setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        getProperties().set ("faderTrackTop", (int) FaderGeom::trackTop);
        getProperties().set ("faderTrackLen", (int) FaderGeom::trackLen);
        setPopupMenuEnabled (false);
    }

    float FaderModule::yForDb (float db) const
    {
        const float prop = (float) const_cast<FaderModule*> (this)->valueToProportionOfLength (juce::jlimit (getMinimum(), getMaximum(), (double) db));
        return FaderGeom::trackTop + (1.0f - prop) * FaderGeom::trackLen;
    }

    void FaderModule::setMeters (float l, float r, float grDb, float dt)
    {
        const float fall = 26.0f * dt;
        const float b0 = lvl[0], b1 = lvl[1], g0 = gr;
        lvl[0] = std::max (l, lvl[0] - fall);
        lvl[1] = std::max (r, lvl[1] - fall);
        gr += (grDb - gr) * (1.0f - std::exp (-dt / (grDb > gr ? 0.01f : 0.25f)));
        if (std::abs (lvl[0] - b0) > 0.05f || std::abs (lvl[1] - b1) > 0.05f || std::abs (gr - g0) > 0.02f)
            repaint();
    }

    void FaderModule::renderBackground (juce::Graphics& g)
    {
        using namespace FaderGeom;
        const auto r = getLocalBounds().toFloat().reduced (2.0f);
        drawGraphitePlate (g, r, 9.0f, false, 21);

        g.setColour (juce::Colour (0xffc9ced3));
        g.setFont (font (11.5f, Weight::semibold, 0.35f));
        g.drawText (title, juce::Rectangle<float> (0, 9, (float) getWidth(), 16), juce::Justification::centred);
        g.setColour (juce::Colour (0xff6d737a));
        g.drawLine (24, 17.5f, 52, 17.5f, 0.7f);
        g.drawLine ((float) getWidth() - 52, 17.5f, (float) getWidth() - 24, 17.5f, 0.7f);

        // Ladder wells
        for (auto l : { leftLadder, rightLadder })
        {
            g.setColour (juce::Colours::black);
            g.fillRoundedRectangle (l.expanded (2.5f), 5.0f);
            g.setColour (juce::Colours::white.withAlpha (0.12f));
            g.drawRoundedRectangle (l.expanded (2.5f), 5.0f, 0.8f);
        }
        g.setColour (juce::Colour (0xffc9ced3));
        g.setFont (font (11.0f, Weight::semibold, 0.1f));
        g.drawText ("L  R", juce::Rectangle<float> (leftLadder.getX() - 6, leftLadder.getBottom() + 4, leftLadder.getWidth() + 12, 14), juce::Justification::centred);
        g.drawText ("GR", juce::Rectangle<float> (rightLadder.getX() - 6, rightLadder.getBottom() + 4, rightLadder.getWidth() + 12, 14), juce::Justification::centred);

        // Scale both sides of the slot
        g.setFont (font (9.5f));
        for (float m : marks)
        {
            const float y = yForDb (juce::approximatelyEqual (m, -60.0f) ? (float) getMinimum() : m);
            g.setColour (juce::Colour (0xffaab0b6));
            g.drawLine (slot.getX() - 15, y, slot.getX() - 3, y, 1.0f);
            g.drawLine (slot.getRight() + 3, y, slot.getRight() + 15, y, 1.0f);
            const auto t = juce::exactlyEqual (m, -60.0f) ? juce::String::fromUTF8 ("\xe2\x88\x92\xe2\x88\x9e")
                                                          : minus ((m > 0 ? "+" : "") + juce::String ((int) m));
            g.setColour (juce::Colour (0xffc9ced3));
            g.drawText (t, juce::Rectangle<float> (slot.getX() - 40, y - 6, 24, 12), juce::Justification::centredRight);
            g.drawText (t, juce::Rectangle<float> (slot.getRight() + 16, y - 6, 24, 12), juce::Justification::centredLeft);
        }

        // Slot
        g.setColour (juce::Colours::black);
        g.fillRoundedRectangle (slot, slot.getWidth() * 0.5f);
        g.setColour (juce::Colours::white.withAlpha (0.18f));
        g.drawRoundedRectangle (slot.expanded (1.0f), slot.getWidth() * 0.5f + 1.0f, 0.8f);
        g.setColour (juce::Colour (0xff1c1d1f));
        g.drawRoundedRectangle (slot.reduced (3.0f), 4.0f, 1.0f);

        // Display bracket
        const auto plate = display.expanded (14.0f, 4.0f);
        brushed (g, plate, 8.0f, juce::Colour (0xff6a6e72), juce::Colour (0xff2a2c2e), 7);
        screw (g, { plate.getX() + 7, plate.getCentreY() }, 3.2f, false, false, 0.0f);
        screw (g, { plate.getRight() - 7, plate.getCentreY() }, 3.2f, false, false, 0.0f);
        g.setColour (juce::Colour (0xff060504));
        g.fillRoundedRectangle (display, 4.0f);
    }

    void FaderModule::paint (juce::Graphics& g)
    {
        using namespace FaderGeom;
        bg.draw (g, getLocalBounds(), [this] (juce::Graphics& ig) { renderBackground (ig); });

        // Stereo level ladder (two columns) and GR ladder (fills from the top).
        const int segs = 28;
        auto ledColour = [] (float frac)   // frac 0 bottom .. 1 top
        {
            return frac > 0.9f ? juce::Colour (0xffff2a1a) : frac > 0.78f ? juce::Colour (0xffff8a1e)
                 : frac > 0.62f ? juce::Colour (0xffffd43a) : juce::Colour (0xff41e068);
        };
        for (int ch = 0; ch < 2; ++ch)
        {
            const float colW = (leftLadder.getWidth() - 2.0f) * 0.5f;
            const float x = leftLadder.getX() + (float) ch * (colW + 2.0f);
            const float segH = (leftLadder.getHeight() - (float) (segs - 1)) / (float) segs;
            const float frac = juce::jlimit (0.0f, 1.0f, (lvl[ch] + 60.0f) / 66.0f);   // -60 .. +6 dBFS
            for (int i = 0; i < segs; ++i)
            {
                const float f = ((float) i + 0.5f) / segs;
                const auto s = juce::Rectangle<float> (x, leftLadder.getBottom() - (float) (i + 1) * (segH + 1.0f) + 1.0f, colW, segH);
                const auto c = ledColour (f);
                const bool on = f <= frac;
                if (on) { g.setColour (c.withAlpha (0.3f)); g.fillRoundedRectangle (s.expanded (1.0f), 1.5f); }
                g.setColour (on ? c : c.withMultipliedBrightness (0.18f).withMultipliedSaturation (0.7f));
                g.fillRoundedRectangle (s, 1.0f);
            }
        }
        {
            const float segH = (rightLadder.getHeight() - (float) (segs - 1)) / (float) segs;
            const float frac = juce::jlimit (0.0f, 1.0f, gr / 20.0f);   // 0 .. 20 dB from the top
            for (int i = 0; i < segs; ++i)
            {
                const float f = ((float) i + 0.5f) / segs;
                const auto s = juce::Rectangle<float> (rightLadder.getX(), rightLadder.getY() + (float) i * (segH + 1.0f), rightLadder.getWidth(), segH);
                const bool on = f <= frac && gr > 0.05f;
                if (on) { g.setColour (colour.withAlpha (0.3f)); g.fillRoundedRectangle (s.expanded (1.0f), 1.5f); }
                g.setColour (on ? colour.brighter (0.2f) : colour.withMultipliedBrightness (0.16f).withMultipliedSaturation (0.6f));
                g.fillRoundedRectangle (s, 1.0f);
            }
        }

        // Lit centre line from the bottom of the slot up to the cap.
        const float prop = (float) valueToProportionOfLength (getValue());
        const float capCy = trackTop + (1.0f - prop) * trackLen;
        const float lineTop = capCy + 10.0f, lineBottom = slot.getBottom() - 6.0f;
        if (lineBottom > lineTop && isEnabled())
        {
            const float cx = slot.getCentreX();
            g.setColour (colour.withAlpha (0.25f));
            g.fillRoundedRectangle (cx - 3.0f, lineTop, 6.0f, lineBottom - lineTop, 3.0f);
            g.setGradientFill (juce::ColourGradient (colour.brighter (0.5f), cx, lineTop, colour.withAlpha (0.6f), cx, lineBottom, false));
            g.fillRoundedRectangle (cx - 1.2f, lineTop, 2.4f, lineBottom - lineTop, 1.2f);
        }

        // Cap: chrome with grooves and a glowing line in the path colour.
        const juce::Rectangle<float> capR (slot.getCentreX() - 22.0f, capCy - 18.0f, 44.0f, 36.0f);
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.fillRoundedRectangle (capR.translated (0, 4).expanded (1.5f), 5.0f);
        {
            juce::ColourGradient chrome (juce::Colour (0xffe9ecee), 0, capR.getY(), juce::Colour (0xff3b3e41), 0, capR.getBottom(), false);
            chrome.addColour (0.18, juce::Colour (0xff8d9196));
            chrome.addColour (0.45, juce::Colour (0xffc7cacd));
            chrome.addColour (0.55, juce::Colour (0xff5d6165));
            chrome.addColour (0.8, juce::Colour (0xffb5b9bc));
            g.setGradientFill (chrome);
            g.fillRoundedRectangle (capR, 4.0f);
        }
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        for (float dy : { -11.0f, -5.5f, 5.5f, 11.0f })
            g.drawLine (capR.getX() + 3, capCy + dy, capR.getRight() - 3, capCy + dy, 0.7f);
        g.setColour (juce::Colours::white.withAlpha (0.5f));
        g.drawLine (capR.getX() + 4, capR.getY() + 1, capR.getRight() - 4, capR.getY() + 1, 0.8f);
        g.setColour (colour.withAlpha (0.35f));
        g.fillRect (capR.getX() + 1, capCy - 2.0f, capR.getWidth() - 2, 4.0f);
        g.setColour (colour.brighter (0.4f));
        g.fillRect (capR.getX() + 1, capCy - 0.8f, capR.getWidth() - 2, 1.6f);

        // Value display
        g.setColour (colour);
        g.setFont (font (16.0f, Weight::semibold));
        auto text = getTextFromValue (getValue()).upToFirstOccurrenceOf (" dB", false, false);
        g.drawText (minus (text), display.withTrimmedRight (22), juce::Justification::centredRight);
        g.setFont (font (10.5f, Weight::semibold));
        g.drawText ("dB", display.withTrimmedLeft (display.getWidth() - 20), juce::Justification::centredLeft);
    }
}
