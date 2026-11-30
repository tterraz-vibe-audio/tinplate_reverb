/*
 * Tinplate Reverb - user interface (DPF / NanoVG).
 *
 * Copyright (C) 2026 Tinplate authors
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Everything is drawn in a logical 900 x 888 space, scaled to the window size (resizable,
 * aspect ratio kept).  Top row, what makes the reverb, left to right in the order of the signal:
 *   1 INPUT (pre-delay, free or locked to the tempo: SYNC; the delay added for plate B; split
 *   between the two plates, STEREO input) -> 2 PLATES (one row per plate: bandwidth, tail,
 *   damping, size, its decay time) -> 3 LOOP (shared by both plates: depth and rate of the
 *   modulation, DRIFT; smooth, shimmer and its interval; FREEZE).
 * Below, what shapes it: 4 CLEAR (on / off, floor, trigger, fade, window, state) and 5 TONE &
 * WIDTH (low cut, high cut, width, mono bass), 6 DUCKING (duck, threshold, attack, release, cut
 * meter) and 7 GATE (on / off, threshold, hold, fade, state), and on the right 8 MIX (faders DRY,
 * REVERB, OUTPUT, link; meters IN, REVERB, OUT).  Then 9 HISTORY (input and reverb peaks, cut of
 * the ducking, clearings, with the thresholds, over the last 3, 7 or 30 s),
 * and at the bottom the decay time (RT60) of each plate in use against frequency with the tone of
 * the wet signal (bandwidths weighted by the split, low and high cut).
 * SYNC under Pre-delay, STEREO (input) under Split; FREEZE under the knobs of OUTPUT, MONO BASS
 * with the width.  The row of
 * a plate that gets no input (Split at 0 or 100 %) is dimmed.  The plates are A (brass) and B
 * (copper): badges, decay times and curves in their colour.
 * Knobs: drag vertically (Shift = fine), mouse wheel, double-click or Ctrl+click = default,
 * right-click = type a value (Enter / Escape).  Every control has a tooltip.
 * A / B: two sets of settings to compare (header: A | B, copy to the other); the inactive one is
 * saved with the project (DPF state "ab").
 * Presets: drop-down list in the header (click to open, wheel over the closed box to step),
 * factory presets then the presets saved by the user (TinplateUserPresets.hpp: "Save current
 * settings...", name typed in the box; delete with the cross of a saved preset, clicked twice).
 * RANDOM (header, by Bypass): draws the settings that shape the sound (the plates, split,
 * modulation, smooth, pre-delays, filters, width, mono bass) over the travel of their knobs; levels,
 * link, ducking, clear, gate, shimmer, drift, sync, stereo input, freeze and bypass are kept.
 * Two themes, Slate (dark) and Tin (light), switched by the SLATE | TIN pill of the header; the
 * choice is a preference of the user (TinplatePrefs.hpp), not saved with the project.
 */

#include "DistrhoUI.hpp"
#include "TinplateParams.hpp"
#include "TinplatePrefs.hpp"
#include "TinplateUserPresets.hpp"
#include "Rt60.hpp"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <locale>
#include <random>
#include <sstream>
#include <string>
#include <vector>

START_NAMESPACE_DISTRHO

using DGL_NAMESPACE::Color;

static const float kW = 900.0f;
static const float kH = 888.0f;
static const float kPi = 3.14159265358979f;
static const float kArcStart = 0.75f * kPi;
static const float kArcSweep = 1.5f * kPi;

// ------------------------------------------------------------------------------------------------
// Themes: every colour of the interface.  Slate (dark: steel blue and brass on slate) and Tin
// (light: the same accents on pale metal).  The choice is a preference of the user
// (TinplatePrefs.hpp), switched by the SLATE | TIN pill of the header.

struct Theme {
    // background, header, panels
    Color bg0, bg1, bgGlow, header0, header1, headerLine, panel0, panel1, panelEdge, panelShadow, divider;
    // text: normal, secondary, faint, on an accent fill
    Color text, dim, faint, onAccent;
    // accents: steel (hot), brass (gold), dark steel (deep)
    Color hot, gold, deep, arrow, brandGlow;
    // buttons, LEDs, segmented selectors, recessed wells
    Color btnOn0, btnOn1, btnOff0, btnOff1, btnOnEdge, ledGlow, ledGlowEnd, ledOn, ledOff;
    Color well, plot, deepWell, hoverEdge, sel0, sel1;
    // knobs
    Color knobShadow, knob0, knob1, knobIn0, knobIn1, knobEdge, arcGlow, arcGlowActive, pointerGlow, pointer;
    // decay plot, meters
    Color grid, gridZero, curveGlow, tone, meterEdge;
    // tooltip; label of the Bypass button when bypassed
    Color tipBg, tipEdge, bypassText;
    // plate B (copper; plate A is brass, gold): its badges, decay time and curve, and the glow of the curve
    Color plateB, plateBGlow;
};

static Color transparent(const Color& c)
{
    Color t(c);
    t.alpha = 0.0f;
    return t;
}

static const Theme kThemes[TinplatePrefs::kThemeCount] = {
    {   // Slate
        Color(12, 15, 19), Color(24, 30, 37), Color(80, 160, 200, 0.16f), Color(28, 35, 43), Color(14, 18, 23),
        Color(Color(110, 190, 225), Color(0, 0, 0), 0.35f),
        Color(27, 33, 40), Color(20, 25, 31), Color(52, 64, 76), Color(0, 0, 0, 0.55f), Color(52, 64, 76, 0.7f),
        Color(220, 228, 234), Color(130, 146, 158), Color(84, 98, 110), Color(235, 245, 250),
        Color(110, 190, 225), Color(232, 196, 120), Color(40, 90, 120), Color(110, 190, 225, 0.7f),
        Color(110, 190, 225, 0.6f),
        Color(52, 110, 145), Color(28, 70, 98), Color(32, 40, 48), Color(21, 26, 32), Color(110, 190, 225, 0.8f),
        Color(130, 210, 240, 0.8f), Color(130, 210, 240, 0.0f), Color(200, 240, 255), Color(44, 54, 62),
        Color(13, 17, 21), Color(11, 14, 18), Color(9, 12, 15), Color(110, 190, 225, 0.6f),
        Color(60, 130, 170), Color(30, 80, 110),
        Color(0, 0, 0, 0.7f), Color(78, 90, 100), Color(26, 31, 37), Color(66, 77, 86), Color(22, 27, 32),
        Color(0, 0, 0, 0.6f), Color(110, 190, 225, 0.18f), Color(110, 190, 225, 0.30f), Color(110, 190, 225, 0.35f),
        Color(190, 225, 240),
        Color(60, 75, 88, 0.6f), Color(100, 120, 135, 0.8f), Color(232, 196, 120, 0.22f), Color(110, 190, 225),
        Color(44, 56, 66),
        Color(8, 11, 14, 0.95f), Color(110, 190, 225, 0.6f), Color(232, 196, 120),
        Color(228, 138, 100), Color(228, 138, 100, 0.22f),
    },
    {   // Tin (light grey with a slight sage green tint)
        Color(201, 209, 208), Color(214, 221, 219), Color(30, 110, 150, 0.07f), Color(223, 230, 227),
        Color(210, 219, 217), Color(30, 110, 150, 0.55f),
        Color(228, 234, 230), Color(221, 228, 225), Color(182, 194, 195), Color(40, 55, 70, 0.16f),
        Color(182, 194, 195, 0.8f),
        Color(30, 38, 45), Color(95, 108, 118), Color(140, 150, 158), Color(229, 236, 233),
        Color(25, 110, 150), Color(150, 105, 25), Color(15, 70, 100), Color(25, 110, 150, 0.75f),
        Color(25, 110, 150, 0.22f),
        Color(40, 130, 170), Color(20, 90, 125), Color(229, 234, 231), Color(214, 221, 219),
        Color(25, 110, 150, 0.9f),
        Color(40, 160, 210, 0.55f), Color(40, 160, 210, 0.0f), Color(20, 140, 200), Color(182, 193, 194),
        Color(215, 223, 221), Color(229, 234, 231), Color(199, 209, 208), Color(25, 110, 150, 0.7f),
        Color(40, 130, 170), Color(20, 90, 125),
        Color(40, 55, 70, 0.30f), Color(231, 237, 233), Color(199, 209, 208), Color(228, 234, 230),
        Color(207, 216, 214),
        Color(90, 105, 118, 0.45f), Color(25, 110, 150, 0.12f), Color(25, 110, 150, 0.22f), Color(25, 110, 150, 0.18f),
        Color(20, 90, 125),
        Color(140, 155, 165, 0.35f), Color(110, 125, 135, 0.7f), Color(150, 105, 25, 0.15f), Color(25, 110, 150),
        Color(178, 191, 192),
        Color(231, 237, 233, 0.97f), Color(25, 110, 150, 0.6f), Color(255, 236, 200),
        Color(170, 75, 42), Color(170, 75, 42, 0.15f),
    },
};

static const char* const kThemeNames[TinplatePrefs::kThemeCount] = { "SLATE", "TIN" };

// ------------------------------------------------------------------------------------------------
// Layout

struct Rect {
    float x, y, w, h;
    bool contains(const float px, const float py) const
    {
        return px >= x && px <= x + w && py >= y && py <= y + h;
    }
};

// Layout of a mode: advanced (everything) or simple (plate A, its loop, tone and width, mix, decay
// plot; plate B, clear, ducking, gate, shimmer and the history hidden, off in the DSP).  A part
// missing from a mode has the rect kNone.
static const Rect kNone = { -1000, -1000, 0, 0 };

struct Layout {
    float h;   // height of the logical space (the width is kW)
    // sections, history, decay plot
    Rect secIn, secTank, secLoop, secClear, secTone, secDuck, secGate, secMix, history, histPlot, histLengthBox,
         decay, plot;
    // buttons and small parts
    Rect freeze, rt, sync, drift, stereo, duckMeter, clearBtn, link, clearState, gateBtn, gateState;
    // meters: three vertical bars in MIX, right of the faders, as tall as them; dBFS scale on their left
    float meterX[3], meterW, meterTop, meterBottom;
};

static const Layout kLayouts[2] = {
    {   // advanced
        888.0f,
        { 20, 70, 150, 320 }, { 180, 70, 430, 320 }, { 620, 70, 260, 320 },
        { 20, 400, 300, 110 }, { 330, 400, 300, 110 }, { 20, 520, 300, 110 }, { 330, 520, 300, 110 },
        { 640, 400, 240, 230 },
        { 20, 640, 860, 110 }, { 150, 650, 680, 84 }, { 30, 728, 92, 14 },
        { 20, 760, 860, 118 }, { 150, 768, 680, 94 },
        { 690, 344, 120, 26 }, { 515, 120, 85, 190 }, { 112, 161, 50, 18 }, { 798, 136, 56, 18 },
        { 112, 306, 50, 18 }, { 175, 533, 95, 8 }, { 130, 408, 44, 18 }, { 700, 416, 22, 18 },
        { 180, 408, 80, 18 }, { 440, 528, 44, 18 }, { 490, 528, 80, 18 },
        { 822.0f, 840.0f, 858.0f }, 8.0f, 440.0f, 580.0f,
    },
    {   // simple: one row of plate A, the loop without shimmer, then tone and width over the decay
        // plot, the mix on their right
        510.0f,
        { 20, 70, 150, 190 }, { 180, 70, 430, 190 }, { 620, 70, 260, 190 },
        kNone, { 20, 270, 610, 110 }, kNone, kNone,
        { 640, 270, 240, 230 },
        kNone, kNone, kNone,
        { 20, 390, 610, 110 }, { 150, 398, 460, 84 },
        { 752, 208, 116, 26 }, { 515, 120, 85, 80 }, { 39, 212, 52, 18 }, { 677, 212, 56, 18 },
        { 99, 212, 52, 18 }, kNone, kNone, { 700, 286, 22, 18 },
        kNone, kNone, kNone,
        { 822.0f, 840.0f, 858.0f }, 8.0f, 310.0f, 450.0f,
    },
};

// knobs and faders (a fader: cx, cy = centre of its track, r = half its length)
enum { kKnobPredelay = 0, kKnobBandwidth, kKnobTail, kKnobDamping, kKnobWet, kKnobWidth, kKnobLowCut,
       kKnobOutput, kKnobDuck, kKnobThreshold, kKnobAttack, kKnobRelease, kKnobFloor, kKnobTrigger, kKnobFade,
       kKnobWindow, kKnobDry, kKnobSize, kKnobHighCut, kKnobModDepth, kKnobModRate, kKnobNote, kKnobMonoBass,
       kKnobSplit, kKnobBandwidth2, kKnobTail2, kKnobDamping2, kKnobSize2, kKnobSmooth, kKnobPredelay2,
       kKnobGateThreshold, kKnobHold, kKnobGateFade, kKnobShimmer, kKnobInterval, kKnobNote2, kNumKnobs };

// PLATES: one row per plate (bandwidth, tail, damping, size); LOOP: two rows of three
static constexpr float kGridX[4] = { 255.0f, 330.0f, 405.0f, 480.0f };
static constexpr float kGridY[2] = { 150.0f, 275.0f };
static constexpr float kGridR = 22.0f;
static constexpr float kLoopX[3] = { 665.0f, 745.0f, 825.0f };
static constexpr float kLoopY[2] = { 145.0f, 255.0f };
// bands of four small knobs (CLEAR, TONE & WIDTH, DUCKING, GATE): x from the left of the band
static constexpr float kBandX[4] = { 42.0f, 112.0f, 182.0f, 252.0f };
static constexpr float kBandR = 18.0f;
static constexpr float kRow2Y = 456.0f, kRow3Y = 576.0f;

struct KnobDef {
    int param;
    float cx, cy, r;
    const char* label;
    const char* help;
};

