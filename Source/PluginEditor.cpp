#include "PluginEditor.h"

using namespace juce;

namespace
{
    // All coordinates are pixels in the reference mockup (1344 x 756), cropped to the unit.
    constexpr int cropX = 52, cropY = 88, baseW = 1238, baseH = 580;
    const Colour ink { 0xffd8d8d4 }, red { 0xffff3b30 }, amber { 0xffffb43a }, green { 0xff55e06a };
    const float meterDb[9] { 3, 2, 0, -3, -6, -12, -18, -24, -30 };

    void led (Graphics& g, float x, float y, Colour c, bool lit, float r = 4.5f)
    {
        if (lit) { g.setColour (c.withAlpha (0.25f)); g.fillEllipse (x - r * 2, y - r * 2, r * 4, r * 4); }
        g.setColour (lit ? c : c.withMultipliedBrightness (0.28f));
        g.fillEllipse (x - r, y - r, r * 2, r * 2);
        g.setColour (Colours::black.withAlpha (0.7f));
        g.drawEllipse (x - r, y - r, r * 2, r * 2, 1.0f);
    }

    void text (Graphics& g, const String& s, int cx, int cy, float h = 13.0f, int w = 130)
    {
        g.setFont (RD80LookAndFeel::font (h));
        g.drawText (s, cx - w / 2, cy - 9, w, 18, Justification::centred, false);
    }

    void screw (Graphics& g, float x, float y)
    {
        g.setGradientFill (ColourGradient (Colour (0xff8b8d90), x - 6, y - 6, Colour (0xff1b1c1e), x + 7, y + 7, false));
        g.fillEllipse (x - 9, y - 9, 18, 18);
        g.setColour (Colour (0xff101012));
        g.drawLine (x - 4, y - 4, x + 4, y + 4, 2.0f);
        g.drawLine (x - 4, y + 4, x + 4, y - 4, 2.0f);
    }

    void brushed (Graphics& g, Rectangle<float> r, Colour base, float radius, Random& rng)
    {
        g.setGradientFill (ColourGradient (base.brighter (0.12f), 0, r.getY(), base.darker (0.25f), 0, r.getBottom(), false));
        g.fillRoundedRectangle (r, radius);
        Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (r.reduced (1.0f).toNearestInt());
        for (int i = 0; i < (int) (r.getHeight() * 7); ++i)     // horizontal brush strokes
        {
            const float y = r.getY() + rng.nextFloat() * r.getHeight();
            const float x = r.getX() + rng.nextFloat() * r.getWidth() - 100.0f;
            g.setColour ((rng.nextBool() ? Colours::white : Colours::black).withAlpha (rng.nextFloat() * 0.07f));
            g.fillRect (x, y, 40.0f + rng.nextFloat() * 300.0f, 0.6f);
        }
        for (int i = 0; i < 90; ++i)                            // edge wear
        {
            g.setColour (Colours::white.withAlpha (rng.nextFloat() * 0.18f));
            const float y = rng.nextBool() ? r.getY() + 1.5f : r.getBottom() - 2.5f;
            g.fillRect (r.getX() + rng.nextFloat() * r.getWidth(), y, 1.0f + rng.nextFloat() * 9.0f, 0.8f);
        }
        g.setColour (Colours::white.withAlpha (0.12f));
        g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
    }

    // Seven-segment digit; bits are segments a..g.
    void digit (Graphics& g, int value, float x, float y)
    {
        static const int map[10] { 0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f };
        const Rectangle<float> seg[7] { { 4, 0, 14, 4 }, { 18, 3, 4, 15 }, { 18, 21, 4, 15 }, { 4, 35, 14, 4 },
                                        { 0, 21, 4, 15 }, { 0, 3, 4, 15 }, { 4, 17.5f, 14, 4 } };
        for (int i = 0; i < 7; ++i)
        {
            const bool lit = value >= 0 && (map[value] >> i & 1) != 0;
            g.setColour (lit ? red : red.withAlpha (0.09f));
            g.fillRoundedRectangle (seg[i].translated (x, y), 1.5f);
        }
    }
}

