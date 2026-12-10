/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal */
/* The Spinal Synth engine: the voice stack. Plan R1 covers what is here: NIGEL (osc 1, morphing
 * PolyBLEP waves with a metallic-FM tap), DAVID (osc 2, detune, cross/ring mod, hard sync),
 * DEREK (the sub, an octave down) and the BIG BOTTOM unison — 6 poly voices plus 3 unison ones
 * that glide note to note legato. The amp envelopes are snappy. The tube drive and the ZDF filter
 * arrive in R2, the arena FX and the 11 stage in R3.
 *
 * Float, like every fm1-base render (the FM-1's FPU is float-only and fastmath.h is the maths
 * library). No malloc, no tables, no int64: the render runs in the audio interrupt.
 * This header is the contract between app.c (which owns the screen and the controls) and the
 * engine (which owns the sound). Part of the unity build (app.c) and its own -O2 unit
 * (dsp/engine.c, fm1.toml o2). */
#pragma once
#include <stdint.h>

#define ENG_POLY 6                     /* the poly voices */
#define ENG_UNI 3                      /* the Big Bottom unison voices */

/* parameters, 0..1, set from the main loop and read by the render (a plain float store: one
 * write a word, the same way the template passes voice_note) */
enum {
    P_SHAPE,                           /* osc 1's wave: 0 saw .. 1 square */
    P_DETUNE,                          /* osc 2 and the unison's spread, in semitone fractions */
    P_XMOD,                            /* osc 2 into osc 1: ring/cross-mod and the metallic-FM depth */
    P_SUB,                             /* DEREK's level in the mix */
    P_SYNC,                            /* osc 2 hard-syncs osc 1: the sweep lead */
    P_GLIDE,                           /* the unison's portamento time (and poly re-trigger glide) */
    P_UNI,                             /* 0.5 up: Big Bottom mode — the unison follows the top note */
    NP
};

void eng_init(void);
void eng_param(uint8_t id, float v);
float eng_get(uint8_t id);
void eng_note_on(int32_t note, uint32_t vel);   /* MIDI note, velocity 0..127 */
void eng_note_off(int32_t note);
void eng_all_off(void);                          /* panic: every envelope to release, now */
int eng_live(void);                              /* voices sounding: the tests watch this at 6 + 3 */
int eng_top_note(void);                          /* the note the player last struck (-1: none held) */

void eng_render(int32_t *lr, uint32_t n, uint32_t master_q12);   /* Q23 stereo, like app_render */
