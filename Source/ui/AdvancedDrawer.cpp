#include "AdvancedDrawer.h"
#include "../PluginProcessor.h"

using namespace Graphite;

namespace
{
    // Drawer-local layout (mockup drawer starts at y = 800).
    const juce::Rectangle<int> leftPlate (12, 12, 842, 416);
    const juce::Rectangle<int> keyPlate (866, 12, 402, 176);
    const juce::Rectangle<int> tonePlate (866, 200, 402, 228);
    constexpr int graphX = 28, graphY = 164, graphW = 810, graphH = 186;
    constexpr int rowH = 33;

    float FX (double f) { return 48.0f + (float) ((std::log10 (f) - std::log10 (20.0)) / 3.0 * 748.0); }
    double fromFX (float x) { return 20.0 * std::pow (10.0, (double) (x - 48.0f) / 748.0 * 3.0); }
    float FY (double db) { return 32.0f - (float) std::max (db, -24.0) * 5.0f; }
}

//==============================================================================
// Detector filter response with draggable HPF and LPF nodes.
class AdvancedDrawer::FilterGraph : public juce::Component, public juce::SettableTooltipClient
{
public:
    FilterGraph (AdvancedDrawer& d) : owner (d) { setMouseCursor (juce::MouseCursor::LeftRightResizeCursor); }

    struct Curve { float hpf, lpf; int slope; };

    Curve curveFor (int path) const
    {
        if (path == 0)
            return { owner.param (ParamID::aScHpf), owner.param (ParamID::aScLpf), (int) owner.param (ParamID::aScHpfSlope) };
        return { owner.param (ParamID::bScHpf), owner.param (ParamID::bScLpf), (int) owner.param (ParamID::bScHpfSlope) };
    }

    static double responseDb (const Curve& c, double f)
    {
        double db = 0.0;
        if (c.hpf > dbc::hpfOffHz + 0.5f)
        {
            const int order = c.slope == 0 ? 1 : c.slope == 1 ? 2 : 4;
            const double r = std::pow (f / c.hpf, 2.0 * order);
            db += 10.0 * std::log10 (r / (1.0 + r));
        }
        if (c.lpf < dbc::lpfOffHz - 1.0f)
        {
            const double r = std::pow (f / c.lpf, 4.0);
            db += 10.0 * std::log10 (1.0 / (1.0 + r));
        }
        return db;
    }