static constexpr KnobDef kKnobs[kNumKnobs] = {
    { kParamPredelay,  65.0f, 125.0f, 18.0f, "PRE-DELAY A",
      "Delay before plate A, 0 to 250 ms: separates the reverb from the direct sound (clearer vocals). "
      "A change crossfades in 30 ms." },
    { kParamBandwidth, kGridX[0], kGridY[0], kGridR, "BANDWIDTH",
      "Plate A: low-pass at the input of the plate (control of the original). Low: darker, softer "
      "onset. Shown: its -3 dB frequency at this sample rate." },
    { kParamTail,      kGridX[1], kGridY[0], kGridR, "TAIL",
      "Plate A: length of the reverb, gain of the loop of the plate (control of the original, 0 to 1; "
      "same law up to 1.16: 10 s at 500 Hz). Shown: the decay time at 500 Hz, measured on the plate." },
    { kParamDamping,   kGridX[2], kGridY[0], kGridR, "DAMPING",
      "Plate A: low-pass inside the loop (control of the original): the highs die sooner than the "
      "lows. Shown: its -3 dB frequency at this sample rate." },
    { kParamWet,       735.0f, 510.0f, 70.0f, "REVERB",
      "Level of the reverb alone, dB (at the bottom: off). Reverb at 0 dB and Dry off: reverb only "
      "(for a send)." },
    { kParamWidth,     330.0f + kBandX[2], kRow2Y, kBandR, "WIDTH",
      "Stereo width of the reverb: 0 % mono, 100 % as the plate gives it, 200 % side doubled." },
    { kParamLowCut,    330.0f + kBandX[0], kRow2Y, kBandR, "LOW CUT",
      "High-pass on the reverb only (12 dB / octave): keeps the low end of the mix clear. "
      "At the minimum: off." },
    { kParamOutput,    782.0f, 510.0f, 70.0f, "OUTPUT",
      "Gain of the whole output, dry and wet." },
    { kParamDuck,       20.0f + kBandX[0], kRow3Y, kBandR, "DUCK",
      "Ducking: the reverb is lowered while the input plays and comes back in the gaps "
      "(clearer vocals). Largest cut of the reverb, dB. At 0: off." },
    { kParamThreshold, 20.0f + kBandX[1], kRow3Y, kBandR, "THRESHOLD",
      "Input peak level where the ducking starts: the reverb is cut by as many dB as the input "
      "goes over it, at most the Duck depth." },
    { kParamAttack,    20.0f + kBandX[2], kRow3Y, kBandR, "ATTACK",
      "How fast the reverb goes down when the input comes in." },
    { kParamRelease,   20.0f + kBandX[3], kRow3Y, kBandR, "RELEASE",
      "How fast the reverb comes back when the input stops: short, it swells in every gap; "
      "long, it comes back at the end of the phrase." },
    { kParamFloor,     20.0f + kBandX[0], kRow2Y, kBandR, "FLOOR",
      "Clear: the detection is armed while the input stays under this peak level (and the "
      "previous clearing has ended)." },
    { kParamTrigger,   20.0f + kBandX[1], kRow2Y, kBandR, "TRIGGER",
      "Clear: an armed input that goes over this level within the Window is a new attack, and "
      "empties the plate." },
    { kParamFade,      20.0f + kBandX[2], kRow2Y, kBandR, "FADE",
      "Clear: how fast the old reverb fades out at a new attack (the new sound goes into an "
      "empty plate at once)." },
    { kParamWindow,    20.0f + kBandX[3], kRow2Y, kBandR, "WINDOW",
      "Clear: longest time for the input to go from Floor to Trigger to count as an attack. "
      "Short: only sharp attacks (drums, plucks); long: softer ones too." },
    { kParamDry,       688.0f, 510.0f, 70.0f, "DRY",
      "Level of the dry signal, dB (at the bottom: off). Not delayed: no latency." },
    { kParamSize,      kGridX[3], kGridY[0], kGridR, "SIZE",
      "Plate A: lengths of its delays, 50 to 200 % (100 %: the original). Larger: deeper, denser and "
      "longer (the decay grows with the size). A change glides in 100 ms (brief pitch glide)." },
    { kParamHighCut,   330.0f + kBandX[1], kRow2Y, kBandR, "HIGH CUT",
      "Low-pass on the reverb only (12 dB / octave): a darker tail, the attack and the dry sound "
      "untouched. At the maximum: off." },
    { kParamModDepth,  kLoopX[0], kLoopY[0], kGridR, "DEPTH",
      "Depth of the modulation of both plates (slow chorus of the tail), 0 to 200 %. 100 %: the "
      "original. 0: still plates, no loss of highs." },
    { kParamModRate,   kLoopX[1], kLoopY[0], kGridR, "RATE",
      "Rate of the modulation of both plates, 0.1 to 5 Hz. 1.2 Hz: the original. A change keeps the "
      "phase (no click)." },
    { kParamNote,      65.0f, 125.0f, 18.0f, "PRE-DELAY A",
      "Pre-delay of plate A locked to the tempo of the host (SYNC on): a note value, 1/64 to 1/4, dotted (D) "
      "or triplet (T); 120 BPM when the host gives no tempo, at most 2 s. A change of tempo crossfades." },
    { kParamMonoBass,  330.0f + kBandX[3], kRow2Y, kBandR, "MONO BASS",
      "The reverb is mono below this frequency (its side signal high-passed, 12 dB / octave): a "
      "steadier low end, safe in mono. At the minimum: off." },
    { kParamSplit,     65.0f, 315.0f, 18.0f, "SPLIT",
      "Share of the input sent to each plate, at constant power (plate A gets cos, plate B sin of "
      "Split x 90 degrees: the level of the reverb stays about the same). 0 %: plate A only, the "
      "original; 100 %: plate B only. A plate without input rings out, then stops computing." },
    { kParamBandwidth2, kGridX[0], kGridY[1], kGridR, "BANDWIDTH",
      "Plate B: low-pass at its input, as for plate A. Shown: its -3 dB frequency." },
    { kParamTail2,     kGridX[1], kGridY[1], kGridR, "TAIL",
      "Plate B: length of the reverb, as for plate A. Shown: the decay time of plate B at 500 Hz." },
    { kParamDamping2,  kGridX[2], kGridY[1], kGridR, "DAMPING",
      "Plate B: low-pass inside its loop, as for plate A. Shown: its -3 dB frequency." },
    { kParamSize2,     kGridX[3], kGridY[1], kGridR, "SIZE",
      "Plate B: lengths of its delays, 50 to 200 %. A plate B of another size than plate A makes the "
      "two tails differ (a denser, less metallic sum)." },
    { kParamSmooth,    kLoopX[0], kLoopY[1], kGridR, "SMOOTH",
      "Both plates: evens out the end of the tail (no more level waves, beats at 11 and 33 Hz) by lower "
      "coefficients of the allpasses of the loop and short allpasses added; 0 %: the original. The "
      "decay time at 500 Hz is kept (Tail compensated); the tail turns a little grainier." },
    { kParamPredelay2, 65.0f, 215.0f, 18.0f, "PRE-DELAY B",
      "Delay before plate B, 0 to 250 ms, independent of plate A: with Split, a reverb in two times "
      "(one plate at once, the other later). The same as plate A: both start together. A change "
      "crossfades in 30 ms." },
    { kParamGateThreshold, 330.0f + kBandX[1], kRow3Y, kBandR, "THRESHOLD",
      "Gate: input peak level that opens it (and keeps it open). Set it under the hits, over the "
      "noise and the bleed between them." },
    { kParamHold,      330.0f + kBandX[2], kRow3Y, kBandR, "HOLD",
      "Gate: how long the reverb stays open after the input fell under the threshold: the length of "
      "the gated reverb." },
    { kParamGateFade,  330.0f + kBandX[3], kRow3Y, kBandR, "FADE",
      "Gate: how fast the reverb is cut once Hold is over. Short: the abrupt cut of the gated drums "
      "of the 80s; long: a softer end." },
    { kParamShimmer,   kLoopX[1], kLoopY[1], kGridR, "SHIMMER",
      "Share of the feedback of both plates transposed at each round trip (constant power): the tail "
      "rises (or falls) by the interval again and again, as a choir. 0: off. More shimmer: the tail "
      "moves sooner out of the band, it is shorter. Off while frozen." },
    { kParamInterval,  kLoopX[2], kLoopY[1], kGridR, "INTERVAL",
      "Transposition of the shimmer at each round trip: an octave down (-12), a fourth (+5), a fifth "
      "(+7), an octave (+12), an octave and a fifth (+19), two octaves (+24)." },
    { kParamNote2,     65.0f, 215.0f, 18.0f, "PRE-DELAY B",
      "Pre-delay of plate B locked to the tempo of the host (SYNC on): its own note value, 1/64 to 1/4, "
      "dotted (D) or triplet (T); at most 2 s." },
};

// kKnobs follows the order of the enum above
static_assert(kKnobs[kKnobPredelay].param == kParamPredelay && kKnobs[kKnobBandwidth].param == kParamBandwidth
              && kKnobs[kKnobTail].param == kParamTail && kKnobs[kKnobDamping].param == kParamDamping
              && kKnobs[kKnobWet].param == kParamWet && kKnobs[kKnobWidth].param == kParamWidth
              && kKnobs[kKnobLowCut].param == kParamLowCut && kKnobs[kKnobOutput].param == kParamOutput
              && kKnobs[kKnobDuck].param == kParamDuck && kKnobs[kKnobThreshold].param == kParamThreshold
              && kKnobs[kKnobAttack].param == kParamAttack && kKnobs[kKnobRelease].param == kParamRelease
              && kKnobs[kKnobFloor].param == kParamFloor && kKnobs[kKnobTrigger].param == kParamTrigger
              && kKnobs[kKnobFade].param == kParamFade && kKnobs[kKnobWindow].param == kParamWindow
              && kKnobs[kKnobDry].param == kParamDry && kKnobs[kKnobSize].param == kParamSize
              && kKnobs[kKnobHighCut].param == kParamHighCut && kKnobs[kKnobModDepth].param == kParamModDepth
              && kKnobs[kKnobModRate].param == kParamModRate && kKnobs[kKnobNote].param == kParamNote
              && kKnobs[kKnobMonoBass].param == kParamMonoBass && kKnobs[kKnobSplit].param == kParamSplit
              && kKnobs[kKnobBandwidth2].param == kParamBandwidth2 && kKnobs[kKnobTail2].param == kParamTail2
              && kKnobs[kKnobDamping2].param == kParamDamping2 && kKnobs[kKnobSize2].param == kParamSize2
              && kKnobs[kKnobSmooth].param == kParamSmooth && kKnobs[kKnobPredelay2].param == kParamPredelay2
              && kKnobs[kKnobGateThreshold].param == kParamGateThreshold && kKnobs[kKnobHold].param == kParamHold
              && kKnobs[kKnobGateFade].param == kParamGateFade && kKnobs[kKnobShimmer].param == kParamShimmer
              && kKnobs[kKnobInterval].param == kParamInterval && kKnobs[kKnobNote2].param == kParamNote2,
              "kKnobs: one entry per knob, in the order of the enum");

static const Rect kPreset  = { 272, 16, 170, 26 };     // drop-down box; the list opens below it
static const Rect kAB      = { 450, 17, 48, 24 };      // A | B
static const Rect kCopy    = { 502, 17, 34, 24 };      // copy the current set to the other
static const Rect kMode    = { 544, 17, 100, 24 };     // SIMPLE | ADVANCED
static const float kMenuItemH = 22.0f;     // preset list: item
static const float kMenuHeaderH = 20.0f;   // section title (FACTORY, USER)
static const float kMenuDividerH = 9.0f;   // line before "Save current settings..."

// rows of the preset list
enum { kRowHeader = 0, kRowFactory, kRowUser, kRowNone, kRowDivider, kRowSave };

struct MenuRow {
    int kind;
    int index;    // factory preset, saved preset (in fUserNames) or section (0 factory, 1 user)
    float y, h;   // y from the top of the list content
};
static const Rect kTheme   = { 652, 17, 72, 24 };
static const Rect kRandom  = { 730, 17, 46, 24 };     // header, by Bypass: the sound drawn at random
static const Rect kBypass  = { 782, 14, 98, 30 };

// hover zones with a tooltip (knobs are handled separately)
enum {
    kZoneFreeze = 0, kZoneRt, kZonePlot, kZonePreset, kZoneBypass, kZoneTheme, kZoneAB, kZoneCopy,
    kZoneIn, kZoneWet, kZoneOut, kZoneDuckMeter, kZoneClear, kZoneClearState, kZoneLink,
    kZoneStereo, kZoneSync, kZoneHistory, kZoneHistLength, kZoneRandom, kZoneDrift, kZoneGate, kZoneGateState,
    kZoneMode, kNumZones
};

struct Zone {   // its rect: TinplateUI::zoneRect (it depends on the mode)
    const char* title;
    const char* help;
};

static const Zone kZones[kNumZones] = {
    { "FREEZE",
      "Holds the reverb forever: the input of the plate closes and the loop stops losing energy "
      "(no damping, no modulation). Play over the frozen sound; the dry signal still passes." },
    { "DECAY TIME",
      "Time for the reverb of each plate to fall by 60 dB (RT60) at 500 Hz, measured on the impulse "
      "response of the plate (table interpolated, within about 10 %). Dimmed: a plate without input." },
    { "DECAY TIME AND TONE",
      "Decay time (RT60, left scale, seconds) against frequency of each plate with input, set "
      "by its Tail, Damping and Size (plate A brass, plate B copper). Steel, dashed: tone of the reverb (right "
      "scale, dB), set by the Bandwidths weighted by the Split, Low cut and High cut." },
    { "PRESETS",
      "Click to choose a preset: factory presets, then yours (saved for all projects on this "
      "computer). Wheel: next / previous. A * means a setting was changed since it was loaded." },
    { "BYPASS",
      "Passes the input unprocessed (crossfaded in 10 ms, no click)." },
    { "THEME",
      "SLATE: dark. TIN: light. Kept for all instances and projects (a setting of this computer, "
      "not of the project); other open windows change when reopened." },
    { "A / B",
      "Two sets of settings to compare: click A or B to switch. Both are saved with the project." },
    { "COPY",
      "Copies the current settings into the other set (A > B or B > A)." },
    { "IN", "Input peak level, dBFS." },
    { "REVERB",
      "Peak level of the reverb alone (after low cut, width and ducking, before the Reverb fader), "
      "dBFS." },
    { "OUT", "Output peak level, dBFS." },
    { "CUT",
      "Cut of the reverb by the ducking now, dB (0 to 30)." },
    { "CLEAR",
      "A new attack empties the plate: the old reverb fades out and the new sound starts in a "
      "clean plate. Attack: the input rises from under Floor to over Trigger within the Window. "
      "Not while frozen." },
    { "CLEAR STATE",
      "WAITING: the input is not under Floor yet, or the old reverb is still fading. "
      "ARMED: the next attack will clear. CLEARED: lit 0.2 s at each clearing." },
    { "LINK",
      "Links the Dry and Reverb faders as the Blend of the original: raising one lowers the "
      "other (their gains add up to 1, both at most 0 dB). When linking, the Dry fader sets the "
      "mix. Linked, both show one parameter, Mix, which the host automates." },
    { "STEREO INPUT",
      "Off (the original): the plates take the mono sum of L and R. On: each channel feeds its own "
      "half of each plate, the onset of the reverb follows the panning (the tail ends near the centre). "
      "A centred sound gives the same reverb either way." },
    { "SYNC",
      "Locks the pre-delay to the tempo of the host: the knob then sets a note value (1/64 to 1/4, "
      "dotted or triplet)." },
    { "HISTORY",
      "Last seconds, dBFS: input peak (steel), reverb after the ducking (brass), cut of the ducking "
      "(shaded from the top, dB), clearings (vertical lines); dashed: Threshold, Gate, Floor and Trigger "
      "when in use. Set them by eye on the input curve." },
    { "HISTORY LENGTH", "Time shown by the history: 3, 7 or 30 seconds." },
    { "RANDOM",
      "Draws the sound at random, each setting over the travel of its knob: both plates, Split, Depth, "
      "Rate, Smooth, Pre-delay, Plate B delay, Low cut, High cut, Width, Mono bass. Levels, Link, ducking, "
      "Clear, gate, shimmer, Drift, Sync, Stereo input and Freeze are kept. Shown as the preset \"Random\"; "
      "A / B to compare." },
    { "DRIFT",
      "Off (the original): the modulation of both plates follows a sine. On: a slow random curve of the "
      "same depth and rate, no regular vibrato on long tails. A change crossfades in 0.2 s." },
    { "GATE",
      "Gated reverb: the reverb is cut Hold after the input fell under the threshold, then the plates are "
      "emptied (not while frozen); the next hit opens it again in 2 ms." },
    { "GATE STATE",
      "OPEN: the input is over the threshold, or Hold is not over. CLOSING: the fade. CLOSED: the reverb "
      "is cut, the plates empty." },
    { "MODE",
      "SIMPLE: plate A, its loop (modulation, Drift, Smooth, Freeze), tone and width, the mix: plate B, Clear, "
      "ducking, gate and shimmer are off and hidden, their settings kept. ADVANCED: everything. Saved with the "
      "project; a preset that uses plate B, Clear, ducking, gate or shimmer switches to ADVANCED." },
};

static const int kHoverZoneBase = 100;

// A / B state: fewest values read (the set of version 1.1.0, up to Window); older sets are ignored
static const int kAbMinValues = kParamWindow + 1;

// history: one point every 25 ms, the longest length kept; the selector shows the last 3, 7 or 30 s
static const int kHistorySize = 1201;
static const int kHistLengthCount = 3;
static const int kHistSeconds[kHistLengthCount] = { 3, 7, 30 };
static const char* const kHistLengthNames[kHistLengthCount] = { "3 s", "7 s", "30 s" };
enum { kSeriesIn = 0, kSeriesWet, kSeriesCut, kSeriesClear, kNumSeries };
static const float kHistTop = 0.0f, kHistBottom = -80.0f;   // dBFS scale of the history

// position of the dry and wet faders: piecewise linear in dB, off at the bottom
static const int kLawPoints = 6;
static const float kLawDb[kLawPoints] = { -60.0f, -40.0f, -24.0f, -12.0f, 0.0f, 6.0f };
static const float kLawPos[kLawPoints] = { 0.0f, 0.15f, 0.35f, 0.55f, 0.82f, 1.0f };

// ------------------------------------------------------------------------------------------------

class TinplateUI : public UI
{
public:
    TinplateUI()
        : UI(DISTRHO_UI_DEFAULT_WIDTH, DISTRHO_UI_DEFAULT_HEIGHT, true)
    {
        for (int i = 0; i < kParamCount; ++i)
            fValues[i] = kTinplateRanges[i].def;
        for (int i = 0; i < kPresetParamCount; ++i)
            fPresetValues[i] = kTinplatePresets[0].values[i];
        loadSharedResources();
        fFont = findFont(NANOVG_DEJAVU_SANS_TTF);
#ifdef TINPLATE_UI_DEMO_THEME
        fTheme = TINPLATE_UI_DEMO_THEME;   // screenshots: forced, never saved
#else
        fTheme = TinplatePrefs::loadTheme();
#endif
        fT = &kThemes[fTheme];
        fLastPaint = fLastPush = std::chrono::steady_clock::now();
        for (int k = 0; k < kNumSeries; ++k)
            for (int i = 0; i < kHistorySize; ++i)
                fHist[k][i] = 0.0f;
#ifdef TINPLATE_UI_DEMO
        demoHistory();
#endif
#ifdef TINPLATE_UI_DEMO
        // screenshots only (-DTINPLATE_UI_DEMO=<hover id> [-DTINPLATE_UI_DEMO_PRESET=<index>]):
        // a tooltip and meters, since there is no audio
        fHover = TINPLATE_UI_DEMO;
        fValues[kParamMeterIn] = -9.5f;
        fValues[kParamMeterWet] = -17.0f;
        fValues[kParamMeterOut] = -8.2f;
        fValues[kParamMeterDuck] = 7.5f;
        fValues[kParamMeterClear] = 1.0f;
#endif
    }

protected:
    // ------------------------------------------------------------------ host -> UI

    void parameterChanged(const uint32_t index, const float value) override
    {
        if (index >= kParamCount || fValues[index] == value)
            return;
#ifdef TINPLATE_UI_DEMO
        if (index >= static_cast<uint32_t>(kParamFirstOutput))
            return;   // keep the meters of the screenshot
#endif
        fValues[index] = value;
        if (index == kParamAdvanced)
        {
            applyMode();
            return;
        }
        // linked (by the host too): the faders show the levels of the mix
        if ((index == kParamMix || index == kParamLink || index == kParamDry || index == kParamWet) && linked())
            showMix();
        if (index < static_cast<uint32_t>(kParamFirstOutput))
            repaint();
        else
            fMetersChanged = true;
    }

    // saved A / B set: "slot=<0|1>;other=<values of the inactive set>"
    void stateChanged(const char* const key, const char* const value) override
    {
        if (std::strcmp(key, kStateKeys[kStateAB]) == 0)
            readABState(value);
    }

    void programLoaded(const uint32_t index) override
    {
        if (index < static_cast<uint32_t>(kTinplatePresetCount))
        {
            fPreset = static_cast<int>(index);
            fPresetUser = false;
            fPresetName = kTinplatePresets[index].name;
            for (int i = 0; i < kPresetParamCount; ++i)
                fValues[i] = fPresetValues[i] = kTinplatePresets[index].values[i];
            if (simple() && TinplateMode::usesAdvanced(kTinplatePresets[index].values))
            {
                fValues[kParamAdvanced] = 1.0f;   // the DSP did the same
                applyMode();
            }
            repaint();
        }
    }

