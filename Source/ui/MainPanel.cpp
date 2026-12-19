#include "MainPanel.h"
#include "../PluginProcessor.h"
#include "../Presets.h"
#include "../dsp/Compressors.h"

using namespace Graphite;

namespace
{

    constexpr int extra = 80;                       // meter row growth for the hardware meters
    constexpr int pathTop = 66;
    constexpr int meterH = 126 + extra;
    constexpr int headerRowY = pathTop + 137 + extra;
    constexpr int knobTop = pathTop + 186 + extra;
    constexpr int levelsY = 534 + extra;            // top of the levels section

    juce::String minus (juce::String s) { return s.replace ("-", juce::String::fromUTF8 ("\xe2\x88\x92")); }
}

// Knob layouts. Slots keep their place when a mode swaps what they control.
static const std::array<MainPanel::KnobSpec, 6> aSingleKnobs {{
    { ParamID::aThresh,   "THRESHOLD", "-40", "0" },
    { ParamID::aRatio,    "RATIO",     "1.5:1", "10:1" },
    { ParamID::aAttack,   "ATTACK",    "0.1", "30 ms" },
    { ParamID::aRelease,  "RELEASE",   "50", "2.0 s" },
    { ParamID::aKnee,     "KNEE",      "0.0", "12.0 dB" },
    { ParamID::aFbFf,     "FB / FF",   "FB", "FF" } }};

static const std::array<MainPanel::KnobSpec, 6> aDualKnobs {{
    { ParamID::aThresh,     "THRESHOLD",   "-40", "0" },
    { ParamID::aRatio,      "OPTO RATIO",  "1.5:1", "10:1" },
    { ParamID::aRelease,    "OPTO RELEASE","50", "2.0 s" },
    { ParamID::aPeakOffset, "PEAK OFFSET", "0", "+12 dB" },
    { ParamID::aDetBlend,   "DET BLEND",   "RMS", "PEAK" },
    { ParamID::aPeakRatio,  "PEAK RATIO",  "4:1", "20:1" } }};

static const std::array<MainPanel::KnobSpec, 6> bKnobs {{
    { ParamID::bThresh,  "THRESHOLD", "-40", "0" },
    { ParamID::bRatio,   "RATIO",     "4:1", "20:1" },
    { ParamID::bAttack,  "ATTACK",    "0.05", "50 ms" },
    { ParamID::bRelease, "RELEASE",   "20", "2.0 s" },
    { ParamID::bDrive,   "DRIVE",     "0.0", "18.0 dB" },
    { ParamID::bWarmth,  "WARMTH",    "0 %", "100 %" } }};

