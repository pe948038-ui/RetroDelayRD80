#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    // Order matters: indices are used in processBlock.
    enum { input, mono, pingpong, range, time_, fine, x2, rate, depth, wave, modon, feedback,
           invert, lowcut, highcut, hold, mix, output, color, bypass, power, bank, slot };
    const char* const extraIds[] { "bypass", "power", "bank", "slot" };

    float effectiveMs (float rangeIndex, float t, float f, bool doubled)
    {
        const float maxMs = rangeIndex < 0.5f ? 10.0f : rangeIndex < 1.5f ? 100.0f : 1000.0f;
        const float base = juce::jlimit (1.0f, maxMs, 1.0f + t * (maxMs - 1.0f) + f * 0.05f * maxMs);
        return doubled ? base * 2.0f : base;
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout RD80Processor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto f = [&] (const char* id, const char* name, float lo, float hi, float def, float centre = 0.0f)
    {
        NormalisableRange<float> r (lo, hi);
        if (centre > 0) r.setSkewForCentre (centre);
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def));
    };
    auto b = [&] (const char* id, const char* name, bool def)
    {
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def));
    };
    auto c = [&] (const char* id, const char* name, const StringArray& items, int def)
    {
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def));
    };

    f ("input", "Input Level", -60, 10, 0, -6);
    b ("mono", "Mono", false);
    b ("pingpong", "Ping-Pong", false);
    c ("range", "Range", { "10 ms", "100 ms", "1000 ms" }, 2);
    f ("time", "Delay Time", 0, 1, 117.0f / 999.0f);
    f ("fine", "Fine", -1, 1, 0);
    b ("x2", "X2 Multiplier", false);
    f ("rate", "Mod Rate", 0.1f, 15, 0.6f, 2.0f);
    f ("depth", "Mod Depth", 0, 1, 0.08f);
    c ("wave", "Waveform", { "Sine", "Triangle" }, 0);
    b ("modon", "Modulation", true);
    f ("feedback", "Feedback", 0, 1.1f, 0.18f);
    b ("invert", "Phase Invert", false);
    f ("lowcut", "Low Cut", 20, 2000, 100, 200);
    f ("highcut", "High Cut", 1000, 18000, 6500, 5000);
    b ("hold", "Hold", false);
    f ("mix", "Mix", 0, 1, 0.32f);
    f ("output", "Output Level", -6, 10, 0);
    f ("color", "Analog Color", 0, 1, 0.45f);
    b ("bypass", "Bypass", false);
    b ("power", "Power", true);
    c ("bank", "Preset Bank", { "Factory", "User" }, 0);
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { "slot", 1 }, "Preset Slot", 1, 10, 1));
    return layout;
}

RD80Processor::RD80Processor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "RD80", createLayout())
{
    for (int i = 0; i < Preset::numValues; ++i) raw[(size_t) i] = apvts.getRawParameterValue (Preset::ids[(size_t) i]);
    for (int i = 0; i < 4; ++i) raw[(size_t) (bypass + i)] = apvts.getRawParameterValue (extraIds[i]);

    presetName = PresetManager::factory (0).name;
    loadedKey = presetKey();
    abSnapshot[0] = abSnapshot[1] = capture();
    startTimerHz (30);
}

RD80Processor::~RD80Processor() { stopTimer(); }

void RD80Processor::prepareToPlay (double sampleRate, int blockSize)
{
    engine.prepare (juce::dsp::ProcessSpec { sampleRate, (juce::uint32) blockSize, 2 });
}

bool RD80Processor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    const auto m = juce::AudioChannelSet::mono(), s = juce::AudioChannelSet::stereo();
    return (in == s && out == s) || (in == m && out == s) || (in == m && out == m);
}

void RD80Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int ins = getTotalNumInputChannels(), outs = getTotalNumOutputChannels();
    if (buffer.getNumChannels() == 0 || ins == 0 || outs == 0) return;

    auto v = [this] (int i) { return raw[(size_t) i]->load (std::memory_order_relaxed); };
    auto on = [&v] (int i) { return v (i) > 0.5f; };

    rd80::Settings s;
    s.inputDb = v (input);        s.outputDb = v (output);
    s.delayMs = effectiveMs (v (range), v (time_), v (fine), on (x2));
    s.rateHz = v (rate);          s.depth = v (depth);
    s.feedback = v (feedback);    s.color = v (color);
    s.lowCutHz = v (lowcut);      s.highCutHz = v (highcut);
    s.mix = v (mix);
    s.mono = on (mono);           s.pingPong = on (pingpong);
    s.triangle = on (wave);       s.modOn = on (modon);
    s.invert = on (invert);       s.hold = on (hold);
    s.bypass = on (bypass);       s.power = on (power);

    const float* in0 = buffer.getReadPointer (0);
    const float* in1 = ins > 1 ? buffer.getReadPointer (1) : in0;
    float* out0 = buffer.getWritePointer (0);
    float* out1 = outs > 1 ? buffer.getWritePointer (1) : nullptr;
    engine.process (in0, in1, out0, out1, buffer.getNumSamples(), s);
}