    void uiIdle() override
    {
#ifdef TINPLATE_UI_DEMO_PRESET
        if (!fDemoPresetDone)
        {
            fDemoPresetDone = true;
            applyPreset(TINPLATE_UI_DEMO_PRESET);
        }
#endif
#ifdef TINPLATE_UI_DEMO_RANDOM
        if (!fDemoRandomDone)
        {
            fDemoRandomDone = true;
            randomize();   // screenshots: one draw
        }
#endif
#ifdef TINPLATE_UI_DEMO_FREEZE
        if (!fDemoFreezeDone)
        {
            fDemoFreezeDone = true;
            setOnce(kParamFreeze, 1.0f);
        }
#endif
#ifdef TINPLATE_UI_DEMO_CLEAR
        if (!fDemoClearDone)
        {
            fDemoClearDone = true;
            setOnce(kParamClear, 1.0f);
        }
#endif
#ifdef TINPLATE_UI_DEMO_LINK
        if (!fDemoLinkDone)
        {
            fDemoLinkDone = true;
            toggleLink();
        }
#endif
#ifdef TINPLATE_UI_DEMO_MENU
        // screenshots: the list open, the mouse over row TINPLATE_UI_DEMO_MENU
        // (with TINPLATE_UI_DEMO_ARM: its cross clicked once)
        if (!fDemoMenuDone)
        {
            fDemoMenuDone = true;
            openMenu();
            fMenuHover = TINPLATE_UI_DEMO_MENU;
# ifdef TINPLATE_UI_DEMO_ARM
            fDeleteArmed = fMenuHover;
# endif
        }
#endif
#ifdef TINPLATE_UI_DEMO_NAME
        // screenshots: a name being typed
        if (!fDemoNameDone)
        {
            fDemoNameDone = true;
            startNaming();
            fNameText = TINPLATE_UI_DEMO_NAME;
        }
#endif
#ifdef TINPLATE_UI_DEMO_OPTIONS
        if (!fDemoOptionsDone)
        {
            fDemoOptionsDone = true;
            setOnce(kParamStereoIn, 1.0f);
            setOnce(kParamMonoBass, 120.0f);
        }
#endif
#ifdef TINPLATE_UI_DEMO_SIMPLE
        if (!fDemoSimpleDone)
        {
            fDemoSimpleDone = true;
            setMode(false);
        }
#endif
#ifdef TINPLATE_UI_DEMO_EXTRAS
        // screenshots: plate B later, drift, gate, shimmer
        if (!fDemoExtrasDone)
        {
            fDemoExtrasDone = true;
            setOnce(kParamPredelay2, 80.0f);
            setOnce(kParamModShape, 1.0f);
            setOnce(kParamGate, 1.0f);
            setOnce(kParamShimmer, 35.0f);
            fValues[kParamMeterGate] = 1.0f;
        }
#endif
#ifdef TINPLATE_UI_DEMO_SYNC
        if (!fDemoSyncDone)
        {
            fDemoSyncDone = true;
            setOnce(kParamSync, 1.0f);
            setOnce(kParamNote, 8.0f);
        }
#endif
        const auto now = std::chrono::steady_clock::now();
#ifndef TINPLATE_UI_DEMO   // screenshots: the synthetic history is kept
        // history: one point every 25 ms (the DSP gives the peaks of the last ~30 ms)
        if (now - fLastPush >= std::chrono::milliseconds(25))
        {
            fLastPush = now;
            fHistPos = (fHistPos + 1) % kHistorySize;
            fHist[kSeriesIn][fHistPos] = fValues[kParamHistIn];
            fHist[kSeriesWet][fHistPos] = fValues[kParamHistWet];
            fHist[kSeriesCut][fHistPos] = fValues[kParamHistCut];
            const float clears = fValues[kParamHistClears];
            fHist[kSeriesClear][fHistPos] = clears != fLastClears ? 1.0f : 0.0f;
            fLastClears = clears;
            fMetersChanged = true;
        }
#endif
        // meters and history: at most 40 repaints per second
        if (!fMetersChanged || now - fLastPaint < std::chrono::milliseconds(24))
            return;
        fMetersChanged = false;
        fLastPaint = now;
        repaint();
    }

    // ------------------------------------------------------------------ drawing

    void onNanoDisplay() override
    {
        const float s = scaleFactor();
        save();
        scale(s, s);

        drawBackground();
        drawHeader();
        drawInputSection();
        drawTankSection();
        drawLoopSection();
        drawToneSection();
        drawMixSection();
        if (!simple())
        {
            drawDuckSection();
            drawClearSection();
            drawGateSection();
            drawHistory();
        }
        drawDecayPlot();
        if (fMenuOpen)
            drawPresetMenu();
        else if (fNaming)
            drawNamingHint();
        else if (fHover >= 0 && fDrag < 0 && fEdit < 0)
            drawTooltip(fHover);

        restore();
    }

    // ------------------------------------------------------------------ mouse

    bool onMouse(const MouseEvent& ev) override
    {
        const float s = scaleFactor();
        const float x = static_cast<float>(ev.pos.getX()) / s;
        const float y = static_cast<float>(ev.pos.getY()) / s;

        if (!ev.press)
        {
            if (ev.button == kMouseButtonLeft && fDrag >= 0)
            {
                editParameter(target(knob(fDrag).param), false);
                fDrag = -1;
                repaint();
                return true;
            }
            return false;
        }

        if (fEdit >= 0)
            commitEdit(true);
        if (fNaming)
            cancelNaming();   // a click elsewhere cancels the name being typed

        // open list: a click chooses an item; outside the list it closes it (and goes no further)
        if (fMenuOpen)
        {
            menuClick(x, y, ev.button == kMouseButtonLeft);
            return true;
        }
        const int k = knobAt(x, y);

        if (ev.button == kMouseButtonRight)
        {
            if (k < 0 || stepped(knob(k).param))
                return false;   // a note value or an interval is chosen with the knob, not typed
            fEdit = k;
            formatNumber(knob(k).param, fEditText, sizeof(fEditText));
            fEditFresh = true;
            repaint();
            return true;
        }

        if (ev.button != kMouseButtonLeft)
            return false;

        if (clickButton(x, y))
            return true;

        if (k < 0)
            return false;

        const int p = knob(k).param;
        const bool doubleClick = k == fLastClickTarget && ev.time - fLastClickTime < 350;
        fLastClickTarget = k;
        fLastClickTime = ev.time;

        if (doubleClick || (ev.mod & kModifierControl))
        {
            setOnce(p, defaultValue(p));
            fLastClickTarget = -1;
            return true;
        }

        fDrag = k;
        fLastY = y;
        fDragNorm = toNorm(p, fValues[p]);
        editParameter(target(p), true);
        repaint();
        return true;
    }

    // buttons and selectors of the window; true if one was clicked
    bool clickButton(const float x, const float y)
    {
        if (L().stereo.contains(x, y)) { toggle(kParamStereoIn); return true; }
        if (L().sync.contains(x, y)) { toggle(kParamSync); return true; }
        if (L().drift.contains(x, y)) { toggle(kParamModShape); return true; }
        if (L().gateBtn.contains(x, y)) { toggle(kParamGate); return true; }
        if (kMode.contains(x, y)) { setMode(segmentAt(kMode, x, 2) > 0.5f); return true; }
        if (L().histLengthBox.contains(x, y))
        {
            fHistLength = static_cast<int>(segmentAt(L().histLengthBox, x, kHistLengthCount));
            repaint();
            return true;
        }
        if (kPreset.contains(x, y)) { openMenu(); return true; }
        if (kAB.contains(x, y)) { switchSlot(static_cast<int>(segmentAt(kAB, x, 2))); return true; }
        if (kCopy.contains(x, y)) { copySlot(); return true; }
        if (kBypass.contains(x, y)) { toggle(kParamBypass); return true; }
        if (kRandom.contains(x, y)) { randomize(); return true; }
        if (kTheme.contains(x, y)) { setTheme(static_cast<int>(segmentAt(kTheme, x, TinplatePrefs::kThemeCount))); return true; }
        if (L().freeze.contains(x, y)) { toggle(kParamFreeze); return true; }
        if (L().clearBtn.contains(x, y)) { toggle(kParamClear); return true; }
        if (L().link.contains(x, y)) { toggleLink(); return true; }
        return false;
    }

    bool onMotion(const MotionEvent& ev) override
    {
        const float s = scaleFactor();
        const float x = static_cast<float>(ev.pos.getX()) / s;
        const float y = static_cast<float>(ev.pos.getY()) / s;

        if (fMenuOpen)
        {
            int row = rowAt(x, y);
            if (row >= 0 && fRows[row].kind != kRowFactory && fRows[row].kind != kRowUser && fRows[row].kind != kRowSave)
                row = -1;
            const bool onCross = row >= 0 && fRows[row].kind == kRowUser && crossRect(rowRect(row)).contains(x, y);
            if (row != fMenuHover || onCross != fMenuOnCross)
            {
                if (row != fMenuHover)
                    fDeleteArmed = -1;
                fMenuHover = row;
                fMenuOnCross = onCross;
                repaint();
            }
            return true;
        }

        if (fDrag >= 0)
        {
            const int p = knob(fDrag).param;
            float pixels = (ev.mod & kModifierShift) ? 900.0f : 220.0f;
            if (isFader(p))
                pixels = 2.0f * knob(fDrag).r * ((ev.mod & kModifierShift) ? 4.0f : 1.0f);   // follows the mouse
            // an integer parameter (note value, interval) moves by whole steps: the position is accumulated
            const float norm = (stepped(p) ? fDragNorm : toNorm(p, fValues[p])) + (fLastY - y) / pixels;
            fDragNorm = std::fmin(std::fmax(norm, 0.0f), 1.0f);
            fLastY = y;
            changeValue(p, fromNorm(p, norm));
            return true;
        }

        int h = knobAt(x, y);
        if (h < 0)
            for (int z = 0; z < kNumZones; ++z)
                if (zoneRect(z).contains(x, y))
                {
                    h = kHoverZoneBase + z;
                    break;
                }
        if (h != fHover)
        {
            fHover = h;
            repaint();
        }
        return false;
    }

    bool onScroll(const ScrollEvent& ev) override
    {
        const float s = scaleFactor();
        const float x = static_cast<float>(ev.pos.getX()) / s, y = static_cast<float>(ev.pos.getY()) / s;
        const float d = static_cast<float>(ev.delta.getY());
        if (fMenuOpen)
        {
            // long list: scrolls
            const float most = fMenuContentH - menuVisibleH();
            if (most > 0.0f && d != 0.0f)
            {
                fMenuScroll = std::fmin(std::fmax(fMenuScroll - d * kMenuItemH, 0.0f), most);
                fMenuHover = fDeleteArmed = -1;
                repaint();
            }
            return true;
        }
        if (kPreset.contains(x, y) && !fNaming)
        {
            // wheel up: previous preset, down: next
            if (d != 0.0f)
                stepPreset(d > 0.0f ? -1 : 1);
            return true;
        }
        const int k = knobAt(x, y);
        if (k < 0)
            return false;
        const int p = knob(k).param;
        if (stepped(p))
        {
            // one note value or interval per notch
            if (d != 0.0f)
                setOnce(p, clampValue(p, std::round(fValues[p]) + (d > 0.0f ? 1.0f : -1.0f)));
            return true;
        }
        const float step = (ev.mod & kModifierShift) ? 0.005f : 0.025f;
        setOnce(p, fromNorm(p, toNorm(p, fValues[p]) + d * step));
        return true;
    }

    // ------------------------------------------------------------------ keyboard (value entry)

    bool onKeyboard(const KeyboardEvent& ev) override
    {
        if (fMenuOpen && ev.press && ev.key == kKeyEscape)
        {
            closeMenu();
            return true;
        }
        if (fNaming)
        {
            if (!ev.press)
                return true;
            if (ev.key == kKeyEnter)
                commitNaming();
            else if (ev.key == kKeyEscape)
                cancelNaming();
            else if ((ev.key == kKeyBackspace || ev.key == kKeyDelete) && !fNameText.empty())
            {
                fNameText.pop_back();
                fNameError = false;
                repaint();
            }
            return true;
        }
        if (fEdit < 0 || !ev.press)
            return fEdit >= 0;
        if (ev.key == kKeyEnter)
            commitEdit(true);
        else if (ev.key == kKeyEscape)
            commitEdit(false);
        else if (ev.key == kKeyBackspace || ev.key == kKeyDelete)
        {
            const size_t n = std::strlen(fEditText);
            if (fEditFresh)
                fEditText[0] = '\0';
            else if (n > 0)
                fEditText[n - 1] = '\0';
            fEditFresh = false;
            repaint();
        }
        return true;
    }

    bool onCharacterInput(const CharacterInputEvent& ev) override
    {
        if (fNaming)
        {
            // characters allowed in a preset name (TinplateUserPresets::validName)
            const uint32_t c = ev.character;
            if (c >= 32 && c <= 126 && std::strchr("<>:\"/\\|?*", static_cast<int>(c)) == nullptr
                && fNameText.size() < TinplateUserPresets::kMaxNameLength)
            {
                fNameText.push_back(static_cast<char>(c));
                fNameError = false;
                repaint();
            }
            return true;
        }
        if (fEdit < 0)
            return false;
        char c = static_cast<char>(ev.character);
        if (c == ',')
            c = '.';
        if ((c >= '0' && c <= '9') || c == '.' || c == '-' || c == '+')
        {
            if (fEditFresh)
                fEditText[0] = '\0';
            fEditFresh = false;
            const size_t n = std::strlen(fEditText);
            if (n + 1 < sizeof(fEditText))
            {
                fEditText[n] = c;
                fEditText[n + 1] = '\0';
            }
            repaint();
        }
        return true;
    }

private:
    // ------------------------------------------------------------------ helpers

    float scaleFactor() const { return static_cast<float>(getWidth()) / kW; }

    // ---- mode: simple or advanced (hidden parameter Advanced, saved with the project)

    bool simple() const { return fValues[kParamAdvanced] < 0.5f; }

    const Layout& L() const { return kLayouts[simple() ? 1 : 0]; }

    // a knob of the advanced mode only
    static bool advancedOnly(const int i)
    {
        switch (i)
        {
        case kKnobPredelay2: case kKnobNote2: case kKnobSplit: case kKnobBandwidth2: case kKnobTail2: case kKnobDamping2:
        case kKnobSize2: case kKnobShimmer: case kKnobInterval: case kKnobDuck: case kKnobThreshold:
        case kKnobAttack: case kKnobRelease: case kKnobFloor: case kKnobTrigger: case kKnobFade:
        case kKnobWindow: case kKnobGateThreshold: case kKnobHold: case kKnobGateFade:
            return true;
        default:
            return false;
        }
    }

    // a knob where the mode puts it (kKnobs: the advanced mode)
    KnobDef knob(const int i) const
    {
        KnobDef d = kKnobs[i];
        if (!simple())
            return d;
        static const float kToneX[4] = { 95.0f, 248.0f, 401.0f, 554.0f };
        switch (i)
        {
        case kKnobPredelay: case kKnobNote:   // one plate: centred, SYNC and STEREO under it
            d.label = "PRE-DELAY";
            d.cx = 95.0f;
            d.cy = 140.0f;
            break;
        case kKnobSmooth: d.cx = kLoopX[2]; d.cy = kLoopY[0]; break;
        case kKnobLowCut: d.cx = kToneX[0]; d.cy = 326.0f; break;
        case kKnobHighCut: d.cx = kToneX[1]; d.cy = 326.0f; break;
        case kKnobWidth: d.cx = kToneX[2]; d.cy = 326.0f; break;
        case kKnobMonoBass: d.cx = kToneX[3]; d.cy = 326.0f; break;
        case kKnobDry: case kKnobWet: case kKnobOutput: d.cy -= 130.0f; break;   // MIX 130 higher
        default: break;
        }
        return d;
    }

    // rect of a hover zone in the current mode
    Rect zoneRect(const int z) const
    {
        const Layout& l = L();
        switch (z)
        {
        case kZoneFreeze: return l.freeze;
        case kZoneRt: return l.rt;
        case kZonePlot: return l.plot;
        case kZonePreset: return kPreset;
        case kZoneBypass: return kBypass;
        case kZoneTheme: return kTheme;
        case kZoneAB: return kAB;
        case kZoneCopy: return kCopy;
        case kZoneIn:
        case kZoneWet:
        case kZoneOut:
            return { l.meterX[z - kZoneIn] - 3, l.meterTop - 4, l.meterW + 6, l.meterBottom - l.meterTop + 28 };
        case kZoneDuckMeter:
            if (simple())
                return kNone;
            return { l.duckMeter.x - 36, l.duckMeter.y - 7, l.duckMeter.w + 76, 22 };
        case kZoneClear: return l.clearBtn;
        case kZoneClearState: return l.clearState;
        case kZoneLink: return l.link;
        case kZoneStereo: return l.stereo;
        case kZoneSync: return l.sync;
        case kZoneHistory: return l.histPlot;
        case kZoneHistLength: return l.histLengthBox;
        case kZoneRandom: return kRandom;
        case kZoneDrift: return l.drift;
        case kZoneGate: return l.gateBtn;
        case kZoneGateState: return l.gateState;
        case kZoneMode: return kMode;
        default: return kNone;
        }
    }

    // the window at the height of the mode, its width kept
    void applyMode()
    {
        const float h = L().h;
        const uint w = getWidth() > 0 ? getWidth() : static_cast<uint>(kW);
        setGeometryConstraints(static_cast<uint>(kW), static_cast<uint>(h), true, true, false);
        setSize(w, static_cast<uint>(std::lround(w * h / kW)));
        fHover = -1;
        repaint();
    }

