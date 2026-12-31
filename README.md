# RETRODELAY RD-80

## Build (Windows 11 x64)
Needs Visual Studio 2026 with "Desktop development with C++", CMake 4.2 or newer, and Git.
The VS 2026 generator is **18** (17 is VS 2022).

    cmake -B build -G "Visual Studio 18 2026" -A x64
    cmake --build build --config Release --parallel

In the Standalone, unmute the input under Options (JUCE mutes it by default to avoid feedback).

Use a local JUCE with `-DJUCE_PATH=C:/dev/JUCE`. Outputs are in `build/RetroDelayRD80_artefacts/Release/`.
The VST3 is copied to `%LOCALAPPDATA%\Programs\Common\VST3` (disable with `-DRD80_COPY_AFTER_BUILD=OFF`).
JUCE 9.0.7 (a security release) is newer than the 9.0.6 requested; to use it, change `GIT_TAG`.
Check the JUCE licence terms before distributing.

## DSP test (no JUCE needed; Developer Command Prompt)
    cl /std:c++20 /EHsc /O2 /ITests\stub Tests\DspTest.cpp && DspTest.exe

## Behaviour notes
- Range sets the maximum: Delay Time runs from 1 ms to 10/100/1000 ms, Fine adds ±5 % of range, X2 doubles.
- Meter 0 = -6 dBFS. CLIP = 0 dBFS, OVERLOAD = +3 dBFS.
- HOLD: short click latches, press longer than 450 ms is momentary. The loop length is fixed while held.
- Right-click MONO/STEREO for ping-pong (the mockup has no separate switch).
- Double-click a knob to reset it.
- Preset name is saved in the plugin state (APVTS parameters cannot hold text). A/B is in memory only.
- A rename reaches the User bank file when you press STORE.
- BANK/SLOT automation is applied by a 30 Hz message-thread timer: not sample-accurate, and it may lag offline renders.
- The host draws the window's close/minimise buttons; the plugin has a resize corner.

## Cubase 15 Pro checklist (tick each)
- [ ] Plug-in Manager lists it under Delay; loads on mono and stereo tracks.
- [ ] Every knob: moves, shows its value, records and plays back automation.
- [ ] Meters follow input; CLIP and OVERLOAD light on hot signals.
- [ ] MONO, ping-pong, RANGE, X2, WAVEFORM, MOD: audible change and correct LED/position.
- [ ] TAP sets time, stays within RANGE, LED blinks in tempo.
- [ ] PHASE INVERT, HOLD (both gestures), BYPASS (no click), POWER (mute and dim).
- [ ] Feedback at 110 % self-oscillates without runaway.
- [ ] Memory 1-10, `<` `>`, both bank buttons load the right preset and LED.
- [ ] STORE, then restart Cubase: the User slot persists.
- [ ] Export, change settings, LOAD the file: settings return.
- [ ] EDIT NAME updates both displays (try typing spaces).
- [ ] A/B switches between two edits.
- [ ] Save, close and reopen the project: edited settings and name return.
- [ ] Export Audio Mixdown, real-time and offline, sounds as expected.
