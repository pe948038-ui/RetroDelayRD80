#include "PresetManager.h"
#include <cmath>

const std::array<const char*, Preset::numValues> Preset::ids {
    "input", "mono", "pingpong", "range", "time", "fine", "x2", "rate", "depth", "wave",
    "modon", "feedback", "invert", "lowcut", "highcut", "hold", "mix", "output", "color" };

namespace
{
    Preset make (const char* name, float ms, float fb, float loCut, float hiCut, float mix,
                 float color, float rate = 0.8f, float depth = 0.0f, bool triangle = false,
                 bool pingPong = false, int range = 2, bool x2 = false, bool invert = false,
                 float output = 0.0f)
    {
        const float rangeMax = range == 0 ? 10.0f : range == 1 ? 100.0f : 1000.0f;
        const float time = (ms - 1.0f) / (rangeMax - 1.0f);
        return { name, { 0.0f, 0.0f, (float) pingPong, (float) range, time, 0.0f, (float) x2,
                         rate, depth, (float) triangle, depth > 0 ? 1.0f : 0.0f, fb, (float) invert,
                         loCut, hiCut, 0.0f, mix, output, color } };
    }
}

Preset PresetManager::factory (int slot)
{
    //           name                    ms    fb     lo     hi     mix   color rate  depth  tri    ping   rng x2    inv
    static const std::array<Preset, numSlots> bank {
        make ("80s TAPE SLAPBACK",      118, 0.18f, 100,  6500, 0.32f, 0.45f, 0.6f, 0.08f),
        make ("CHORUS RACK ECHO",       320, 0.35f, 150,  7000, 0.38f, 0.25f, 0.9f, 0.45f),
        make ("DUB DUBBING 1/4",        500, 0.72f, 220,  2800, 0.42f, 0.60f, 0.3f, 0.10f),
        make ("STEREO PING-PONG 80s",   375, 0.50f, 120,  8000, 0.40f, 0.20f, 0.5f, 0.0f, false, true),
        make ("DARK CAVERN HOLD",       850, 0.80f,  90,  1900, 0.45f, 0.40f, 0.2f, 0.20f),
        make ("DOUBLER THICKENER",       28, 0.00f,  80, 12000, 0.45f, 0.15f, 1.2f, 0.30f, true, false, 1),
        make ("ANALOG WARMTH 450ms",    450, 0.42f,  80,  3800, 0.35f, 0.70f, 0.4f, 0.06f),
        make ("FAST METALLIC RING",       6, 0.92f, 300, 14000, 0.40f, 0.10f, 0.2f, 0.0f, false, false, 0, false, true),
        make ("AMBIENT SWELL",          700, 0.68f, 200,  5000, 0.55f, 0.30f, 0.35f, 0.35f, false, true, 2, true),
        make ("SELF-OSC EDGE",          260, 1.04f, 180,  4200, 0.35f, 0.65f, 0.25f, 0.05f, false, false, 2, false, false, -3.0f) };
    return bank[(size_t) juce::jlimit (0, numSlots - 1, slot)];
}

PresetManager::PresetManager() { load(); }

juce::File PresetManager::userBankFile()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
        .getChildFile ("PetizoOrejudo").getChildFile ("RetroDelayRD80").getChildFile ("UserPresets.xml");
}

std::unique_ptr<juce::XmlElement> PresetManager::toXml (const Preset& p)
{
    auto xml = std::make_unique<juce::XmlElement> ("RD80Preset");
    xml->setAttribute ("version", 1);
    xml->setAttribute ("name", p.name);
    for (int i = 0; i < Preset::numValues; ++i)
    {
        auto* child = xml->createNewChildElement ("Param");
        child->setAttribute ("id", Preset::ids[(size_t) i]);
        child->setAttribute ("value", (double) p.values[(size_t) i]);
    }
    return xml;
}

bool PresetManager::fromXml (const juce::XmlElement& xml, Preset& out)
{
    if (! xml.hasTagName ("RD80Preset")) return false;
    Preset p = factory (0);                                   // missing parameters keep defaults
    p.name = xml.getStringAttribute ("name", "UNTITLED").substring (0, 24);
    for (auto* child : xml.getChildWithTagNameIterator ("Param"))
        for (int i = 0; i < Preset::numValues; ++i)
            if (child->getStringAttribute ("id") == Preset::ids[(size_t) i])
            {
                const auto v = (float) child->getDoubleAttribute ("value", p.values[(size_t) i]);
                if (std::isfinite (v)) p.values[(size_t) i] = v;   // ranges are enforced by APVTS
            }
    out = p;
    return true;
}

void PresetManager::load()
{
    for (int i = 0; i < numSlots; ++i)
    {
        userBank[(size_t) i] = factory (0);
        userBank[(size_t) i].name = "USER " + juce::String (i + 1);
    }
    if (auto xml = juce::parseXML (userBankFile()))
        for (auto* child : xml->getChildWithTagNameIterator ("RD80Preset"))
        {
            const int slot = child->getIntAttribute ("slot", 0) - 1;
            if (slot >= 0 && slot < numSlots)
                fromXml (*child, userBank[(size_t) slot]);
        }
}

Preset PresetManager::user (int slot)
{
    load();
    return userBank[(size_t) juce::jlimit (0, numSlots - 1, slot)];
}

bool PresetManager::storeUser (int slot, const Preset& preset)
{
    load();
    slot = juce::jlimit (0, numSlots - 1, slot);
    userBank[(size_t) slot] = preset;

    juce::XmlElement root ("RD80UserBank");
    for (int i = 0; i < numSlots; ++i)
    {
        auto child = toXml (userBank[(size_t) i]);
        child->setAttribute ("slot", i + 1);
        root.addChildElement (child.release());
    }
    const auto file = userBankFile();
    return file.getParentDirectory().createDirectory().wasOk() && root.writeTo (file);
}

bool PresetManager::exportFile (const juce::File& file, const Preset& p) { return toXml (p)->writeTo (file); }

bool PresetManager::importFile (const juce::File& file, Preset& out)
{
    if (file.getSize() > 1024 * 1024) return false;
    auto xml = juce::parseXML (file);
    return xml != nullptr && fromXml (*xml, out);
}