    void setMode(const bool advanced)
    {
        if (advanced == !simple())
            return;
        setOnce(kParamAdvanced, advanced ? 1.0f : 0.0f);
        applyMode();
    }

    double sampleRate() const { return getSampleRate() > 0.0 ? getSampleRate() : 44100.0; }

    bool frozen() const { return fValues[kParamFreeze] > 0.5f; }

    static float defaultValue(const int p) { return kTinplateRanges[p].def; }

    static bool logarithmic(const int p)
    {
        return p == kParamLowCut || p == kParamHighCut || p == kParamModRate || p == kParamAttack || p == kParamRelease || p == kParamFade
            || p == kParamWindow || p == kParamMonoBass || p == kParamHold || p == kParamGateFade;
    }

    static bool isFader(const int p) { return p == kParamWet || p == kParamDry || p == kParamOutput; }

    // integer parameters: a knob in whole steps
    static bool stepped(const int p) { return p == kParamNote || p == kParamNote2 || p == kParamInterval; }

    // position of the dry and wet faders: piecewise linear in dB (kLawDb, kLawPos)
    static float levelToNorm(const float db)
    {
        if (db <= kLawDb[0])
            return 0.0f;
        for (int i = 1; i < kLawPoints; ++i)
            if (db <= kLawDb[i])
                return kLawPos[i - 1] + (kLawPos[i] - kLawPos[i - 1]) * (db - kLawDb[i - 1]) / (kLawDb[i] - kLawDb[i - 1]);
        return 1.0f;
    }

    static float normToLevel(const float n)
    {
        for (int i = 1; i < kLawPoints; ++i)
            if (n <= kLawPos[i])
                return kLawDb[i - 1] + (kLawDb[i] - kLawDb[i - 1]) * (n - kLawPos[i - 1]) / (kLawPos[i] - kLawPos[i - 1]);
        return kLawDb[kLawPoints - 1];
    }

    // knob position: low cut, attack and release logarithmic, the others linear
    static float toNorm(const int p, const float v)
    {
        const TinplateRange& r = kTinplateRanges[p];
        if (p == kParamWet || p == kParamDry)
            return levelToNorm(v);
        if (logarithmic(p))
            return std::log(std::fmax(v, r.min) / r.min) / std::log(r.max / r.min);
        return (v - r.min) / (r.max - r.min);
    }

    static float fromNorm(const int p, float n)
    {
        const TinplateRange& r = kTinplateRanges[p];
        n = std::fmin(std::fmax(n, 0.0f), 1.0f);
        if (p == kParamWet || p == kParamDry)
            return normToLevel(n);
        if (logarithmic(p))
            return r.min * std::pow(r.max / r.min, n);
        if (stepped(p))
            return std::round(r.min + n * (r.max - r.min));
        return r.min + n * (r.max - r.min);
    }

    static float clampValue(const int p, const float v)
    {
        const TinplateRange& r = kTinplateRanges[p];
        return std::fmin(std::fmax(v, r.min), r.max);
    }

    static float segmentAt(const Rect& r, const float x, const int count)
    {
        const int i = static_cast<int>((x - r.x) / (r.w / count));
        return static_cast<float>(i < 0 ? 0 : i >= count ? count - 1 : i);
    }

    bool linked() const { return fValues[kParamLink] > 0.5f; }

    bool synced() const { return fValues[kParamSync] > 0.5f; }

    // pre-delay: the knob in ms, or the note value when locked
    bool knobVisible(const int i) const
    {
        if (simple() && advancedOnly(i))
            return false;
        if (i == kKnobPredelay || i == kKnobPredelay2)
            return !synced();
        if (i == kKnobNote || i == kKnobNote2)
            return synced();
        return true;
    }

    // linked: the dry and reverb faders are views of the parameter Mix
    bool viewOfMix(const int p) const { return linked() && !fLoading && (p == kParamDry || p == kParamWet); }

    // the parameter an edit of p writes
    int target(const int p) const { return viewOfMix(p) ? static_cast<int>(kParamMix) : p; }

    // faders at the levels of the mix (display only: the levels themselves are not written)
    void showMix()
    {
        fValues[kParamWet] = TinplateLaw::mixWetDb(fValues[kParamMix]);
        fValues[kParamDry] = TinplateLaw::mixDryDb(fValues[kParamMix]);
    }

    void changeValue(const int p, float v)
    {
        if (viewOfMix(p))
        {
            // linked, as the blend of the original: a fader sets the mix (both at most 0 dB)
            const float g = TinplateLaw::levelGain(std::fmin(v, 0.0f));
            const float mix = TinplateLaw::mixOfWetGain(p == kParamWet ? g : 1.0f - g);
            if (fValues[kParamMix] != mix)
            {
                fValues[kParamMix] = mix;
                setParameterValue(kParamMix, mix);
            }
            showMix();
            repaint();
            return;
        }
        if (fValues[p] == v)
            return;
        fValues[p] = v;
        setParameterValue(p, v);
        repaint();
    }

    // one complete edit gesture
    void setOnce(const int p, const float v)
    {
        const int t = target(p);
        editParameter(t, true);
        changeValue(p, v);
        editParameter(t, false);
    }

    // link or unlink the dry and reverb faders (parameters Link and Mix, applied by the DSP).
    // Linking: the dry fader sets the mix.  Unlinking: the levels take those shown (no jump).
    void toggleLink()
    {
        if (!linked())
        {
            const float g = TinplateLaw::levelGain(std::fmin(fValues[kParamDry], 0.0f));
            setOnce(kParamMix, TinplateLaw::mixOfWetGain(1.0f - g));
            setOnce(kParamLink, 1.0f);
            showMix();
        }
        else
        {
            const float wet = fValues[kParamWet], dry = fValues[kParamDry];
            setOnce(kParamLink, 0.0f);
            fValues[kParamWet] = fValues[kParamDry] = 1e9f;   // force the writes
            setOnce(kParamWet, wet);
            setOnce(kParamDry, dry);
        }
        repaint();
    }

    void toggle(const int p) { setOnce(p, fValues[p] > 0.5f ? 0.0f : 1.0f); }

    // interface only: no parameter, no effect on the sound; saved as a preference of the user
    void setTheme(const int theme)
    {
        if (theme == fTheme)
            return;
        fTheme = theme;
        fT = &kThemes[theme];
#ifndef TINPLATE_UI_DEMO_THEME
        TinplatePrefs::saveTheme(theme);
#endif
        repaint();
    }

    // ---- A / B: the active set is the live parameters, the other one is kept here

    void storeSlot(const int slot)
    {
        Slot& s = fSlots[slot];
        for (int i = 0; i < kPresetParamCount; ++i)
        {
            s.values[i] = fValues[i];
            s.presetValues[i] = fPresetValues[i];
        }
        s.preset = fPreset;
        s.user = fPresetUser;
        s.name = fPresetName;
        s.set = true;
    }

    void switchSlot(const int slot)
    {
        if (slot == fSlot)
            return;
        storeSlot(fSlot);
        fSlot = slot;
        if (!fSlots[slot].set)
            storeSlot(slot);   // first visit: starts as a copy of the other set
        const Slot s = fSlots[slot];
        loadValues(s.values);
        for (int i = 0; i < kPresetParamCount; ++i)
            fPresetValues[i] = s.presetValues[i];
        fPreset = s.preset;
        fPresetUser = s.user;
        fPresetName = s.name;
        writeABState();
        repaint();
    }

    void copySlot()
    {
        storeSlot(1 - fSlot);
        writeABState();
        repaint();
    }

    void writeABState()
    {
        const Slot& other = fSlots[1 - fSlot];
        std::string text = "slot=" + std::to_string(fSlot) + ";other=";
        for (int i = 0; i < kPresetParamCount; ++i)
            text += (i ? "," : "") + TinplateUserPresets::number(other.set ? other.values[i] : fValues[i]);
        setState(kStateKeys[kStateAB], text.c_str());
    }

    void readABState(const char* const value)
    {
        const char* const slot = std::strstr(value, "slot=");
        const char* const other = std::strstr(value, "other=");
        if (slot == nullptr || other == nullptr || (slot[5] != '0' && slot[5] != '1'))
            return;
        std::istringstream in(other + 6);
        in.imbue(std::locale::classic());
        // a set saved by an older version has fewer values: the missing ones take their defaults
        float values[kPresetParamCount];
        int count = 0;
        for (int i = 0; i < kPresetParamCount; ++i)
        {
            float v = 0.0f;
            if (!(in >> v) || !std::isfinite(v))
                break;
            values[i] = clampValue(i, v);
            count = i + 1;
            char comma = ',';
            if (!(in >> comma) || comma != ',')
                break;
        }
        if (count < kAbMinValues)
            return;
        for (int i = count; i < kPresetParamCount; ++i)
            values[i] = defaultValue(i);
        fSlot = slot[5] - '0';
        Slot& s = fSlots[1 - fSlot];
        for (int i = 0; i < kPresetParamCount; ++i)
            s.values[i] = s.presetValues[i] = values[i];
        s.preset = -1;
        s.user = false;
        s.name = fSlot == 0 ? "Set B" : "Set A";   // the preset of a saved set is not kept
        s.set = true;
        repaint();
    }

    // loads a set of values: one edit gesture per parameter, remembered to show the "*"
    void loadValues(const float values[kPresetParamCount])
    {
        fLoading = true;   // the values are taken as they are, link or not
        for (int i = 0; i < kPresetParamCount; ++i)
        {
            setOnce(i, values[i]);
            fPresetValues[i] = values[i];
        }
        fLoading = false;
        if (linked())
            showMix();
        repaint();
    }

    // RANDOM: the settings that shape the sound drawn uniformly over the travel of their knobs
    // (logarithmic ones too); the others kept
    void randomize()
    {
        static const int kDrawn[] = { kParamBandwidth, kParamTail, kParamDamping, kParamSize, kParamModDepth,
                                      kParamModRate, kParamPredelay, kParamLowCut, kParamHighCut, kParamWidth,
                                      kParamMonoBass, kParamSplit, kParamBandwidth2, kParamTail2, kParamDamping2,
                                      kParamSize2, kParamSmooth, kParamPredelay2 };
        float values[kPresetParamCount];
        for (int i = 0; i < kPresetParamCount; ++i)
            values[i] = fValues[i];
        std::uniform_real_distribution<float> draw(0.0f, 1.0f);
        for (const int p : kDrawn)
            if (!simple() || (p != kParamSplit && p != kParamBandwidth2 && p != kParamTail2 && p != kParamDamping2
                              && p != kParamSize2 && p != kParamPredelay2))
                values[p] = clampValue(p, fromNorm(p, draw(fRandom)));
        loadValues(values);
        fPreset = -1;
        fPresetUser = false;
        fPresetName = "Random";
    }

    void applyPreset(const int index)
    {
        if (TinplateMode::usesAdvanced(kTinplatePresets[index].values))
            setMode(true);
        loadValues(kTinplatePresets[index].values);
        fPreset = index;
        fPresetUser = false;
        fPresetName = kTinplatePresets[index].name;
    }

    // a saved preset, read from its file now (it may have been changed by another instance)
    void applyUserPreset(const std::string& name)
    {
        float values[kPresetParamCount];
        if (!TinplateUserPresets::load(name, values))
            return;
        if (TinplateMode::usesAdvanced(values))
            setMode(true);
        loadValues(values);
        fPreset = -1;
        fPresetUser = true;
        fPresetName = name;
    }

    // next (+1) or previous (-1) preset, factory presets then saved ones, in a loop
    void stepPreset(const int step)
    {
        fUserNames = TinplateUserPresets::list();
        const int n = kTinplatePresetCount + static_cast<int>(fUserNames.size());
        int pos = fPreset;
        if (fPresetUser)
        {
            pos = kTinplatePresetCount - 1;   // deleted meanwhile: between the two sections
            for (size_t j = 0; j < fUserNames.size(); ++j)
                if (TinplateUserPresets::sameName(fUserNames[j], fPresetName))
                    pos = kTinplatePresetCount + static_cast<int>(j);
        }
        pos = (pos + step + n) % n;
        if (pos < kTinplatePresetCount)
            applyPreset(pos);
        else
            applyUserPreset(fUserNames[pos - kTinplatePresetCount]);
    }

    bool isCurrentRow(const MenuRow& m) const
    {
        if (m.kind == kRowFactory)
            return !fPresetUser && fPreset == m.index;
        return m.kind == kRowUser && fPresetUser && TinplateUserPresets::sameName(fUserNames[m.index], fPresetName);
    }

    // ---- preset list: rows, read again from the folder each time the list opens

    void buildRows()
    {
        fUserNames = TinplateUserPresets::list();
        fRows.clear();
        float y = 4.0f;
        const auto add = [&](const int kind, const int index, const float h) {
            fRows.push_back({ kind, index, y, h });
            y += h;
        };
        add(kRowHeader, 0, kMenuHeaderH);
        for (int i = 0; i < kTinplatePresetCount; ++i)
            add(kRowFactory, i, kMenuItemH);
        add(kRowHeader, 1, kMenuHeaderH + 10.0f);
        if (fUserNames.empty())
            add(kRowNone, 0, kMenuItemH);
        for (size_t j = 0; j < fUserNames.size(); ++j)
            add(kRowUser, static_cast<int>(j), kMenuItemH);
        add(kRowDivider, 0, kMenuDividerH);
        add(kRowSave, 0, kMenuItemH);
        fMenuContentH = y + 4.0f;
        fMenuScroll = std::fmin(fMenuScroll, std::fmax(fMenuContentH - menuVisibleH(), 0.0f));
    }

    static float menuTop() { return kPreset.y + kPreset.h + 4.0f; }

    float menuVisibleH() const { return std::fmin(fMenuContentH, L().h - menuTop() - 8.0f); }

    Rect rowRect(const int i) const
    {
        return { kPreset.x, menuTop() + fRows[i].y - fMenuScroll, kPreset.w, fRows[i].h };
    }

    // cross that deletes a saved preset (on the right of its row)
    static Rect crossRect(const Rect& r) { return { r.x + r.w - 26.0f, r.y, 26.0f, r.h }; }

    int rowAt(const float x, const float y) const
    {
        const Rect list = { kPreset.x, menuTop(), kPreset.w, menuVisibleH() };
        if (!list.contains(x, y))
            return -1;
        for (int i = 0; i < static_cast<int>(fRows.size()); ++i)
            if (rowRect(i).contains(x, y))
                return i;
        return -1;
    }

    void openMenu()
    {
        fMenuScroll = 0.0f;
        buildRows();
        fMenuOpen = true;
        fMenuHover = fDeleteArmed = -1;
        fMenuOnCross = false;
        repaint();
    }

    void closeMenu()
    {
        fMenuOpen = false;
        fMenuHover = fDeleteArmed = -1;
        repaint();
    }

    void menuClick(const float x, const float y, const bool left)
    {
        const int row = rowAt(x, y);
        if (row < 0)
        {
            closeMenu();
            return;
        }
        if (!left)
            return;
        const MenuRow m = fRows[row];
        if (m.kind == kRowUser && crossRect(rowRect(row)).contains(x, y))
        {
            // first click arms, second click deletes (no undo)
            if (fDeleteArmed == row)
            {
                TinplateUserPresets::erase(fUserNames[m.index]);
                buildRows();
                fDeleteArmed = fMenuHover = -1;
            }
            else
                fDeleteArmed = row;
            repaint();
            return;
        }
        if (m.kind == kRowFactory)
        {
            closeMenu();
            applyPreset(m.index);
        }
        else if (m.kind == kRowUser)
        {
            const std::string name = fUserNames[m.index];
            closeMenu();
            applyUserPreset(name);
        }
        else if (m.kind == kRowSave)
        {
            closeMenu();
            startNaming();
        }
    }

    // ---- saving: the name is typed in the preset box

    void startNaming()
    {
        fUserNames = TinplateUserPresets::list();
        fNaming = true;
        fNameText = fPresetUser ? fPresetName : std::string();
        fNameError = false;
        repaint();
    }

    void cancelNaming()
    {
        fNaming = false;
        repaint();
    }

    static std::string trimmed(const std::string& s)
    {
        const size_t a = s.find_first_not_of(' ');
        if (a == std::string::npos)
            return std::string();
        return s.substr(a, s.find_last_not_of(' ') - a + 1);
    }

    void commitNaming()
    {
        const std::string name = trimmed(fNameText);
        if (!TinplateUserPresets::validName(name) || TinplateUserPresets::isFactoryName(name))
            return;   // the hint says why
        float values[kPresetParamCount];
        for (int i = 0; i < kPresetParamCount; ++i)
            values[i] = fValues[i];
        if (!TinplateUserPresets::save(name, values))
        {
            fNameError = true;
            repaint();
            return;
        }
        for (int i = 0; i < kPresetParamCount; ++i)
            fPresetValues[i] = values[i];
        fNaming = false;
        fPreset = -1;
        fPresetUser = true;
        fPresetName = name;
        repaint();
    }

    // what Enter will do with the name typed; error: Enter does nothing
    const char* namingHint(bool& error) const
    {
        const std::string name = trimmed(fNameText);
        error = true;
        if (fNameError)
            return "Could not write the preset file (folder not writable).";
        if (!name.empty() && TinplateUserPresets::isFactoryName(name))
            return "This is the name of a factory preset: choose another one.";
        if (!name.empty() && !TinplateUserPresets::validName(name))
            return "Invalid name: no dot at the end, not CON, PRN, AUX, NUL, COM1 or LPT1.";
        error = false;
        if (name.empty())
            return "Type a name. Enter: save. Esc: cancel.";
        for (const std::string& other : fUserNames)
            if (TinplateUserPresets::sameName(other, name))
                return "Enter: replace your preset of this name. Esc: cancel.";
        return "Enter: save (kept for all projects on this computer). Esc: cancel.";
    }