//==============================================================================
MainPanel::MainPanel (DualBusProcessor& p)
    : proc (p), apvts (p.apvts)
{
    // Header ------------------------------------------------------------------
    presetBox.leftChevron = true;
    presetBox.getText = [this]
    {
        return proc.uiState().getProperty ("preset", "Default").toString();
    };
    presetBox.showMenu = [this] (DropDown& dd)
    {
        juce::PopupMenu m;
        m.addSectionHeader ("Factory presets");
        const auto& list = Presets::factory();
        const auto current = proc.uiState().getProperty ("preset").toString();
        for (int i = 0; i < (int) list.size(); ++i)
            m.addItem (i + 1, list[(size_t) i].name, true, current == list[(size_t) i].name);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&dd), [this] (int r)
        {
            if (r > 0) { proc.setCurrentProgram (r - 1); repaint(); }
        });
    };
    presetBox.onPrev = [this]
    {
        const int n = proc.getNumPrograms();
        proc.setCurrentProgram ((proc.getCurrentProgram() + n - 1) % n);
    };
    addAndMakeVisible (presetBox);

    abButton.setClickingTogglesState (false);
    abButton.onClick = [this] { proc.toggleSnapshot(); abButton.setButtonText (proc.getSnapshotSlot() == 0 ? "A/B" : "B/A"); };
    abButton.setToggleState (true, juce::dontSendNotification);
    abButton.setTooltip ("Compare two settings: stores this one and recalls the other");
    addAndMakeVisible (abButton);

    matchButton.onClick = [this] { proc.matchLoudness(); };
    matchButton.setTooltip ("Trim the output so it matches the bypassed loudness (LUFS-S)");
    addAndMakeVisible (matchButton);

    phaseButton.setClickingTogglesState (true);
    phaseButton.onClick = [this] { proc.phaseCheck = phaseButton.getToggleState(); };
    phaseButton.setTooltip ("Null test: bypasses all gain reduction and colour and plays A + B against dry in inverse polarity");
    addAndMakeVisible (phaseButton);

    osBox.getText = [this] { return Choices::oversampling[(int) param (ParamID::oversampling)]; };
    osBox.showMenu = [this] (DropDown& dd)
    {
        juce::PopupMenu m;
        m.addSectionHeader ("Oversampling (all paths)");
        const int cur = (int) param (ParamID::oversampling);
        for (int i = 0; i < Choices::oversampling.size(); ++i)
            m.addItem (i + 1, Choices::oversampling[i], true, i == cur);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&dd), [this] (int r)
        {
            if (r > 0) setParam (ParamID::oversampling, (float) (r - 1));
        });
    };
    addAndMakeVisible (osBox);

    advButton.chevron = true;
    advButton.setClickingTogglesState (false);
    advButton.onClick = [this] { if (onToggleDrawer) onToggleDrawer(); };
    addAndMakeVisible (advButton);

    powerButton.setClickingTogglesState (true);
    powerButton.setTooltip ("Bypass");
    powerAtt = std::make_unique<ButtonAtt> (apvts, ParamID::bypass, powerButton);
    addAndMakeVisible (powerButton);

    // Paths -----------------------------------------------------------------------
    buildPath (pathA, true);
    buildPath (pathB, false);
    updatePathBindings();

    // Centre ------------------------------------------------------------------------
    addAndMakeVisible (grGraph);

    linkBox.fontSize = 14.0f;
    linkBox.getText = [this] { return (int) param (ParamID::linkMode) == 1 ? juce::String ("B FOLLOWS A") : juce::String ("INDEPENDENT"); };
    linkBox.showMenu = [this] (DropDown& dd)
    {
        juce::PopupMenu m;
        m.addSectionHeader ("Detector linking");
        const int cur = (int) param (ParamID::linkMode);
        m.addItem (1, "Independent", true, cur == 0);
        m.addItem (2, "B follows A", true, cur == 1);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&dd), [this] (int r)
        {
            if (r > 0) setParam (ParamID::linkMode, (float) (r - 1));
        });
    };
    addAndMakeVisible (linkBox);
    scaleAtt = std::make_unique<SliderAtt> (apvts, ParamID::linkScale, scaleBox);
    amountAtt = std::make_unique<SliderAtt> (apvts, ParamID::linkAmount, amountBox);
    scaleBox.setTooltip ("B's gain reduction = A's x Scale");
    amountBox.setTooltip ("How much of B's gain reduction follows A (the rest is B's own detector)");
    addAndMakeVisible (scaleBox);
    addAndMakeVisible (amountBox);

    // Levels -----------------------------------------------------------------------
    addAndMakeVisible (inMeter);
    addAndMakeVisible (outMeter);
    const char* faderIds[] = { ParamID::inputTrim, ParamID::dryLevel, ParamID::aLevel, ParamID::bLevel, ParamID::outputTrim };
    juce::Slider* faders[] = { &inFader, &dryFader, &aFader, &bFader, &outFader };
    for (int i = 0; i < 5; ++i)
    {
        faderAtt[(size_t) i] = std::make_unique<SliderAtt> (apvts, faderIds[i], *faders[i]);
        faders[i]->setDoubleClickReturnValue (true, apvts.getParameter (faderIds[i])->convertFrom0to1 (apvts.getParameter (faderIds[i])->getDefaultValue()));
        addAndMakeVisible (*faders[i]);
    }
    dryFader.setTooltip ("Dry level (Path A in Parallel mode)");

    autoGainButton.setClickingTogglesState (false);
    autoGainButton.lampOverride = [this] { return (int) param (ParamID::autoGain) != 0; };
    autoGainButton.onClick = [this]
    {
        setParam (ParamID::autoGain, (int) param (ParamID::autoGain) == 0 ? 1.0f : 0.0f);
    };
    autoGainButton.setTooltip ("Makeup gain tracks each path's gain reduction (set Frozen in Advanced)");
    addAndMakeVisible (autoGainButton);

    softClipButton.setClickingTogglesState (true);
    softClipAtt = std::make_unique<ButtonAtt> (apvts, ParamID::softClip, softClipButton);
    addAndMakeVisible (softClipButton);
}

