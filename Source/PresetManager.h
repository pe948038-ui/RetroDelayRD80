#pragma once
#include <juce_core/juce_core.h>
#include <array>

struct Preset
{
    static constexpr int numValues = 19;
    static const std::array<const char*, numValues> ids;   // APVTS parameter IDs stored in a preset

    juce::String name;
    std::array<float, numValues> values {};                // natural (un-normalised) values
};

class PresetManager
{
public:
    static constexpr int numSlots = 10;

    PresetManager();

    static Preset factory (int slot);                      // slot 0..9
    Preset user (int slot);                                // re-reads disk (other instances may have saved)
    bool storeUser (int slot, const Preset&);

    static bool exportFile (const juce::File&, const Preset&);
    static bool importFile (const juce::File&, Preset&);
    static juce::File userBankFile();

private:
    static std::unique_ptr<juce::XmlElement> toXml (const Preset&);
    static bool fromXml (const juce::XmlElement&, Preset&);
    void load();
    std::array<Preset, numSlots> userBank;
};