//==============================================================================
RD80LookAndFeel::RD80LookAndFeel()
{
    setColour (TextButton::textColourOffId, ink);
    setColour (TextButton::textColourOnId, amber);
    setColour (PopupMenu::backgroundColourId, Colour (0xff26282b));
    setColour (TooltipWindow::backgroundColourId, Colour (0xff1a1b1d));
}

Font RD80LookAndFeel::font (float height, bool bold)
{
    return Font (FontOptions (height, bold ? Font::bold : Font::plain));
}

void RD80LookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                        float a0, float a1, Slider& s)
{
    const auto c = Rectangle<int> (x, y, w, h).toFloat().getCentre();
    const float r = (float) jmin (w, h) * 0.39f, angle = a0 + pos * (a1 - a0);
    const bool dark = (bool) s.getProperties()["dark"];

    g.setColour (Colours::black.withAlpha (0.5f));
    g.fillEllipse (c.x - r, c.y - r + 4, r * 2, r * 2);                  // drop shadow
    g.setGradientFill (ColourGradient (Colour (0xff55575b), c.x, c.y - r, Colour (0xff0e0f10), c.x, c.y + r, false));
    g.fillEllipse (c.x - r, c.y - r, r * 2, r * 2);

    const float cap = r * 0.74f;
    g.setGradientFill (ColourGradient (dark ? Colour (0xff3a3b3e) : Colour (0xfff1f1ee), c.x - cap, c.y - cap,
                                       dark ? Colour (0xff121214) : Colour (0xff6f7175), c.x + cap, c.y + cap, false));
    g.fillEllipse (c.x - cap, c.y - cap, cap * 2, cap * 2);

    Path pointer;
    pointer.addRoundedRectangle (-1.6f, -r + 1.0f, 3.2f, r * 0.65f, 1.0f);
    g.setColour (dark ? Colours::white : Colour (0xff161616));
    if (! dark) { g.setColour (Colours::white); g.fillPath (pointer, AffineTransform::rotation (angle).translated (c));
                  g.setColour (Colour (0xff161616));
                  g.drawLine ({ c.getPointOnCircumference (cap * 0.25f, angle), c.getPointOnCircumference (cap, angle) }, 2.2f); }
    else g.fillPath (pointer, AffineTransform::rotation (angle).translated (c));
}

void RD80LookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (Colour (down ? 0xff1b1c1f : over ? 0xff3b3e42 : 0xff303236));
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (Colour (0xff0d0e0f));
    g.drawRoundedRectangle (r, 4.0f, 1.2f);
}

//==============================================================================
void LeverSwitch::paintButton (Graphics& g, bool, bool)
{
    const auto c = getLocalBounds().toFloat().getCentre();
    g.setColour (Colour (0xff77797c));
    g.fillEllipse (c.x - 13, c.y - 13, 26, 26);
    g.setColour (Colour (0xff1c1d1f));
    g.fillEllipse (c.x - 9, c.y - 9, 18, 18);
    const float dy = getToggleState() == upWhenOn ? -12.0f : 12.0f;
    g.setGradientFill (ColourGradient (Colours::white, c.x - 5, c.y + dy - 5, Colour (0xff65676b), c.x + 5, c.y + dy + 5, false));
    g.drawLine (c.x, c.y, c.x, c.y + dy, 7.0f);
    g.fillEllipse (c.x - 6, c.y + dy - 6, 12, 12);
}

void LeverSwitch::mouseDown (const MouseEvent& e)
{
    if (e.mods.isPopupMenu()) { if (onRightClick) onRightClick(); return; }
    Button::mouseDown (e);
}

void LeverSwitch::mouseUp (const MouseEvent& e)
{
    if (! e.mods.isPopupMenu()) Button::mouseUp (e);
}

