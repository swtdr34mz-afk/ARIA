/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (ARIA) */
/* The panel's materials, drawn once and kept as images (at 2x, sharp when the window is scaled up): brushed and
 * anodised aluminium, knurled knobs with spun-aluminium caps, fader caps, screws, the displays' glass. The light
 * comes from the top left. */
#pragma once
#include <juce_graphics/juce_graphics.h>
#include <functional>

namespace aria_art {

constexpr float SCALE = 2.0f;            /* the images' pixels per panel unit */

juce::Image panel(int w, int h);         /* the face: black anodised, brushed, lit from above */
juce::Image sidePlate(int w, int h, bool right);
juce::Image knob(float diameter);        /* the knob without its pointer: shadow, knurled skirt, cap */
juce::Image faderCap();
void releaseCaches();                    /* (the last editor closed) */

/* The parts as the window shows them: made for the screen's pixels (sharp at any window size and in the zoom), each a
 * little different (seed: rib phase, cap brightness, wear). Sizes in pixels; the picture's centre is the part's. */
juce::Image knobPx(float rPx, bool big, juce::uint32 seed, float use);   /* MATRATZE's knob, radius rPx; use 0..1: its wear */
float knobLift(float r);                                          /* how high its top is drawn over its foot */
juce::Point<float> knobTop(float r, juce::uint32 seed);           /* where its top sits over its foot (for the pointer) */
juce::Image faderCapPx(float unitPx, juce::uint32 seed, float fromLamp);   /* the 24 x 14 cap; fromLamp 0..1: its shadow's length */
juce::Image buttonPx(float wPx, float hPx, float radPx, juce::Colour col, bool lit, juce::uint32 seed);
/* a picture kept by key (sizes and seeds in it); cleared with releaseCaches */
const juce::Image &cached(const juce::String &key, const std::function<juce::Image()> &make);
/* draws a picture made at d pixels a unit, centred on (x, y) in units */
void drawCentred(juce::Graphics &g, const juce::Image &img, float x, float y, float d, float opacity = 1.0f);
/* the screen's pixels a unit for g (in steps of 1/50) */
float density(juce::Graphics &g);
extern bool moving;                                               /* (the zoom is moving: fewer picture sizes) */
void screw(juce::Graphics &g, juce::Point<float> c, float r, float angle);
void bezel(juce::Graphics &g, juce::Rectangle<float> r);        /* a display's recess and its black glass */
void glass(juce::Graphics &g, juce::Rectangle<float> r);        /* the reflection over a display */
void glowText(juce::Graphics &g, const juce::String &t, juce::Rectangle<float> r, juce::Colour c,
              juce::Justification j, float glow);

} // namespace aria_art