    juce::Path curvePath (const Curve& c, bool closed) const
    {
        juce::Path p;
        for (int i = 0; i <= 160; ++i)
        {
            const double f = 20.0 * std::pow (10.0, 3.0 * i / 160.0);
            const juce::Point<float> pt (FX (f), FY (responseDb (c, f)));
            if (i == 0) p.startNewSubPath (closed ? juce::Point<float> (48.0f, 152.0f) : pt);
            if (i > 0 || closed) p.lineTo (pt);
        }
        if (closed) { p.lineTo (796.0f, 152.0f); p.closeSubPath(); }
        return p;
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        fillWell (g, r);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff15171a), 0, 1, juce::Colour (0xff0e0f11), 0, r.getHeight(), false));
        g.fillRoundedRectangle (r.reduced (1.5f), 6.0f);

        g.setFont (font (12.0f));
        const std::pair<double, const char*> fg[] = { { 50, "50" }, { 100, "100" }, { 200, "200" }, { 500, "500" }, { 1000, "1k" }, { 2000, "2k" }, { 5000, "5k" }, { 10000, "10k" } };
        for (auto& [f, t] : fg)
        {
            const float x = FX (f);
            g.setColour (juce::Colour (0xff1d2125));
            g.drawLine (x, 16, x, 152, 1.0f);
            g.setColour (juce::Colour (0xff8a9096));
            g.drawLine (x, 152, x, 157, 1.0f);
            g.setColour (Col::textMid);
            g.drawText (t, juce::Rectangle<float> (x - 20, 164, 40, 14), juce::Justification::centred);
        }
        const std::tuple<double, const char*, juce::uint32> dg[] = { { 0, "0", 0xff2a2e33 }, { -12, "-12", 0xff1d2125 }, { -24, "-24", 0xff2a2e33 } };
        for (auto& [db, t, c] : dg)
        {
            const float y = FY (db);
            g.setColour (juce::Colour (c));
            g.drawLine (48, y, 796, y, 1.0f);
            g.setColour (Col::textMid);
            g.drawText (juce::String (t).replace ("-", juce::String::fromUTF8 ("\xe2\x88\x92")), juce::Rectangle<float> (4, y - 7, 36, 14), juce::Justification::centredRight);
        }
        g.drawText ("Hz", juce::Rectangle<float> (4, 164, 36, 14), juce::Justification::centredRight);

        const int sel = owner.scPath, other = 1 - sel;
        const auto selLine = sel == 0 ? Col::aLine : Col::bLine;
        const auto selGlow = sel == 0 ? Col::aGlow : Col::bGlow;
        const auto otherLine = other == 0 ? Col::aLine : Col::bLine;

        g.saveState();
        g.reduceClipRegion (juce::Rectangle<int> (48, 10, 749, 145));
        {
            juce::Path dashed;
            const float dashes[] = { 5.0f, 4.0f };
            juce::PathStrokeType (1.4f).createDashedStroke (dashed, curvePath (curveFor (other), false), dashes, 2);
            g.setColour (otherLine.withAlpha (0.7f));
            g.fillPath (dashed);
        }
        const auto c = curveFor (sel);
        g.setGradientFill (juce::ColourGradient (selGlow.withAlpha (0.32f), 0, 32, selGlow.withAlpha (0.02f), 0, 152, false));
        g.fillPath (curvePath (c, true));
        drawGlowLine (g, curvePath (c, false), selLine, selGlow);
        g.restoreState();

        // Nodes
        auto node = [&] (double f, bool on, const juce::String& text, bool alignLeft)
        {
            const float x = FX (f), y = FY (on ? -3.0 : 0.0);
            if (on)
            {
                g.setColour (selGlow.withAlpha (0.22f));
                g.fillEllipse (juce::Rectangle<float> (20, 20).withCentre ({ x, y }));
            }
            g.setColour (on ? selLine : juce::Colour (0xff121417));
            g.fillEllipse (juce::Rectangle<float> (11, 11).withCentre ({ x, y }));
            g.setColour (on ? juce::Colour (0xff0e0f11) : selLine);
            g.drawEllipse (juce::Rectangle<float> (11, 11).withCentre ({ x, y }), 2.0f);
            g.setFont (font (12.0f));
            g.setColour (on ? Col::textHi : Col::textDim);
            const auto tr = alignLeft ? juce::Rectangle<float> (x + 12, y - 22, 110, 14) : juce::Rectangle<float> (x - 122, y - 22, 110, 14);
            g.drawText (text, tr, alignLeft ? juce::Justification::centredLeft : juce::Justification::centredRight);
        };
        const bool hpOn = c.hpf > dbc::hpfOffHz + 0.5f, lpOn = c.lpf < dbc::lpfOffHz - 1.0f;
        node (hpOn ? c.hpf : dbc::hpfOffHz, hpOn, hpOn ? "HPF " + juce::String (juce::roundToInt (c.hpf)) + " Hz" : juce::String ("HPF off (drag)"), true);
        node (lpOn ? c.lpf : dbc::lpfOffHz, lpOn, lpOn ? "LPF " + juce::String (c.lpf / 1000.0f, 1) + " kHz" : juce::String ("LPF off (drag)"), false);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto c = curveFor (owner.scPath);
        const float dh = std::abs (e.position.x - FX (std::max (c.hpf, dbc::hpfOffHz)));
        const float dl = std::abs (e.position.x - FX (std::min (c.lpf, dbc::lpfOffHz)));
        dragging = dh <= dl ? hpfId() : lpfId();
        if (auto* p = owner.apvts.getParameter (dragging)) p->beginChangeGesture();
        mouseDrag (e);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragging == nullptr) return;
        auto* p = owner.apvts.getParameter (dragging);
        const auto range = p->getNormalisableRange();
        const float f = juce::jlimit (range.start, range.end, (float) fromFX (e.position.x));
        p->setValueNotifyingHost (p->convertTo0to1 (f));
        repaint();
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (dragging != nullptr)
            if (auto* p = owner.apvts.getParameter (dragging)) p->endChangeGesture();
        dragging = nullptr;
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const auto c = curveFor (owner.scPath);
        const float dh = std::abs (e.position.x - FX (std::max (c.hpf, dbc::hpfOffHz)));
        const float dl = std::abs (e.position.x - FX (std::min (c.lpf, dbc::lpfOffHz)));
        auto* p = owner.apvts.getParameter (dh <= dl ? hpfId() : lpfId());
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->getDefaultValue());
        p->endChangeGesture();
        repaint();
    }