    bool presetModified() const
    {
        for (int i = 0; i < kPresetParamCount; ++i)
            if (!((i == kParamDry || i == kParamWet) && linked() && fPresetValues[kParamLink] > 0.5f)
                && std::fabs(fValues[i] - fPresetValues[i]) > 1e-4f)
                return true;
        return false;
    }

    void commitEdit(const bool apply)
    {
        if (fEdit < 0)
            return;
        if (apply && fEditText[0] != '\0')
        {
            char* end = nullptr;
            const float v = std::strtof(fEditText, &end);
            if (end != fEditText && std::isfinite(v))
            {
                const int p = knob(fEdit).param;
                setOnce(p, clampValue(p, v));
            }
        }
        fEdit = -1;
        repaint();
    }

    int knobAt(const float x, const float y) const
    {
        for (int i = 0; i < kNumKnobs; ++i)
        {
            if (!knobVisible(i))
                continue;
            const float dx = x - knob(i).cx, dy = y - knob(i).cy;
            if (isFader(knob(i).param))
            {
                if (std::fabs(dx) <= 16.0f && std::fabs(dy) <= knob(i).r + 10.0f)
                    return i;
                continue;
            }
            const float r = knob(i).r + 8.0f;
            if (dx * dx + dy * dy <= r * r)
                return i;
        }
        return -1;
    }

    // value typed with the keyboard: the number in the unit of the parameter
    void formatNumber(const int p, char* buf, const size_t size) const
    {
        const float v = fValues[p];
        const char* fmt = "%.1f";
        if (p <= kParamDamping || p == kParamBandwidth2 || p == kParamTail2 || p == kParamDamping2)
            fmt = "%.3f";
        else if (p == kParamModRate)
            fmt = "%.2f";
        else if (p == kParamPredelay || p == kParamLowCut || p == kParamHighCut || p == kParamWidth || p == kParamSize || p == kParamModDepth
                 || p == kParamThreshold
                 || p == kParamRelease || p == kParamFloor || p == kParamTrigger || p == kParamFade
                 || p == kParamWindow || p == kParamMonoBass || p == kParamSplit || p == kParamSize2
                 || p == kParamSmooth || p == kParamPredelay2 || p == kParamGateThreshold || p == kParamHold
                 || p == kParamGateFade || p == kParamShimmer)
            fmt = "%.0f";
        std::snprintf(buf, size, fmt, v);
    }

    // decay time of plate A (0) or B (1) at a frequency, s (infinite when frozen)
    double decaySeconds(const double hz, const int plate = 0) const
    {
        if (frozen())
            return INFINITY;
        return plate == 0
             ? TinplateRt60::seconds(fValues[kParamTail], fValues[kParamDamping], fValues[kParamSize] * 0.01f, hz,
                                     sampleRate())
             : TinplateRt60::seconds(fValues[kParamTail2], fValues[kParamDamping2], fValues[kParamSize2] * 0.01f, hz,
                                     sampleRate());
    }

    // sends of the two plates (as the DSP: constant power, exactly 1 and 0 at the ends)
    void sends(float g[2]) const
    {
        // simple mode: plate A alone, as the DSP
        const float split = simple() ? 0.0f : std::fmin(std::fmax(fValues[kParamSplit], 0.0f), 100.0f);
        const double a = 0.5 * M_PI * 0.01 * split;
        g[0] = split <= 0.0f ? 1.0f : split >= 100.0f ? 0.0f : static_cast<float>(std::cos(a));
        g[1] = split <= 0.0f ? 0.0f : split >= 100.0f ? 1.0f : static_cast<float>(std::sin(a));
    }

    // a plate gets input (its row lit, its curve drawn)
    bool plateInUse(const int plate) const
    {
        float g[2];
        sends(g);
        return g[plate] > 0.0f;
    }

    static void frequencyText(const double hz, char* buf, const size_t size)
    {
        if (hz <= 0.0)
            std::snprintf(buf, size, "open");
        else if (hz >= 1000.0)
            std::snprintf(buf, size, "%.1f kHz", hz / 1000.0);
        else
            std::snprintf(buf, size, "%.0f Hz", hz);
    }

    // short text under a knob; detail: the longer form of the tooltip title
    void valueText(const int p, char* buf, const size_t size, const bool detail) const
    {
        const float v = fValues[p];
        char f[24];
        switch (p)
        {
        // the plate knobs, small: the effect only (the value of the control in the tooltip)
        case kParamBandwidth:
        case kParamBandwidth2:
            frequencyText(TinplateLaw::onePoleCutoff(static_cast<float>(TinplateLaw::bandwidthCoef(v)), sampleRate()),
                          f, sizeof(f));
            if (detail)
                std::snprintf(buf, size, "%.3f (-3 dB at %s)", v, f);
            else
                std::snprintf(buf, size, "%s", f);
            break;
        case kParamDamping:
        case kParamDamping2:
            frequencyText(TinplateLaw::onePoleCutoff(static_cast<float>(TinplateLaw::dampingCoef(v)), sampleRate()),
                          f, sizeof(f));
            if (detail)
                std::snprintf(buf, size, "%.3f (-3 dB at %s)", v, f);
            else
                std::snprintf(buf, size, "%s", f);
            break;
        case kParamTail:
        case kParamTail2:
        {
            const bool two = p == kParamTail2;
            const double t = TinplateRt60::seconds(v, fValues[two ? kParamDamping2 : kParamDamping],
                                                   fValues[two ? kParamSize2 : kParamSize] * 0.01f, 500.0, sampleRate());
            if (detail)
                std::snprintf(buf, size, "%.3f (RT60 %.2f s at 500 Hz)", v, t);
            else
                std::snprintf(buf, size, "%.1f s", t);
            break;
        }
        case kParamSplit:
            if (detail)
            {
                float g[2];
                sends(g);
                std::snprintf(buf, size, "%.0f %% (plate A x %.2f, plate B x %.2f)", v, g[0], g[1]);
            }
            else if (v < 0.5f)
                std::snprintf(buf, size, "plate A");
            else if (v >= 99.5f)
                std::snprintf(buf, size, "plate B");
            else
                std::snprintf(buf, size, "%.0f %%", v);
            break;
        case kParamWet:
        case kParamDry:
            if (v <= kLevelOff + 0.05f)
                std::snprintf(buf, size, "off");
            else
                std::snprintf(buf, size, "%+.1f dB", v);
            break;
        case kParamPredelay: std::snprintf(buf, size, "%.0f ms", v); break;
        case kParamNote:
        case kParamNote2:
            std::snprintf(buf, size, detail ? "%s at the tempo of the host" : "%s  |  sync",
                          TinplateNote::kNames[TinplateNote::index(v)]);
            break;
        case kParamMonoBass:
            if (v <= kMonoBassOff + 0.05f)
                std::snprintf(buf, size, "off");
            else
                std::snprintf(buf, size, detail ? "%.0f Hz (mono below)" : "%.0f Hz", v);
            break;
        case kParamHighCut:
            if (v >= kHighCutOff - 0.5f)
                std::snprintf(buf, size, "off");
            else
                std::snprintf(buf, size, "%.1f kHz", v * 0.001f);
            break;
        case kParamLowCut:
            if (v <= kLowCutOff + 0.05f)
                std::snprintf(buf, size, "off");
            else
                std::snprintf(buf, size, "%.0f Hz", v);
            break;
        case kParamWidth:
        case kParamSize:
        case kParamSize2:
        case kParamModDepth: std::snprintf(buf, size, "%.0f %%", v); break;
        case kParamSmooth:
            if (v < 0.5f)
                std::snprintf(buf, size, detail ? "0 %% (the original)" : "off");
            else
                std::snprintf(buf, size, "%.0f %%", v);
            break;
        case kParamPredelay2: std::snprintf(buf, size, "%.0f ms", v); break;
        case kParamShimmer:
            if (v < 0.5f)
                std::snprintf(buf, size, "off");
            else
                std::snprintf(buf, size, "%.0f %%", v);
            break;
        case kParamInterval:
        {
            static const char* const kIntervalNames[TinplateShimmer::kCount] = {
                "octave down", "fourth", "fifth", "octave", "octave + fifth", "two octaves"
            };
            const int i = TinplateShimmer::index(v);
            if (detail)
                std::snprintf(buf, size, "%s semitones (%s)", TinplateShimmer::kNames[i], kIntervalNames[i]);
            else
                std::snprintf(buf, size, "%s st", TinplateShimmer::kNames[i]);
            break;
        }
        case kParamGateThreshold: std::snprintf(buf, size, "%.0f dBFS", v); break;
        case kParamHold:
        case kParamGateFade:
            if (v >= 999.5f)
                std::snprintf(buf, size, "%.2f s", v * 0.001f);
            else
                std::snprintf(buf, size, v < 9.95f ? "%.1f ms" : "%.0f ms", v);
            break;
        case kParamModRate:  std::snprintf(buf, size, "%.2f Hz", v); break;
        case kParamOutput: std::snprintf(buf, size, "%+.1f dB", v); break;
        case kParamDuck:
            if (v < 0.05f)
                std::snprintf(buf, size, "off");
            else
                std::snprintf(buf, size, detail ? "%.1f dB (largest cut of the reverb)" : "%.1f dB", v);
            break;
        case kParamThreshold:
        case kParamFloor:
        case kParamTrigger:   std::snprintf(buf, size, "%.0f dBFS", v); break;
        case kParamFade:      std::snprintf(buf, size, "%.0f ms", v); break;
        case kParamWindow:    std::snprintf(buf, size, v < 9.95f ? "%.1f ms" : "%.0f ms", v); break;
        case kParamAttack:    std::snprintf(buf, size, v < 9.95f ? "%.1f ms" : "%.0f ms", v); break;
        case kParamRelease:
            if (v >= 999.5f)
                std::snprintf(buf, size, "%.2f s", v * 0.001f);
            else
                std::snprintf(buf, size, "%.0f ms", v);
            break;
        default:           std::snprintf(buf, size, "%.2f", v); break;
        }
    }

    static std::string dbText(const float g)
    {
        char b[24];
        if (g <= 1e-6f)
            std::snprintf(b, sizeof(b), "-inf dB");
        else
            std::snprintf(b, sizeof(b), "%.1f dB", 20.0f * std::log10(g));
        return b;
    }

    void label(const float x, const float y, const float size, const Color& c, const int align,
               const char* str, const float spacing = 0.0f)
    {
        fontFaceId(fFont);
        fontSize(size);
        textLetterSpacing(spacing);
        fillColor(c);
        textAlign(align);
        text(x, y, str, nullptr);
    }

    void panel(const Rect& r)
    {
        if (r.w <= 0.0f)
            return;   // not in this mode
        beginPath();
        rect(r.x - 10, r.y - 10, r.w + 20, r.h + 24);
        roundedRect(r.x, r.y, r.w, r.h, 8);
        pathWinding(CW);
        fillPaint(boxGradient(r.x, r.y + 3, r.w, r.h, 10, 14, fT->panelShadow, transparent(fT->panelShadow)));
        fill();

        beginPath();
        roundedRect(r.x, r.y, r.w, r.h, 8);
        fillPaint(linearGradient(r.x, r.y, r.x, r.y + r.h, fT->panel0, fT->panel1));
        fill();
        strokeWidth(1.0f);
        strokeColor(fT->panelEdge);
        stroke();
    }

    // numbered section title: "1  INPUT  what it does"
    void sectionTitle(const Rect& r, const char* number, const char* title, const char* subtitle)
    {
        const float cx = r.x + 18, cy = r.y + 17;
        beginPath();
        circle(cx, cy, 8.5f);
        fillPaint(linearGradient(0, cy - 8, 0, cy + 8, fT->hot, fT->deep));
        fill();
        label(cx, cy + 0.5f, 10, fT->onAccent, ALIGN_CENTER | ALIGN_MIDDLE, number);
        label(cx + 15, cy, 11, fT->text, ALIGN_LEFT | ALIGN_MIDDLE, title, 2);
        label(r.x + r.w - 12, cy, 9, fT->faint, ALIGN_RIGHT | ALIGN_MIDDLE, subtitle, 0.5f);
    }

    void divider(const float x0, const float x1, const float y)
    {
        beginPath();
        moveTo(x0, y + 0.5f);
        lineTo(x1, y + 0.5f);
        strokeWidth(1.0f);
        strokeColor(fT->divider);
        stroke();
    }

    // small arrow in the gap between two sections: the signal goes from left to right
    void flowArrow(const float x, const float y)
    {
        beginPath();
        moveTo(x - 3, y - 7);
        lineTo(x + 4, y);
        lineTo(x - 3, y + 7);
        closePath();
        fillColor(fT->arrow);
        fill();
    }

    void button(const Rect& r, const bool on, const char* str, const float size = 11.0f)
    {
        beginPath();
        roundedRect(r.x, r.y, r.w, r.h, 5);
        fillPaint(linearGradient(r.x, r.y, r.x, r.y + r.h,
                                 on ? fT->btnOn0 : fT->btnOff0,
                                 on ? fT->btnOn1 : fT->btnOff1));
        fill();
        strokeWidth(1.0f);
        strokeColor(on ? fT->btnOnEdge : fHover == hoverOf(r) ? fT->hoverEdge : fT->panelEdge);
        stroke();
        if (str)
            label(r.x + r.w * 0.5f, r.y + r.h * 0.5f, size, on ? fT->onAccent : fT->dim, ALIGN_CENTER | ALIGN_MIDDLE, str, 1);
    }

    void led(const float x, const float y, const bool on)
    {
        if (on)
        {
            beginPath();
            circle(x, y, 10);
            fillPaint(radialGradient(x, y, 2, 10, fT->ledGlow, fT->ledGlowEnd));
            fill();
        }
        beginPath();
        circle(x, y, 4.0f);
        fillColor(on ? fT->ledOn : fT->ledOff);
        fill();
    }

    void segmented(const Rect& r, const char* const* labels, const int count, const int selected,
                   const float size)
    {
        const float sw = r.w / count;
        beginPath();
        roundedRect(r.x, r.y, r.w, r.h, 5);
        fillColor(fT->well);
        fill();
        strokeWidth(1.0f);
        strokeColor(fHover == hoverOf(r) ? fT->hoverEdge : fT->panelEdge);
        stroke();
        for (int i = 0; i < count; ++i)
        {
            if (i == selected)
            {
                beginPath();
                roundedRect(r.x + i * sw + 1.5f, r.y + 1.5f, sw - 3.0f, r.h - 3.0f, 4);
                fillPaint(linearGradient(0, r.y, 0, r.y + r.h, fT->sel0, fT->sel1));
                fill();
            }
            label(r.x + (i + 0.5f) * sw, r.y + r.h * 0.5f, size, i == selected ? fT->onAccent : fT->dim,
                  ALIGN_CENTER | ALIGN_MIDDLE, labels[i], 0.5f);
        }
    }

    int hoverOf(const Rect& r) const
    {
        for (int z = 0; z < kNumZones; ++z)
            if (zoneRect(z).x == r.x && zoneRect(z).y == r.y)
                return kHoverZoneBase + z;
        return -2;
    }

    // ------------------------------------------------------------------ parts

    void drawBackground()
    {
        beginPath();
        rect(0, 0, kW, L().h);
        fillPaint(linearGradient(0, 0, 0, L().h, fT->bg1, fT->bg0));
        fill();

        beginPath();
        rect(0, 0, kW, L().h);
        fillPaint(radialGradient(kW * 0.5f, L().h + 80, 40, 560, fT->bgGlow, transparent(fT->bgGlow)));
        fill();

        panel(L().secIn);
        panel(L().secTank);
        panel(L().secLoop);
        panel(L().secClear);
        panel(L().secTone);
        panel(L().secDuck);
        panel(L().secGate);
        panel(L().secMix);
        panel(L().history);
        panel(L().decay);
        flowArrow(L().secIn.x + L().secIn.w + 5, L().secIn.y + L().secIn.h * 0.5f);
        flowArrow(L().secTank.x + L().secTank.w + 5, L().secTank.y + L().secTank.h * 0.5f);
    }