MainPanel::~MainPanel() = default;

//==============================================================================
float MainPanel::param (const char* id) const
{
    return apvts.getRawParameterValue (id)->load();
}

void MainPanel::setParam (const char* id, float v)
{
    auto* p = apvts.getParameter (id);
    p->beginChangeGesture();
    p->setValueNotifyingHost (p->convertTo0to1 (v));
    p->endChangeGesture();
}

void MainPanel::buildPath (PathUi& ui, bool isA)
{
    ui.isA = isA;
    ui.colour = isA ? Col::a : Col::b;
    ui.x = isA ? 18 : 883;

    if (isA)
    {
        auto m = std::make_unique<SteelVu>();
        ui.steel = m.get();
        ui.meter = std::move (m);
    }
    else
    {
        auto m = std::make_unique<TubeVuMeter>();
        ui.tube = m.get();
        ui.meter = std::move (m);
        ui.tube->setTooltip ("Needle: Path B gain reduction. Bar: drive, how loud the harmonics from Drive and Warmth are against the Path B signal. The tubes light while saturation is engaged.");
    }
    addAndMakeVisible (*ui.meter);

    ui.onButton = std::make_unique<HwButton> ("ON", isA ? HwButton::lampBlue : HwButton::lampAmber);
    ui.onButton->setClickingTogglesState (true);
    ui.onButton->flat = true;
    ui.onButton->fontSize = 14.0f;
    ui.onAtt = std::make_unique<ButtonAtt> (apvts, isA ? ParamID::aOn : ParamID::bOn, *ui.onButton);
    addAndMakeVisible (*ui.onButton);

    if (isA)
    {
        ui.routing = std::make_unique<SegSwitch> (juce::StringArray { "INSERT", "PARALLEL" });
        ui.routing->attach (*apvts.getParameter (ParamID::aRouting));
        ui.routing->setTooltip ("Insert: A is the main signal, no dry. Parallel: a Dry fader joins the blend.");
        addAndMakeVisible (*ui.routing);
    }

    ui.mode = std::make_unique<DropDown>();
    ui.mode->getText = [this, isA] { return pathModeText (isA); };
    ui.mode->showMenu = [this, &ui] (DropDown& dd) { showPathMenu (ui, dd); };
    addAndMakeVisible (*ui.mode);

    const auto& specs = isA ? aSingleKnobs : bKnobs;
    for (size_t i = 0; i < 6; ++i)
    {
        if (isA) ui.knobs[i] = std::make_unique<LedKnob> (specs[i].label, specs[i].lo, specs[i].hi, ui.colour);
        else     ui.knobs[i] = std::make_unique<FireKnob> (specs[i].label, specs[i].lo, specs[i].hi, ui.colour);
        addAndMakeVisible (*ui.knobs[i]);
    }
    bindKnobs (ui, specs);
}

void MainPanel::bindKnobs (PathUi& ui, const std::array<KnobSpec, 6>& specs)
{
    for (size_t i = 0; i < 6; ++i)
    {
        if (ui.boundIds[i] == specs[i].id) continue;
        ui.knobAtt[i].reset();
        auto& k = *ui.knobs[i];
        k.setLabel (specs[i].label, specs[i].lo, specs[i].hi);
        ui.knobAtt[i] = std::make_unique<SliderAtt> (apvts, specs[i].id, k);
        auto* prm = apvts.getParameter (specs[i].id);
        k.setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
        ui.boundIds[i] = specs[i].id;
        k.valueOverride = nullptr;
        const juce::String id (specs[i].id);
        k.detent.reset();
        if (id == ParamID::aFbFf)
        {
            k.detent = 50.0;   // centre detent: 50 / 50
            k.valueOverride = [&k] { return juce::approximatelyEqual (k.getValue(), 50.0) ? juce::String ("50 / 50") : k.getTextFromValue (k.getValue()); };
        }
        if (id == ParamID::aRelease)
            k.valueOverride = [this, &k]
            {
                const bool opto = (int) param (ParamID::aMode) == 1 || (int) param (ParamID::aChar) != 0;
                return param (ParamID::aAutoRel) > 0.5f && ! opto ? juce::String ("AUTO") : k.getTextFromValue (k.getValue());
            };
        else if (id == ParamID::bRelease)
            k.valueOverride = [this, &k] { return param (ParamID::bAutoRel) > 0.5f ? juce::String ("AUTO") : k.getTextFromValue (k.getValue()); };
        else if (id == ParamID::bRatio)
            k.valueOverride = [this, &k] { return param (ParamID::bAllButtons) > 0.5f ? juce::String ("ALL") : k.getTextFromValue (k.getValue()); };
    }
}

