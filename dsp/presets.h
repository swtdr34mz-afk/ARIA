/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (ARIA) */
#pragma once
#include "aria.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct { int p; float v; } aria_set_t;          /* a parameter and its value; p -1 ends a list */
typedef struct { const char *name, *category; const aria_set_t *set; } aria_preset_t;
/* the factory: the INIT PATCH and three SIGNATURE sounds to learn from (ORBITAL DAWN pad, POLY BRASS poly, OVERLOAD
 * BASS bass) - the rest is the player's to make. LEGACY: the old bank, kept as their own presets for players who had
 * it (written once to Presets/Legacy), for the MPC and the tests. */
#define ARIA_NPRESETS 4
extern const aria_preset_t ARIA_PRESETS[ARIA_NPRESETS];
#define ARIA_NLEGACY 98
extern const aria_preset_t ARIA_LEGACY[ARIA_NLEGACY];
void aria_preset_values(int i, float *out);             /* every parameter's value in factory sound i (ARIA_NPARAM) */
void aria_legacy_values(int i, float *out);             /* the same for the old bank's sound i */
void aria_factory_keymaps(aria_t *a);                   /* key maps 1-4: the chords of C major and C minor */

#ifdef __cplusplus
}
#endif