    void drawHeader()
    {
        beginPath();
        rect(0, 0, kW, 56);
        fillPaint(linearGradient(0, 0, 0, 56, fT->header0, fT->header1));
        fill();
        beginPath();
        moveTo(0, 56.5f);
        lineTo(kW, 56.5f);
        strokeColor(fT->headerLine);
        strokeWidth(1.0f);
        stroke();

        fontFaceId(fFont);
        fontSize(30);
        textLetterSpacing(6);
        textAlign(ALIGN_LEFT | ALIGN_MIDDLE);
        fontBlur(10);
        fillColor(fT->brandGlow);
        text(26, 29, "TINPLATE", nullptr);
        fontBlur(0);
        fillPaint(linearGradient(0, 14, 0, 44, fT->ledOn, fT->hot));
        text(26, 29, "TINPLATE", nullptr);
        label(204, 31, 11, fT->dim, ALIGN_LEFT | ALIGN_MIDDLE, "REVERB", 3);

        // preset drop-down box
        beginPath();
        roundedRect(kPreset.x, kPreset.y, kPreset.w, kPreset.h, 5);
        fillColor(fT->well);
        fill();
        strokeWidth(1.0f);
        strokeColor(fMenuOpen || fNaming ? fT->gold : fHover == hoverOf(kPreset) ? fT->hoverEdge : fT->panelEdge);
        stroke();
        char name[64];
        if (fNaming)
        {
            std::snprintf(name, sizeof(name), "%s_", fNameText.c_str());
            label(kPreset.x + 12, kPreset.y + kPreset.h * 0.5f, 12, fT->gold, ALIGN_LEFT | ALIGN_MIDDLE, name, 0.5f);
        }
        else
        {
            std::snprintf(name, sizeof(name), "%s%s", fPresetName.c_str(), presetModified() ? " *" : "");
            label(kPreset.x + 12, kPreset.y + kPreset.h * 0.5f, 12, fT->text, ALIGN_LEFT | ALIGN_MIDDLE, name, 0.5f);
        }
        // arrow: down when closed, up when open
        const float ax = kPreset.x + kPreset.w - 14, ay = kPreset.y + kPreset.h * 0.5f, d = fMenuOpen ? -1.0f : 1.0f;
        beginPath();
        moveTo(ax - 5, ay - 2.5f * d);
        lineTo(ax + 5, ay - 2.5f * d);
        lineTo(ax, ay + 3.5f * d);
        closePath();
        fillColor(fMenuOpen ? fT->gold : fT->dim);
        fill();

        // A / B and copy
        const char* const ab[2] = { "A", "B" };
        segmented(kAB, ab, 2, fSlot, 11);
        button(kCopy, false, fSlot == 0 ? "A>B" : "B>A", 9);

        // freeze

        // theme
        segmented(kTheme, kThemeNames, TinplatePrefs::kThemeCount, fTheme, 9);

        // mode
        static const char* const kModeNames[2] = { "SIMPLE", "ADVANCED" };
        segmented(kMode, kModeNames, 2, simple() ? 0 : 1, 8.5f);

        // random: a one-shot button (no state)
        button(kRandom, false, "RANDOM", 8);

        // bypass
        const bool bypassed = fValues[kParamBypass] > 0.5f;
        button(kBypass, bypassed, nullptr);
        led(kBypass.x + 16, kBypass.y + kBypass.h * 0.5f, !bypassed);
        label(kBypass.x + kBypass.w * 0.5f + 9, kBypass.y + kBypass.h * 0.5f, 11.5f, bypassed ? fT->bypassText : fT->text,
              ALIGN_CENTER | ALIGN_MIDDLE, bypassed ? "BYPASSED" : "ACTIVE", 1.8f);
    }

    void drawInputSection()
    {
        sectionTitle(L().secIn, "1", "INPUT", "");
        // three knobs of the same size, one above the other: the pre-delays of the plates, the split
        drawKnob(synced() ? kKnobNote : kKnobPredelay);
        button(L().sync, synced(), "SYNC", 8.5f);
        button(L().stereo, fValues[kParamStereoIn] > 0.5f, "STEREO", 8.5f);
        if (simple())
            return;
        // pre-delay of plate B, dimmed when plate B gets no input
        globalAlpha(plateInUse(1) ? 1.0f : 0.35f);
        drawKnob(synced() ? kKnobNote2 : kKnobPredelay2);
        globalAlpha(1.0f);
        divider(L().secIn.x + 12, L().secIn.x + L().secIn.w - 12, 274);
        drawKnob(kKnobSplit);
        // the ends of the split: plate A, plate B
        const KnobDef k = knob(kKnobSplit);
        const float e = k.r + 22.0f;
        plateBadge(k.cx + e * std::cos(kArcStart), k.cy + e * std::sin(kArcStart), 0, plateInUse(0));
        plateBadge(k.cx + e * std::cos(kArcStart + kArcSweep), k.cy + e * std::sin(kArcStart + kArcSweep), 1,
                   plateInUse(1));
    }

    // colour of plate A (brass) or B (copper)
    Color plateColor(const int plate) const { return plate == 0 ? fT->gold : fT->plateB; }

    // small disc with the letter of a plate, in its colour; lit when the plate gets input
    void plateBadge(const float cx, const float cy, const int plate, const bool lit)
    {
        beginPath();
        circle(cx, cy, 7.5f);
        fillColor(lit ? plateColor(plate) : fT->deepWell);
        fill();
        label(cx, cy + 0.5f, 9.5f, lit ? fT->panel1 : fT->faint, ALIGN_CENTER | ALIGN_MIDDLE, plate == 0 ? "A" : "B");
    }

    void drawTankSection()
    {
        const bool frozen = this->frozen();
        sectionTitle(L().secTank, "2", simple() ? "PLATE" : "PLATES", simple() ? "the tank of the original"
                                                                             : "two tanks of the original");
        // one row per plate: bandwidth, tail, damping, size, then its decay time at 500 Hz; a plate
        // without input is dimmed
        static const int kRows[2][4] = { { kKnobBandwidth, kKnobTail, kKnobDamping, kKnobSize },
                                         { kKnobBandwidth2, kKnobTail2, kKnobDamping2, kKnobSize2 } };
        const float cx = L().rt.x + L().rt.w * 0.5f;
        for (int row = 0; row < (simple() ? 1 : 2); ++row)
        {
            const bool used = plateInUse(row);
            if (!simple())
                plateBadge(L().secTank.x + 16, kGridY[row], row, used);
            const float a = used ? 1.0f : 0.35f;
            for (int c = 0; c < 4; ++c)
            {
                // tail and damping do not act while frozen; size does (pitch glide of the frozen sound)
                globalAlpha(frozen && (c == 1 || c == 2) ? 0.35f * a : a);
                drawKnob(kRows[row][c]);
            }
            globalAlpha(used ? 1.0f : 0.4f);
            char b[32];
            if (frozen)
                std::snprintf(b, sizeof(b), "infinite");
            else
                std::snprintf(b, sizeof(b), "%.2f s", decaySeconds(500.0, row));
            label(cx, kGridY[row] - 14, 8.5f, fT->dim, ALIGN_CENTER | ALIGN_MIDDLE, "RT60 500 HZ", 0.8f);
            label(cx, kGridY[row] + 6, 15, plateColor(row), ALIGN_CENTER | ALIGN_MIDDLE, b, 1);
            globalAlpha(1.0f);
        }
        if (!simple())
            divider(L().secTank.x + 12, L().secTank.x + L().secTank.w - 12, 226);
    }

    void drawLoopSection()
    {
        const bool frozen = this->frozen();
        sectionTitle(L().secLoop, "3", "LOOP", simple() ? "" : "both plates");
        if (frozen)
            globalAlpha(0.35f);   // the modulation stops while frozen
        drawKnob(kKnobModDepth);
        drawKnob(kKnobModRate);
        button(L().drift, fValues[kParamModShape] > 0.5f, "DRIFT", 8.5f);
        globalAlpha(1.0f);
        if (!simple())
            divider(L().secLoop.x + 12, L().secLoop.x + L().secLoop.w - 12, 214);
        drawKnob(kKnobSmooth);
        if (frozen)
            globalAlpha(0.35f);   // no shimmer while frozen
        drawKnob(kKnobShimmer);
        if (fValues[kParamShimmer] < 0.5f)
            globalAlpha(0.35f);
        drawKnob(kKnobInterval);
        globalAlpha(1.0f);
        ledButton(L().freeze, frozen, "FREEZE");
    }

    void drawToneSection()
    {
        sectionTitle(L().secTone, simple() ? "4" : "5", "TONE & WIDTH", "of the reverb");
        drawKnob(kKnobLowCut);
        drawKnob(kKnobHighCut);
        drawKnob(kKnobWidth);
        drawKnob(kKnobMonoBass);
    }

    void drawMixSection()
    {
        sectionTitle(L().secMix, simple() ? "5" : "8", "MIX", "");
        // scale of the dry and reverb faders, on the left of the dry one
        const KnobDef& f = knob(kKnobDry);
        const float marks[] = { 6.0f, 0.0f, -12.0f, -24.0f, -40.0f, -60.0f };
        for (const float db : marks)
        {
            char b[8];
            std::snprintf(b, sizeof(b), db <= kLevelOff ? "-inf" : db > 0.0f ? "+%.0f" : "%.0f", db);
            label(f.cx - 15, f.cy + f.r - 2.0f * f.r * levelToNorm(db), 7.5f, fT->faint, ALIGN_RIGHT | ALIGN_MIDDLE, b);
        }
        drawKnob(kKnobDry);
        drawKnob(kKnobWet);
        drawKnob(kKnobOutput);
        drawLink();
        drawMeters();
    }

    void drawDuckSection()
    {
        const bool off = fValues[kParamDuck] < 0.05f;
        sectionTitle(L().secDuck, "6", "DUCKING", "");
        drawKnob(kKnobDuck);
        if (off)
            globalAlpha(0.35f);   // no effect while the depth is 0
        drawKnob(kKnobThreshold);
        drawKnob(kKnobAttack);
        drawKnob(kKnobRelease);
        globalAlpha(1.0f);

        // cut of the reverb, 0 .. 30 dB, growing from the left
        const Rect& m = L().duckMeter;
        const float cy = m.y + m.h * 0.5f;
        label(m.x - 8, cy, 9.5f, fT->text, ALIGN_RIGHT | ALIGN_MIDDLE, "CUT", 1);
        beginPath();
        roundedRect(m.x, m.y, m.w, m.h, 2);
        fillColor(fT->deepWell);
        fill();
        strokeWidth(1.0f);
        strokeColor(fT->meterEdge);
        stroke();
        const float f = std::fmin(std::fmax(fValues[kParamMeterDuck] / 30.0f, 0.0f), 1.0f);
        if (f > 0.002f)
        {
            beginPath();
            roundedRect(m.x + 1.5f, m.y + 1.5f, (m.w - 3.0f) * f, m.h - 3.0f, 1.5f);
            fillPaint(linearGradient(m.x, 0, m.x + m.w, 0, fT->deep, fT->hot));
            fill();
        }
        beginPath();
        for (int d = 10; d < 30; d += 10)
        {
            const float x = m.x + 1.5f + (m.w - 3.0f) * d / 30.0f;
            moveTo(x + 0.5f, m.y - 2);
            lineTo(x + 0.5f, m.y + m.h + 2);
        }
        strokeColor(fT->grid);
        stroke();
        char b[16];
        std::snprintf(b, sizeof(b), fValues[kParamMeterDuck] < 0.05f ? "0.0" : "-%.1f", fValues[kParamMeterDuck]);
        label(m.x + m.w + 8, cy, 9.5f, fT->dim, ALIGN_LEFT | ALIGN_MIDDLE, b);
    }

    // a switch with a LED (freeze)
    void ledButton(const Rect& r, const bool on, const char* str)
    {
        button(r, on, nullptr);
        led(r.x + 14, r.y + r.h * 0.5f, on);
        label(r.x + r.w * 0.5f + 8, r.y + r.h * 0.5f, 9.5f, on ? fT->onAccent : fT->dim, ALIGN_CENTER | ALIGN_MIDDLE, str, 1.2f);
    }

    void drawClearSection()
    {
        const bool on = fValues[kParamClear] > 0.5f;
        sectionTitle(L().secClear, "4", "CLEAR", "");
        button(L().clearBtn, on, "CLEAR", 8.5f);

        const int state = static_cast<int>(fValues[kParamMeterClear] + 0.5f);
        const char* text = !on ? "off" : state == 2 ? "CLEARED" : state == 1 ? "ARMED" : "waiting";
        const Color c = !on ? fT->faint : state == 2 ? fT->hot : state == 1 ? fT->gold : fT->dim;
        label(L().clearState.x, L().clearState.y + L().clearState.h * 0.5f, 9.5f, c, ALIGN_LEFT | ALIGN_MIDDLE, text, 1.0f);

        if (!on)
            globalAlpha(0.35f);   // no effect while clear is off
        drawKnob(kKnobFloor);
        drawKnob(kKnobTrigger);
        drawKnob(kKnobFade);
        drawKnob(kKnobWindow);
        globalAlpha(1.0f);
    }

    void drawGateSection()
    {
        const bool on = fValues[kParamGate] > 0.5f;
        sectionTitle(L().secGate, "7", "GATE", "");
        button(L().gateBtn, on, "GATE", 8.5f);
        const float g = fValues[kParamMeterGate];
        const char* text = !on ? "off" : g >= 0.999f ? "OPEN" : g <= 0.0f ? "CLOSED" : "closing";
        const Color c = !on ? fT->faint : g >= 0.999f ? fT->hot : g <= 0.0f ? fT->gold : fT->dim;
        label(L().gateState.x, L().gateState.y + L().gateState.h * 0.5f, 9.5f, c, ALIGN_LEFT | ALIGN_MIDDLE, text, 1.0f);
        if (!on)
            globalAlpha(0.35f);   // no effect while the gate is off
        drawKnob(kKnobGateThreshold);
        drawKnob(kKnobHold);
        drawKnob(kKnobGateFade);
        globalAlpha(1.0f);
    }

    // chain between the dry and reverb faders: whole when linked, broken when not
    void drawLink()
    {
        const float cx = L().link.x + L().link.w * 0.5f, cy = L().link.y + L().link.h * 0.5f;
        const bool hover = fHover == hoverOf(L().link);
        strokeWidth(1.6f);
        strokeColor(linked() ? fT->gold : hover ? fT->text : fT->dim);
        beginPath();
        if (linked())
        {
            roundedRect(cx - 9.5f, cy - 3.5f, 11.0f, 7.0f, 3.5f);
            roundedRect(cx - 1.5f, cy - 3.5f, 11.0f, 7.0f, 3.5f);
        }
        else
        {
            roundedRect(cx - 11.0f, cy - 3.5f, 9.0f, 7.0f, 3.5f);
            roundedRect(cx + 2.0f, cy - 3.5f, 9.0f, 7.0f, 3.5f);
            moveTo(cx - 1.0f, cy - 5.0f);
            lineTo(cx - 0.2f, cy - 8.0f);
            moveTo(cx + 1.0f, cy + 5.0f);
            lineTo(cx + 0.2f, cy + 8.0f);
        }
        stroke();
    }

    // vertical fader: track, fill from the bottom to the cap, ticks, label and value below
    void drawFader(const int i)
    {
        const KnobDef& k = knob(i);
        const int p = k.param;
        const bool active = i == fHover || i == fDrag || i == fEdit;
        const float n = toNorm(p, fValues[p]);
        const float top = k.cy - k.r, bottom = k.cy + k.r, y = bottom - 2.0f * k.r * n;

        beginPath();
        roundedRect(k.cx - 3.0f, top - 3.0f, 6.0f, 2.0f * k.r + 6.0f, 3.0f);
        fillColor(fT->deepWell);
        fill();
        if (n > 0.001f)
        {
            beginPath();
            roundedRect(k.cx - 3.0f, y, 6.0f, bottom + 3.0f - y, 3.0f);
            fillPaint(linearGradient(0, bottom, 0, top, fT->deep, active ? fT->gold : fT->hot));
            fill();
        }
        // ticks: 0 dB and the marks of the scale
        beginPath();
        if (p == kParamOutput)
        {
            for (float db = -24.0f; db <= 12.0f; db += 12.0f)
            {
                const float ty = bottom - 2.0f * k.r * toNorm(p, db);
                moveTo(k.cx + 8.0f, ty + 0.5f);
                lineTo(k.cx + (db == 0.0f ? 15.0f : 12.0f), ty + 0.5f);
            }
        }
        else
        {
            const float marks[] = { 6.0f, 0.0f, -12.0f, -24.0f, -40.0f };
            for (const float db : marks)
            {
                const float ty = bottom - 2.0f * k.r * levelToNorm(db);
                moveTo(k.cx - 12.0f, ty + 0.5f);
                lineTo(k.cx - (db == 0.0f ? 7.0f : 9.0f), ty + 0.5f);
            }
        }
        strokeWidth(1.0f);
        strokeColor(fT->grid);
        stroke();

        // cap
        beginPath();
        roundedRect(k.cx - 13.0f, y - 6.0f + 2.0f, 26.0f, 12.0f, 3.0f);
        fillColor(fT->knobShadow);
        fill();
        beginPath();
        roundedRect(k.cx - 13.0f, y - 6.0f, 26.0f, 12.0f, 3.0f);
        fillPaint(linearGradient(0, y - 6.0f, 0, y + 6.0f, fT->knob0, fT->knob1));
        fill();
        strokeWidth(1.0f);
        strokeColor(fT->knobEdge);
        stroke();
        beginPath();
        moveTo(k.cx - 9.0f, y + 0.5f);
        lineTo(k.cx + 9.0f, y + 0.5f);
        strokeWidth(1.6f);
        strokeColor(active ? fT->gold : fT->pointer);
        stroke();

        char buf[48];
        valueText(p, buf, sizeof(buf), false);
        label(k.cx, bottom + 19.0f, 9.5f, fT->text, ALIGN_CENTER | ALIGN_MIDDLE, k.label, 1.0f);
        const float vy = bottom + 33.0f;
        if (i == fEdit)
        {
            const float bw = 46.0f, bx = k.cx - bw * 0.5f;
            beginPath();
            roundedRect(bx, vy - 9, bw, 18, 4);
            fillColor(fT->deepWell);
            fill();
            strokeWidth(1.0f);
            strokeColor(fT->gold);
            stroke();
            char e[40];
            std::snprintf(e, sizeof(e), "%s_", fEditText);
            label(k.cx, vy, 10.5f, fT->gold, ALIGN_CENTER | ALIGN_MIDDLE, e);
        }
        else
            label(k.cx, vy, 9.5f, active ? fT->gold : fT->dim, ALIGN_CENTER | ALIGN_MIDDLE, buf);
    }