private:
    const char* hpfId() const { return owner.scPath == 0 ? ParamID::aScHpf : ParamID::bScHpf; }
    const char* lpfId() const { return owner.scPath == 0 ? ParamID::aScLpf : ParamID::bScLpf; }

    AdvancedDrawer& owner;
    const char* dragging = nullptr;
};

//==============================================================================
AdvancedDrawer::AdvancedDrawer (DualBusProcessor& p)
    : proc (p), apvts (p.apvts)
{
    pathSwitch.onChange = [this] (int i) { selectPath (i); };
    addAndMakeVisible (pathSwitch);

    slopeSwitch.setTooltip ("Sidechain high-pass slope (dB per octave)");
    addAndMakeVisible (slopeSwitch);

    listenButton.setClickingTogglesState (true);
    listenButton.onClick = [this] { proc.listen = listenButton.getToggleState() ? scPath + 1 : 0; };
    listenButton.setTooltip ("Solo the selected path's sidechain (detector) signal");
    addAndMakeVisible (listenButton);

    graph = std::make_unique<FilterGraph> (*this);
    graph->setTooltip ("Drag the HPF and LPF points. Double-click a point to reset it.");
    addAndMakeVisible (*graph);

    linkBox.setTooltip ("Stereo link: 100% keeps the image locked");
    addAndMakeVisible (linkBox);
    addAndMakeVisible (detBox);

    // Tone and quality
    osBox.getText = [this] { return Choices::oversampling[(int) param (ParamID::oversampling)]; };
    osBox.showMenu = [this] (DropDown& dd)
    {
        juce::PopupMenu m;
        const int cur = (int) param (ParamID::oversampling);
        for (int i = 0; i < Choices::oversampling.size(); ++i) m.addItem (i + 1, Choices::oversampling[i], true, i == cur);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&dd), [this] (int r) { if (r > 0) setParam (ParamID::oversampling, (float) (r - 1)); });
    };
    addAndMakeVisible (osBox);

    autoGainBox.getText = [this] { return Choices::autoGain[(int) param (ParamID::autoGain)]; };
    autoGainBox.showMenu = [this] (DropDown& dd)
    {
        juce::PopupMenu m;
        const int cur = (int) param (ParamID::autoGain);
        for (int i = 0; i < Choices::autoGain.size(); ++i) m.addItem (i + 1, Choices::autoGain[i], true, i == cur);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&dd), [this] (int r) { if (r > 0) setParam (ParamID::autoGain, (float) (r - 1)); });
    };
    autoGainBox.setTooltip ("Frozen holds the current makeup so it does not ride the mix");
    addAndMakeVisible (autoGainBox);

    calAtt = std::make_unique<SliderAtt> (apvts, ParamID::calibration, calBox);
    calBox.setTooltip ("Level that reads 0 VU. Colour stages react the same at any mix level once this is set.");
    addAndMakeVisible (calBox);

    sizeBox.getText = [this] { return juce::String (juce::roundToInt ((float) proc.uiState().getProperty ("scale", 1.0f) * 100.0f)) + " %"; };
    sizeBox.showMenu = [this] (DropDown& dd)
    {
        juce::PopupMenu m;
        const int sizes[] = { 70, 80, 90, 100, 115, 125 };
        const int cur = juce::roundToInt ((float) proc.uiState().getProperty ("scale", 1.0f) * 100.0f);
        for (int s : sizes) m.addItem (s, juce::String (s) + " %", true, s == cur);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&dd), [this] (int r)
        {
            if (r > 0 && onScaleChange) onScaleChange ((float) r / 100.0f);
        });
    };
    addAndMakeVisible (sizeBox);

    selectPath ((int) proc.uiState().getProperty ("scPath", 0));
}

