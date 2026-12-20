#include "Widgets.h"

namespace Graphite
{
    namespace
    {
        juce::Point<float> polar (juce::Point<float> c, float r, float deg)
        {
            const float a = juce::degreesToRadians (deg);
            return { c.x + r * std::sin (a), c.y - r * std::cos (a) };
        }

        void line (juce::Path& p, juce::Point<float> c, float r0, float r1, float deg)
        {
            p.startNewSubPath (polar (c, r0, deg));
            p.lineTo (polar (c, r1, deg));
        }

        juce::String minusSign (juce::String s)
        {
            // Typographic minus like the mockup.
            return s.replace ("-", juce::String::fromUTF8 ("\xe2\x88\x92"));
        }
    }

    //==============================================================================
    Knob::Knob (juce::String l, juce::String lo, juce::String hi, juce::Colour c)
        : label (std::move (l)), minText (std::move (lo)), maxText (std::move (hi)), colour (c)
    {
        setSliderStyle (juce::Slider::RotaryVerticalDrag);
        setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        setMouseDragSensitivity (220);
        setVelocityBasedMode (false);
        setPopupMenuEnabled (false);
    }

    void Knob::setLabel (const juce::String& l, const juce::String& lo, const juce::String& hi)
    {
        label = l; minText = lo; maxText = hi;
        repaint();
    }

