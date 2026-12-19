#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Presets.h"

#define DBC_PARAM_LIST(X) \
    X (bypass) X (inputTrim) X (outputTrim) X (oversampling) X (calibration) X (autoGain) X (softClip) X (dryLevel) \
    X (linkMode) X (linkScale) X (linkAmount) \
    X (aOn) X (aRouting) X (aMode) X (aChar) X (aPeakChar) X (aOrder) X (aThresh) X (aRatio) X (aAttack) X (aRelease) \
    X (aAutoRel) X (aKnee) X (aFbFf) X (aDetBlend) X (aPeakOffset) X (aPeakRatio) X (aLevel) \
    X (aScHpf) X (aScHpfSlope) X (aScLpf) X (aStereoLink) \
    X (bOn) X (bChar) X (bThresh) X (bRatio) X (bAllButtons) X (bAttack) X (bRelease) X (bAutoRel) X (bDrive) \
    X (bDrivePos) X (bWarmth) X (bLevel) X (bScHpf) X (bScHpfSlope) X (bScLpf) X (bStereoLink)

struct DualBusProcessor::RawParams
{
   #define DBC_DECLARE(name) std::atomic<float>* name = nullptr;
    DBC_PARAM_LIST (DBC_DECLARE)
   #undef DBC_DECLARE

    explicit RawParams (juce::AudioProcessorValueTreeState& apvts)
    {
       #define DBC_FETCH(name) name = apvts.getRawParameterValue (ParamID::name); jassert (name != nullptr);
        DBC_PARAM_LIST (DBC_FETCH)
       #undef DBC_FETCH
    }
};

//==============================================================================
DualBusProcessor::DualBusProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "DUALBUS", Params::createLayout()),
      raw (std::make_unique<RawParams> (apvts))
{
    apvts.state.setProperty ("stateVersion", 1, nullptr);
    startTimerHz (10);
}

DualBusProcessor::~DualBusProcessor()
{
    stopTimer();
}

bool DualBusProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void DualBusProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    lastSampleRate = sampleRate;
    maxBlock = std::max (1, samplesPerBlock);
    engine.prepare (sampleRate, samplesPerBlock, getTotalNumOutputChannels());

    readSettings (settings);
    // Settle oversampling before reporting latency, so the host gets the right figure up front.
    juce::AudioBuffer<float> silent (2, 1);
    silent.clear();
    engine.process (silent, settings);
    engine.reset();

    const int lat = engine.getLatencySamples();
    pendingLatency = lat;
    reportedLatency = lat;
    setLatencySamples (lat);
}

void DualBusProcessor::reset()
{
    engine.reset();
}

void DualBusProcessor::readSettings (dbc::EngineSettings& s) const noexcept
{
    const auto& r = *raw;
    auto f = [] (std::atomic<float>* a) { return a->load (std::memory_order_relaxed); };
    auto b = [&] (std::atomic<float>* a) { return f (a) >= 0.5f; };
    auto i = [&] (std::atomic<float>* a) { return (int) std::lround (f (a)); };

    s.bypass = b (r.bypass);
    s.inputTrimDb = f (r.inputTrim);
    s.outputTrimDb = f (r.outputTrim);
    s.osIndex = i (r.oversampling);
    s.calibrationDb = f (r.calibration);
    s.autoGain = i (r.autoGain);
    s.softClip = b (r.softClip);
    s.parallel = i (r.aRouting) == 1;
    s.dryDb = f (r.dryLevel);

    s.bFollowsA = i (r.linkMode) == 1;
    s.linkScale = f (r.linkScale);
    s.linkAmount = f (r.linkAmount) * 0.01f;

    s.aOn = b (r.aOn);
    s.aDual = i (r.aMode) == 1;
    s.aPeakFirst = i (r.aOrder) == 1;
    s.aChar = dbc::toCharacterA (i (r.aChar));
    s.aPeakChar = dbc::toPeakCharacter (i (r.aPeakChar));
    s.aThresh = f (r.aThresh);
    s.aRatio = f (r.aRatio);
    s.aAttack = f (r.aAttack);
    s.aRelease = f (r.aRelease);
    s.aAutoRel = b (r.aAutoRel);
    s.aKnee = f (r.aKnee);
    s.aFeedback = 1.0f - f (r.aFbFf) * 0.01f;   // FB/FF knob: 0 = pure feedback
    s.aDetBlend = f (r.aDetBlend) * 0.01f;
    s.aPeakOffset = f (r.aPeakOffset);
    s.aPeakRatio = f (r.aPeakRatio);
    s.aLevelDb = f (r.aLevel);
    s.aScHpf = f (r.aScHpf);
    s.aScSlope = i (r.aScHpfSlope);
    s.aScLpf = f (r.aScLpf);
    s.aStereoLink = f (r.aStereoLink) * 0.01f;

    s.bOn = b (r.bOn);
    s.bChar = dbc::toCharacterB (i (r.bChar));
    s.bThresh = f (r.bThresh);
    s.bRatio = f (r.bRatio);
    s.bAllButtons = b (r.bAllButtons);
    s.bAttack = f (r.bAttack);
    s.bRelease = f (r.bRelease);
    s.bAutoRel = b (r.bAutoRel);
    s.bDrive = f (r.bDrive);
    s.bDrivePost = i (r.bDrivePos) == 1;
    s.bWarmth = f (r.bWarmth) * 0.01f;
    s.bLevelDb = f (r.bLevel);
    s.bScHpf = f (r.bScHpf);
    s.bScSlope = i (r.bScHpfSlope);
    s.bScLpf = f (r.bScLpf);
    s.bStereoLink = f (r.bStereoLink) * 0.01f;

    s.phaseCheck = phaseCheck.load (std::memory_order_relaxed);
    s.listen = listen.load (std::memory_order_relaxed);
}

void DualBusProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    for (auto ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    readSettings (settings);

    // Hosts may send more than the announced block size; process in chunks.
    const int total = buffer.getNumSamples();
    for (int start = 0; start < total; start += maxBlock)
    {
        const int n = std::min (maxBlock, total - start);
        juce::AudioBuffer<float> chunk (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), start, n);
        engine.process (chunk, settings);
    }

    // Latency only changes with oversampling. The timer reports it from the message thread.
    pendingLatency.store (engine.getLatencySamples(), std::memory_order_relaxed);
}

void DualBusProcessor::timerCallback()
{
    const int lat = pendingLatency.load();
    if (lat != reportedLatency.load())
    {
        reportedLatency = lat;
        setLatencySamples (lat);
    }
}

//==============================================================================
void DualBusProcessor::matchLoudness()
{
    const float in = engine.meters.inLufs.load(), out = engine.meters.outLufs.load();
    if (in < -70.0f || out < -70.0f) return;   // nothing playing

    auto* p = apvts.getParameter (ParamID::outputTrim);
    const float current = apvts.getRawParameterValue (ParamID::outputTrim)->load();
    const float target = juce::jlimit (-24.0f, 12.0f, current + (in - out));
    p->beginChangeGesture();
    p->setValueNotifyingHost (p->convertTo0to1 (target));
    p->endChangeGesture();
}

void DualBusProcessor::toggleSnapshot()
{
    // Store the current settings in this slot, then recall the other one (if it was ever set).
    auto paramsOnly = [this]
    {
        auto copy = apvts.copyState();
        copy.removeChild (copy.getChildWithName ("UI"), nullptr);
        return copy;
    };

    snapshots[snapshotSlot] = paramsOnly();
    snapshotSlot ^= 1;

    if (snapshots[snapshotSlot].isValid())
    {
        for (auto* param : getParameters())
            if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (param))
            {
                if (ranged->getParameterID() == ParamID::bypass) continue;
                auto child = snapshots[snapshotSlot].getChildWithProperty ("id", ranged->getParameterID());
                if (child.isValid())
                    ranged->setValueNotifyingHost (ranged->convertTo0to1 ((float) child["value"]));
            }
    }
}

int DualBusProcessor::getNumPrograms()
{
    return (int) Presets::factory().size();
}

void DualBusProcessor::setCurrentProgram (int index)
{
    const auto& list = Presets::factory();
    if (! juce::isPositiveAndBelow (index, (int) list.size())) return;
    currentProgram = index;
    Presets::apply (apvts, list[(size_t) index]);
    uiState().setProperty ("preset", juce::String (list[(size_t) index].name), nullptr);
}

const juce::String DualBusProcessor::getProgramName (int index)
{
    const auto& list = Presets::factory();
    return juce::isPositiveAndBelow (index, (int) list.size()) ? juce::String (list[(size_t) index].name) : juce::String();
}

juce::AudioProcessorParameter* DualBusProcessor::getBypassParameter() const
{
    return apvts.getParameter (ParamID::bypass);
}

void DualBusProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("stateVersion", 1, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void DualBusProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);

            // Migrate: "aFeedback" (0..100 % feedback) became "aFbFf" (0 = feedback, 100 = feed-forward).
            if (! tree.getChildWithProperty ("id", ParamID::aFbFf).isValid())
            {
                auto old = tree.getChildWithProperty ("id", ParamID::legacyAFeedback);
                const float fb = old.isValid() ? (float) old.getProperty ("value", 30.0f) : 30.0f;
                juce::ValueTree p ("PARAM");
                p.setProperty ("id", ParamID::aFbFf, nullptr).setProperty ("value", 100.0f - fb, nullptr);
                tree.appendChild (p, nullptr);
            }
            if (auto old = tree.getChildWithProperty ("id", ParamID::legacyAFeedback); old.isValid())
                tree.removeChild (old, nullptr);
            apvts.replaceState (tree);

            // Push every restored value back through the parameter. A bool or choice whose raw
            // normalised value was off-grid (e.g. 0.53) but rounds to the restored value is not
            // updated by replaceState, so it would keep reporting the stale raw value to the host.
            for (auto* param : getParameters())
                if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (param))
                {
                    const float restored = apvts.getRawParameterValue (ranged->getParameterID())->load();
                    ranged->setValueNotifyingHost (ranged->convertTo0to1 (restored));
                }
        }
}

juce::AudioProcessorEditor* DualBusProcessor::createEditor()
{
    return new DualBusEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DualBusProcessor();
}
