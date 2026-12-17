#include "GraphiteLookAndFeel.h"
#include "DualBusFonts.h"

namespace Graphite
{
    // Embedded typefaces. They live only as long as some LookAndFeel holds them, so they are
    // released while JUCE is still running rather than during static destruction when the
    // plugin library unloads (which can crash in FreeType after JUCE has shut down).
    struct Faces
    {
        juce::Typeface::Ptr medium, semibold, bold, display, serif;
        static inline std::atomic<Faces*> current { nullptr };

        Faces()
        {
            using namespace DualBusFonts;
            medium   = juce::Typeface::createSystemTypefaceFor (BarlowMedium_ttf, BarlowMedium_ttfSize);
            semibold = juce::Typeface::createSystemTypefaceFor (BarlowSemiBold_ttf, BarlowSemiBold_ttfSize);
            bold     = juce::Typeface::createSystemTypefaceFor (BarlowBold_ttf, BarlowBold_ttfSize);
            display  = juce::Typeface::createSystemTypefaceFor (MichromaRegular_ttf, MichromaRegular_ttfSize);
            serif    = juce::Typeface::createSystemTypefaceFor (EBGaramond_ttf, EBGaramond_ttfSize);
            current = this;
        }

        ~Faces() { current = nullptr; }
    };

    juce::Font font (float height, Weight w, float tracking)
    {
        auto* f = Faces::current.load();
        if (f == nullptr)
            return juce::Font (juce::FontOptions (height * 1.2f).withKerningFactor (tracking));
        auto face = w == Weight::semibold ? f->semibold : w == Weight::bold ? f->bold : w == Weight::display ? f->display : w == Weight::serif ? f->serif : f->medium;
        // CSS px sizes in the mockup are em sizes; JUCE heights are ascent + descent (~1.2 em for Barlow).
        return juce::Font (juce::FontOptions (face).withHeight (height * 1.2f).withKerningFactor (tracking));
    }

