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
    P_UNI,                             /* the face: 0 six-voice poly, 0.5 LEAD (one gliding voice),
                                        * 1 Big Bottom (the three-voice unison follows the top note) */
    P_DRIVE,                           /* R2: the tube stage: asymmetry and how hard NIGEL pushes it */
    P_CUT,                             /* R2: the filter's cutoff floor to ceiling, 0..11's 0..10 */
    P_RES,                             /* R2: resonance; at the top the filter sings on its own */
    P_E2,                                /* R2: env 2's depth on the cutoff, in octaves either way */
    P_FMODE,                           /* R2: 0 the 4-pole ladder LP, 1 the 2-pole band, 2 the 2-pole high */
    P_LRATE,                           /* LFO rate: 0..3 tempo-synced (bar/half/beat/eighth), 4..11 free 2..400 Hz */
    P_LFAMT,                           /* LFO amount, FILTER destination: cutoff swing */
    P_LPAMT,                           /* LFO amount, PITCH destination: cents */
    P_LAAMT,                           /* LFO amount, AMP destination: per-voice tremolo */
    P_LSHAPE,                          /* LFO shape: sine, triangle, saw, square, sample-and-hold */
    P_ATT,                             /* amp ADSR: attack time, ~1 ms .. ~1.5 s */
    P_DEC,                             /* amp ADSR: decay time constant, ~5 ms .. ~3 s */
    P_SUS,                             /* amp ADSR: sustain level */
    P_REL,                             /* amp ADSR: release time constant, ~5 ms .. ~3 s */
    P_CHOR,                            /* R3: STEREO CHORUS, the 80s ensemble: its level in the mix */
    P_DEL,                             /* R3: ARENA DELAY: ping-pong, tempo's eighths, its level */
    P_REV,                             /* R3: STONEHENGE: the stone-slab hall, its level */
    NP
};

void eng_init(void);
void eng_param(uint8_t id, float v);
float eng_get(uint8_t id);
void eng_tempo(float bpm);                   /* the synced LFO stops and the delay's eighths ride this */
void eng_env_refresh(void);                 /* page 4 turned: held voices take the new ADSR now */
void eng_note_on(int32_t note, uint32_t vel);   /* MIDI note, velocity 0..127: shapes the burst, not the level */
void eng_note_off(int32_t note);
void eng_arm_pinch(void);                        /* R4: the next fresh strike gets the pinch harmonic squeal */
void eng_all_off(void);                          /* panic: every envelope to release, now */
int eng_live(void);                              /* voices sounding: the tests watch this at 6 + 3 */
int eng_top_note(void);                          /* the note the player last struck (-1: none held) */

/* R5 the kit: eight synthesized lanes, no samples and no tables — a swept sine, a noisy band and
 * a noisy top, per-lane numbers that a KIT name re-dresses (ANALOG, PUNK, BLAST, DISCO, and the
 * machine faces 666.8 / 666.9 / 666.6 / 666.7) — into the stack before the arena so the band plays
 * in one room. Lanes answer to the GM percussion notes, which is what channel 10 means on any pad
 * or cable and what R8's MIDI out will send. Safe from the audio interrupt (a plain store the
 * render reads), and from the main loop. */
enum { DR_KICK, DR_SNARE, DR_CLAP, DR_TOM, DR_CHAT, DR_OHAT, DR_RIDE, DR_CRASH, DR_N };
enum { KIT_ANALOG, KIT_PUNK, KIT_BLAST, KIT_DISCO, KIT_808, KIT_909, KIT_606, KIT_707, KIT_N };
void eng_drum(int which, uint32_t vel);          /* struck: velocity 0..127 decides how hard */
int eng_drum_gm(uint32_t note);                  /* a GM percussion note's lane, -1 if unmapped */
int eng_drum_note(int lane);                     /* and back: the GM note a lane sends, -1 if none */
void eng_kit(int which);                         /* the character the next strikes wear */
int eng_kit_now(void);
void eng_drum_level(float on);                   /* the kit in the mix: 0 is a dry grid */
int eng_drum_live(void);                         /* any envelope still open: the tests watch this */

void eng_render(int32_t *lr, uint32_t n, uint32_t master_q12);   /* Q23 stereo, like app_render */