AdvancedDrawer::~AdvancedDrawer() = default;

float AdvancedDrawer::param (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

void AdvancedDrawer::setParam (const char* id, float v)
{
    auto* p = apvts.getParameter (id);
    p->beginChangeGesture();
    p->setValueNotifyingHost (p->convertTo0to1 (v));
    p->endChangeGesture();
}

void AdvancedDrawer::selectPath (int index)
{
    scPath = juce::jlimit (0, 1, index);
    proc.uiState().setProperty ("scPath", scPath, nullptr);
    pathSwitch.setIndex (scPath, false);
    slopeSwitch.setAmber (scPath == 1);
    slopeSwitch.attach (*apvts.getParameter (scPath == 0 ? ParamID::aScHpfSlope : ParamID::bScHpfSlope));

    linkAtt.reset();
    linkAtt = std::make_unique<SliderAtt> (apvts, scPath == 0 ? ParamID::aStereoLink : ParamID::bStereoLink, linkBox);
    linkBox.setValueColour (scPath == 0 ? Col::a : Col::b);

    detAtt.reset();
    if (scPath == 0)
    {
        detAtt = std::make_unique<SliderAtt> (apvts, ParamID::aDetBlend, detBox);
        detBox.textFromValueFunction = [] (double v)
        {
            return "RMS " + juce::String (100 - juce::roundToInt (v)) + " / Pk " + juce::String (juce::roundToInt (v));
        };
        detBox.setTooltip ("Detector blend: RMS (opto-like) to peak. In dual stage it splits the work between the stages.");
    }
    detBox.setVisible (scPath == 0);

    if (proc.listen.load() != 0)
        proc.listen = scPath + 1;

    listenButton.lampOverride = nullptr;
    repaint();
}

juce::String AdvancedDrawer::chainText (int slot) const
{
    const bool a = scPath == 0;
    switch (slot)
    {
        case 0: return "Internal";
        case 1: return "L/R, link " + juce::String (juce::roundToInt (param (a ? ParamID::aStereoLink : ParamID::bStereoLink))) + "%";
        case 2:
        {
            const float hp = param (a ? ParamID::aScHpf : ParamID::bScHpf), lp = param (a ? ParamID::aScLpf : ParamID::bScLpf);
            juce::StringArray parts;
            if (hp > dbc::hpfOffHz + 0.5f) parts.add ("HPF " + juce::String (juce::roundToInt (hp)));
            if (lp < dbc::lpfOffHz - 1.0f) parts.add ("LPF " + juce::String (lp / 1000.0f, 1) + "k");
            return parts.isEmpty() ? juce::String ("Off") : parts.joinIntoString (" + ");
        }
        case 3:
            if (a)
            {
                if ((int) param (ParamID::aMode) == 1) return "Opto + peak";
                const int b = juce::roundToInt (param (ParamID::aDetBlend));
                return "RMS " + juce::String (100 - b) + " / Pk " + juce::String (b);
            }
            if (param (ParamID::bAllButtons) > 0.5f) return "Peak, all buttons";
            return (int) param (ParamID::bChar) == 1 ? juce::String ("Peak (FET)") : juce::String ("RMS 50 / Pk 50");
        case 4:
            if (a) return "Path A GR";
            return (int) param (ParamID::linkMode) == 1 ? juce::String ("B GR (follows A)") : juce::String ("Path B GR");
        default: return {};
    }
}

void AdvancedDrawer::refresh()
{
    bool changed = false;
    for (int i = 0; i < 5; ++i)
    {
        const auto t = chainText (i);
        if (t != chain[i]) { chain[i] = t; changed = true; }
    }
    const int lat = proc.getReportedLatency();
    if (lat != latencySamples) { latencySamples = lat; changed = true; }
    if (changed) repaint();

    listenButton.setToggleState (proc.listen.load() != 0, juce::dontSendNotification);
    graph->repaint();
    osBox.repaint();
    autoGainBox.repaint();
    sizeBox.repaint();
}

void AdvancedDrawer::resized()
{
    pathSwitch.setBounds (150, 26, 200, 30);
    slopeSwitch.setBounds (596, 28, 116, 28);
    listenButton.setBounds (leftPlate.getRight() - 16 - 104, 25, 104, 32);
    graph->setBounds (graphX, graphY, graphW, graphH);
    linkBox.setBounds (146, 384, 86, 30);
    detBox.setBounds (leftPlate.getRight() - 16 - 150, 364, 150, 52);

    const int rowX = tonePlate.getRight() - 16 - 126;
    int y = tonePlate.getY() + 55;
    osBox.setBounds (rowX, y + 1, 126, 31);       y += rowH;
    calBox.setBounds (rowX, y + 1, 126, 31);      y += rowH;
    autoGainBox.setBounds (rowX, y + 1, 126, 31); y += rowH;
    sizeBox.setBounds (rowX, y + 1, 126, 31);
}

void AdvancedDrawer::paint (juce::Graphics& g)
{
    drawPanelTexture (g, getLocalBounds().toFloat(), juce::Colour (0xff18191c), juce::Colour (0xff121315));
    g.setColour (juce::Colour (0xff050506));
    g.fillRect (0, 0, getWidth(), 1);
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.6f), 0, 1, juce::Colours::transparentBlack, 0, 9, false));
    g.fillRect (0, 1, getWidth(), 8);

    const bool a = scPath == 0;
    const auto col = a ? Col::a : Col::b;

    // ---- Sidechain plate ----
    fillPlate (g, leftPlate.toFloat());
    g.setFont (font (15.0f, Weight::semibold, 0.2f));
    g.setColour (col.withAlpha (0.3f));
    g.drawText ("SIDECHAIN", juce::Rectangle<float> (27, 23, 120, 34), juce::Justification::centredLeft);
    g.setColour (col);
    g.drawText ("SIDECHAIN", juce::Rectangle<float> (28, 24, 120, 34), juce::Justification::centredLeft);

    g.setColour (Col::textDim);
    g.setFont (font (11.0f, Weight::semibold, 0.14f));
    g.drawText ("HPF SLOPE", juce::Rectangle<float> (510, 28, 80, 28), juce::Justification::centredRight);

    g.setColour (col.withAlpha (0.25f));
    g.fillRect (28.0f, 64.0f, 810.0f, 6.0f);
    g.setColour (col.withAlpha (0.9f));
    g.fillRect (28.0f, 66.0f, 810.0f, 2.0f);

    // Chain strip
    {
        const char* keys[] = { "SOURCE", "STEREO", "FILTERS", "DETECTOR", "DRIVES" };
        const float arrowW = 18.0f, gap = 4.0f;
        const float w = (810.0f - 4.0f * (arrowW + 2.0f * gap)) / 5.0f;
        float x = 28.0f;
        for (int i = 0; i < 5; ++i)
        {
            const juce::Rectangle<float> r (x, 80.0f, w, 50.0f);
            fillWell (g, r);
            if (i == 4)
            {
                g.setColour (col.withAlpha (0.25f));
                g.drawRoundedRectangle (r.expanded (1.5f), 8.0f, 3.0f);
                g.setColour (col);
                g.drawRoundedRectangle (r.reduced (0.5f), 7.0f, 1.0f);
            }
            g.setColour (Col::textDim);
            g.setFont (font (10.5f, Weight::semibold, 0.14f));
            g.drawText (keys[i], r.reduced (11, 7).withHeight (13), juce::Justification::topLeft);
            g.setColour (i == 4 ? col : Col::textHi);
            g.setFont (font (14.5f));
            g.drawText (chain[i], r.reduced (11, 6).withTrimmedTop (16), juce::Justification::topLeft, true);
            x += w;
            if (i < 4)
            {
                juce::Path arrow;
                const float ax = x + gap, ay = 105.0f;
                arrow.startNewSubPath (ax + 1, ay); arrow.lineTo (ax + 15, ay);
                arrow.startNewSubPath (ax + 11, ay - 4); arrow.lineTo (ax + 15, ay); arrow.lineTo (ax + 11, ay + 4);
                g.setColour (juce::Colour (0xff7a8086));
                g.strokePath (arrow, juce::PathStrokeType (1.6f));
                x += arrowW + 2.0f * gap;
            }
        }
    }

    g.setColour (Col::textDim);
    g.setFont (font (11.0f, Weight::semibold, 0.14f));
    g.drawText ("DETECTOR FILTER RESPONSE", juce::Rectangle<float> (30, 142, 300, 18), juce::Justification::centredLeft);
    g.setColour (Col::textMid);
    g.setFont (font (13.0f));
    g.drawText (a ? "Solid: Path A  /  dashed: Path B" : "Solid: Path B  /  dashed: Path A",
                juce::Rectangle<float> (500, 142, 336, 18), juce::Justification::centredRight);

    // Stereo link visual (two circles that overlap more as link rises)
    {
        const float link = param (a ? ParamID::aStereoLink : ParamID::bStereoLink) / 100.0f;
        const float dd = 36.0f * (1.0f - link) + 4.0f;
        const float cy = 389.0f, cx = 78.0f;
        for (float dx : { -dd * 0.5f, dd * 0.5f })
        {
            auto circle = juce::Rectangle<float> (40, 40).withCentre ({ cx + dx, cy });
            g.setColour ((a ? Col::aGlow : Col::bGlow).withAlpha (0.14f));
            g.fillEllipse (circle);
            g.setColour (a ? Col::aLine : Col::bLine);
            g.drawEllipse (circle, 1.6f);
        }
        g.setColour (Col::textHi);
        g.setFont (font (12.5f, Weight::semibold));
        g.drawText ("L", juce::Rectangle<float> (cx - dd * 0.5f - 9 - 8, cy - 8, 16, 16), juce::Justification::centred);
        g.drawText ("R", juce::Rectangle<float> (cx + dd * 0.5f + 9 - 8, cy - 8, 16, 16), juce::Justification::centred);

        g.setColour (Col::textDim);
        g.setFont (font (11.0f, Weight::semibold, 0.14f));
        g.drawText ("STEREO LINK", juce::Rectangle<float> (146, 364, 100, 16), juce::Justification::centredLeft);
        g.setColour (juce::Colour (0xff34383d));
        g.fillRect (250.0f, 367.0f, 1.0f, 44.0f);
        g.fillRect ((float) leftPlate.getRight() - 16 - 150 - 18, 367.0f, 1.0f, 44.0f);
    }

    // M/S detector weighting: phase 2, shown disabled so the layout stays put.
    {
        const juce::Rectangle<float> r (268, 364, 400, 50);
        g.beginTransparencyLayer (0.35f);
        g.setColour (Col::textMid);
        g.setFont (font (13.0f));
        g.drawText ("Side", r.withHeight (16), juce::Justification::centredLeft);
        g.drawText ("Mid", r.withHeight (16), juce::Justification::centredRight);
        g.setColour (Col::textDim);
        g.setFont (font (11.0f, Weight::semibold, 0.14f));
        g.drawText ("DETECTOR M/S WEIGHT", r.withHeight (16), juce::Justification::centred);
        g.setColour (juce::Colour (0xff050506));
        g.fillRoundedRectangle (r.getX(), r.getY() + 28, r.getWidth(), 8, 4.0f);
        fillFaderCap (g, juce::Rectangle<float> (16, 22).withCentre ({ r.getCentreX(), r.getY() + 32 }), 0);
        g.endTransparencyLayer();
        g.setColour (Col::textDim);
        g.setFont (font (10.5f, Weight::semibold, 0.14f));
        g.drawText ("PHASE 2", r.withY (r.getBottom() - 10).withHeight (12), juce::Justification::centred);
    }

    if (! a)
    {
        const juce::Rectangle<float> r ((float) leftPlate.getRight() - 16 - 150, 364, 150, 52);
        fillWell (g, r);
        g.setColour (Col::textDim);
        g.setFont (font (10.5f, Weight::semibold, 0.14f));
        g.drawText ("DETECTOR", r.reduced (12, 7).withHeight (13), juce::Justification::topLeft);
        g.setColour (Col::b);
        g.setFont (font (16.0f));
        g.drawText (chain[3], r.reduced (12, 6).withTrimmedTop (16), juce::Justification::topLeft, true);
    }

    // ---- Key input and ducking (phase 2) ----
    {
        fillPlate (g, keyPlate.toFloat());
        auto r = keyPlate.toFloat().reduced (16, 12);
        g.setColour (juce::Colour (0xffd4d8dc));
        g.setFont (font (15.0f, Weight::semibold, 0.2f));
        g.drawText ("KEY INPUT AND DUCKING", r.withHeight (28), juce::Justification::centredLeft);
        g.setColour (Col::textDim);
        g.setFont (font (10.5f, Weight::semibold, 0.14f));
        g.drawText ("PHASE 2", r.withHeight (28), juce::Justification::centredRight);
        g.setColour (juce::Colour (0xff34383d));
        g.fillRect (r.getX(), r.getY() + 36, r.getWidth(), 1.0f);

        g.beginTransparencyLayer (0.35f);
        const juce::Rectangle<float> src (r.getX(), r.getY() + 50, 250, 44);
        fillWell (g, src);
        g.setColour (Col::textDim);
        g.setFont (font (10.0f, Weight::semibold, 0.14f));
        g.drawText ("KEY SOURCE", src.reduced (12, 6).withHeight (12), juce::Justification::topLeft);
        g.setColour (Col::textHi);
        g.setFont (font (14.5f));
        g.drawText ("External key input", src.reduced (12, 6).withTrimmedTop (14), juce::Justification::topLeft);
        g.setColour (Col::textDim);
        g.setFont (font (11.0f, Weight::semibold, 0.14f));
        g.drawText ("TARGET", juce::Rectangle<float> (r.getX(), r.getY() + 108, 60, 28), juce::Justification::centredLeft);
        fillTrough (g, juce::Rectangle<float> (r.getX() + 70, r.getY() + 108, r.getWidth() - 70, 28));
        g.setColour (juce::Colour (0xff9aa1a8));
        g.setFont (font (12.0f, Weight::semibold, 0.04f));
        const float tw = (r.getWidth() - 70) / 3.0f;
        const char* targets[] = { "MID", "SIDE", "BOTH" };
        for (int i = 0; i < 3; ++i)
            g.drawText (targets[i], juce::Rectangle<float> (r.getX() + 70 + tw * (float) i, r.getY() + 108, tw, 28), juce::Justification::centred);
        g.endTransparencyLayer();
    }

    // ---- Tone and quality ----
    {
        fillPlate (g, tonePlate.toFloat());
        auto r = tonePlate.toFloat().reduced (16, 12);
        g.setColour (juce::Colour (0xffd4d8dc));
        g.setFont (font (15.0f, Weight::semibold, 0.2f));
        g.drawText ("TONE AND QUALITY", r.withHeight (28), juce::Justification::centredLeft);
        g.setColour (juce::Colour (0xff34383d));
        g.fillRect (r.getX(), r.getY() + 36, r.getWidth(), 1.0f);

        const char* rows[] = { "Oversampling", "Calibration (0 VU)", "Auto gain", "UI size", "Latency" };
        float y = (float) tonePlate.getY() + 55.0f;
        g.setFont (font (15.0f));
        for (auto* label : rows)
        {
            g.setColour (juce::Colour (0xffd9dce0));
            g.drawText (label, juce::Rectangle<float> (r.getX(), y, 200, (float) rowH), juce::Justification::centredLeft);
            y += (float) rowH;
        }
        const juce::Rectangle<float> lat ((float) tonePlate.getRight() - 16 - 126, y - (float) rowH + 1, 126, 31);
        fillWell (g, lat, 5.0f);
        const double sr = proc.getSampleRateSafe();
        g.setColour (Col::readout);
        g.setFont (font (16.0f));
        g.drawText (juce::String (1000.0 * latencySamples / sr, 1) + " ms", lat.reduced (12, 0), juce::Justification::centredRight);
    }
}