    void Knob::paint (juce::Graphics& g)
    {
        const float alpha = isEnabled() ? 1.0f : 0.35f;
        const juce::Point<float> c { getWidth() * 0.5f, 42.0f };
        const float prop = (float) valueToProportionOfLength (getValue());
        const auto col = colour.withMultipliedAlpha (alpha);

        // Tick ring: lit up to the current value.
        juce::Path lit, unlit;
        for (int i = 0; i <= 40; ++i)
        {
            const float f = (float) i / 40.0f, d = -135.0f + 270.0f * f;
            line (f <= prop + 0.001f ? lit : unlit, c, i % 5 ? 33.0f : 31.5f, 37.0f, d);
        }
        g.setColour (juce::Colour (0xff5a5f65).withMultipliedAlpha (alpha));
        g.strokePath (unlit, juce::PathStrokeType (1.1f));
        g.setColour (col);
        g.strokePath (lit, juce::PathStrokeType (1.3f));

        // Value arc with glow.
        if (prop > 0.002f)
        {
            juce::Path arc;
            arc.addCentredArc (c.x, c.y, 39.5f, 39.5f, 0.0f, juce::degreesToRadians (-135.0f),
                               juce::degreesToRadians (-135.0f + 270.0f * prop), true);
            g.setColour (col.withMultipliedAlpha (0.16f));
            g.strokePath (arc, juce::PathStrokeType (7.0f));
            g.setColour (col);
            g.strokePath (arc, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // Knob body: shadow, skirt, knurl, cap.
        g.setColour (juce::Colours::black.withAlpha (0.55f * alpha));
        g.fillEllipse (juce::Rectangle<float> (60.0f, 60.0f).withCentre (c.translated (0, 3)));
        {
            juce::ColourGradient skirt (juce::Colour (0xff4a4e53), c.x, c.y - 29, juce::Colour (0xff08090a), c.x, c.y + 29, false);
            skirt.addColour (0.5, juce::Colour (0xff1c1e20));
            g.setGradientFill (skirt);
            g.fillEllipse (juce::Rectangle<float> (58.0f, 58.0f).withCentre (c));
        }
        {
            juce::Path knurl;
            for (int i = 0; i < 72; ++i)
                line (knurl, c, 26.2f, 28.8f, (float) i * 5.0f);
            g.setColour (juce::Colour (0xff050505).withAlpha (0.8f));
            g.strokePath (knurl, juce::PathStrokeType (1.1f));
        }
        {
            juce::ColourGradient cap (juce::Colour (0xff4b4f54), c.x - 23.5f * 0.24f, c.y - 23.5f * 0.4f,
                                      juce::Colour (0xff0a0b0c), c.x + 23.5f, c.y + 23.5f, true);
            cap.addColour (0.45, juce::Colour (0xff1d1f22));
            g.setGradientFill (cap);
            g.fillEllipse (juce::Rectangle<float> (47.0f, 47.0f).withCentre (c));
            g.setColour (juce::Colours::black.withAlpha (0.6f));
            g.drawEllipse (juce::Rectangle<float> (47.0f, 47.0f).withCentre (c), 1.0f);
        }

        // Pointer.
        const float d = -135.0f + 270.0f * prop;
        g.setColour (juce::Colour (0xfff3f5f7).withMultipliedAlpha (alpha));
        g.drawLine ({ polar (c, 7.0f, d), polar (c, 21.0f, d) }, 3.2f);

        drawTexts (g, alpha, 74.0f);
    }

    void Knob::drawTexts (juce::Graphics& g, float alpha, float minMaxY)
    {
        const float cx = getWidth() * 0.5f;
        g.setColour (juce::Colour (0xffc3c8cd).withMultipliedAlpha (alpha));
        g.setFont (font (11.5f));
        g.drawText (minusSign (minText), juce::Rectangle<float> (cx - 70, minMaxY, 60, 14), juce::Justification::centred);
        g.drawText (minusSign (maxText), juce::Rectangle<float> (cx + 10, minMaxY, 60, 14), juce::Justification::centred);

        g.setColour (juce::Colour (0xffe1e4e7).withMultipliedAlpha (alpha));
        g.setFont (font (15.0f, Weight::medium, 0.02f));
        g.drawText (label, juce::Rectangle<float> (0, 88, (float) getWidth(), 18), juce::Justification::centred);

        const auto text = valueOverride ? valueOverride() : getTextFromValue (getValue());
        g.setColour (colour.withMultipliedAlpha (alpha));
        g.setFont (font (15.5f));
        g.drawText (minusSign (text), juce::Rectangle<float> (0, 108, (float) getWidth(), 19), juce::Justification::centred);
    }

    //==============================================================================
    Fader::Fader (juce::String n, int style, juce::Colour vc)
        : name (std::move (n)), capStyle (style), valueColour (vc)
    {
        setSliderStyle (juce::Slider::LinearVertical);
        setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        getProperties().set ("faderTrackTop", 45);
        getProperties().set ("faderTrackLen", 142);
        setPopupMenuEnabled (false);
    }

    void Fader::paint (juce::Graphics& g)
    {
        const float alpha = isEnabled() ? 1.0f : 0.35f;
        g.beginTransparencyLayer (alpha);

        g.setColour (Col::textHi);
        g.setFont (font (16.0f, Weight::medium, 0.03f));
        g.drawText (name, juce::Rectangle<float> (0, 4, 90, 20), juce::Justification::centred);

        g.setColour (juce::Colour (0xff5a5f64));
        for (float y = 36.0f; y < 194.0f; y += 15.7f)
        {
            g.fillRect (23.0f, y, 14.0f, 1.0f);
            g.fillRect (53.0f, y, 14.0f, 1.0f);
        }

        g.setColour (juce::Colour (0xff050506));
        g.fillRoundedRectangle (41.0f, 30.0f, 8.0f, 172.0f, 4.0f);
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.drawLine (43.0f, 202.5f, 47.0f, 202.5f, 1.0f);

        const float prop = (float) valueToProportionOfLength (getValue());
        const float capTop = 30.0f + (1.0f - prop) * 142.0f;
        fillFaderCap (g, { 27.0f, capTop, 36.0f, 30.0f }, capStyle);

        g.setColour (valueColour);
        g.setFont (font (16.0f));
        g.drawText (minusSign (getTextFromValue (getValue())), juce::Rectangle<float> (0, 206, 90, 22), juce::Justification::centred);

        g.endTransparencyLayer();
    }

    //==============================================================================
    DragBox::DragBox (juce::String k, juce::Colour vc, bool b)
        : key (std::move (k)), valueColour (vc), boxed (b)
    {
        setSliderStyle (juce::Slider::RotaryVerticalDrag);
        setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        setMouseDragSensitivity (160);
        setPopupMenuEnabled (false);
        setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    }

    void DragBox::paint (juce::Graphics& g)
    {
        const float alpha = isEnabled() ? 1.0f : 0.35f;
        auto r = getLocalBounds().toFloat();
        const auto text = minusSign (getTextFromValue (getValue()));

        if (boxed)
        {
            fillWell (g, r, 7.0f);
            g.setColour (Col::textDim.withMultipliedAlpha (alpha));
            g.setFont (font (10.5f, Weight::semibold, 0.14f));
            g.drawText (key, r.reduced (12, 7).withHeight (13), juce::Justification::topLeft);
            g.setColour (valueColour.withMultipliedAlpha (alpha));
            g.setFont (font (16.0f));
            g.drawText (text, r.reduced (12, 6).withTrimmedTop (16), juce::Justification::topLeft);
        }
        else
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff202326), 0, 0, juce::Colour (0xff151719), 0, r.getHeight(), false));
            g.fillRoundedRectangle (r, 5.0f);
            g.setColour (juce::Colour (0xff3a3e43));
            g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);
            g.setColour (valueColour.withMultipliedAlpha (alpha));
            g.setFont (font (14.5f));
            g.drawText (text, r.reduced (8, 0), juce::Justification::centred);
        }
    }

    //==============================================================================
    HwButton::HwButton (const juce::String& buttonText, int lamp, bool sel)
        : juce::Button (buttonText), lampColour (lamp), showSelected (sel)
    {
    }

    void HwButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
    {
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        const bool selected = showSelected && getToggleState();
        const float alpha = isEnabled() ? 1.0f : 0.4f;

        if (flat)
        {
            const bool on = lampOverride ? lampOverride() : getToggleState();
            g.setFont (font (fontSize));
            const float tw = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), getButtonText());
            const float x0 = r.getCentreX() - (tw + 16.0f) * 0.5f;
            drawLamp (g, { x0 + 4.5f, r.getCentreY() }, on ? lampColour : 0);
            g.setColour ((highlighted || down ? Col::textHi : juce::Colour (0xffd7dade)).withMultipliedAlpha (alpha));
            g.drawText (getButtonText(), juce::Rectangle<float> (x0 + 16.0f, r.getY(), tw + 2, r.getHeight()), juce::Justification::centredLeft);
            return;
        }

        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.fillRoundedRectangle (r.translated (0, 1), 5.0f);
        g.setGradientFill (selected || down
            ? juce::ColourGradient (juce::Colour (0xff24272b), 0, r.getY(), juce::Colour (0xff181a1d), 0, r.getBottom(), false)
            : juce::ColourGradient (juce::Colour (0xff2b2e32), 0, r.getY(), juce::Colour (0xff1c1e21), 0, r.getBottom(), false));
        g.fillRoundedRectangle (r, 5.0f);
        if (selected)
        {
            g.setColour (juce::Colour (0x2ea0bed7));
            g.drawRoundedRectangle (r.reduced (2.0f), 4.0f, 3.0f);
        }
        else
        {
            g.setColour (juce::Colours::white.withAlpha (0.07f));
            g.drawLine (r.getX() + 4, r.getY() + 1, r.getRight() - 4, r.getY() + 1, 1.0f);
        }
        g.setColour (selected ? juce::Colour (0xff9aa6b1) : highlighted ? juce::Colour (0xff565b61) : juce::Colour (0xff3b3f44));
        g.drawRoundedRectangle (r, 5.0f, 1.0f);

        // Content: [lamp] text [chevron], centred as a group.
        g.setFont (font (fontSize));
        const auto label = getButtonText();
        const float textW = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), label);
        const bool hasLamp = lampColour != noLamp;
        const float gap = 9.0f;
        float total = textW + (hasLamp ? 9.0f + gap : 0.0f) + (chevron ? gap + 10.0f : 0.0f);
        float x = r.getCentreX() - total * 0.5f;

        if (hasLamp)
        {
            const bool on = lampOverride ? lampOverride() : getToggleState();
            drawLamp (g, { x + 4.5f, r.getCentreY() }, on ? lampColour : 0);
            x += 9.0f + gap;
        }
        g.setColour (Col::textHi.withMultipliedAlpha (alpha));
        g.drawText (label, juce::Rectangle<float> (x, r.getY(), textW + 2, r.getHeight()), juce::Justification::centredLeft);
        x += textW + gap;
        if (chevron)
            drawChevron (g, { x + 5.0f, r.getCentreY() }, chevronUp);
    }

    //==============================================================================
    SegSwitch::SegSwitch (juce::StringArray l, bool a, bool lamps)
        : labels (std::move (l)), amber (a), withLamps (lamps)
    {
        setRepaintsOnMouseActivity (true);
    }

    void SegSwitch::attach (juce::RangedAudioParameter& param)
    {
        attachment = std::make_unique<juce::ParameterAttachment> (param, [this] (float v) { setIndex ((int) std::lround (v), false); });
        attachment->sendInitialUpdate();
        onChange = [this] (int i) { if (attachment) attachment->setValueAsCompleteGesture ((float) i); };
    }

    void SegSwitch::setIndex (int i, bool notify)
    {
        i = juce::jlimit (0, labels.size() - 1, i);
        if (i == index) return;
        index = i;
        repaint();
        if (notify && onChange) onChange (i);
    }

    void SegSwitch::mouseDown (const juce::MouseEvent& e)
    {
        if (! isEnabled()) return;
        const float w = (getWidth() - 4.0f) / (float) labels.size();
        const int i = juce::jlimit (0, labels.size() - 1, (int) ((e.position.x - 2.0f) / w));
        if (i != index)
        {
            index = i;
            repaint();
            if (onChange) onChange (i);
        }
    }

    void SegSwitch::paint (juce::Graphics& g)
    {
        const float alpha = isEnabled() ? 1.0f : 0.4f;
        auto r = getLocalBounds().toFloat();
        fillTrough (g, r);
        const float w = (r.getWidth() - 4.0f) / (float) labels.size();
        for (int i = 0; i < labels.size(); ++i)
        {
            auto s = juce::Rectangle<float> (2.0f + w * (float) i, 2.0f, w, r.getHeight() - 4.0f);
            const bool on = i == index;
            if (on)
            {
                g.setColour (juce::Colours::black.withAlpha (0.6f));
                g.fillRoundedRectangle (s.translated (0, 1), 3.0f);
                g.setGradientFill (juce::ColourGradient (juce::Colour (0xff34383d), 0, s.getY(), juce::Colour (0xff25282c), 0, s.getBottom(), false));
                g.fillRoundedRectangle (s, 3.0f);
                g.setColour (juce::Colours::white.withAlpha (0.08f));
                g.drawLine (s.getX() + 3, s.getY() + 0.5f, s.getRight() - 3, s.getY() + 0.5f, 1.0f);
            }
            g.setFont (font (fontSize, Weight::semibold, 0.04f));
            const auto onCol = amber ? Col::bSeg : Col::aSeg;
            g.setColour ((on ? onCol : juce::Colour (0xff9aa1a8)).withMultipliedAlpha (alpha));
            if (withLamps)
            {
                const float tw = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), labels[i]);
                const float x = s.getCentreX() - (tw + 15.0f) * 0.5f;
                drawLamp (g, { x + 3.5f, s.getCentreY() }, on ? (amber || i == 1 ? 2 : 1) : 0);
                g.setColour ((on ? (i == 1 ? Col::bSeg : Col::aSeg) : juce::Colour (0xff9aa1a8)).withMultipliedAlpha (alpha));
                g.drawText (labels[i], juce::Rectangle<float> (x + 13.0f, s.getY(), tw + 4, s.getHeight()), juce::Justification::centredLeft);
            }
            else
            {
                g.drawText (labels[i], s, juce::Justification::centred);
            }
        }
    }

    //==============================================================================
    DropDown::DropDown()
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void DropDown::paint (juce::Graphics& g)
    {
        auto r = getLocalBounds().toFloat();
        const float alpha = isEnabled() ? 1.0f : 0.4f;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff202326), 0, 0, juce::Colour (0xff151719), 0, r.getHeight(), false));
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (juce::Colours::black.withAlpha (0.4f));
        g.drawLine (r.getX() + 4, r.getY() + 1.5f, r.getRight() - 4, r.getY() + 1.5f, 2.0f);
        g.setColour (juce::Colour (0xff3a3e43));
        g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);

        float x = 10.0f;
        if (leftChevron)
        {
            g.saveState();
            g.addTransform (juce::AffineTransform::rotation (juce::MathConstants<float>::halfPi, 20.0f, r.getCentreY()));
            drawChevron (g, { 20.0f, r.getCentreY() }, false);
            g.restoreState();
            x = 40.0f;
        }
        g.setColour (Col::textHi.withMultipliedAlpha (alpha));
        g.setFont (font (fontSize));
        g.drawText (getText ? getText() : juce::String(), r.withLeft (x).withTrimmedRight (24), juce::Justification::centredLeft);
        drawChevron (g, { r.getRight() - 14.0f, r.getCentreY() }, false);
    }

    void DropDown::mouseDown (const juce::MouseEvent& e)
    {
        if (! isEnabled()) return;
        if (leftChevron && e.position.x < 34.0f && onPrev) { onPrev(); repaint(); return; }
        if (showMenu) showMenu (*this);
    }

    //==============================================================================
    VuMeter::VuMeter (juce::String n) : name (std::move (n)) {}

    float VuMeter::posOf (float db)
    {
        static const float tbl[][2] = { { 0, 0 }, { -2, .093f }, { -4, .227f }, { -6, .367f }, { -8, .507f }, { -12, .7f }, { -16, .85f }, { -20, 1 } };
        for (int i = 1; i < 8; ++i)
            if (db >= tbl[i][0])
            {
                const auto* a = tbl[i - 1]; const auto* b = tbl[i];
                return a[1] + (b[1] - a[1]) * (db - a[0]) / (b[0] - a[0]);
            }
        return 1.0f;
    }

    void VuMeter::setGr (float grDb, float dt)
    {
        const float target = -juce::jlimit (0.0f, 22.0f, grDb);
        const float k = 1.0f - std::exp (-dt / 0.065f);   // VU-like integration
        const float before = needleDb;
        needleDb += (target - needleDb) * k;
        if (std::abs (needleDb - before) > 0.005f) repaint();
    }

    void VuMeter::paint (juce::Graphics& g)
    {
        const juce::Rectangle<float> bezel (14, 3, 356, 120);
        g.setColour (juce::Colours::black.withAlpha (0.7f));
        g.fillRoundedRectangle (bezel.translated (0, 3), 8.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2c2f33), 0, bezel.getY(), juce::Colour (0xff111214), 0, bezel.getBottom(), false));
        g.fillRoundedRectangle (bezel, 8.0f);
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.drawLine (bezel.getX() + 8, bezel.getY() + 0.5f, bezel.getRight() - 8, bezel.getY() + 0.5f, 1.0f);

        const juce::Rectangle<float> face (bezel.getX() + 6, bezel.getY() + 6, 344, 108);
        g.saveState();
        g.reduceClipRegion (face.toNearestInt());
        g.addTransform (juce::AffineTransform::translation (face.getX(), face.getY()));
        {
            juce::ColourGradient cream (juce::Colour (0xfffbf1dc), 172, 81, juce::Colour (0xffc9b089), 172 + 258, 81, true);
            cream.addColour (0.65, juce::Colour (0xfff0dfbd));
            g.setGradientFill (cream);
            g.fillRect (0.0f, 0.0f, 344.0f, 108.0f);
        }
        const juce::Point<float> c { 172.0f, 52.0f + 330.0f };
        const float R = 330.0f, span = 21.0f;
        auto angOf = [&] (float db) { return -span + 2.0f * span * posOf (db); };
        const auto ink = juce::Colour (0xff2a231b);

        juce::Path arc;
        arc.addCentredArc (c.x, c.y, R, R, 0.0f, juce::degreesToRadians (-span), juce::degreesToRadians (span), true);
        juce::Path ticks;
        static const float tbl[] = { 0, -2, -4, -6, -8, -12, -16, -20 };
        for (int i = 1; i < 8; ++i)
            for (int j = 0; j < 4; ++j)
            {
                const float db = tbl[i - 1] + (tbl[i] - tbl[i - 1]) * (float) j / 4.0f;
                line (ticks, c, R - (j ? 6.0f : 10.0f), R, angOf (db));
            }
        line (ticks, c, R - 10.0f, R, angOf (-20.0f));
        g.setColour (ink);
        g.strokePath (arc, juce::PathStrokeType (1.3f));
        g.strokePath (ticks, juce::PathStrokeType (1.3f));

        g.setFont (font (13.5f));
        for (float db : tbl)
        {
            const auto p = polar (c, R + 11.0f, angOf (db));
            g.drawText (juce::exactlyEqual (db, 0.0f) ? juce::String ("0") : minusSign (juce::String ((int) db)),
                        juce::Rectangle<float> (40, 16).withCentre (p.translated (0, -4.5f)), juce::Justification::centred);
        }
        g.setFont (font (15.0f, Weight::semibold));
        g.drawText (name, juce::Rectangle<float> (22, 10, 120, 20), juce::Justification::centredLeft);
        g.setFont (font (subText.isEmpty() ? 15.0f : 12.5f));
        g.drawText (subText.isEmpty() ? juce::String ("dB") : subText, juce::Rectangle<float> (150, 10, 172, 20), juce::Justification::centredRight);

        // Needle.
        const auto tip = polar (c, R + 4.0f, angOf (needleDb));
        g.setColour (juce::Colour (0xff1a1510));
        g.drawLine ({ { 172.0f, 108.0f }, tip }, 2.2f);
        {
            juce::Path pivot;
            pivot.addCentredArc (172.0f, 108.0f, 20.0f, 13.0f, 0.0f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true);
            pivot.closeSubPath();
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff55493c), 172, 98, juce::Colour (0xff15110d), 172, 112, true));
            g.fillPath (pivot);
        }
        // Glass and frame.
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.22f), 0, 0, juce::Colours::white.withAlpha (0.0f), 0, 43, false));
        g.fillRect (0.0f, 0.0f, 344.0f, 108.0f);
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.drawRect (0.0f, 0.0f, 344.0f, 108.0f, 3.0f);
        g.restoreState();
    }

    //==============================================================================
    GlowMeter::GlowMeter (juce::String n) : name (std::move (n)) { setOpaque (false); }

    float GlowMeter::frac (float db)
    {
        static const float t[][2] = { { -60, 0 }, { -42, .18f }, { -30, .34f }, { -24, .45f }, { -18, .58f }, { -12, .72f }, { -6, .86f }, { 0, 1 } };
        if (db <= -60.0f) return 0.0f;
        if (db >= 0.0f) return 1.0f;
        for (int i = 1; i < 8; ++i)
            if (db <= t[i][0])
                return t[i - 1][1] + (t[i][1] - t[i - 1][1]) * (db - t[i - 1][0]) / (t[i][0] - t[i - 1][0]);
        return 1.0f;
    }

    void GlowMeter::setLevels (float pL, float pR, float rL, float rR, float dt)
    {
        const float p[2] = { pL, pR }, r[2] = { rL, rR };
        bool changed = false;
        for (int c = 0; c < 2; ++c)
        {
            const float p0 = peak[c], r0 = rms[c], h0 = hold[c];
            peak[c] = std::max (p[c], peak[c] - 26.0f * dt);
            rms[c] = r[c] > rms[c] ? r[c] : rms[c] + (r[c] - rms[c]) * (1.0f - std::exp (-dt / 0.15f));
            // Peak hold: 2 s, then falls.
            holdAge[c] += dt;
            if (p[c] >= hold[c]) { hold[c] = p[c]; holdAge[c] = 0.0f; }
            else if (holdAge[c] > 2.0f) hold[c] = std::max (p[c], hold[c] - 20.0f * dt);
            changed = changed || std::abs (peak[c] - p0) > 0.05f || std::abs (rms[c] - r0) > 0.05f || std::abs (hold[c] - h0) > 0.05f;
        }
        if (changed) repaint();
    }

    void GlowMeter::paint (juce::Graphics& g)
    {
        auto r = getLocalBounds().toFloat();
        fillWell (g, r);

        g.setColour (Col::textHi);
        g.setFont (font (14.0f, Weight::medium, 0.2f));
        g.drawText (name, r.withY (6).withHeight (18), juce::Justification::centred);

        constexpr float barTop = 42.0f, barH = 132.0f, barW = 21.0f;
        const float barX[2] = { 12.0f, r.getWidth() - 12.0f - barW };
        auto yOf = [&] (float db) { return barTop + barH * (1.0f - frac (db)); };

        // Centre scale
        g.setFont (font (10.5f));
        for (float db : { 0.0f, -6.0f, -12.0f, -18.0f, -24.0f, -30.0f, -42.0f, -60.0f })
        {
            const float y = yOf (db);
            g.setColour (juce::Colour (0xff5d636a));
            g.drawLine (barX[0] + barW + 5, y, barX[0] + barW + 9, y, 1.0f);
            g.drawLine (barX[1] - 9, y, barX[1] - 5, y, 1.0f);
            g.setColour (juce::Colour (0xffb9bfc5));
            g.drawText (minusSign (juce::String ((int) db)), juce::Rectangle<float> (r.getCentreX() - 16, y - 6, 32, 12), juce::Justification::centred);
        }

        // Colour along the bar, fixed to the dB scale.
        auto barGradient = [&] (float x, float alpha)
        {
            juce::ColourGradient grad (juce::Colour (0xff16d43a).withAlpha (alpha), x, barTop + barH, juce::Colour (0xffff3b30).withAlpha (alpha), x, barTop, false);
            grad.addColour (frac (-30.0f), juce::Colour (0xff3ad92a).withAlpha (alpha));
            grad.addColour (frac (-18.0f), juce::Colour (0xff9be21c).withAlpha (alpha));
            grad.addColour (frac (-12.0f), juce::Colour (0xffe6e81e).withAlpha (alpha));
            grad.addColour (frac (-6.0f), juce::Colour (0xffffb020).withAlpha (alpha));
            grad.addColour (frac (-3.0f), juce::Colour (0xffff6a24).withAlpha (alpha));
            return grad;
        };

        for (int c = 0; c < 2; ++c)
        {
            const juce::Rectangle<float> bar (barX[c], barTop, barW, barH);
            g.setColour (Col::textDim);
            g.setFont (font (12.0f, Weight::semibold));
            g.drawText (c == 0 ? "L" : "R", bar.withY (barTop - 16).withHeight (14), juce::Justification::centred);

            // Recessed slot
            g.setColour (juce::Colour (0xff050506));
            g.fillRoundedRectangle (bar.expanded (3.0f), 4.0f);
            g.setColour (juce::Colours::white.withAlpha (0.08f));
            g.drawRoundedRectangle (bar.expanded (3.5f), 4.5f, 0.8f);

            // Unlit track: a dark trace of the colours.
            g.setGradientFill (barGradient (bar.getX(), 0.10f));
            g.fillRect (bar);

            // Faint fill up to the current peak, bright fill up to RMS.
            const float yPk = yOf (peak[c]), yRms = yOf (rms[c]);
            if (yPk < bar.getBottom())
            {
                g.setGradientFill (barGradient (bar.getX(), 0.28f));
                g.fillRect (bar.withTop (yPk));
            }
            if (yRms < bar.getBottom())
            {
                const auto lit = bar.withTop (yRms);
                g.saveState();
                g.setGradientFill (barGradient (bar.getX(), 0.22f));
                g.fillRoundedRectangle (lit.expanded (3.0f, 1.0f), 3.0f);   // glow
                g.restoreState();
                g.setGradientFill (barGradient (bar.getX(), 1.0f));
                g.fillRect (lit);
                // Soft highlight down the middle of the bar.
                juce::ColourGradient sheen (juce::Colours::white.withAlpha (0.0f), lit.getX(), 0, juce::Colours::white.withAlpha (0.0f), lit.getRight(), 0, false);
                sheen.addColour (0.45, juce::Colours::white.withAlpha (0.16f));
                g.setGradientFill (sheen);
                g.fillRect (lit);
                // Bright cap on the RMS level.
                g.setColour (juce::Colours::white.withAlpha (0.25f));
                g.fillRect (lit.getX(), yRms - 1.5f, lit.getWidth(), 3.0f);
                g.setColour (juce::Colour (0xfff6ff7a));
                g.fillRect (lit.getX(), yRms - 0.75f, lit.getWidth(), 1.5f);
            }

            // Peak hold line
            if (hold[c] > -60.0f)
            {
                const float y = yOf (hold[c]);
                g.setColour (juce::Colour (0xffff3b3b).withAlpha (0.35f));
                g.fillRect (bar.getX(), y - 1.8f, bar.getWidth(), 3.6f);
                g.setColour (juce::Colour (0xffff4d4d));
                g.fillRect (bar.getX(), y - 0.8f, bar.getWidth(), 1.6f);
            }
        }

        // PEAK / RMS readouts
        const juce::Rectangle<float> box (8, 186, r.getWidth() - 16, 38);
        g.setColour (juce::Colour (0xff0c0d0f));
        g.fillRoundedRectangle (box, 5.0f);
        g.setColour (juce::Colours::white.withAlpha (0.09f));
        g.drawRoundedRectangle (box, 5.0f, 0.8f);
        g.drawLine (box.getX() + 4, box.getCentreY(), box.getRight() - 4, box.getCentreY(), 0.7f);
        auto fmt = [] (float db) { return db <= -60.0f ? juce::String::fromUTF8 ("\xe2\x88\x92\xe2\x88\x9e") : minusSign ((db > 0.0f ? "+" : "") + juce::String (db, 1)); };
        const float rowH = box.getHeight() * 0.5f;
        for (int row = 0; row < 2; ++row)
        {
            const float y = box.getY() + (float) row * rowH;
            g.setColour (Col::textDim);
            g.setFont (font (9.5f, Weight::medium, 0.1f));
            g.drawText (row == 0 ? "PK" : "RMS", juce::Rectangle<float> (box.getX() + 5, y, 26, rowH), juce::Justification::centredLeft);
            g.setColour (row == 0 ? juce::Colour (0xffff6b5e) : juce::Colour (0xff8ee04a));
            g.setFont (font (12.5f, Weight::semibold));
            for (int c = 0; c < 2; ++c)
            {
                const float v = row == 0 ? hold[c] : rms[c];
                g.drawText (fmt (v), juce::Rectangle<float> (box.getX() + 26 + (float) c * 46, y, 42, rowH), juce::Justification::centredRight);
            }
        }
    }

    //==============================================================================
    GrGraph::GrGraph() { setOpaque (false); }

    void GrGraph::push (float a, float b, float dt)
    {
        histA[(size_t) write] = a;
        histB[(size_t) write] = b;
        histDt[(size_t) write] = dt;
        write = (write + 1) % historyLen;
        filled = std::min (filled + 1, historyLen);
        repaint();
    }

    void GrGraph::paint (juce::Graphics& g)
    {
        auto r = getLocalBounds().toFloat();
        fillWell (g, r);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff15171a), 0, 1, juce::Colour (0xff0e0f11), 0, r.getHeight(), false));
        g.fillRoundedRectangle (r.reduced (1.5f), 6.0f);

        g.setColour (juce::Colour (0xffd4d8dc));
        g.setFont (font (17.0f, Weight::semibold, 0.29f));
        g.drawText ("GAIN REDUCTION", juce::Rectangle<float> (0, 36, r.getWidth(), 24), juce::Justification::centred);
        g.setColour (juce::Colour (0xff6b7076));
        g.drawLine (52, 48.5f, 113, 48.5f, 1.0f);
        g.drawLine (357, 48.5f, 418, 48.5f, 1.0f);

        const float bottom = (float) getHeight() - 52.0f, k = (bottom - 70.0f) / 20.0f;
        auto Y = [=] (float db) { return 70.0f + db * k; };   // db = reduction, positive
        auto X = [] (float t) { return 78.0f + t * 124.7f; };

        g.setFont (font (12.0f));
        for (int i = 0; i <= 8; ++i)
        {
            const float y = Y (2.5f * (float) i);
            g.setColour (juce::Colour (0xff1d2125));
            g.drawLine (78, y, 452, y, 1.0f);
            g.setColour (juce::Colour (0xff8a9096));
            g.drawLine (72, y, 78, y, 1.0f);
            g.setColour (Col::textMid);
            g.drawText (i ? minusSign ("-" + juce::String (2.5f * (float) i, 1)) : juce::String ("0.0"),
                        juce::Rectangle<float> (20, y - 7, 46, 14), juce::Justification::centredRight);
        }
        for (int i = 0; i <= 6; ++i)
        {
            const float x = X ((float) i * 0.5f);
            g.setColour (juce::Colour (0xff8a9096));
            g.drawLine (x, bottom, x, bottom + 6, 1.0f);
            g.setColour (Col::textMid);
            g.drawText (juce::String (3.0f - (float) i * 0.5f, 1) + " s", juce::Rectangle<float> (x - 24, bottom + 12, 48, 14), juce::Justification::centred);
        }
        g.drawText ("dB", juce::Rectangle<float> (14, (70.0f + bottom) * 0.5f - 7.0f, 30, 14), juce::Justification::centredLeft);
        {
            juce::Path axis;
            axis.startNewSubPath (78, 70); axis.lineTo (78, bottom); axis.lineTo (452, bottom);
            g.setColour (juce::Colour (0xff8a9096));
            g.strokePath (axis, juce::PathStrokeType (1.0f));
        }

        // History, newest at the right edge, 3 s window. Each point sits at its real age
        // (sum of the frame times after it), so an uneven UI timer can't stretch the trace.
        auto build = [&] (const std::array<float, historyLen>& h)
        {
            juce::Path p;
            float age = 0.0f;
            for (int i = 0; i < filled; ++i)
            {
                const int idx = (write - 1 - i + historyLen) % historyLen;
                const auto pt = juce::Point<float> (X (3.0f - std::min (age, 3.2f)), Y (juce::jlimit (0.0f, 20.0f, h[(size_t) idx])));
                if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
                if (age > 3.0f) break;
                age += histDt[(size_t) idx];
            }
            return p;
        };
        g.saveState();
        g.reduceClipRegion (juce::Rectangle<int> (78, 60, 376, (int) bottom - 56));
        if (filled > 1)
        {
            if (showB) drawGlowLine (g, build (histB), Col::bLine, Col::bGlow);
            if (showA) drawGlowLine (g, build (histA), Col::aLine, Col::aGlow);
        }
        g.restoreState();

        g.setFont (font (11.5f));
        g.setColour (Col::aLine);
        g.fillRect (324.0f, bottom - 45.0f, 23.0f, 2.4f);
        g.setColour (Col::bLine);
        g.fillRect (324.0f, bottom - 26.0f, 23.0f, 2.4f);
        g.setColour (juce::Colour (0xffdfe3e7));
        g.drawText ("A GLUE", juce::Rectangle<float> (357, bottom - 51.0f, 90, 14), juce::Justification::centredLeft);
        g.drawText ("B CHARACTER", juce::Rectangle<float> (357, bottom - 32.0f, 90, 14), juce::Justification::centredLeft);
    }
}