void MainPanel::updatePathBindings()
{
    const int aMode = (int) param (ParamID::aMode);
    if (aMode != lastAMode)
    {
        bindKnobs (pathA, aMode == 1 ? aDualKnobs : aSingleKnobs);
        lastAMode = aMode;
    }

    // Grey out (never hide) what the current character does not use.
    if (aMode == 0)
    {
        const auto uses = dbc::usesFor (dbc::toCharacterA ((int) param (ParamID::aChar)));
        pathA.knobs[2]->setEnabled (uses.attack);
        pathA.knobs[3]->setEnabled (uses.release);
        pathA.knobs[4]->setEnabled (uses.knee);
        pathA.knobs[5]->setEnabled (uses.feedback);
    }
    else
    {
        for (auto& k : pathA.knobs) k->setEnabled (true);
    }

    const bool allButtons = param (ParamID::bAllButtons) > 0.5f;
    pathB.knobs[1]->setEnabled (! allButtons);
    pathB.knobs[2]->setEnabled (! allButtons);

    dryFader.setEnabled ((int) param (ParamID::aRouting) == 1);
}

juce::String MainPanel::pathModeText (bool isA) const
{
    if (isA)
    {
        if ((int) param (ParamID::aMode) == 1) return "DUAL";
        static const char* names[] = { "VCA", "OPTO SS", "OPTO TUBE" };
        return names[juce::jlimit (0, 2, (int) param (ParamID::aChar))];
    }
    juce::String s = (int) param (ParamID::bChar) == 1 ? "FET" : "TAPE SMASH";
    if (param (ParamID::bAllButtons) > 0.5f) s << " ALL";
    return s;
}

void MainPanel::applyCharacterDefaults (bool forPathA, int index)
{
    if ((bool) proc.uiState().getProperty ("keepTiming", false)) return;
    if (forPathA)
    {
        const auto d = dbc::defaultsFor (dbc::toCharacterA (index));
        setParam (ParamID::aAttack, d.attackMs);
        setParam (ParamID::aRelease, d.releaseMs);
        setParam (ParamID::aKnee, d.kneeDb);
        setParam (ParamID::aFbFf, 100.0f - d.feedback * 100.0f);
        setParam (ParamID::aDetBlend, d.detBlend * 100.0f);
    }
    else
    {
        const auto d = dbc::defaultsFor (dbc::toCharacterB (index));
        setParam (ParamID::bAttack, d.attackMs);
        setParam (ParamID::bRelease, d.releaseMs);
    }
}