void CapButton::paintButton (Graphics& g, bool, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (Colour (0xff0c0c0d));
    g.fillRoundedRectangle (r, 3.0f);
    r = r.reduced (2.5f).translated (0, down ? 1.0f : 0.0f);
    const bool lit = getToggleState() && ! dimmed;
    const Colour top = lit ? Colour (0xfffff1c9) : Colour (0xffc9c8c0), bottom = lit ? Colour (0xffffb64d) : Colour (0xff85847e);
    g.setGradientFill (ColourGradient (top, 0, r.getY(), bottom, 0, r.getBottom(), false));
    g.fillRoundedRectangle (r, 2.0f);
    if (dimmed) { g.setColour (Colours::black.withAlpha (0.45f)); g.fillRoundedRectangle (r, 2.0f); }
    g.setColour (Colour (0xff1a1a1a));
    g.setFont (RD80LookAndFeel::font (15.0f));
    g.drawText (text, r, Justification::centred, false);
}

void CapButton::mouseUp (const MouseEvent& e)
{
    const bool longPress = releaseAfterLongPress && e.getLengthOfMousePress() > 450;
    Button::mouseUp (e);
    if (longPress) setToggleState (false, sendNotificationSync);   // momentary behaviour
}

//==============================================================================
RD80Editor::RD80Editor (RD80Processor& p) : AudioProcessorEditor (p), proc (p)
{
    canvas.setLookAndFeel (&lnf);
    tooltips.setLookAndFeel (&lnf);
    addAndMakeVisible (canvas);
    renderBackground();

    auto param = [this] (const char* id) -> RangedAudioParameter& { return *proc.apvts.getParameter (id); };
    auto knob = [&] (Slider& s, const char* id, int cx, int cy, std::function<String (double)> show)
    {
        s.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (Slider::NoTextBox, true, 0, 0);
        s.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
        s.setBounds (cx - 36, cy - 36, 72, 72);
        canvas.addAndMakeVisible (s);
        sliderLinks.add (new SliderParameterAttachment (param (id), s));
        s.textFromValueFunction = std::move (show);
        s.setPopupDisplayEnabled (true, false, this);
    };
    auto percent = [] (double v) { return String (roundToInt (v * 100)) + " %"; };
    auto hz = [] (double v) { return (v < 20 ? String (v, 2) : String (roundToInt (v))) + " Hz"; };
    auto db = [] (double v) { return v <= -59.9 ? String ("-inf dB") : String (v, 1) + " dB"; };

    knob (inputKnob, "input", 196, 303, db);
    knob (timeKnob, "time", 410, 378, [this] (double) { return String (proc.delayMs(), 1) + " ms"; });
    knob (fineKnob, "fine", 507, 378, [this] (double) { return String (proc.delayMs(), 1) + " ms"; });
    knob (rateKnob, "rate", 623, 303, hz);
    knob (depthKnob, "depth", 720, 303, percent);
    knob (feedbackKnob, "feedback", 837, 303, percent);
    knob (lowKnob, "lowcut", 837, 410, hz);
    knob (highKnob, "highcut", 933, 410, hz);
    knob (mixKnob, "mix", 1048, 303, percent);
    knob (outputKnob, "output", 1147, 303, db);
    knob (colorKnob, "color", 1147, 484, percent);
    rangeKnob.getProperties().set ("dark", true);
    knob (rangeKnob, "range", 293, 494, [] (double v) { return String (v < 0.5 ? "10 ms" : v < 1.5 ? "100 ms" : "1000 ms"); });
    rangeKnob.setRotaryParameters (MathConstants<float>::pi * 1.75f, MathConstants<float>::pi * 2.25f, true);

    auto lever = [&] (LeverSwitch& s, const char* id, int cx, int cy, bool upWhenOn)
    {
        s.upWhenOn = upWhenOn;
        s.setBounds (cx - 18, cy - 22, 36, 44);
        canvas.addAndMakeVisible (s);
        buttonLinks.add (new ButtonParameterAttachment (param (id), s));
    };
    lever (monoSw, "mono", 196, 488, true);
    lever (x2Sw, "x2", 507, 488, true);
    lever (waveSw, "wave", 623, 488, false);       // up = sine
    lever (modSw, "modon", 720, 488, true);
    lever (powerSw, "power", 172, 617, true);
    monoSw.setTooltip ("Mono / stereo. Right-click for ping-pong.");
    monoSw.onRightClick = [this] { proc.setValue ("pingpong", proc.value ("pingpong") > 0.5f ? 0.0f : 1.0f); };

    auto cap = [&] (CapButton& b, int x, int y, int w, int h)
    {
        b.setBounds (x, y, w, h);
        canvas.addAndMakeVisible (b);
    };
    cap (tapBtn, 389, 474, 43, 29);
    cap (invertBtn, 912, 291, 43, 29);
    cap (holdBtn, 864, 490, 43, 29);
    cap (bypassBtn, 1029, 474, 43, 29);
    for (auto* b : { &invertBtn, &holdBtn, &bypassBtn }) b->setClickingTogglesState (true);
    holdBtn.releaseAfterLongPress = true;
    buttonLinks.add (new ButtonParameterAttachment (param ("invert"), invertBtn));
    buttonLinks.add (new ButtonParameterAttachment (param ("hold"), holdBtn));
    buttonLinks.add (new ButtonParameterAttachment (param ("bypass"), bypassBtn));
    tapBtn.setTriggeredOnMouseDown (true);
    tapBtn.onClick = [this] { tap(); };

    for (int i = 0; i < 10; ++i)
    {
        cap (memory[(size_t) i], 237 + i * 42, 605, 33, 33);
        memory[(size_t) i].text = String (i + 1);
        memory[(size_t) i].onClick = [this, i] { proc.selectPreset (proc.value ("bank") > 0.5f, i); };
    }
    cap (storeBtn, 921, 605, 43, 29);
    cap (loadBtn, 984, 605, 43, 29);
    cap (bankBtn, 1055, 605, 43, 29);
    cap (editBtn, 1127, 605, 43, 29);

    auto toggleBank = [this] { proc.selectPreset (proc.value ("bank") < 0.5f, roundToInt (proc.value ("slot")) - 1); };
    auto step = [this] (int d)
    {
        const int i = (roundToInt (proc.value ("slot")) - 1 + d + 10) % 10;
        proc.selectPreset (proc.value ("bank") > 0.5f, i);
    };
    bankBtn.onClick = toggleBank;
    topBankBtn.onClick = toggleBank;
    prevBtn.onClick = [step] { step (-1); };
    nextBtn.onClick = [step] { step (1); };
    storeBtn.onClick = [this] { store(); };
    saveBtn.onClick = [this] { showSaveMenu(); };
    loadBtn.onClick = [this] { chooseImport(); };
    topLoadBtn.onClick = [this] { chooseImport(); };
    editBtn.onClick = [this] { lcdName.setText (proc.getPresetName(), dontSendNotification); lcdName.showEditor(); };
    abBtn.onClick = [this] { proc.toggleAB(); };

    const std::pair<TextButton*, Rectangle<int>> top[] {
        { &prevBtn, { 445, 138, 31, 34 } }, { &nextBtn, { 477, 138, 31, 34 } }, { &topBankBtn, { 522, 138, 122, 34 } },
        { &saveBtn, { 651, 138, 49, 34 } }, { &topLoadBtn, { 708, 138, 51, 34 } }, { &abBtn, { 1171, 138, 41, 34 } } };
    for (auto& t : top) { t.first->setBounds (t.second); canvas.addAndMakeVisible (*t.first); }

    topName.setBounds (134, 138, 308, 34);
    topName.setFont (RD80LookAndFeel::font (16.0f));
    topName.setColour (Label::textColourId, ink);
    lcdName.setBounds (688, 601, 198, 35);
    lcdName.setFont (Font (FontOptions (Font::getDefaultMonospacedFontName(), 18.0f, Font::bold)));
    lcdName.setColour (Label::textColourId, red);
    lcdName.setColour (Label::textWhenEditingColourId, red);
    lcdName.setColour (TextEditor::backgroundColourId, Colour (0xff200607));
    lcdName.setJustificationType (Justification::centred);
    lcdName.setEditable (false, true, false);      // double-click also renames
    lcdName.onTextChange = [this] { proc.setPresetName (lcdName.getText()); };
    lcdName.onEditorShow = [this]
    {
        if (auto* ed = lcdName.getCurrentTextEditor())
        {
            ed->setText (proc.getPresetName(), false);
            ed->setInputRestrictions (24);
            ed->selectAll();
        }
    };
    canvas.addAndMakeVisible (topName);
    canvas.addAndMakeVisible (lcdName);

    for (auto& pk : proc.engine.peaks) pk.exchange (0.0f);   // discard stale peaks

    setResizable (true, true);
    setResizeLimits (baseW * 7 / 10, baseH * 7 / 10, baseW * 2, baseH * 2);
    getConstrainer()->setFixedAspectRatio ((double) baseW / baseH);
    setSize (baseW, baseH);
    startTimerHz (30);
    timerCallback();
}

