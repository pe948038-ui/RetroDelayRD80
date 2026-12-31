#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "DelayEngine.h"
#include "PresetManager.h"

class RD80Processor : public juce::AudioProcessor, private juce::Timer
{
public:
    RD80Processor();
    ~RD80Processor() override;

    void prepareToPlay (double sampleRate, int blockSize) override;
    void releaseResources() override {}
    void reset() override { engine.reset(); }
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "RETRODELAY RD-80"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 20.0; }
    juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter ("bypass"); }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- used by the editor (message thread) ----
    float value (const juce::String& id) const { return apvts.getRawParameterValue (id)->load(); }
    void setValue (const juce::String& id, float naturalValue);
    float delayMs() const;                       // effective time, including FINE and X2
    void setDelayMs (float ms);                  // used by TAP TEMPO
    void selectPreset (bool userBank, int slot); // slot 0..9
    bool storeToUser();
    bool importPreset (const juce::File&);
    bool exportPreset (const juce::File&);
    void toggleAB();
    bool isB() const { return abIndex == 1; }
    juce::String getPresetName() const;
    void setPresetName (const juce::String&);

    juce::AudioProcessorValueTreeState apvts;
    rd80::DelayEngine engine;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void timerCallback() override;               // follows host automation of BANK / SLOT
    Preset capture() const;
    void apply (const Preset&);
    int presetKey() const;

    PresetManager presets;
    juce::CriticalSection stateLock;             // never taken on the audio thread
    juce::String presetName;
    int loadedKey = 0, abIndex = 0;
    Preset abSnapshot[2];
    std::array<std::atomic<float>*, 23> raw {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RD80Processor)
};