void MainPanel::showPathMenu (PathUi& ui, DropDown& dd)
{
    juce::PopupMenu m;
    const bool keep = (bool) proc.uiState().getProperty ("keepTiming", false);

    if (ui.isA)
    {
        const int mode = (int) param (ParamID::aMode), chr = (int) param (ParamID::aChar);
        m.addSectionHeader ("Mode");
        m.addItem (1, "Single", true, mode == 0);
        m.addItem (2, "Dual stage (opto into peak)", true, mode == 1);
        m.addSectionHeader (mode == 1 ? "Body stage" : "Character");
        m.addItem (11, "VCA (2500 style)", true, chr == 0);
        m.addItem (12, "Opto Solid-state (LA-3A style)", true, chr == 1);
        m.addItem (13, "Opto Tube (LA-2A style)", true, chr == 2);
        if (mode == 1)
        {
            const int pk = (int) param (ParamID::aPeakChar), ord = (int) param (ParamID::aOrder);
            m.addSectionHeader ("Peak catcher");
            m.addItem (21, "VCA (about 1 ms)", true, pk == 0);
            m.addItem (22, "FET (1176 style)", true, pk == 1);
            m.addSectionHeader ("Stage order");
            m.addItem (31, "Opto first (natural)", true, ord == 0);
            m.addItem (32, "Peak first (tighter)", true, ord == 1);
        }
        m.addSeparator();
        m.addItem (41, "Auto release", mode == 0 && chr == 0, param (ParamID::aAutoRel) > 0.5f);
        m.addItem (42, "Keep timing when switching character", true, keep);
    }
    else
    {
        const int chr = (int) param (ParamID::bChar), pos = (int) param (ParamID::bDrivePos);
        m.addSectionHeader ("Character");
        m.addItem (11, "Tape/tube smash (Fatso style)", true, chr == 0);
        m.addItem (12, "FET (1176 style)", true, chr == 1);
        m.addItem (13, "All buttons mode", true, param (ParamID::bAllButtons) > 0.5f);
        m.addSectionHeader ("Drive");
        m.addItem (21, "Before the compressor", true, pos == 0);
        m.addItem (22, "After the compressor", true, pos == 1);
        m.addSeparator();
        m.addItem (41, "Auto release", true, param (ParamID::bAutoRel) > 0.5f);
        m.addItem (42, "Keep timing when switching character", true, keep);
    }

    const bool isA = ui.isA;
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&dd), [this, isA] (int r)
    {
        if (r <= 0) return;
        if (r == 42) { proc.uiState().setProperty ("keepTiming", ! (bool) proc.uiState().getProperty ("keepTiming", false), nullptr); return; }
        if (isA)
        {
            if (r == 1 || r == 2) setParam (ParamID::aMode, (float) (r - 1));
            else if (r >= 11 && r <= 13) { setParam (ParamID::aChar, (float) (r - 11)); applyCharacterDefaults (true, r - 11); }
            else if (r == 21 || r == 22) setParam (ParamID::aPeakChar, (float) (r - 21));
            else if (r == 31 || r == 32) setParam (ParamID::aOrder, (float) (r - 31));
            else if (r == 41) setParam (ParamID::aAutoRel, param (ParamID::aAutoRel) > 0.5f ? 0.0f : 1.0f);
        }
        else
        {
            if (r == 11 || r == 12) { setParam (ParamID::bChar, (float) (r - 11)); applyCharacterDefaults (false, r - 11); }
            else if (r == 13) setParam (ParamID::bAllButtons, param (ParamID::bAllButtons) > 0.5f ? 0.0f : 1.0f);
            else if (r == 21 || r == 22) setParam (ParamID::bDrivePos, (float) (r - 21));
            else if (r == 41) setParam (ParamID::bAutoRel, param (ParamID::bAutoRel) > 0.5f ? 0.0f : 1.0f);
        }
        updatePathBindings();
        repaint();
    });
}