RD80Editor::~RD80Editor()
{
    stopTimer();
    canvas.setLookAndFeel (nullptr);
    tooltips.setLookAndFeel (nullptr);
}

void RD80Editor::resized()
{
    canvas.setBounds (0, 0, 1344, 756);
    canvas.setTransform (AffineTransform::translation (-cropX, -cropY).scaled ((float) getWidth() / baseW));
}

//==============================================================================
void RD80Editor::renderBackground()
{
    background = Image (Image::RGB, 1344 * 2, 756 * 2, true);
    Graphics g (background);
    g.addTransform (AffineTransform::scale (2.0f));
    g.fillAll (Colour (0xff17191c));
    Random rng (80);

    brushed (g, { 118, 90, 1108, 98 }, Colour (0xff303337), 6, rng);        // header
    g.setColour (Colours::black.withAlpha (0.6f));
    g.fillRect (119, 122, 1106, 2);
    g.fillRoundedRectangle (132, 138, 312, 34, 4);
    g.setColour (ink);
    g.setFont (RD80LookAndFeel::font (15.0f));
    g.drawText ("VST3  |  RETRODELAY RD-80  |  ANALOG RACK DELAY", 132, 96, 600, 20, Justification::centredLeft);

    brushed (g, { 54, 188, 66, 479 }, Colour (0xff35373a), 6, rng);         // rack ears
    brushed (g, { 1224, 188, 66, 479 }, Colour (0xff35373a), 6, rng);
    for (float x : { 77.0f, 1267.0f })
        for (float y : { 208.0f, 648.0f })
        {
            g.setColour (Colour (0xff0a0a0b));
            g.fillRoundedRectangle (x - 16, y - 11, 32, 22, 11);
            g.setColour (Colour (0xff77797c));
            g.drawRoundedRectangle (x - 16, y - 11, 32, 22, 11, 1.5f);
        }
    for (float x : { 68.0f, 1244.0f })                                      // side handles
    {
        g.setColour (Colour (0xff0c0d0e));
        g.fillRoundedRectangle (x + 3, 283, 28, 298, 12);
        g.setGradientFill (ColourGradient (Colour (0xff5b5e62), x, 0, Colour (0xff17181a), x + 26, 0, false));
        g.fillRoundedRectangle (x, 278, 26, 298, 12);
    }

    brushed (g, { 118, 188, 1108, 365 }, Colour (0xff292b2e), 3, rng);      // faceplate
    brushed (g, { 118, 553, 1108, 114 }, Colour (0xff25272a), 3, rng);      // bottom strip
    for (auto s : { Point<float> (141, 214), Point<float> (1202, 214), Point<float> (141, 578),
                    Point<float> (141, 642), Point<float> (1202, 578), Point<float> (1202, 642) })
        screw (g, s.x, s.y);

    g.setColour (Colours::white.withAlpha (0.16f));
    for (int x : { 352, 565, 778, 992 }) g.fillRect (x, 217, 1, 312);

    g.setColour (ink);
    const std::pair<const char*, int> titles[] { { "INPUT & METERING", 244 }, { "DELAY TIME", 458 },
        { "MODULATION", 671 }, { "FEEDBACK & FILTER", 885 }, { "MIX & OUTPUT", 1098 } };
    for (auto& t : titles) text (g, t.first, t.second, 225, 16.0f, 200);

    struct L { const char* s; int x, y; };
    const L labels[] { { "INPUT LEVEL", 196, 257 }, { "CLIP", 292, 257 }, { "OVERLOAD", 196, 375 },
        { "MONO", 196, 461 }, { "RANGE", 293, 440 }, { "DELAY TIME", 410, 331 }, { "FINE", 507, 331 },
        { "TAP TEMPO", 410, 444 }, { "X2", 507, 461 }, { "MULTIPLIER", 507, 515 }, { "RATE", 623, 257 },
        { "DEPTH", 720, 257 }, { "WAVEFORM", 623, 444 }, { "SINE", 623, 460 }, { "TRIANGLE", 623, 515 },
        { "MOD", 720, 461 }, { "ON/OFF", 720, 515 }, { "FEEDBACK", 837, 257 }, { "PHASE", 933, 264 },
        { "INVERT", 933, 278 }, { "LOW CUT", 837, 364 }, { "HIGH CUT", 933, 364 }, { "HOLD", 885, 477 },
        { "MIX (DRY/WET)", 1048, 257 }, { "OUTPUT LEVEL", 1147, 257 }, { "BYPASS", 1050, 461 },
        { "ANALOG COLOR", 1147, 437 }, { "POWER", 191, 578 }, { "PRESET MEMORY", 443, 574 }, { "PRESET", 786, 587 },
        { "STORE /", 942, 581 }, { "SAVE", 942, 594 }, { "LOAD", 1005, 594 }, { "BANK:", 1077, 581 },
        { "EDIT", 1149, 581 }, { "NAME", 1149, 594 } };
    for (auto& l : labels) text (g, l.s, l.x, l.y);
    text (g, "FACTORY / USER", 1074, 594, 11.0f);

    const L ends[] { { "-inf", 174, 341 }, { "+10", 221, 341 }, { "10ms", 262, 466 }, { "100ms", 293, 456 },
        { "1000ms", 330, 466 }, { "0.1", 601, 341 }, { "15 Hz", 649, 341 }, { "0", 699, 341 }, { "MAX", 747, 341 },
        { "0", 815, 341 }, { "110%", 862, 341 }, { "20Hz", 813, 448 }, { "MAX", 863, 448 }, { "WARM", 903, 448 },
        { "TAPE", 961, 448 }, { "MIN", 1025, 341 }, { "MAX", 1076, 341 }, { "-6", 1124, 341 }, { "+10", 1174, 341 },
        { "DRIVE", 1118, 522 }, { "MAX", 1174, 522 } };
    for (auto& l : ends) text (g, l.s, l.x, l.y, 11.0f, 50);
    for (int i = 0; i < 9; ++i) text (g, (meterDb[i] > 0 ? "+" : "") + String ((int) meterDb[i]), 292, 278 + roundToInt (i * 15.4f), 11.0f, 26);

    for (auto c : { Point<float> (196, 303), Point<float> (410, 378), Point<float> (507, 378), Point<float> (623, 303),
                    Point<float> (720, 303), Point<float> (837, 303), Point<float> (837, 410), Point<float> (933, 410),
                    Point<float> (1048, 303), Point<float> (1147, 303), Point<float> (1147, 484) })
        for (int i = 0; i <= 8; ++i)                                        // scale ticks
        {
            const float a = MathConstants<float>::pi * (1.25f + 1.5f * (float) i / 8.0f);
            g.drawLine ({ c.getPointOnCircumference (31, a), c.getPointOnCircumference (36, a) }, 1.3f);
        }

    g.fillRect (237, 574, 140, 1); g.fillRect (509, 574, 140, 1);           // memory bracket
    g.fillRect (237, 574, 1, 9);   g.fillRect (648, 574, 1, 9);
    g.setColour (Colour (0xff0b0b0c));
    g.fillRoundedRectangle (154, 593, 38, 54, 4);                           // power bezel
    g.setColour (Colour (0xff190506));
    g.fillRoundedRectangle (377, 255, 163, 55, 4);                          // time display
    g.fillRoundedRectangle (684, 600, 204, 37, 4);                          // name display
}

