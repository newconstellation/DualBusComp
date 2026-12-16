#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "dsp/Engine.h"
#include "Params.h"

class DualBusProcessor : public juce::AudioProcessor,
                         private juce::Timer
{
public:
    DualBusProcessor();
    ~DualBusProcessor() override;

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorParameter* getBypassParameter() const override;

    //==============================================================================
    // Message-thread helpers used by the editor.
    void matchLoudness();
    void toggleSnapshot();              // A/B compare between two settings slots
    int  getSnapshotSlot() const noexcept { return snapshotSlot; }

    juce::AudioProcessorValueTreeState apvts;
    dbc::EngineMeters& meters() noexcept { return engine.meters; }
    int getReportedLatency() const noexcept { return reportedLatency.load(); }
    double getSampleRateSafe() const noexcept { return lastSampleRate.load(); }

    // Momentary controls (not saved with the session).
    std::atomic<bool> phaseCheck { false };
    std::atomic<int>  listen { 0 };      // 0 off, 1 Path A sidechain, 2 Path B sidechain

    // Editor state kept in the session.
    juce::ValueTree uiState() { return apvts.state.getOrCreateChildWithName ("UI", nullptr); }

private:
    void timerCallback() override;
    void readSettings (dbc::EngineSettings& s) const noexcept;

    dbc::Engine engine;
    dbc::EngineSettings settings;
    struct RawParams;
    std::unique_ptr<RawParams> raw;   // cached parameter atomics, read on the audio thread

    std::atomic<int> pendingLatency { 0 }, reportedLatency { 0 };
    std::atomic<double> lastSampleRate { 48000.0 };
    int currentProgram = 0;
    int maxBlock = 512;

    juce::ValueTree snapshots[2];
    int snapshotSlot = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DualBusProcessor)
};