//==============================================================================
void MainPanel::PowerButton::paintButton (juce::Graphics& g, bool highlighted, bool)
{
    // Toggle state = bypassed. Lit blue while the plugin is active.
    const auto c = getToggleState() ? juce::Colour (0xff5a5f65) : Col::power.brighter (highlighted ? 0.15f : 0.0f);
    juce::Path p;
    p.addCentredArc (17.0f, 17.5f, 9.5f, 9.5f, 0.0f, juce::degreesToRadians (35.0f), juce::degreesToRadians (325.0f), true);
    p.startNewSubPath (17.0f, 6.5f);
    p.lineTo (17.0f, 16.5f);
    g.setColour (c);
    g.strokePath (p, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void MainPanel::resized()
{
    // Header (positions follow the Graphite MK II mockup).
    presetBox.setBounds (295, 11, 264, 34);
    abButton.setBounds (603, 12, 68, 32);
    matchButton.setBounds (693, 12, 68, 32);
    phaseButton.setBounds (783, 12, 128, 32);
    osBox.setBounds (935, 12, 72, 32);
    advButton.setBounds (1043, 12, 136, 32);
    powerButton.setBounds (1230, 11, 34, 34);

    for (auto* ui : { &pathA, &pathB })
    {
        const int x = ui->x;
        ui->meter->setBounds (x, pathTop, 379, meterH);
        const int ddW = ui->isA ? 92 : 142;
        int right = x + 2 + 376;
        ui->mode->setBounds (right - ddW, headerRowY + 4, ddW, 32);
        right -= ddW + 6;
        if (ui->routing)
        {
            ui->routing->setBounds (right - 136, headerRowY + 6, 136, 28);
            right -= 140;
        }
        ui->onButton->setBounds (right - 50, headerRowY + 6, 50, 28);
        for (size_t i = 0; i < 6; ++i)
            ui->knobs[i]->setBounds (x + (int) (i % 3) * 126, knobTop + (int) (i / 3) * 133, 126, 127);
    }

    grGraph.setBounds (407, 71, 470, 358 + extra);

    // Detector strip
    linkBox.setBounds (407 + 98, 437 + extra + 24, 128, 32);
    scaleBox.setBounds (407 + 290, 437 + extra + 24, 58, 32);
    amountBox.setBounds (407 + 404, 437 + extra + 24, 54, 32);

    inMeter.setBounds (30, levelsY + 13, 134, 231);
    outMeter.setBounds (1116, levelsY + 13, 134, 231);
    inFader.setBounds (176, levelsY + 12, 90, 236);
    dryFader.setBounds (268, levelsY + 12, 90, 236);
    aFader.setBounds (362, levelsY + 15, 160, 236);
    bFader.setBounds (528, levelsY + 15, 160, 236);
    outFader.setBounds (692, levelsY + 12, 90, 236);

    autoGainButton.setBounds (802, levelsY + 163, 150, 36);
    softClipButton.setBounds (958, levelsY + 163, 150, 36);
    autoGainButton.fontSize = softClipButton.fontSize = 16.0f;
}

void MainPanel::paint (juce::Graphics& g)
{
    bg.draw (g, getLocalBounds(), [this] (juce::Graphics& ig) { renderBackground (ig); });

    // Readout values (the wells are part of the background)
    const int rx[3] = { 802, 910, 1018 }, rw[3] = { 102, 102, 90 };
    for (int i = 0; i < 3; ++i)
    {
        const juce::Rectangle<float> r ((float) rx[i], (float) levelsY + 57, (float) rw[i], 85);
        g.setColour (juce::Colour (0xffd9dce0));
        g.setFont (font (14.5f));
        g.drawText (readKey[i], r.withHeight (32).withTrimmedTop (11), juce::Justification::centred);
        g.setColour (Col::readout);
        g.setFont (font (33.0f, Weight::medium, 0.01f));
        g.drawText (minus (readVal[i]), r.withTrimmedTop (32).withHeight (44), juce::Justification::centred);
    }
}

void MainPanel::renderBackground (juce::Graphics& g)
{
    const auto full = getLocalBounds().toFloat();
    drawPanelTexture (g, full, juce::Colour (0xff1a1b1d), juce::Colour (0xff111213));

    // Header bar
    {
        const juce::Rectangle<float> h (0, 0, 1280, 56);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff25272b), 0, 0, juce::Colour (0xff191a1d), 0, 56, false));
        g.fillRect (h);
        g.setColour (juce::Colour (0xff050506));
        g.fillRect (0.0f, 55.0f, 1280.0f, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.fillRect (0.0f, 56.0f, 1280.0f, 1.0f);

        // Engraved Michroma wordmark
        const auto title = juce::Rectangle<float> (24, 10, 230, 36);
        g.setFont (font (25.0f, Weight::display, 0.02f));
        g.setColour (juce::Colours::black);
        g.drawText ("DUAL BUS", title.translated (0, 1), juce::Justification::centredLeft);
        g.setColour (juce::Colour (0xffe2e5e8));
        for (float dx : { -0.4f, 0.0f, 0.4f })
            g.drawText ("DUAL BUS", title.translated (dx, 0), juce::Justification::centredLeft);

        g.setColour (juce::Colour (0xff3c4045));
        g.fillRect (272.0f, 11.0f, 1.0f, 34.0f);
        g.fillRect (1207.0f, 11.0f, 1.0f, 34.0f);
    }

    // Main panel: graphite plate
    drawGraphitePlate (g, { 6, 60, 1268, (float) (472 + extra) }, 8.0f, true, 31);

    // Path titles and colour rules
    for (auto* ui : { &pathA, &pathB })
    {
        const float x = (float) ui->x + 2.0f;
        const auto glow = ui->colour.withAlpha (0.55f);
        g.setFont (font (38.0f, Weight::bold));
        g.setColour (glow.withAlpha (0.25f));
        g.drawText (ui->isA ? "A" : "B", juce::Rectangle<float> (x - 1, (float) headerRowY - 1, 40, 42), juce::Justification::centredLeft);
        g.setColour (ui->colour);
        g.drawText (ui->isA ? "A" : "B", juce::Rectangle<float> (x, (float) headerRowY, 40, 40), juce::Justification::centredLeft);
        g.setColour (juce::Colour (0xffe8ebee));
        g.setFont (font (25.0f));
        g.drawText (ui->isA ? "GLUE" : "CHARACTER", juce::Rectangle<float> (x + 30, (float) headerRowY, 160, 40), juce::Justification::centredLeft);

        const juce::Rectangle<float> rule (x, (float) (pathTop + 178 + extra), 376, 2);
        g.setColour (glow.withAlpha (0.25f));
        g.fillRect (rule.expanded (0, 2));
        g.setColour (ui->colour.withAlpha (0.9f));
        g.fillRect (rule);
    }

    // Detector strip well
    {
        const juce::Rectangle<float> r (407, (float) (437 + extra), 470, 80);
        fillWell (g, r);
        g.setColour (juce::Colour (0xffd9dce0));
        g.setFont (font (14.0f));
        g.drawText ("DETECTOR", juce::Rectangle<float> (r.getX() + 14, r.getY(), 80, r.getHeight()), juce::Justification::centredLeft);
        g.setColour (juce::Colour (0xff34383d));
        g.fillRect (r.getX() + 238, r.getY() + 23, 1.0f, 34.0f);
        g.setColour (juce::Colour (0xffd9dce0));
        g.drawText ("SCALE", juce::Rectangle<float> (r.getX() + 246, r.getY(), 44, r.getHeight()), juce::Justification::centredLeft);
        g.drawText ("AMT", juce::Rectangle<float> (r.getX() + 364, r.getY(), 38, r.getHeight()), juce::Justification::centredLeft);
    }

    // Levels section: graphite plate
    {
        drawGraphitePlate (g, { 6, (float) levelsY + 4, 1268, 258 }, 8.0f, true, 41);
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.fillRect (172.0f, (float) levelsY + 26, 1.0f, 214.0f);
        g.fillRect (792.0f, (float) levelsY + 26, 1.0f, 214.0f);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.fillRect (173.0f, (float) levelsY + 26, 1.0f, 214.0f);
        g.fillRect (793.0f, (float) levelsY + 26, 1.0f, 214.0f);
    }

    // Readout wells
    const int rx[3] = { 802, 910, 1018 }, rw[3] = { 102, 102, 90 };
    for (int i = 0; i < 3; ++i)
        fillWell (g, { (float) rx[i], (float) levelsY + 57, (float) rw[i], 85 });
}