void RD80Editor::paintCanvas (Graphics& g)
{
    g.drawImageTransformed (background, AffineTransform::scale (0.5f));
    const bool on = proc.value ("power") > 0.5f;
    const auto now = Time::getMillisecondCounter();

    for (int i = 0; i < 9; ++i)
        for (int ch = 0; ch < 2; ++ch)
        {
            const Colour c = i < 2 ? red : i < 4 ? amber : green;
            const bool isPeak = hold[ch] >= meterDb[i] && (i == 0 || hold[ch] < meterDb[i - 1]);
            led (g, ch == 0 ? 273.0f : 312.0f, 278.0f + 15.4f * (float) i, c, on && (level[ch] >= meterDb[i] || isPeak));
        }
    led (g, 320, 257, red, on && (now < clipUntil[0] || now < clipUntil[1]));
    led (g, 196, 393, red, on && now < overloadUntil, 5.5f);

    const float ms = proc.delayMs();
    const bool blink = std::fmod (Time::getMillisecondCounterHiRes(), jmax (100.0, (double) ms)) < 70.0;
    led (g, 410, 461, amber, on && blink);
    led (g, 533, 488, amber, on && proc.value ("x2") > 0.5f);
    led (g, 746, 488, red, on && proc.value ("modon") > 0.5f);
    led (g, 955, 305, amber, on && proc.value ("invert") > 0.5f, 3.5f);
    led (g, 916, 504, red, on && proc.value ("hold") > 0.5f);

    g.setColour (ink);
    text (g, proc.value ("pingpong") > 0.5f ? "PING-PONG" : "STEREO", 196, 515);

    // Delay time: four digits, one decimal below 100 ms.
    const bool decimal = ms < 99.95f;
    const int shown = roundToInt (decimal ? ms * 10.0f : ms);
    for (int i = 0, divisor = 1000; i < 4; ++i, divisor /= 10)
    {
        const bool blank = ! on || (shown < divisor && ! (decimal && i >= 2) && i < 3);
        digit (g, blank ? -1 : (shown / divisor) % 10, 387.0f + (float) i * 30.0f, 263.0f);
    }
    g.setColour (red.withAlpha (on && decimal ? 1.0f : 0.1f));
    g.fillEllipse (470.5f, 298, 4, 4);
    g.setColour (red.withAlpha (on ? 1.0f : 0.15f));
    g.setFont (RD80LookAndFeel::font (15.0f));
    g.drawText ("ms", 509, 284, 28, 18, Justification::centredLeft);

    const int slot = roundToInt (proc.value ("slot")) - 1;
    for (int i = 0; i < 10; ++i) led (g, 253.5f + 42.0f * (float) i, 592, red, on && i == slot);
}