void RD80Processor::setValue (const juce::String& id, float naturalValue)
{
    if (auto* p = apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (naturalValue));
        p->endChangeGesture();
    }
}

float RD80Processor::delayMs() const
{
    return effectiveMs (value ("range"), value ("time"), value ("fine"), value ("x2") > 0.5f);
}

void RD80Processor::setDelayMs (float ms)
{
    const float maxMs = value ("range") < 0.5f ? 10.0f : value ("range") < 1.5f ? 100.0f : 1000.0f;
    const float base = juce::jlimit (1.0f, maxMs, value ("x2") > 0.5f ? ms * 0.5f : ms);
    setValue ("fine", 0.0f);
    setValue ("time", (base - 1.0f) / (maxMs - 1.0f));
}

int RD80Processor::presetKey() const
{
    return (value ("bank") > 0.5f ? 100 : 0) + juce::roundToInt (value ("slot"));
}

Preset RD80Processor::capture() const
{
    Preset p;
    p.name = getPresetName();
    for (int i = 0; i < Preset::numValues; ++i) p.values[(size_t) i] = value (Preset::ids[(size_t) i]);
    return p;
}

void RD80Processor::apply (const Preset& p)
{
    for (int i = 0; i < Preset::numValues; ++i) setValue (Preset::ids[(size_t) i], p.values[(size_t) i]);
    setPresetName (p.name);
}

void RD80Processor::selectPreset (bool userBank, int slotIndex)
{
    const juce::ScopedLock sl (stateLock);
    setValue ("bank", userBank ? 1.0f : 0.0f);
    setValue ("slot", (float) (slotIndex + 1));
    loadedKey = presetKey();
    apply (userBank ? presets.user (slotIndex) : PresetManager::factory (slotIndex));
}

void RD80Processor::timerCallback()
{
    const juce::ScopedLock sl (stateLock);
    const int key = presetKey();
    if (key != loadedKey)
        selectPreset (key >= 100, key % 100 - 1);
}

bool RD80Processor::storeToUser()
{
    const juce::ScopedLock sl (stateLock);
    const int slotIndex = juce::roundToInt (value ("slot")) - 1;
    if (! presets.storeUser (slotIndex, capture())) return false;
    setValue ("bank", 1.0f);
    loadedKey = presetKey();            // already loaded: don't re-read it
    return true;
}

bool RD80Processor::importPreset (const juce::File& file)
{
    Preset p;
    if (! PresetManager::importFile (file, p)) return false;
    apply (p);
    return true;
}

bool RD80Processor::exportPreset (const juce::File& file) { return PresetManager::exportFile (file, capture()); }

void RD80Processor::toggleAB()
{
    abSnapshot[abIndex] = capture();
    abIndex = 1 - abIndex;
    apply (abSnapshot[abIndex]);
}

juce::String RD80Processor::getPresetName() const
{
    const juce::ScopedLock sl (stateLock);
    return presetName;
}

void RD80Processor::setPresetName (const juce::String& n)
{
    const juce::ScopedLock sl (stateLock);
    presetName = n.trim().isEmpty() ? juce::String ("UNTITLED") : n.trim().substring (0, 24);
}

void RD80Processor::getStateInformation (juce::MemoryBlock& data)
{
    const juce::ScopedLock sl (stateLock);
    auto state = apvts.copyState();
    state.setProperty ("presetName", presetName, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, data);
}

void RD80Processor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;

    const juce::ScopedLock sl (stateLock);
    apvts.replaceState (juce::ValueTree::fromXml (*xml));
    presetName = apvts.state.getProperty ("presetName", "UNTITLED").toString();
    loadedKey = presetKey();            // keep the project's edited values
    abSnapshot[0] = abSnapshot[1] = capture();
    abIndex = 0;
}

juce::AudioProcessorEditor* RD80Processor::createEditor() { return new RD80Editor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RD80Processor(); }