//==============================================================================
void MainPanel::refresh (float dt)
{
    auto& m = proc.meters();

    // The UI timer can tick more often than the host delivers audio blocks (large buffers),
    // so a frame with no new block holds the last reading instead of dropping to zero.
    const float grA = std::max (0.0f, m.grA.takeOrHold (held.grA));
    const float grB = std::max (0.0f, m.grB.takeOrHold (held.grB));
    const float grA1 = m.grA1.takeOrHold (held.grA1), grA2 = m.grA2.takeOrHold (held.grA2);
    pathA.steel->setGr (param (ParamID::aOn) > 0.5f ? grA : 0.0f, dt);
    {
        // Tubes light while Path B's saturation (drive or warmth) is in the signal.
        const bool engaged = param (ParamID::bOn) > 0.5f && ! proc.phaseCheck.load() && proc.listen.load() == 0
                          && (param (ParamID::bDrive) > 0.05f || param (ParamID::bWarmth) > 0.5f);
        const float amount = juce::jlimit (0.0f, 1.0f, 0.45f + 0.45f * param (ParamID::bDrive) / 12.0f + 0.15f * param (ParamID::bWarmth) / 100.0f);
        const float driveRaw = m.bDrive.takeOrHold (held.drive);
        const float driveDb = engaged ? driveRaw : -200.0f;
        pathB.tube->update (grB, driveDb, engaged ? amount : 0.0f, dt);
    }
    aFader.setMeters (m.aOut[0].takeOrHold (held.aOut[0]), m.aOut[1].takeOrHold (held.aOut[1]), param (ParamID::aOn) > 0.5f ? grA : 0.0f, dt);
    bFader.setMeters (m.bOut[0].takeOrHold (held.bOut[0]), m.bOut[1].takeOrHold (held.bOut[1]), param (ParamID::bOn) > 0.5f ? grB : 0.0f, dt);
    firePhase += dt;
    for (auto& k : pathB.knobs)
        if (auto* fk = dynamic_cast<FireKnob*> (k.get())) { fk->setPhase (firePhase); fk->repaint(); }
    grGraph.setFrameRate (1.0f / std::max (dt, 0.001f));
    {
        // History display ballistics: instant attack, 50 ms release, so frame-to-frame
        // timing jitter doesn't read as GR jumping around.
        const float rel = 1.0f - std::exp (-dt / 0.05f);
        auto ballistic = [rel] (float& shown, float target) { shown = target > shown ? target : shown + (target - shown) * rel; return shown; };
        grGraph.push (ballistic (held.grShownA, param (ParamID::aOn) > 0.5f ? grA : 0.0f),
                      ballistic (held.grShownB, param (ParamID::bOn) > 0.5f ? grB : 0.0f));
    }

    pathA.steel->engraving = (int) param (ParamID::aMode) == 1
        ? "BODY " + juce::String (grA1, 1) + "   CATCH " + juce::String (grA2, 1)
        : juce::String();

    inMeter.setLevels (m.inPeak[0].takeOrHold (held.inPk[0]), m.inPeak[1].takeOrHold (held.inPk[1]), m.inRms[0].load(), m.inRms[1].load(), dt);
    const float oL = m.outPeak[0].takeOrHold (held.outPk[0]), oR = m.outPeak[1].takeOrHold (held.outPk[1]);
    outMeter.setLevels (oL, oR, m.outRms[0].load(), m.outRms[1].load(), dt);

    // Readouts
    const float inL = m.inLufs.load(), outL = m.outLufs.load();
    juce::String v0, v1, v2, k0 = "VS BYPASS";
    if (proc.phaseCheck.load())
    {
        k0 = "NULL dBFS";
        const float res = m.residual.takeOrHold (held.residual);
        v0 = res <= -140.0f ? juce::String ("<-140") : juce::String (res, 0);
    }
    else
    {
        v0 = (inL > -70.0f && outL > -70.0f) ? ((outL - inL >= 0.05f ? "+" : "") + juce::String (outL - inL, 1)) : juce::String ("--");
    }
    v1 = outL > -70.0f ? juce::String (outL, 1) : juce::String ("--");

    const float pk = std::max (oL, oR);
    peakHoldAge += dt;
    if (pk >= peakHold || peakHoldAge > 2.0f) { peakHold = pk; peakHoldAge = 0.0f; }
    v2 = peakHold > -70.0f ? juce::String (peakHold, 1) : juce::String ("--");

    if (k0 != readKey[0] || v0 != readVal[0] || v1 != readVal[1] || v2 != readVal[2])
    {
        readKey[0] = k0; readVal[0] = v0; readVal[1] = v1; readVal[2] = v2;
        repaint (802, levelsY + 57, 306, 85);
    }

    phaseButton.setToggleState (proc.phaseCheck.load(), juce::dontSendNotification);
    updatePathBindings();

    // Cheap: these only repaint their own small areas.
    presetBox.repaint();
    osBox.repaint();
    linkBox.repaint();
    pathA.mode->repaint();
    pathB.mode->repaint();
    autoGainButton.repaint();
    for (auto& k : pathA.knobs) if (k->valueOverride) k->repaint();
    for (auto& k : pathB.knobs) if (k->valueOverride) k->repaint();
    scaleBox.setEnabled ((int) param (ParamID::linkMode) == 1);
    amountBox.setEnabled ((int) param (ParamID::linkMode) == 1);
}