void RD80Editor::timerCallback()
{
    const auto now = Time::getMillisecondCounter();
    for (int ch = 0; ch < 2; ++ch)
    {
        const float peak = proc.engine.peaks[(size_t) ch].exchange (0.0f);
        const float db = Decibels::gainToDecibels (peak, -100.0f) + 6.0f;    // meter 0 = -6 dBFS
        level[ch] = jmax (db, level[ch] - 1.5f);
        if (db >= hold[ch] || now > holdUntil[ch]) { hold[ch] = db; holdUntil[ch] = now + 1500; }
        if (peak >= 0.999f) clipUntil[ch] = now + 1000;                      // 0 dBFS
        if (peak >= 1.41f)  overloadUntil = now + 2500;                      // +3 dBFS
    }

    const bool on = proc.value ("power") > 0.5f;
    const bool user = proc.value ("bank") > 0.5f;
    const int slot = roundToInt (proc.value ("slot")) - 1;
    const String name = proc.getPresetName();

    topName.setText ("PRESET " + String (slot + 1).paddedLeft ('0', 2) + ": " + name, dontSendNotification);
    if (! lcdName.isBeingEdited())
        lcdName.setText (! on ? String() : now < flashUntil ? flashText : name, dontSendNotification);
    topBankBtn.setButtonText (user ? "BANK: USER 1-10" : "BANK: FACTORY");
    bankBtn.text = user ? "U" : "F";
    abBtn.setButtonText (proc.isB() ? "a/B" : "A/b");

    for (int i = 0; i < 10; ++i) memory[(size_t) i].setToggleState (i == slot, dontSendNotification);
    for (auto* b : { &tapBtn, &invertBtn, &holdBtn, &bypassBtn, &storeBtn, &loadBtn, &bankBtn, &editBtn })
    { b->dimmed = ! on; b->repaint(); }
    for (auto& b : memory) { b.dimmed = ! on; b.repaint(); }

    // Repaint only the areas that change.
    for (auto r : { Rectangle<int> (260, 245, 70, 165), Rectangle<int> (180, 378, 32, 30), Rectangle<int> (130, 505, 135, 20),
                    Rectangle<int> (375, 250, 170, 65), Rectangle<int> (398, 450, 24, 22), Rectangle<int> (522, 476, 24, 24),
                    Rectangle<int> (735, 476, 24, 24), Rectangle<int> (945, 295, 20, 20), Rectangle<int> (904, 492, 24, 24),
                    Rectangle<int> (240, 582, 410, 20) })
        canvas.repaint (r);
}