    void fillWell (juce::Graphics& g, juce::Rectangle<float> r, float radius)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff141518), r.getX(), r.getY(),
                                                 juce::Colour (0xff0f1012), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, radius);
        // inner shadow
        for (int i = 0; i < 4; ++i)
        {
            g.setColour (juce::Colours::black.withAlpha (0.22f - 0.05f * (float) i));
            g.drawRoundedRectangle (r.reduced (0.5f + (float) i).withTrimmedBottom (-(float) i * 0.5f), radius, 1.0f);
        }
        g.setColour (Col::wellEdge);
        g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.drawLine (r.getX() + radius, r.getBottom() + 0.5f, r.getRight() - radius, r.getBottom() + 0.5f, 1.0f);
    }

    void fillPlate (juce::Graphics& g, juce::Rectangle<float> r, float radius)
    {
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (r.translated (0, 2).expanded (1), radius + 1);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff202226), r.getX(), r.getY(),
                                                 juce::Colour (0xff18191c), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, radius);
        g.setColour (juce::Colour (0xff2c2f33));
        g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.drawLine (r.getX() + radius, r.getY() + 1.0f, r.getRight() - radius, r.getY() + 1.0f, 1.0f);
    }

    void fillTrough (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setColour (juce::Colour (0xff101113));
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.drawRoundedRectangle (r.reduced (1.0f).withTrimmedBottom (1.0f), 4.0f, 1.0f);
        g.setColour (juce::Colour (0xff33373b));
        g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);
    }

    void drawLamp (juce::Graphics& g, juce::Point<float> c, int colour)
    {
        const float r = 4.5f;
        auto area = juce::Rectangle<float> (r * 2, r * 2).withCentre (c);
        if (colour == 0)
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3c4046), c.x - 1, c.y - 1.5f,
                                                     juce::Colour (0xff17191b), c.x + r, c.y + r, true));
            g.fillEllipse (area);
            g.setColour (juce::Colours::black);
            g.drawEllipse (area, 0.6f);
            return;
        }
        const auto hi = colour == 1 ? juce::Colour (0xffe8f8ff) : juce::Colour (0xfffff1d6);
        const auto mid = colour == 1 ? juce::Colour (0xff59c3f5) : juce::Colour (0xffffaa3a);
        const auto lo = colour == 1 ? juce::Colour (0xff1d6f9c) : juce::Colour (0xffa45f10);
        const auto glow = colour == 1 ? juce::Colour (0xff4dbdf2) : juce::Colour (0xffff9f2e);
        for (int i = 3; i >= 1; --i)
        {
            g.setColour (glow.withAlpha (0.12f));
            g.fillEllipse (area.expanded ((float) i * 1.6f));
        }
        juce::ColourGradient grad (hi, c.x - 1.0f, c.y - 1.5f, lo, c.x + r, c.y + r, true);
        grad.addColour (0.55, mid);
        g.setGradientFill (grad);
        g.fillEllipse (area);
    }

    void drawChevron (juce::Graphics& g, juce::Point<float> c, bool up, juce::Colour col)
    {
        juce::Path p;
        const float s = 4.0f;
        if (up) { p.startNewSubPath (c.x - s, c.y + s * 0.5f); p.lineTo (c.x, c.y - s * 0.5f); p.lineTo (c.x + s, c.y + s * 0.5f); }
        else    { p.startNewSubPath (c.x - s, c.y - s * 0.5f); p.lineTo (c.x, c.y + s * 0.5f); p.lineTo (c.x + s, c.y - s * 0.5f); }
        g.setColour (col);
        g.strokePath (p, juce::PathStrokeType (2.0f, juce::PathStrokeType::mitered, juce::PathStrokeType::square));
    }

    void drawPanelTexture (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour top, juce::Colour bottom)
    {
        g.setGradientFill (juce::ColourGradient (top, r.getX(), r.getY(), bottom, r.getX(), r.getBottom(), false));
        g.fillRect (r);
        // fine brushed lines
        g.setColour (juce::Colours::white.withAlpha (0.016f));
        for (float y = r.getY(); y < r.getBottom(); y += 3.0f)
            g.fillRect (r.getX(), y, r.getWidth(), 1.0f);
    }

    void drawFaderCap (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour accent, bool glow)
    {
        const float rad = juce::jmin (4.0f, r.getHeight() * 0.14f);

        // Soft contact shadow, deeper below the cap than above it.
        for (int i = 4; i >= 1; --i)
        {
            const float e = (float) i * 1.6f;
            g.setColour (juce::Colours::black.withAlpha (0.13f));
            g.fillRoundedRectangle (r.translated (0, 2.0f + (float) i * 1.2f).expanded (e * 0.6f, e * 0.4f), rad + e);
        }

        // Body (the cap's side walls show as a dark rim).
        g.setColour (juce::Colour (0xff141618));
        g.fillRoundedRectangle (r, rad);

        // Top face: sculpted finger dish, light from above.
        const auto top = r.reduced (1.2f, 1.0f);
        {
            juce::ColourGradient prof (juce::Colour (0xfff3f5f6), 0, top.getY(), juce::Colour (0xff34383b), 0, top.getBottom(), false);
            prof.addColour (0.07, juce::Colour (0xffd6dadd));
            prof.addColour (0.20, juce::Colour (0xff9a9fa3));
            prof.addColour (0.36, juce::Colour (0xff5b6064));
            prof.addColour (0.45, juce::Colour (0xff8d9397));
            prof.addColour (0.55, juce::Colour (0xff4c5155));
            prof.addColour (0.66, juce::Colour (0xffa9aeb2));
            prof.addColour (0.82, juce::Colour (0xff7e8387));
            prof.addColour (0.94, juce::Colour (0xff4a4f53));
            g.setGradientFill (prof);
            g.fillRoundedRectangle (top, rad - 0.5f);
        }

        // Fine horizontal brushing.
        {
            g.saveState();
            g.reduceClipRegion (top.toNearestInt());
            juce::Random rng (77);
            for (float y = top.getY() + 0.5f; y < top.getBottom(); y += 0.75f)
            {
                const bool lightLine = rng.nextBool();
                g.setColour ((lightLine ? juce::Colours::white : juce::Colours::black).withAlpha (0.025f + 0.05f * rng.nextFloat()));
                const float x0 = top.getX() + rng.nextFloat() * top.getWidth() * 0.3f;
                g.drawHorizontalLine ((int) y, x0, top.getRight() - rng.nextFloat() * top.getWidth() * 0.3f);
            }
            g.restoreState();
        }

        // Front and back chamfers: a bright bevel facing the light, a dark one facing away.
        {
            const float bh = top.getHeight() * 0.17f;
            auto upper = top.withHeight (bh), lower = top.withTop (top.getBottom() - bh);
            g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.55f), 0, upper.getY(), juce::Colours::white.withAlpha (0.1f), 0, upper.getBottom(), false));
            g.fillRoundedRectangle (upper, rad - 0.5f);
            g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.15f), 0, lower.getY(), juce::Colours::black.withAlpha (0.55f), 0, lower.getBottom(), false));
            g.fillRoundedRectangle (lower, rad - 0.5f);
            g.setColour (juce::Colours::black.withAlpha (0.4f));
            g.drawLine (upper.getX() + 1, upper.getBottom(), upper.getRight() - 1, upper.getBottom(), 0.8f);
            g.setColour (juce::Colours::white.withAlpha (0.35f));
            g.drawLine (lower.getX() + 1, lower.getY(), lower.getRight() - 1, lower.getY(), 0.8f);
        }

        // Rounded shoulders left and right.
        {
            juce::ColourGradient side (juce::Colours::black.withAlpha (0.45f), top.getX(), 0, juce::Colours::black.withAlpha (0.45f), top.getRight(), 0, false);
            side.addColour (0.16, juce::Colours::black.withAlpha (0.0f));
            side.addColour (0.84, juce::Colours::black.withAlpha (0.0f));
            g.setGradientFill (side);
            g.fillRoundedRectangle (top, rad - 0.5f);
        }

        // Lips: specular top edge, shadowed bottom edge.
        g.setColour (juce::Colours::white.withAlpha (0.8f));
        g.drawLine (top.getX() + rad, top.getY() + 0.6f, top.getRight() - rad, top.getY() + 0.6f, 0.9f);
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.drawLine (top.getX() + rad, top.getBottom() - 0.6f, top.getRight() - rad, top.getBottom() - 0.6f, 1.0f);

        // Grip ridges either side of the line.
        const float cy = top.getCentreY();
        for (float k : { -0.3f, 0.3f })
        {
            const float y = cy + k * top.getHeight();
            g.setColour (juce::Colours::black.withAlpha (0.35f));
            g.drawLine (top.getX() + 4, y, top.getRight() - 4, y, 0.8f);
            g.setColour (juce::Colours::white.withAlpha (0.28f));
            g.drawLine (top.getX() + 4, y + 0.9f, top.getRight() - 4, y + 0.9f, 0.7f);
        }

        // Inset groove with the coloured line.
        const auto groove = juce::Rectangle<float> (top.getX() + 2.0f, cy - 2.2f, top.getWidth() - 4.0f, 4.4f);
        g.setColour (juce::Colour (0xff0a0b0c));
        g.fillRoundedRectangle (groove, 1.5f);
        g.setColour (juce::Colours::white.withAlpha (0.3f));
        g.drawLine (groove.getX() + 1, groove.getBottom() + 0.4f, groove.getRight() - 1, groove.getBottom() + 0.4f, 0.7f);
        if (glow)
        {
            g.setColour (accent.withAlpha (0.35f));
            g.fillRoundedRectangle (groove.reduced (0.5f, 0.6f), 1.2f);
        }
        g.setColour (glow ? accent.brighter (0.35f) : accent);
        g.fillRoundedRectangle (groove.reduced (1.0f, 1.4f), 0.8f);
    }

    void fillFaderCap (juce::Graphics& g, juce::Rectangle<float> r, int style)
    {
        const auto accent = style == 1 ? juce::Colour (0xff6cc9f5) : style == 2 ? juce::Colour (0xffffae40) : juce::Colour (0xffe8eaec);
        drawFaderCap (g, r, accent, style != 0);
    }

    void drawGlowLine (juce::Graphics& g, const juce::Path& p, juce::Colour line, juce::Colour glow, float width)
    {
        g.setColour (glow.withAlpha (0.2f));
        g.strokePath (p, juce::PathStrokeType (7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (line);
        g.strokePath (p, juce::PathStrokeType (width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    //==============================================================================
    LookAndFeel::LookAndFeel()
    {
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff1c1e21));
        setColour (juce::PopupMenu::textColourId, Col::textHi);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff2c3035));
        setColour (juce::PopupMenu::highlightedTextColourId, Col::aSeg);
        setColour (juce::PopupMenu::headerTextColourId, Col::textDim);
        setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xff1c1e21));
        setColour (juce::TooltipWindow::textColourId, Col::textHi);
        setColour (juce::TooltipWindow::outlineColourId, juce::Colour (0xff3b3f44));
    }

    LookAndFeel::~LookAndFeel() = default;

    void LookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
    {
        g.fillAll (juce::Colour (0xff1c1e21));
        g.setColour (juce::Colour (0xff3b3f44));
        g.drawRect (0, 0, w, h);
    }

    void LookAndFeel::drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                                         bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& text,
                                         const juce::String& shortcutKeyText, const juce::Drawable* icon,
                                         const juce::Colour* textColour)
    {
        if (isSeparator)
        {
            g.setColour (juce::Colour (0xff34383d));
            g.fillRect (area.reduced (8, 0).withHeight (1).withY (area.getCentreY()));
            return;
        }
        auto r = area.toFloat();
        if (isHighlighted && isActive)
        {
            g.setColour (juce::Colour (0xff2c3035));
            g.fillRect (r);
        }
        if (isTicked)
            drawLamp (g, { r.getX() + 14.0f, r.getCentreY() }, 1);

        g.setColour (! isActive ? Col::textDim.withAlpha (0.5f) : isHighlighted ? Col::aSeg : Col::textHi);
        g.setFont (font (15.0f));
        g.drawText (text, r.withTrimmedLeft (28).withTrimmedRight (10), juce::Justification::centredLeft);
        juce::ignoreUnused (hasSubMenu, shortcutKeyText, icon, textColour);
    }

    void LookAndFeel::drawPopupMenuSectionHeader (juce::Graphics& g, const juce::Rectangle<int>& area, const juce::String& name)
    {
        g.setColour (Col::textDim);
        g.setFont (font (11.0f, Weight::semibold, 0.14f));
        g.drawText (name.toUpperCase(), area.reduced (12, 0).toFloat(), juce::Justification::bottomLeft);
    }

    juce::Slider::SliderLayout LookAndFeel::getSliderLayout (juce::Slider& s)
    {
        // Faders: the draggable range is the cap's travel, not the whole component.
        if (s.getProperties().contains ("faderTrackTop"))
        {
            juce::Slider::SliderLayout l;
            const int top = (int) s.getProperties()["faderTrackTop"];
            const int len = (int) s.getProperties()["faderTrackLen"];
            l.sliderBounds = { 0, top, s.getWidth(), len };
            return l;
        }
        return LookAndFeel_V4::getSliderLayout (s);
    }
}