    void drawKnob(const int i)
    {
        if (simple() && advancedOnly(i))
            return;
        const KnobDef& k = knob(i);
        const int p = k.param;
        if (isFader(p))
        {
            drawFader(i);
            return;
        }
        const bool active = i == fHover || i == fDrag || i == fEdit;
        const float n = toNorm(p, fValues[p]);
        const float a = kArcStart + n * kArcSweep;
        const bool big = k.r >= 30.0f;
        const float track = k.r + (big ? 9.0f : 6.0f);
        const float tw = big ? 5.0f : 3.5f;

        beginPath();
        arc(k.cx, k.cy, track, kArcStart, kArcStart + kArcSweep, CW);
        lineCap(ROUND);
        strokeWidth(tw);
        strokeColor(fT->deepWell);
        stroke();

        if (n > 0.001f)
        {
            beginPath();
            arc(k.cx, k.cy, track, kArcStart, a, CW);
            strokeWidth(tw * 3.2f);
            strokeColor(active ? fT->arcGlowActive : fT->arcGlow);
            stroke();

            beginPath();
            arc(k.cx, k.cy, track, kArcStart, a, CW);
            strokeWidth(tw);
            strokePaint(linearGradient(k.cx - track, k.cy + track, k.cx + track, k.cy - track, fT->deep,
                                       active ? fT->gold : fT->hot));
            stroke();
        }

        beginPath();
        circle(k.cx, k.cy + 4, k.r + 2);
        fillPaint(radialGradient(k.cx, k.cy + 4, k.r - 4, k.r + 8, fT->knobShadow, transparent(fT->knobShadow)));
        fill();

        beginPath();
        circle(k.cx, k.cy, k.r);
        fillPaint(linearGradient(k.cx, k.cy - k.r, k.cx, k.cy + k.r, fT->knob0, fT->knob1));
        fill();
        beginPath();
        circle(k.cx, k.cy, k.r * 0.84f);
        fillPaint(radialGradient(k.cx - k.r * 0.3f, k.cy - k.r * 0.4f, 2, k.r * 1.1f,
                                 fT->knobIn0, fT->knobIn1));
        fill();
        strokeWidth(1.0f);
        strokeColor(fT->knobEdge);
        stroke();

        const float ca = std::cos(a), sa = std::sin(a);
        beginPath();
        moveTo(k.cx + ca * k.r * 0.30f, k.cy + sa * k.r * 0.30f);
        lineTo(k.cx + ca * k.r * 0.78f, k.cy + sa * k.r * 0.78f);
        lineCap(ROUND);
        strokeWidth(big ? 4.0f : 3.0f);
        strokeColor(fT->pointerGlow);
        stroke();
        strokeWidth(big ? 2.2f : 1.8f);
        strokeColor(active ? fT->gold : fT->pointer);
        stroke();

        char buf[48];
        valueText(p, buf, sizeof(buf), false);
        const bool small = k.r <= 18.0f;
        const float gap = big ? 24.0f : small ? 14.0f : 17.0f;
        label(k.cx, k.cy + k.r + gap, big ? 12.5f : small ? 10 : 11, fT->text, ALIGN_CENTER | ALIGN_MIDDLE, k.label,
              big ? 3 : small ? 1.0f : 1.5f);
        const float vx = k.cx, vy = k.cy + k.r + gap + (big ? 16.0f : small ? 13.0f : 15.0f);

        if (i == fEdit)
        {
            const float bw = 76.0f, bx = vx - bw * 0.5f;
            beginPath();
            roundedRect(bx, vy - 10, bw, 20, 4);
            fillColor(fT->deepWell);
            fill();
            strokeWidth(1.0f);
            strokeColor(fT->gold);
            stroke();
            char e[40];
            std::snprintf(e, sizeof(e), "%s_", fEditText);
            label(bx + bw * 0.5f, vy, 12, fT->gold, ALIGN_CENTER | ALIGN_MIDDLE, e);
        }
        else
        {
            label(vx, vy, big ? 12 : 11, active ? fT->gold : fT->dim, ALIGN_CENTER | ALIGN_MIDDLE, buf);
        }
    }

    // vertical peak meter, -60 .. +6 dBFS, its name under it
    void meterBar(const int row, const char* name, const float db)
    {
        const float x = L().meterX[row], h = L().meterBottom - L().meterTop;
        beginPath();
        roundedRect(x, L().meterTop, L().meterW, h, 2);
        fillColor(fT->deepWell);
        fill();
        strokeWidth(1.0f);
        strokeColor(fT->meterEdge);
        stroke();
        const float f = std::fmin(std::fmax((db + 60.0f) / 66.0f, 0.0f), 1.0f);
        if (f > 0.002f)
        {
            const float top = L().meterBottom - 1.5f - (h - 3.0f) * f;
            beginPath();
            roundedRect(x + 1.5f, top, L().meterW - 3.0f, L().meterBottom - 1.5f - top, 1.5f);
            fillPaint(linearGradient(0, L().meterBottom, 0, L().meterTop, fT->deep, row == 1 ? fT->hot : fT->gold));
            fill();
        }
        // 0 dBFS tick
        const float y0 = L().meterBottom - 1.5f - (h - 3.0f) * (60.0f / 66.0f);
        beginPath();
        moveTo(x - 2, y0 + 0.5f);
        lineTo(x + L().meterW + 2, y0 + 0.5f);
        strokeColor(fT->gridZero);
        stroke();
        label(x + L().meterW * 0.5f, L().meterBottom + 19.0f, 7.5f, fT->text, ALIGN_CENTER | ALIGN_MIDDLE, name);
    }

    void drawMeters()
    {
        meterBar(0, "IN", fValues[kParamMeterIn]);
        meterBar(1, "REV", fValues[kParamMeterWet]);
        meterBar(2, "OUT", fValues[kParamMeterOut]);
        // dBFS scale on the left of the bars
        const float h = L().meterBottom - L().meterTop;
        const float marks[] = { 0.0f, -12.0f, -24.0f, -36.0f, -48.0f, -60.0f };
        for (const float db : marks)
        {
            const float y = L().meterBottom - 1.5f - (h - 3.0f) * ((db + 60.0f) / 66.0f);
            char b[8];
            std::snprintf(b, sizeof(b), "%.0f", db);
            label(L().meterX[0] - 4.0f, y, 7, fT->faint, ALIGN_RIGHT | ALIGN_MIDDLE, b);
        }
    }

    // tone of the wet signal, dB: bandwidth low-passes of the plates (powers weighted by the sends),
    // low and high cut (2nd-order Butterworth)
    double toneDb(const double hz) const
    {
        const double sr = sampleRate();
        float s[2];
        sends(s);
        const double g1 = TinplateLaw::onePoleGain(static_cast<float>(TinplateLaw::bandwidthCoef(fValues[kParamBandwidth])),
                                                   hz, sr);
        const double g2 = TinplateLaw::onePoleGain(static_cast<float>(TinplateLaw::bandwidthCoef(fValues[kParamBandwidth2])),
                                                   hz, sr);
        double g = std::sqrt(s[0] * s[0] * g1 * g1 + s[1] * s[1] * g2 * g2);
        const float lc = fValues[kParamLowCut];
        if (lc > kLowCutOff)
        {
            const double r4 = std::pow(hz / lc, 4.0);
            g *= std::sqrt(r4 / (1.0 + r4));
        }
        const float hc = fValues[kParamHighCut];
        if (hc < kHighCutOff)
        {
            const double r4 = std::pow(hz / std::fmin(hc, 0.45 * sr), 4.0);
            g *= std::sqrt(1.0 / (1.0 + r4));
        }
        return 20.0 * std::log10(std::fmax(g, 1e-6));
    }

    void drawDecayPlot()
    {
        const Rect& r = L().plot;
        const double sr = sampleRate();
        const double fmax = std::fmin(20000.0, 0.5 * sr);
        const auto fx = [&](const double hz) {
            return r.x + r.w * static_cast<float>(std::log(hz / 20.0) / std::log(1000.0));
        };

        // legend
        label(L().decay.x + 12, L().decay.y + 16, 10, fT->text, ALIGN_LEFT | ALIGN_MIDDLE, "DECAY TIME", 1);
        label(L().decay.x + 12, L().decay.y + 30, 10, fT->text, ALIGN_LEFT | ALIGN_MIDDLE, "AND TONE", 1);
        beginPath();
        moveTo(L().decay.x + 12, L().decay.y + 56.5f);
        lineTo(L().decay.x + 26, L().decay.y + 56.5f);
        lineCap(ROUND);
        strokeWidth(2.0f);
        strokeColor(fT->gold);
        stroke();
        label(L().decay.x + 32, L().decay.y + 56, 9.5f, fT->dim, ALIGN_LEFT | ALIGN_MIDDLE,
              simple() ? "RT60 (s)" : "RT60 A (s)", 0.3f);
        if (!simple())
        {
            beginPath();
            moveTo(L().decay.x + 12, L().decay.y + 74.5f);
            lineTo(L().decay.x + 26, L().decay.y + 74.5f);
            strokeWidth(2.0f);
            strokeColor(fT->plateB);
            stroke();
            label(L().decay.x + 32, L().decay.y + 74, 9.5f, fT->dim, ALIGN_LEFT | ALIGN_MIDDLE, "RT60 B (s)", 0.3f);
        }
        const float yTone = L().decay.y + (simple() ? 74.0f : 92.0f);
        beginPath();
        for (float xx = L().decay.x + 12; xx < L().decay.x + 26; xx += 5.0f)
        {
            moveTo(xx, yTone + 0.5f);
            lineTo(xx + 2.5f, yTone + 0.5f);
        }
        strokeWidth(1.6f);
        strokeColor(fT->tone);
        stroke();
        label(L().decay.x + 32, yTone, 9.5f, fT->dim, ALIGN_LEFT | ALIGN_MIDDLE, "tone (dB)", 0.3f);

        beginPath();
        rect(r.x, r.y, r.w, r.h);
        fillColor(fT->plot);
        fill();

        // time scale: 2, 4, 6, 8, 10, 12, 16, 20, 24 or 32 s full scale
        double top = 0.0;
        for (int j = 0; j <= 60; ++j)
        {
            const double hz = 20.0 * std::pow(fmax / 20.0, j / 60.0);
            for (int pl = 0; pl < 2; ++pl)
                if (plateInUse(pl))
                    top = std::fmax(top, frozen() ? 0.0 : decaySeconds(hz, pl));
        }
        const double full = frozen() ? 6.0 : top <= 1.9 ? 2.0 : top <= 3.8 ? 4.0 : top <= 5.7 ? 6.0
                          : top <= 7.6 ? 8.0 : top <= 9.5 ? 10.0 : top <= 11.4 ? 12.0 : top <= 15.2 ? 16.0
                          : top <= 19.0 ? 20.0 : top <= 22.8 ? 24.0 : 32.0;
        const auto ty = [&](const double s) {
            return r.y + r.h * (1.0f - static_cast<float>(std::fmin(s / full, 1.0)));
        };
        const auto dy = [&](const double d) {
            return r.y + r.h * static_cast<float>(std::fmin(std::fmax(-d / 30.0, 0.0), 1.0));
        };

        // grid: octaves, seconds
        strokeWidth(1.0f);
        beginPath();
        const double grid[] = { 50, 100, 200, 500, 1000, 2000, 5000, 10000 };
        for (const double hz : grid)
        {
            moveTo(fx(hz) + 0.5f, r.y);
            lineTo(fx(hz) + 0.5f, r.y + r.h);
        }
        for (double s = full / 4.0; s < full; s += full / 4.0)
        {
            moveTo(r.x, ty(s) + 0.5f);
            lineTo(r.x + r.w, ty(s) + 0.5f);
        }
        strokeColor(fT->grid);
        stroke();
        const char* const gridNames[] = { "50", "100", "200", "500", "1k", "2k", "5k", "10k" };
        for (int j = 0; j < 8; ++j)
            label(fx(grid[j]), r.y + r.h + 8, 8, fT->faint, ALIGN_CENTER | ALIGN_MIDDLE, gridNames[j]);
        label(r.x + r.w, r.y + r.h + 8, 8, fT->faint, ALIGN_RIGHT | ALIGN_MIDDLE, "Hz");
        for (double s = 0.0; s <= full + 1e-9; s += full / 4.0)
        {
            char b[16];
            std::snprintf(b, sizeof(b), "%g", s);
            label(r.x - 5, ty(s), 8, Color(fT->gold, fT->faint, 0.4f), ALIGN_RIGHT | ALIGN_MIDDLE, b);
        }
        for (int d = 0; d <= 30; d += 10)
        {
            char b[8];
            std::snprintf(b, sizeof(b), "%d", -d);
            label(r.x + r.w + 5, dy(-d), 8, Color(fT->tone, fT->faint, 0.4f), ALIGN_LEFT | ALIGN_MIDDLE, b);
        }

        save();
        scissor(r.x, r.y - 2, r.w, r.h + 4);
        const int n = 120;
        const float xEnd = fx(fmax);
        // tone (dashed)
        {
            beginPath();
            for (int j = 0; j <= n; ++j)
            {
                const double hz = 20.0 * std::pow(fmax / 20.0, static_cast<double>(j) / n);
                const float x = fx(hz), y = dy(toneDb(hz));
                if (j % 2 == 0)
                    moveTo(x, y);
                else
                    lineTo(x, y);
            }
            lineCap(ROUND);
            strokeWidth(1.6f);
            strokeColor(fT->tone);
            stroke();
        }
        // decay time of each plate with input, in its colour (B under A)
        for (int pl = 1; pl >= 0; --pl)
        {
            if (!plateInUse(pl))
                continue;
            for (int pass = 0; pass < 2; ++pass)
            {
                beginPath();
                for (int j = 0; j <= n; ++j)
                {
                    const double hz = 20.0 * std::pow(fmax / 20.0, static_cast<double>(j) / n);
                    const float y = frozen() ? r.y + 1.0f : ty(decaySeconds(hz, pl));
                    if (j == 0)
                        moveTo(fx(hz), y);
                    else
                        lineTo(fx(hz), y);
                }
                lineCap(ROUND);
                lineJoin(ROUND);
                strokeWidth(pass == 0 ? 7.0f : 2.2f);
                strokeColor(pass == 0 ? (pl == 0 ? fT->curveGlow : fT->plateBGlow) : plateColor(pl));
                stroke();
            }
        }
        restore();
        if (xEnd < r.x + r.w - 1.0f)
            label(xEnd + 6, r.y + r.h * 0.5f, 8.5f, fT->faint, ALIGN_LEFT | ALIGN_MIDDLE, "Nyquist");
        if (frozen())
            label(r.x + r.w * 0.5f, r.y + 16, 10, fT->gold, ALIGN_CENTER | ALIGN_MIDDLE, "FROZEN: infinite decay", 1);
    }

    // ---- history

    int historyPoints() const { return kHistSeconds[fHistLength] * 40 + 1; }

    // value j (0: oldest) of a series over the length shown
    float histAt(const int series, const int j) const
    {
        return fHist[series][(fHistPos + 1 + (kHistorySize - historyPoints()) + j) % kHistorySize];
    }

    // a dashed horizontal line at a level, named at the left (ducking) or right (clear) end of the plot
    void histLevel(const float y, const Color& c, const char* name, const bool left, const float shift = 0.0f)
    {
        const Rect& r = L().histPlot;
        beginPath();
        for (float xx = r.x; xx < r.x + r.w; xx += 8.0f)
        {
            moveTo(xx, y + 0.5f);
            lineTo(xx + 4.0f, y + 0.5f);
        }
        strokeWidth(1.0f);
        strokeColor(c);
        stroke();
        if (left)
            label(r.x + 4 + shift, y - 5, 7.5f, c, ALIGN_LEFT | ALIGN_MIDDLE, name, 0.5f);
        else
            label(r.x + r.w - 4, y - 5, 7.5f, c, ALIGN_RIGHT | ALIGN_MIDDLE, name, 0.5f);
    }

    void legendLine(const float x, const float y, const Color& c, const char* name, const int style)
    {
        beginPath();
        if (style == 1)   // shaded box (cut)
        {
            rect(x, y - 4, 14, 8);
            Color shade(c);
            shade.alpha = 0.3f;
            fillColor(shade);
            fill();
        }
        else if (style == 2)   // vertical tick (clearing)
        {
            moveTo(x + 7, y - 5);
            lineTo(x + 7, y + 5);
            strokeWidth(1.6f);
            strokeColor(c);
            stroke();
        }
        else
        {
            moveTo(x, y + 0.5f);
            lineTo(x + 14, y + 0.5f);
            lineCap(ROUND);
            strokeWidth(2.0f);
            strokeColor(c);
            stroke();
        }
        label(x + 20, y, 9.5f, fT->dim, ALIGN_LEFT | ALIGN_MIDDLE, name, 0.3f);
    }

