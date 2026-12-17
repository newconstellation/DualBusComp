#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// Graphite MK II look (J Rock's own mockup): dark graphite panels, cream VU meters,
// black knobs with blue (Path A) and amber (Path B) arcs, Barlow + Michroma type.
namespace Graphite
{
    namespace Col
    {
        inline const juce::Colour text      { 0xffdde0e3 };
        inline const juce::Colour textHi    { 0xffe3e6e9 };
        inline const juce::Colour textMid   { 0xffc6cbd0 };
        inline const juce::Colour textDim   { 0xffa3aab1 };
        inline const juce::Colour readout   { 0xffd6ecf8 };
        inline const juce::Colour a         { 0xff6cc9f5 };
        inline const juce::Colour aLine     { 0xff7fd6ff };
        inline const juce::Colour aGlow     { 0xff45c0f5 };
        inline const juce::Colour aSeg      { 0xffbfe8ff };
        inline const juce::Colour b         { 0xffffae40 };
        inline const juce::Colour bLine     { 0xffffad45 };
        inline const juce::Colour bGlow     { 0xffff9a2a };
        inline const juce::Colour bSeg      { 0xffffcf8f };
        inline const juce::Colour power     { 0xff5cc6f5 };
        inline const juce::Colour divider   { 0xff303338 };
        inline const juce::Colour wellEdge  { 0xff2b2e32 };
    }

    enum class Weight { medium, semibold, bold, display, serif };
    juce::Font font (float height, Weight w = Weight::medium, float tracking = 0.0f);

    // Shared drawing helpers so every widget matches the mockup.
    void fillWell (juce::Graphics&, juce::Rectangle<float> r, float radius = 7.0f);
    void fillPlate (juce::Graphics&, juce::Rectangle<float> r, float radius = 6.0f);
    void fillTrough (juce::Graphics&, juce::Rectangle<float> r);              // segmented switch background
    void drawLamp (juce::Graphics&, juce::Point<float> centre, int colour);   // 0 off, 1 blue, 2 amber
    void drawChevron (juce::Graphics&, juce::Point<float> centre, bool up, juce::Colour c = juce::Colour (0xffcfd3d7));
    void drawPanelTexture (juce::Graphics&, juce::Rectangle<float> r, juce::Colour top, juce::Colour bottom);
    void fillFaderCap (juce::Graphics&, juce::Rectangle<float> r, int style); // 0 chrome, 1 blue, 2 amber
    // Sculpted brushed-steel console fader cap with an inset accent line.
    void drawFaderCap (juce::Graphics&, juce::Rectangle<float> r, juce::Colour accent, bool glow);
    void drawGlowLine (juce::Graphics&, const juce::Path& p, juce::Colour line, juce::Colour glow, float width = 2.2f);

    struct Faces;

    class LookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        LookAndFeel();
        ~LookAndFeel() override;

        juce::Font getPopupMenuFont() override { return font (15.0f); }
        void drawPopupMenuBackground (juce::Graphics&, int width, int height) override;
        void drawPopupMenuItem (juce::Graphics&, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                                bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& text,
                                const juce::String& shortcutKeyText, const juce::Drawable* icon,
                                const juce::Colour* textColour) override;
        void drawPopupMenuSectionHeader (juce::Graphics&, const juce::Rectangle<int>&, const juce::String&) override;
        juce::Slider::SliderLayout getSliderLayout (juce::Slider&) override;

    private:
        juce::SharedResourcePointer<Faces> faces;   // keeps the embedded fonts loaded
    };
}
