// Renders the editor to PNG with live audio running, for design review.
// Usage: DualBusSnapshot out.png [--drawer] [--preset N] [--scale S] [--parallel] [--dual]
#include "PluginProcessor.h"
#include "PluginEditor.h"

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI init;
    juce::StringArray args;
    for (int i = 1; i < argc; ++i) args.add (argv[i]);
    const juce::File out = juce::File::getCurrentWorkingDirectory().getChildFile (args.isEmpty() ? "snapshot.png" : args[0]);

    DualBusProcessor proc;
    const int presetIdx = args.indexOf ("--preset");
    if (presetIdx >= 0) proc.setCurrentProgram (args[presetIdx + 1].getIntValue());
    proc.uiState().setProperty ("drawer", args.contains ("--drawer"), nullptr);
    auto set = [&] (const char* id, float v) { auto* p = proc.apvts.getParameter (id); p->setValueNotifyingHost (p->convertTo0to1 (v)); };
    if (args.contains ("--parallel")) set (ParamID::aRouting, 1);
    if (args.contains ("--dual")) set (ParamID::aMode, 1);

    const double sr = 48000.0;
    const int block = 256;
    proc.setPlayConfigDetails (2, 2, sr, block);
    proc.prepareToPlay (sr, block);

    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    ed->setVisible (true);

    juce::AudioBuffer<float> buf (2, block);
    juce::MidiBuffer midi;
    juce::Random rng (7);
    long n = 0;
    for (int frame = 0; frame < 240; ++frame)   // ~4 s of audio, UI pumped at 60 fps
    {
        for (int b = 0; b < 3; ++b)
        {
            for (int i = 0; i < block; ++i, ++n)
            {
                const double t = (double) n / sr, beat = std::fmod (t, 0.5);
                const float kick = (float) (0.8 * std::exp (-beat * 14.0) * std::sin (2.0 * juce::MathConstants<double>::pi * 55.0 * beat));
                const float snare = std::fmod (t + 0.25, 0.5) < 0.12 ? (float) (0.35 * std::exp (-std::fmod (t + 0.25, 0.5) * 30.0)) * (rng.nextFloat() * 2 - 1) : 0.0f;
                const float pad = 0.12f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * t);
                for (int c = 0; c < 2; ++c) buf.setSample (c, i, kick + snare + pad + 0.02f * (rng.nextFloat() * 2 - 1));
            }
            proc.processBlock (buf, midi);
        }
        juce::MessageManager::getInstance()->runDispatchLoopUntil (16);
    }

    const int scaleIdx = args.indexOf ("--scale");
    const float scale = scaleIdx >= 0 ? args[scaleIdx + 1].getFloatValue() : 1.0f;
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, scale);
    out.deleteFile();
    juce::FileOutputStream os (out);
    juce::PNGImageFormat().writeImageToStream (img, os);
    std::printf ("wrote %s (%d x %d)\n", out.getFullPathName().toRawUTF8(), img.getWidth(), img.getHeight());
    ed.reset();
    return 0;
}