//==============================================================================
void RD80Editor::tap()
{
    const double now = Time::getMillisecondCounterHiRes();
    if (! taps.isEmpty() && now - taps.getLast() > 2500.0) taps.clear();
    taps.add (now);
    if (taps.size() > 5) taps.remove (0);
    if (taps.size() > 1)
        proc.setDelayMs ((float) ((taps.getLast() - taps.getFirst()) / (taps.size() - 1)));
}

void RD80Editor::flash (const String& message)
{
    flashText = message;
    flashUntil = Time::getMillisecondCounter() + 1500;
}

void RD80Editor::store()
{
    const String slot (roundToInt (proc.value ("slot")));
    flash (proc.storeToUser() ? "STORED USER " + slot : String ("SAVE FAILED"));
}

void RD80Editor::showSaveMenu()
{
    PopupMenu m;
    m.setLookAndFeel (&lnf);
    m.addItem (1, "Store in User slot " + String (roundToInt (proc.value ("slot"))));
    m.addItem (2, "Export .rd80preset file...");
    Component::SafePointer<RD80Editor> safe (this);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (saveBtn), [safe] (int choice)
    {
        if (safe == nullptr) return;
        if (choice == 1) safe->store();
        if (choice == 2) safe->chooseExport();
    });
}

void RD80Editor::chooseImport()
{
    chooser = std::make_unique<FileChooser> ("Load preset", File::getSpecialLocation (File::userDocumentsDirectory),
                                             "*.rd80preset;*.rd80;*.xml");
    Component::SafePointer<RD80Editor> safe (this);
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [safe] (const FileChooser& fc)
    {
        const auto file = fc.getResult();
        if (safe != nullptr && file != File() && ! safe->proc.importPreset (file))
            safe->flash ("LOAD FAILED");
    });
}

void RD80Editor::chooseExport()
{
    const auto name = File::createLegalFileName (proc.getPresetName()) + ".rd80preset";
    chooser = std::make_unique<FileChooser> ("Export preset",
        File::getSpecialLocation (File::userDocumentsDirectory).getChildFile (name), "*.rd80preset");
    Component::SafePointer<RD80Editor> safe (this);
    chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles
                          | FileBrowserComponent::warnAboutOverwriting, [safe] (const FileChooser& fc)
    {
        const auto file = fc.getResult();
        if (safe != nullptr && file != File())
            safe->flash (safe->proc.exportPreset (file.withFileExtension ("rd80preset")) ? "EXPORTED" : "SAVE FAILED");
    });
}
