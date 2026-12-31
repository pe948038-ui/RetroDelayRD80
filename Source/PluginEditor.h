#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include "PluginProcessor.h"

class RD80LookAndFeel : public juce::LookAndFeel_V4
{
public:
    RD80LookAndFeel();
    static juce::Font font (float height, bool bold = true);
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return font (13.0f); }
};

// Chrome bat-handle toggle. "up" can represent either the on or the off state.
class LeverSwitch : public juce::Button
{
public:
    LeverSwitch() : juce::Button (juce::String()) { setClickingTogglesState (true); }
    bool upWhenOn = true;
    std::function<void()> onRightClick;
    void paintButton (juce::Graphics&, bool, bool) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
};

// Square rack push button; lights up when toggled on.
class CapButton : public juce::Button
{
public:
    CapButton() : juce::Button (juce::String()) {}
    bool releaseAfterLongPress = false, dimmed = false;
    juce::String text;
    void paintButton (juce::Graphics&, bool, bool) override;
    void mouseUp (const juce::MouseEvent&) override;
};

class RD80Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit RD80Editor (RD80Processor&);
    ~RD80Editor() override;
    void resized() override;

private:
    struct Canvas : juce::Component
    {
        explicit Canvas (RD80Editor& e) : owner (e) {}
        void paint (juce::Graphics& g) override { owner.paintCanvas (g); }
        RD80Editor& owner;
    };

    void timerCallback() override;
    void paintCanvas (juce::Graphics&);
    void renderBackground();
    void tap();
    void chooseImport();
    void chooseExport();
    void showSaveMenu();
    void store();
    void flash (const juce::String&);

    RD80Processor& proc;
    RD80LookAndFeel lnf;
    Canvas canvas { *this };
    juce::TooltipWindow tooltips { this };
    juce::Image background;

    juce::Slider inputKnob, rangeKnob, timeKnob, fineKnob, rateKnob, depthKnob, feedbackKnob,
                 lowKnob, highKnob, mixKnob, outputKnob, colorKnob;
    LeverSwitch monoSw, x2Sw, waveSw, modSw, powerSw;
    CapButton tapBtn, invertBtn, holdBtn, bypassBtn, storeBtn, loadBtn, bankBtn, editBtn;
    std::array<CapButton, 10> memory;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" }, topBankBtn, saveBtn { "SAVE" },
                     topLoadBtn { "LOAD" }, abBtn { "A/B" };
    juce::Label topName, lcdName;

    juce::OwnedArray<juce::SliderParameterAttachment> sliderLinks;
    juce::OwnedArray<juce::ButtonParameterAttachment> buttonLinks;
    std::unique_ptr<juce::FileChooser> chooser;

    float level[2] { -60, -60 }, hold[2] { -60, -60 };
    juce::uint32 holdUntil[2] {}, clipUntil[2] {}, overloadUntil = 0, flashUntil = 0;
    juce::String flashText;
    juce::Array<double> taps;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RD80Editor)
};