    void drawHistory()
    {
        const Rect& r = L().histPlot;
        sectionTitle({ L().history.x, L().history.y, 120, 24 }, "9", "HISTORY", "");
        legendLine(L().history.x + 12, L().history.y + 38, fT->hot, "input", 0);
        legendLine(L().history.x + 12, L().history.y + 52, fT->gold, "reverb", 0);
        legendLine(L().history.x + 12, L().history.y + 66, fT->hot, "cut (dB)", 1);
        legendLine(L().history.x + 12, L().history.y + 80, fT->gold, "clearing", 2);
        segmented(L().histLengthBox, kHistLengthNames, kHistLengthCount, fHistLength, 8);

        beginPath();
        rect(r.x, r.y, r.w, r.h);
        fillColor(fT->plot);
        fill();
        const auto dbY = [&](const float db) {
            return r.y + r.h * std::fmin(std::fmax((kHistTop - db) / (kHistTop - kHistBottom), 0.0f), 1.0f);
        };
        const auto levelY = [&](const float v) { return dbY(v > 1e-5f ? 20.0f * std::log10(v) : -200.0f); };

        // grid every 20 dB, scale on the right
        beginPath();
        for (float db = -20.0f; db > kHistBottom; db -= 20.0f)
        {
            moveTo(r.x, dbY(db) + 0.5f);
            lineTo(r.x + r.w, dbY(db) + 0.5f);
        }
        strokeWidth(1.0f);
        strokeColor(fT->grid);
        stroke();
        for (float db = 0.0f; db > kHistBottom; db -= 20.0f)
        {
            char b[8];
            std::snprintf(b, sizeof(b), "%.0f", db);
            label(r.x + r.w + 5, dbY(db), 8, fT->faint, ALIGN_LEFT | ALIGN_MIDDLE, b);
        }
        label(r.x + r.w + 5, r.y + r.h - 3, 7, fT->faint, ALIGN_LEFT | ALIGN_MIDDLE, "dBFS");
        char b[16];
        std::snprintf(b, sizeof(b), "-%d s", kHistSeconds[fHistLength]);
        label(r.x, r.y + r.h + 8, 8, fT->faint, ALIGN_LEFT | ALIGN_MIDDLE, b);
        label(r.x + r.w, r.y + r.h + 8, 8, fT->faint, ALIGN_RIGHT | ALIGN_MIDDLE, "now");

        const int n = historyPoints();
        const float dx = r.w / (n - 1);
        save();
        scissor(r.x, r.y, r.w, r.h);
        // cut of the ducking, shaded from the top (0 dB at the top, dB down the same scale)
        beginPath();
        moveTo(r.x, r.y);
        for (int j = 0; j < n; ++j)
            lineTo(r.x + j * dx, dbY(-histAt(kSeriesCut, j)));
        lineTo(r.x + r.w, r.y);
        closePath();
        Color shade(fT->hot);
        shade.alpha = 0.22f;
        fillColor(shade);
        fill();
        // clearings
        beginPath();
        for (int j = 0; j < n; ++j)
            if (histAt(kSeriesClear, j) > 0.5f)
            {
                moveTo(r.x + j * dx + 0.5f, r.y);
                lineTo(r.x + j * dx + 0.5f, r.y + r.h);
            }
        Color tick(fT->gold);
        tick.alpha = 0.7f;
        strokeWidth(1.4f);
        strokeColor(tick);
        stroke();
        // levels in use
        if (fValues[kParamDuck] >= 0.05f)
            histLevel(dbY(fValues[kParamThreshold]), Color(fT->hot, fT->plot, 0.35f), "THRESHOLD", true);
        if (fValues[kParamGate] > 0.5f)
            histLevel(dbY(fValues[kParamGateThreshold]), Color(fT->text, fT->plot, 0.45f), "GATE", true,
                      fValues[kParamDuck] >= 0.05f ? 70.0f : 0.0f);
        if (fValues[kParamClear] > 0.5f)
        {
            histLevel(dbY(fValues[kParamFloor]), Color(fT->gold, fT->plot, 0.35f), "FLOOR", false);
            histLevel(dbY(fValues[kParamTrigger]), Color(fT->gold, fT->plot, 0.35f), "TRIGGER", false);
        }
        // reverb, then input on top
        for (const int sr : { kSeriesWet, kSeriesIn })
        {
            beginPath();
            for (int j = 0; j < n; ++j)
            {
                const float y = levelY(histAt(sr, j));
                if (j == 0)
                    moveTo(r.x, y);
                else
                    lineTo(r.x + j * dx, y);
            }
            lineJoin(ROUND);
            lineCap(ROUND);
            strokeWidth(sr == kSeriesIn ? 1.1f : 1.3f);
            strokeColor(sr == kSeriesIn ? fT->hot : fT->gold);
            stroke();
        }
        restore();
    }

#ifdef TINPLATE_UI_DEMO
    // screenshots: a synthetic history (vocal-like phrases, the reverb ducked, two clearings)
    void demoHistory()
    {
        fHistLength = 1;
        const int n = kHistorySize;
        float cut = 0.0f, wet = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            const float t = static_cast<float>(i - (n - 281)) / 40.0f;   // seconds, the 7 s shown from 0
            const float ph = std::fmod(t + 7.0f, 2.3f);
            float in = 0.0004f * (1.0f + 0.5f * std::sin(13.0f * t));   // noise floor, about -68 dBFS
            if (ph < 1.5f)
                in = std::fmax(in, 0.32f * (0.6f + 0.4f * std::sin(7.0f * t) * std::sin(2.3f * t)) * std::fmin(ph * 12.0f, 1.0f));
            else
                in = std::fmax(in, 0.2f * std::exp(-(ph - 1.5f) * 18.0f));
            const float level = in > 1e-5f ? 20.0f * std::log10(in) : -200.0f;
            const float target = std::fmin(std::fmax(level + 30.0f, 0.0f), 12.0f);
            cut = target > cut ? target + 0.08f * (cut - target) : target + 0.92f * (cut - target);
            wet = std::fmax(in * 0.55f, wet * 0.985f);
            fHist[kSeriesIn][i] = in;
            fHist[kSeriesWet][i] = wet * std::pow(10.0f, -cut / 20.0f);
            fHist[kSeriesCut][i] = cut;
#ifdef TINPLATE_UI_DEMO_CLEAR
            fHist[kSeriesClear][i] = ph < 0.026f ? 1.0f : 0.0f;
#endif
        }
        fHistPos = n - 1;
    }
#endif

    // open preset list, drawn over everything: factory presets, a line, saved presets, a line,
    // "Save current settings..."; the current preset is marked with a dot
    void drawPresetMenu()
    {
        const float x = kPreset.x, w = kPreset.w, top = menuTop(), h = menuVisibleH();
        beginPath();
        rect(x - 10, top - 6, w + 20, h + 22);
        roundedRect(x, top, w, h, 6);
        pathWinding(CW);
        fillPaint(boxGradient(x, top + 3, w, h, 8, 12, fT->panelShadow, transparent(fT->panelShadow)));
        fill();
        beginPath();
        roundedRect(x, top, w, h, 6);
        fillColor(fT->tipBg);
        fill();
        strokeWidth(1.0f);
        strokeColor(fT->tipEdge);
        stroke();

        save();
        scissor(x, top + 1, w, h - 2);
        for (int i = 0; i < static_cast<int>(fRows.size()); ++i)
        {
            const MenuRow& m = fRows[i];
            const Rect r = rowRect(i);
            if (r.y + r.h < top || r.y > top + h)
                continue;
            const float cy = r.y + r.h * 0.5f;
            const bool hover = i == fMenuHover;
            switch (m.kind)
            {
            case kRowHeader:
                if (m.index == 1)
                    menuLine(x, w, r.y + 5.0f);
                label(x + 12, r.y + r.h - 9.0f, 8.5f, fT->faint, ALIGN_LEFT | ALIGN_MIDDLE,
                      m.index == 0 ? "FACTORY" : "USER", 1.5f);
                break;
            case kRowDivider:
                menuLine(x, w, cy);
                break;
            case kRowNone:
                label(x + 22, cy, 11, fT->faint, ALIGN_LEFT | ALIGN_MIDDLE, "none saved yet", 0.3f);
                break;
            case kRowSave:
                if (hover)
                    menuHighlight(r);
                label(x + 12, cy, 12, hover ? fT->onAccent : fT->dim, ALIGN_LEFT | ALIGN_MIDDLE, "+", 0.0f);
                label(x + 22, cy, 12, hover ? fT->onAccent : fT->dim, ALIGN_LEFT | ALIGN_MIDDLE,
                      "Save current settings...", 0.3f);
                break;
            default:   // factory or saved preset
            {
                const bool user = m.kind == kRowUser;
                const bool armed = user && i == fDeleteArmed;
                if (hover)
                    menuHighlight(r);
                const Color c = hover ? fT->onAccent : isCurrentRow(m) ? fT->gold : fT->text;
                if (isCurrentRow(m))
                {
                    beginPath();
                    circle(x + 12, cy, 2.5f);
                    fillColor(c);
                    fill();
                }
                save();
                intersectScissor(x, r.y, w - (armed ? 70.0f : user && hover ? 28.0f : 6.0f), r.h);
                label(x + 22, cy, 12, c, ALIGN_LEFT | ALIGN_MIDDLE,
                      user ? fUserNames[m.index].c_str() : kTinplatePresets[m.index].name, 0.5f);
                restore();
                if (user && (hover || armed))
                {
                    // cross: delete (first click arms, the second deletes)
                    const Rect cr = crossRect(r);
                    const float ccx = cr.x + cr.w * 0.5f;
                    const Color xc = armed ? fT->ledOn : fMenuOnCross ? fT->onAccent : Color(fT->onAccent, fT->sel0, 0.45f);
                    if (armed)
                    {
                        beginPath();
                        roundedRect(cr.x + 3, r.y + 3, cr.w - 6, r.h - 6, 3);
                        fillColor(fT->deep);
                        fill();
                        label(cr.x - 4, cy, 10, hover ? fT->onAccent : fT->hot, ALIGN_RIGHT | ALIGN_MIDDLE, "delete?", 0.5f);
                    }
                    beginPath();
                    moveTo(ccx - 3.5f, cy - 3.5f);
                    lineTo(ccx + 3.5f, cy + 3.5f);
                    moveTo(ccx + 3.5f, cy - 3.5f);
                    lineTo(ccx - 3.5f, cy + 3.5f);
                    lineCap(ROUND);
                    strokeWidth(1.6f);
                    strokeColor(xc);
                    stroke();
                }
                break;
            }
            }
        }
        restore();

        // scroll bar when the list is longer than the window
        if (fMenuContentH > h)
        {
            const float most = fMenuContentH - h;
            const float bh = h * h / fMenuContentH;
            beginPath();
            roundedRect(x + w - 4, top + 2 + (h - 4 - bh) * (fMenuScroll / most), 2.5f, bh, 1.2f);
            fillColor(fT->dim);
            fill();
        }
    }

    void menuLine(const float x, const float w, const float y)
    {
        beginPath();
        moveTo(x + 8, y + 0.5f);
        lineTo(x + w - 8, y + 0.5f);
        strokeWidth(1.0f);
        strokeColor(fT->tipEdge);
        stroke();
    }

    void menuHighlight(const Rect& r)
    {
        beginPath();
        roundedRect(r.x + 2, r.y + 1, r.w - 4, r.h - 2, 4);
        fillPaint(linearGradient(0, r.y, 0, r.y + r.h, fT->sel0, fT->sel1));
        fill();
    }

    // under the box while a name is typed: what Enter will do
    void drawNamingHint()
    {
        bool error = false;
        const char* const hint = namingHint(error);
        const float w = 260.0f, pad = 10.0f, x = kPreset.x, y = kPreset.y + kPreset.h + 6.0f;
        fontFaceId(fFont);
        fontSize(10);
        textLetterSpacing(0);
        textAlign(ALIGN_LEFT | ALIGN_TOP);
        float bounds[4];
        textBoxBounds(0, 0, w - 2 * pad, hint, nullptr, bounds);
        const float h = 26.0f + (bounds[3] - bounds[1]) + 6.0f;
        beginPath();
        roundedRect(x, y, w, h, 6);
        fillColor(fT->tipBg);
        fill();
        strokeWidth(1.0f);
        strokeColor(error ? fT->hot : fT->tipEdge);
        stroke();
        label(x + pad, y + 13, 11, fT->gold, ALIGN_LEFT | ALIGN_MIDDLE, "SAVE PRESET", 0.5f);
        fontSize(10);
        textLetterSpacing(0);
        fillColor(error ? fT->hot : fT->text);
        textAlign(ALIGN_LEFT | ALIGN_TOP);
        textBox(x + pad, y + 24, w - 2 * pad, hint, nullptr);
    }

    void drawTooltip(const int hover)
    {
        char title[128];
        const char* help;
        Rect anchor;
        if (hover < kHoverZoneBase)
        {
            const KnobDef& d = knob(hover);
            char v[80];
            valueText(d.param, v, sizeof(v), true);
            std::snprintf(title, sizeof(title), "%s  %s", d.label, v);
            help = d.help;
            const float r = d.r + 10;
            if (isFader(d.param))
                anchor = { d.cx - 20, d.cy - r, 40, 2 * r + 30 };
            else
                anchor = { d.cx - r, d.cy - r, 2 * r, 2 * r };
        }
        else
        {
            const int zone = hover - kHoverZoneBase;
            const Zone& z = kZones[zone];
            if (zone == kZoneIn || zone == kZoneWet || zone == kZoneOut)
            {
                const float db = fValues[zone == kZoneIn ? kParamMeterIn : zone == kZoneWet ? kParamMeterWet : kParamMeterOut];
                if (db <= -59.9f)
                    std::snprintf(title, sizeof(title), "%s  -inf", z.title);
                else
                    std::snprintf(title, sizeof(title), "%s  %.1f dBFS", z.title, db);
            }
            else
                std::snprintf(title, sizeof(title), "%s", z.title);
            help = z.help;
            anchor = zoneRect(zone);
        }

        const float w = 290.0f, pad = 10.0f;
        fontFaceId(fFont);
        fontSize(10);
        textLetterSpacing(0);
        textAlign(ALIGN_LEFT | ALIGN_TOP);
        float bounds[4];
        textBoxBounds(0, 0, w - 2 * pad, help, nullptr, bounds);
        const float h = 26.0f + (bounds[3] - bounds[1]) + 6.0f;

        float x = anchor.x + anchor.w * 0.5f - w * 0.5f;
        x = std::fmin(std::fmax(x, 6.0f), kW - w - 6.0f);
        float y = anchor.y + anchor.h + 6.0f;
        if (y + h > L().h - 4.0f)
            y = anchor.y - h - 6.0f;

        beginPath();
        roundedRect(x, y, w, h, 6);
        fillColor(fT->tipBg);
        fill();
        strokeWidth(1.0f);
        strokeColor(fT->tipEdge);
        stroke();
        label(x + pad, y + 13, 11, fT->gold, ALIGN_LEFT | ALIGN_MIDDLE, title, 0.5f);
        fontSize(10);
        textLetterSpacing(0);
        fillColor(fT->text);
        textAlign(ALIGN_LEFT | ALIGN_TOP);
        textBox(x + pad, y + 24, w - 2 * pad, help, nullptr);
    }

    // ------------------------------------------------------------------ state

    float fValues[kParamCount];
    int fTheme = TinplatePrefs::kThemeSlate;
    const Theme* fT = &kThemes[TinplatePrefs::kThemeSlate];
    FontId fFont = 0;
    int fDrag = -1, fHover = -1, fEdit = -1;
    int fLastClickTarget = -1;
    uint fLastClickTime = 0;
    float fLastY = 0.0f;
    // current preset: factory (fPreset) or saved (fPresetUser), its values when loaded (for the "*")
    int fPreset = 0;
    bool fPresetUser = false;
    std::mt19937 fRandom { std::random_device{}() };
    std::string fPresetName = kTinplatePresets[0].name;
    float fPresetValues[kPresetParamCount];
    // preset list
    bool fMenuOpen = false;
    std::vector<MenuRow> fRows;
    std::vector<std::string> fUserNames;   // saved presets, read when the list opens
    int fMenuHover = -1;                   // selectable row under the mouse (-1: none)
    bool fMenuOnCross = false;             // the mouse is on the cross of that row
    int fDeleteArmed = -1;                 // row whose cross was clicked once
    float fMenuScroll = 0.0f, fMenuContentH = 0.0f;
    // A / B sets: fSlot is live, the other is stored
    struct Slot {
        float values[kPresetParamCount];
        float presetValues[kPresetParamCount];
        int preset = 0;
        bool user = false;
        std::string name;
        bool set = false;
    };
    Slot fSlots[2];
    int fSlot = 0;
    bool fLoading = false;      // loadValues: no linking
    // name of a preset being saved
    bool fNaming = false, fNameError = false;
    std::string fNameText;
    char fEditText[16] = { 0 };
    bool fEditFresh = false;
    // meters: repainted at most 30 times per second
    bool fMetersChanged = false;
    std::chrono::steady_clock::time_point fLastPaint, fLastPush;
    // drag of an integer parameter (accumulated position)
    float fDragNorm = 0.0f;
    // history: fHistPos is the newest point; length shown (index into kHistSeconds)
    float fHist[kNumSeries][kHistorySize];
    int fHistPos = 0, fHistLength = 0;
    float fLastClears = 0.0f;
#ifdef TINPLATE_UI_DEMO_OPTIONS
    bool fDemoOptionsDone = false;
#endif
#ifdef TINPLATE_UI_DEMO_SYNC
    bool fDemoSyncDone = false;
#endif
#ifdef TINPLATE_UI_DEMO_EXTRAS
    bool fDemoExtrasDone = false;
#endif
#ifdef TINPLATE_UI_DEMO_SIMPLE
    bool fDemoSimpleDone = false;
#endif
#ifdef TINPLATE_UI_DEMO_PRESET
    bool fDemoPresetDone = false;
#endif
#ifdef TINPLATE_UI_DEMO_FREEZE
    bool fDemoFreezeDone = false;
#endif
#ifdef TINPLATE_UI_DEMO_RANDOM
    bool fDemoRandomDone = false;
#endif
#ifdef TINPLATE_UI_DEMO_CLEAR
    bool fDemoClearDone = false;
#endif
#ifdef TINPLATE_UI_DEMO_LINK
    bool fDemoLinkDone = false;
#endif
#ifdef TINPLATE_UI_DEMO_MENU
    bool fDemoMenuDone = false;
#endif
#ifdef TINPLATE_UI_DEMO_NAME
    bool fDemoNameDone = false;
#endif

    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TinplateUI)
};

UI* createUI()
{
    return new TinplateUI();
}

END_NAMESPACE_DISTRHO
