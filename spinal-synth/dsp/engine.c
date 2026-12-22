/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal */
/* The Spinal Synth voice engine, R1: oscillators, the Big Bottom unison, amp envelopes, the
 * allocator. See dsp/engine.h for the contract; the tube drive and filter are R2, the FX R3.
 *
 * One render pass: for each live voice, NIGEL (osc 1: a PolyBLEP saw morphing to a square, with
 * a metallic-FM tap bending its phase), DAVID (osc 2: the detunable companion, ring/cross into
 * osc 1, hard-syncing it when asked) and DEREK (the sub, an octave or two below), times the
 * envelope (now a real ADSR from page 4), summed. 27 keys and MIDI in find their note here; in Big
 * Bottom the top struck note moves the three-voice unison, gliding between notes so nothing restarts.
 * One LFO (page 3) bends the filter, the pitch or the post-mix amp.
 *
 * The maths is float on the FM-1's FPU through fastmath.h, the same code on the host so a
 * scripted simulator run and a device run compute the same samples. Nothing here allocates:
 * nine voices, static. No int64 products in the loop (bsp/docs/CPU.md), and a multiply near a
 * load stays a float one. */
#include "engine.h"
/* R5 the render runs from RAM (eng_render's PLAT_RAM_CODE below): .app_ram cannot reach a helper the
 * compiler kept in XIP — the link says so outright (relocation truncated to fit). fastmath.h is every
 * `static inline` and nothing else, so this TU asks them all, literally, to be inlined: same maths,
 * same host/device samples, no out-of-line copy for the RAM code to reach for. The device only: the
 * host build has no sections and needs none of this. */
#ifndef PLAT_HOST
#define FM_FORCE_INLINE
#define inline inline __attribute__((always_inline))
#endif
#include "fastmath.h"
#ifdef FM_FORCE_INLINE
#undef inline
#undef FM_FORCE_INLINE
#endif
#include "plat.h"                        /* PLAT_RAM_CODE / PLAT_FAR: the render runs from RAM (see below) */
#ifdef PLAT_HOST_DEBUG
#include <stdio.h>
#endif

#define SR 44100.0f                     /* nominal; the physical 44,117.6 is the platform's problem */
#define NK (ENG_POLY + ENG_UNI)
/* a tap plays at one level however it lands. Velocity still shapes the strike — the pinch,
 * the drum lanes, MIDI out — it does not scale the note. 0.85 is a firm tap's old level
 * (about 108 of 127), under a full-velocity chord so the wall keeps the headroom it was tuned for. */
#define STRIKE_LVL 0.85f

/* one voice: its note, its three oscillator phases, its envelope */
typedef struct {
    int32_t note;                       /* MIDI, -1 = free */
    uint32_t age;                       /* struck order, for stealing */
    uint8_t held;                       /* its key is down */
    float vel;                          /* the strike's velocity, 0..1: the pinch, not the level */
    float f1, f2, fs;                   /* osc 1 / osc 2 / sub frequency, Hz */
    float ft;                           /* osc 1's target: the glide rides f1 to it, f2 and fs follow */
    float p1, p2, ps;                   /* phases, 0..1 turns */
    float env, env_a;                   /* the amp envelope, and its attack step (per sample) */
    uint8_t st;                         /* 0 attack, 1 decay, 2 sustain, 3 release */
    uint8_t uni;                        /* in the Big Bottom group */
    float spread;                       /* its unison detune, cents */
    float lo, bd, z3, z4;               /* R2 the filter: the state-variable core and the ladder's two further poles */
    uint8_t fc_t;                       /* R5 the gate's cut: the cutoff's coefficient is re-aimed every 16 samples, not every one */
    float fc_f;                         /* and this is the aim held between */
    float dcp, dcs;                     /* R2 the DC blocker after the tube stage's asymmetry */
    float e2, e2a;                      /* R2 env 2: the pluck that bends the cutoff, and its attack step */
    uint8_t e2st;                       /* R2 0 attack, 1 decay, 2 done */
    uint8_t pinch;                      /* R4 the pinch harmonic: armed for this strike, riding the 3rd partial */
    float penv;                         /* R4 its own quick envelope */
} voice_t;

static voice_t vs[NK];
static uint32_t age_cnt;
static float par[NP];                   /* the parameters, 0..1 */
static int32_t held[NK];                /* the struck notes, in order: the top one last */
static uint8_t held_vel[NK];            /* and the velocity each was struck at: the unison falls back to it */
static int nheld;
static uint8_t uni_on;                  /* Big Bottom as the render last saw it */
static float gain_now;                  /* MASTER, glided: no step at a block's edge */
static uint8_t arm_pinch;               /* R4 the pinch is armed until one fresh strike spends it */
static float bpm_now = 140.0f;            /* the tempo the synced LFO and the delay taps ride */
static float lph;                       /* the one LFO's phase, 0..1 turns */
static float sh_val;                    /* its held step when SHAPE is sample-and-hold */
static uint32_t lfo_rng = 20261209u;    /* the S&H and the bursts' shared noise state */

/* R5 the kit, and its faces. A lane is one slot: an envelope that only falls, a body that may
 * sweep, and noise that one of four shapes dresses — and a strike copies its KIT's numbers into
 * the slot, so the render reads only RAM (the tables stay in flash, touched once per strike).
 * The shapes: the kick's raw stick click; the snare's and clap's band; the hat's and ride's
 * crossed top; the crash's held-back, dull wash; the metal's inharmonic pair (the machines'
 * cymbals: two partials off one falling phase, 1 and 2.1, mixed with raw noise). */
enum { SHP_CLICK, SHP_BAND, SHP_CROSS, SHP_DULL, SHP_METAL };
typedef struct {
    float env;                          /* 0 = silent; a strike sets it to the velocity */
    float dec;                          /* per-sample fall */
    float ph;                           /* the tone's phase, turns */
    float f, ft, drop;                  /* its frequency now, where it falls to, how fast */
    float lp, hp;                       /* the noise's leaky poles: the band, and the top */
    float a, b;                         /* the shape's own coefficients */
    float bl, nl, lvl;                  /* body level, noise level, the lane's trim in the mix */
    float peak;                         /* the clap's later bursts re-hit this env */
    uint16_t bt, gap;                   /* samples to the next burst, and the gap's length */
    uint8_t tone;                       /* 1 a swept body with the beater's click (kick, tom), 2 a held one
                                         * (snare, ping), 3 a swept body clean (the machines' booms), 0 none */
    uint8_t shape;                      /* SHP_* */
    uint8_t burst;                      /* bursts left to re-hit (the clap's stacked hands) */
} drum_t;
static drum_t drm[DR_N];
static float drm_mix = 1.0f;            /* the kit in the mix */

/* the kit table, flash-const: pitch, decay, band, level — PLAN R5's slice C, eight lanes per face.
 * ANALOG is the 80s stadium: the three voices the clock commit shipped, untouched, plus the five
 * new lanes tuned beside them. PUNK is short and dry; BLAST everything close and hard; DISCO is
 * built around the clap and an open hat that keeps its breath. */
typedef struct {
    uint8_t tone, shape, vsq, burst;    /* vsq: decay rides v*v (metal keeps its ring when tapped) */
    uint16_t gap_ms;                    /* the clap's burst spacing */
    float f0, fv, ft, drop;             /* the body: start, velocity's share, target, sweep rate */
    float a, b, bl, nl, lvl;            /* the shape's coefficients, and the three levels */
    float d0, dv;                       /* the decay's seconds: base plus velocity's share */
} drum_cfg;
static uint8_t kit_now;                 /* the face the next strikes wear */

static const drum_cfg DRUM_KIT[KIT_N][DR_N] = {{
    /* ANALOG — the stadium. kick 132→44, snare over its 188 Hz shell, hat crossed: all as struck
     * since 496ec83; the new lanes sit at the levels a bar of rock wants them at. One flat row per
     * lane: tone, shape, vsq, burst, gap_ms, f0, fv, ft, drop, a, b, bl, nl, lvl, d0, dv. */
    {1, SHP_CLICK, 0, 0, 0, 132.f, 40.f, 44.f, 1.4e-3f, 0.f, 0.f, 1.f, .10f, 2.3f, .11f, .09f},    /* kick */
    {2, SHP_BAND, 0, 0, 0, 188.f, 0.f, 188.f, 0.f, .35f, .55f, 1.f, 1.5f, 1.15f, .05f, .10f},       /* snare */
    {0, SHP_BAND, 0, 3, 8, 0.f, 0.f, 0.f, 0.f, .45f, .65f, 0.f, 2.2f, 1.8f, .05f, .06f},            /* clap: 3 hands, 8 ms */
    {1, SHP_CLICK, 0, 0, 0, 198.f, 40.f, 66.f, 1.2e-3f, 0.f, 0.f, 1.f, .08f, 2.0f, .25f, .12f},     /* tom */
    {0, SHP_CROSS, 1, 0, 0, 0.f, 0.f, 0.f, 0.f, .55f, 0.f, 0.f, .5f, 1.9f, .012f, .10f},            /* closed hat */
    {0, SHP_CROSS, 1, 0, 0, 0.f, 0.f, 0.f, 0.f, .55f, 0.f, 0.f, .5f, 1.7f, .05f, .20f},             /* open hat */
    {2, SHP_CROSS, 1, 0, 0, 3730.f, 0.f, 3730.f, 0.f, .30f, 0.f, .12f, .35f, 1.1f, .60f, .40f},     /* ride */
    {0, SHP_DULL, 1, 0, 0, 0.f, 0.f, 0.f, 0.f, .25f, 0.f, 0.f, 1.2f, 1.2f, 1.0f, .6f},              /* crash */
}, {
    /* PUNK — short, dry, no hats breathing over the snare. The kick is a thump, not a note; the
     * ride is out of the room entirely and the crash chokes off like a tight kit did. */
    {1, SHP_CLICK, 0, 0, 0, 130.f, 45.f, 48.f, 2.2e-3f, 0.f, 0.f, 1.f, .12f, 2.3f, .08f, .05f},
    {2, SHP_BAND, 0, 0, 0, 200.f, 0.f, 200.f, 0.f, .30f, .60f, 1.f, 1.5f, 1.2f, .04f, .06f},
    {0, SHP_BAND, 0, 3, 8, 0.f, 0.f, 0.f, 0.f, .45f, .65f, 0.f, 2.2f, 1.0f, .03f, .04f},
    {1, SHP_CLICK, 0, 0, 0, 210.f, 30.f, 90.f, 1.6e-3f, 0.f, 0.f, 1.f, .06f, 1.7f, .10f, .06f},
    {0, SHP_CROSS, 1, 0, 0, 0.f, 0.f, 0.f, 0.f, .55f, 0.f, 0.f, .5f, 1.9f, .009f, .04f},
    {0, SHP_CROSS, 1, 0, 0, 0.f, 0.f, 0.f, 0.f, .55f, 0.f, 0.f, .5f, 1.5f, .015f, .04f},
    {2, SHP_CROSS, 1, 0, 0, 3730.f, 0.f, 3730.f, 0.f, .30f, 0.f, .12f, .35f, .1f, .2f, .1f},
    {0, SHP_DULL, 1, 0, 0, 0.f, 0.f, 0.f, 0.f, .30f, 0.f, 0.f, 1.2f, 1.0f, .30f, .2f},
}, {
    /* BLAST — everything close and hard: the metal is tight, the toms are punches, nothing rings
     * while the beat runs double-kick speed. */
    {1, SHP_CLICK, 0, 0, 0, 140.f, 50.f, 50.f, 2.6e-3f, 0.f, 0.f, 1.f, .14f, 2.4f, .07f, .04f},
    {2, SHP_BAND, 0, 0, 0, 205.f, 0.f, 205.f, 0.f, .32f, .58f, 1.f, 1.6f, 1.25f, .045f, .04f},
    {0, SHP_BAND, 0, 3, 8, 0.f, 0.f, 0.f, 0.f, .45f, .62f, 0.f, 2.2f, 1.3f, .04f, .04f},
    {1, SHP_CLICK, 0, 0, 0, 220.f, 30.f, 85.f, 1.8e-3f, 0.f, 0.f, 1.f, .08f, 1.8f, .08f, .05f},
    {0, SHP_CROSS, 1, 0, 0, 0.f, 0.f, 0.f, 0.f, .55f, 0.f, 0.f, .5f, 1.9f, .008f, .03f},
    {0, SHP_CROSS, 1, 0, 0, 0.f, 0.f, 0.f, 0.f, .55f, 0.f, 0.f, .5f, 1.5f, .03f, .06f},
    {2, SHP_CROSS, 1, 0, 0, 3730.f, 0.f, 3730.f, 0.f, .32f, 0.f, .12f, .35f, .4f, .25f, .15f},
    {0, SHP_DULL, 1, 0, 0, 0.f, 0.f, 0.f, 0.f, .30f, 0.f, 0.f, 1.2f, 1.3f, .35f, .15f},
}, {
    /* DISCO — Sex Farm Funk: the kick is a machine, the clap is four hands, and the open hat keeps
     * its full 250 ms of breath on the "and". */
    {1, SHP_CLICK, 0, 0, 0, 126.f, 40.f, 42.f, 1.5e-3f, 0.f, 0.f, 1.f, .10f, 2.4f, .10f, .06f},
    {2, SHP_BAND, 0, 0, 0, 190.f, 0.f, 190.f, 0.f, .35f, .55f, 1.f, 1.5f, .8f, .05f, .08f},
    {0, SHP_BAND, 0, 4, 7, 0.f, 0.f, 0.f, 0.f, .42f, .62f, 0.f, 2.4f, 2.1f, .045f, .05f},
    {1, SHP_CLICK, 0, 0, 0, 198.f, 40.f, 66.f, 1.2e-3f, 0.f, 0.f, 1.f, .08f, 1.8f, .22f, .10f},
    {0, SHP_CROSS, 1, 0, 0, 0.f, 0.f, 0.f, 0.f, .55f, 0.f, 0.f, .5f, 1.8f, .010f, .06f},
    {0, SHP_CROSS, 1, 0, 0, 0.f, 0.f, 0.f, 0.f, .55f, 0.f, 0.f, .5f, 1.8f, .07f, .25f},
    {2, SHP_CROSS, 1, 0, 0, 3730.f, 0.f, 3730.f, 0.f, .28f, 0.f, .14f, .38f, 1.2f, .70f, .40f},
    {0, SHP_DULL, 1, 0, 0, 0.f, 0.f, 0.f, 0.f, .22f, 0.f, 0.f, 1.3f, 1.2f, .9f, .6f},
}, {
    /* 666.8 (the 808) — the drum machine as a room: a deep clean boom (tone 3, no beater click),
     * a tuned shell, four hands, and metal that rings longer than it should. */
    {3, SHP_CLICK, 0, 0, 0, 58.f, 12.f, 40.f, 6.0e-4f, 0.f, 0.f, 1.f, .03f, 2.6f, .45f, .15f},
    {2, SHP_BAND, 0, 0, 0, 180.f, 0.f, 180.f, 0.f, .45f, .40f, .55f, 1.7f, 1.05f, .085f, .05f},
    {0, SHP_BAND, 0, 4, 10, 0.f, 0.f, 0.f, 0.f, .50f, .55f, 0.f, 2.1f, 1.7f, .035f, .03f},
    {3, SHP_CLICK, 0, 0, 0, 120.f, 30.f, 72.f, 1.0e-3f, 0.f, 0.f, 1.f, .04f, 2.0f, .20f, .10f},
    {0, SHP_METAL, 1, 0, 0, 820.f, 0.f, 620.f, 4.0e-4f, .18f, .90f, 0.f, .30f, 2.0f, .020f, .05f},
    {0, SHP_METAL, 1, 0, 0, 760.f, 0.f, 560.f, 1.5e-4f, .18f, .88f, 0.f, .28f, 1.8f, .18f, .25f},
    {0, SHP_METAL, 1, 0, 0, 520.f, 0.f, 420.f, 1.2e-4f, .30f, .50f, 0.f, .26f, 1.2f, .55f, .35f},
    {0, SHP_METAL, 1, 0, 0, 470.f, 0.f, 330.f, 6.0e-5f, .35f, .50f, 0.f, .30f, 1.2f, 1.1f, .5f},
}, {
    /* 666.9 (the 909) — the house kit: a punchier kick, a brighter shell, a tighter clap. */
    {1, SHP_CLICK, 0, 0, 0, 95.f, 30.f, 50.f, 2.0e-3f, 0.f, 0.f, 1.f, .08f, 2.4f, .14f, .08f},
    {2, SHP_BAND, 0, 0, 0, 205.f, 0.f, 205.f, 0.f, .40f, .50f, .75f, 1.8f, 1.1f, .055f, .06f},
    {0, SHP_BAND, 0, 4, 7, 0.f, 0.f, 0.f, 0.f, .48f, .58f, 0.f, 2.3f, 1.8f, .03f, .03f},
    {1, SHP_CLICK, 0, 0, 0, 210.f, 40.f, 110.f, 1.6e-3f, 0.f, 0.f, 1.f, .06f, 1.9f, .13f, .08f},
    {0, SHP_METAL, 1, 0, 0, 900.f, 0.f, 680.f, 4.0e-4f, .18f, .90f, 0.f, .28f, 2.0f, .014f, .04f},
    {0, SHP_METAL, 1, 0, 0, 840.f, 0.f, 620.f, 1.5e-4f, .18f, .88f, 0.f, .26f, 1.8f, .10f, .12f},
    {0, SHP_METAL, 1, 0, 0, 560.f, 0.f, 450.f, 1.2e-4f, .30f, .50f, 0.f, .25f, 1.1f, .35f, .25f},
    {0, SHP_METAL, 1, 0, 0, 500.f, 0.f, 350.f, 6.0e-5f, .35f, .52f, 0.f, .28f, 1.2f, .75f, .4f},
}, {
    /* 666.6 (the 606) — small and dry: a short thump, a high shell, metal that is gone at once. */
    {1, SHP_CLICK, 0, 0, 0, 110.f, 35.f, 55.f, 3.0e-3f, 0.f, 0.f, 1.f, .10f, 2.2f, .07f, .05f},
    {2, SHP_BAND, 0, 0, 0, 240.f, 0.f, 240.f, 0.f, .50f, .40f, .6f, 1.5f, 1.1f, .035f, .03f},
    {0, SHP_BAND, 0, 3, 6, 0.f, 0.f, 0.f, 0.f, .55f, .50f, 0.f, 2.0f, 1.3f, .025f, .02f},
    {1, SHP_CLICK, 0, 0, 0, 260.f, 50.f, 150.f, 2.2e-3f, 0.f, 0.f, 1.f, .05f, 1.7f, .10f, .06f},
    {0, SHP_METAL, 1, 0, 0, 950.f, 0.f, 700.f, 4.0e-4f, .18f, .90f, 0.f, .25f, 1.9f, .008f, .03f},
    {0, SHP_METAL, 1, 0, 0, 880.f, 0.f, 640.f, 1.5e-4f, .18f, .88f, 0.f, .24f, 1.6f, .045f, .06f},
    {0, SHP_METAL, 1, 0, 0, 540.f, 0.f, 430.f, 1.2e-4f, .28f, .48f, 0.f, .22f, 1.0f, .22f, .15f},
    {0, SHP_METAL, 1, 0, 0, 480.f, 0.f, 340.f, 6.0e-5f, .32f, .46f, 0.f, .25f, 1.0f, .45f, .3f},
}, {
    /* 666.7 (the 707) — the in-between: a clicky kick, a gated shell, a clap with a hard edge. */
    {1, SHP_CLICK, 0, 0, 0, 120.f, 35.f, 55.f, 2.4e-3f, 0.f, 0.f, 1.f, .09f, 2.3f, .10f, .06f},
    {2, SHP_BAND, 0, 0, 0, 220.f, 0.f, 220.f, 0.f, .38f, .52f, .8f, 1.7f, 1.15f, .07f, .06f},
    {0, SHP_BAND, 0, 4, 8, 0.f, 0.f, 0.f, 0.f, .45f, .60f, 0.f, 2.2f, 1.6f, .03f, .03f},
    {1, SHP_CLICK, 0, 0, 0, 200.f, 40.f, 100.f, 1.8e-3f, 0.f, 0.f, 1.f, .07f, 1.9f, .14f, .08f},
    {0, SHP_METAL, 1, 0, 0, 860.f, 0.f, 650.f, 4.0e-4f, .18f, .90f, 0.f, .27f, 1.9f, .010f, .04f},
    {0, SHP_METAL, 1, 0, 0, 800.f, 0.f, 600.f, 1.5e-4f, .18f, .88f, 0.f, .25f, 1.7f, .06f, .10f},
    {0, SHP_METAL, 1, 0, 0, 530.f, 0.f, 425.f, 1.2e-4f, .30f, .50f, 0.f, .24f, 1.1f, .40f, .25f},
    {0, SHP_METAL, 1, 0, 0, 460.f, 0.f, 320.f, 6.0e-5f, .34f, .48f, 0.f, .27f, 1.1f, .7f, .4f},
}};

/* R3 the arena: chorus, ping-pong delay, Stonehenge. The rings are the big statics, and they
 * go in the pool — a third of a megabyte of RAM is not one's to take from .bss (plat.h's
 * PLAT_POOL, same rule, stated locally so the engine unit stays free of plat.h). */
#ifdef PLAT_HOST
#define ENG_POOL
#else
#define ENG_POOL __attribute__((section(".pool")))
#endif

#define CHN 4096u                       /* the chorus ring: a tenth of a second */
#define DLN 12288u                      /* each delay line: 278 ms; eighths beyond that are clamped */
#define CBN 2048u                       /* the combs' room; the Stonehenge times below are under it */
#define APN 1024u

ENG_POOL static float ch_ring[CHN];
ENG_POOL static float dl_ring[DLN], dr_ring[DLN];
ENG_POOL static float cb[4][CBN];       /* the four slabs: odd to the left ear, even to the right */
ENG_POOL static float ap1[APN], ap2[APN];
static const int cb_t[4] = {1201, 1423, 1699, 1973};    /* 27..45 ms: a plate of stones, not a wine hall */
static const int ap_t[2] = {613, 811};
static uint32_t ch_p, dl_p, dr_p, cb_p[4], ap1_p, ap2_p;
static float ch_lfo;                    /* the ensemble's sweep, 0.9 Hz */
static uint8_t ch_t;                    /* R5 the gate's cut: the 0.9 Hz sweep needs no value every sample */
static uint32_t cs1, cs2, cs3;          /* the chorus taps, swept at control rate */
static float dl_lp, dr_lp;              /* the feedbacks' high-cut: the tape's wear */
static float cb_lp[4];                  /* the combs' damping */
static float lm_e[2], lm_g[2];          /* the brickwall: the envelope and its gain, per ear */

static PLAT_RAM_CODE float rnd01(void)  /* xorshift32: the cheapest noise that passes as random */
{
    lfo_rng ^= lfo_rng << 13;
    lfo_rng ^= lfo_rng >> 17;
    lfo_rng ^= lfo_rng << 5;
    return (float)(lfo_rng & 0xFFFFu) / 65536.0f;
}

/* R5 the arena's silence gate: the room, the tape and the wall all read and write big rings, and
 * on the pi32v2 those touches cost more per silent sample than a voice does — the panel's idle
 * measured 15 % with nothing playing. So: the arena runs every sample a block carries a signal,
 * keeps running for ARENA_FLUSH after the last one (longer than any ring is long or any tail
 * takes to fall under a denormal, so when it stops, the buffers are already zeros — resume is
 * clean, no thump off stale stones), and until it stops the whole bus path below runs EXACTLY as
 * before: same order, same arithmetic, same samples. The host and the device still agree bit for
 * bit, and null tests stay null. */
#define ARENA_FLUSH ((uint32_t)(2.5f * SR))           /* 2.5 s: combs 1973, delays 12288, chorus 4096, all refilled */
static uint32_t arena_tail;                           /* samples the arena still owes after the last signal */
static float mixbuf[320];                             /* a block's stack, held while the gate decides (APP_BLOCK is 256) */

void eng_init(void)
{
    int32_t i;
    for (i = 0; i < NK; i++) {
        vs[i].note = -1;
        vs[i].uni = (uint8_t)(i >= ENG_POLY);
        vs[i].spread = vs[i].uni ? (float)(i - ENG_POLY - 1) * 24.0f : 0.0f;   /* cents at full detune */
    }
    par[P_SHAPE] = 0.15f;               /* a touch of square in the saw: the bite */
    par[P_DETUNE] = 0.35f;
    par[P_XMOD] = 0.1f;
    par[P_SUB] = 0.3f;
    par[P_SYNC] = 0.0f;
    par[P_GLIDE] = 0.3f;
    par[P_UNI] = 0.0f;
    par[P_DRIVE] = 0.35f;               /* R2: the tube at a gentle rumble */
    par[P_CUT] = 0.85f;                 /* wide open until the player bites it */
    par[P_RES] = 0.15f;
    par[P_E2] = 0.3f;
    par[P_FMODE] = 0.0f;                /* the ladder */
    par[P_LRATE] = 1.0f / 11.0f;        /* the half-note sweep: the old wah-on-the-beat feel */
    par[P_LFAMT] = 0.0f;                /* every destination starts still */
    par[P_LPAMT] = 0.0f;
    par[P_LAAMT] = 0.0f;
    par[P_LSHAPE] = 0.0f;               /* sine */
    par[P_ATT] = 0.0f;                  /* the old snap: a 1 ms attack */
    par[P_DEC] = 3.0f / 11.0f;          /* a short decay */
    par[P_SUS] = 9.0f / 11.0f;          /* and the old 0.9 hold */
    par[P_REL] = 1.0f / 11.0f;          /* a short release */
    par[P_CHOR] = 0.2f;
    par[P_DEL] = 0.15f;
    par[P_REV] = 0.25f;
    uni_on = 0;
    nheld = 0;
    gain_now = 0.0f;
    lph = sh_val = 0.0f;
    arm_pinch = 0;
    ch_p = dl_p = dr_p = ap1_p = ap2_p = 0u;
    ch_lfo = dl_lp = dr_lp = 0.0f;
    cb_lp[0] = cb_lp[1] = cb_lp[2] = cb_lp[3] = 0.0f;
    lm_e[0] = lm_e[1] = 0.0f;
    lm_g[0] = lm_g[1] = 1.0f;
    cb_p[0] = 3; cb_p[1] = 400; cb_p[2] = 800; cb_p[3] = 1200;   /* spread, so the reads start apart */
    arena_tail = ARENA_FLUSH;                        /* the gate starts owed: the first strike finds the room open */
    ch_t = 0;                                        /* the control-rate sweep takes aim on the first sample */
}

void eng_tempo(float bpm)
{
    bpm = fm_clampf(bpm, 30.0f, 300.0f);
    bpm_now = bpm;                        /* the synced LFO stops derive their rate at render time */
}

void eng_param(uint8_t id, float v) { if (id < NP) par[id] = fm_clampf(v, 0.0f, 1.0f); }

/* page 4's ATTACK turned: a voice still rising re-aims its ramp now, not at the next strike.
 * Called from the main loop by the knob turn alone (never by a patch load). SUSTAIN needs no
 * call: the render walks a held voice toward the dial every sample. */
void eng_env_refresh(void)
{
    int32_t i;
    float at = 0.001f * fm_powf(1500.0f, par[P_ATT]);
    for (i = 0; i < NK; i++)
        if (vs[i].note >= 0 && vs[i].st == 0)
            vs[i].env_a = 1.0f / (at * SR);
}

/* R5 a drum struck. The velocity picks how hard and, on the metal, how long; the numbers come off
 * the kit's face, copied into the slot so the render never reaches for the flash table. */
void eng_drum(int which, uint32_t vel)
{
    float v = (float)(vel > 127u ? 127u : vel) / 127.0f;
    const drum_cfg *c;
    drum_t *d;
    if (which < 0 || which >= DR_N || v <= 0.0f)
        return;
    c = &DRUM_KIT[kit_now < KIT_N ? kit_now : 0][which];
    d = &drm[which];
    d->env = d->peak = 0.25f + 0.75f * v;
    d->lp = d->hp = 0.0f;
    d->dec = 1.0f - 1.0f / (c->d0 + c->dv * (c->vsq ? v * v : v)) / SR;
    d->ph = 0.0f;
    d->f = c->f0 + c->fv * v;
    d->ft = c->ft;
    d->drop = c->drop;
    d->a = c->a;
    d->b = c->b;
    d->bl = c->bl;
    d->nl = c->nl;
    d->lvl = c->lvl;
    d->tone = c->tone;
    d->shape = c->shape;
    d->burst = (uint8_t)(c->burst ? c->burst - 1u : 0u);      /* the strike itself is the first */
    d->gap = (uint16_t)(c->gap_ms * SR / 1000.0f);
    d->bt = 0u;
}

/* the GM percussion map, R5: 36 38 39 45 42 46 51 49 — the notes a pad sends, the notes R8's
 * MIDI out will. Unmapped notes are nobody's drum. */
static const uint8_t gm_note[DR_N] = {36u, 38u, 39u, 45u, 42u, 46u, 51u, 49u};
int eng_drum_gm(uint32_t note)
{
    int i;
    for (i = 0; i < DR_N; i++)
        if (gm_note[i] == (uint8_t)(note & 127u))
            return i;
    return -1;
}
int eng_drum_note(int lane)                     /* the map the other way: the note a lane sends */
{
    return lane >= 0 && lane < DR_N ? gm_note[lane] : -1;
}

void eng_kit(int which) { if (which >= 0 && which < KIT_N) kit_now = (uint8_t)which; }
int eng_kit_now(void) { return (int)kit_now; }

void eng_drum_level(float on) { drm_mix = fm_clampf(on, 0.0f, 1.0f); }

int eng_drum_live(void)
{
    int i, n = 0;
    for (i = 0; i < DR_N; i++)
        if (drm[i].env > 1.0f / 4096.0f)
            n++;
    return n;
}

/* one sample of the kit, already summed: the pitch drop is per sample so the kick's tail sweeps
 * clean, and a clap's later bursts re-hit the envelope on their own countdown */
static PLAT_RAM_CODE float drum_sample(void)
{
    float out = 0.0f;
    int i;
    for (i = 0; i < DR_N; i++) {
        drum_t *d = &drm[i];
        float e = d->env, x = 0.0f, nz;
        if (e <= 1.0f / 4096.0f && !d->burst) {
            d->env = 0.0f;
            continue;
        }
        if (d->burst && !d->bt) {                 /* the next hand of the clap lands */
            d->burst--;
            d->bt = d->gap;
            d->env = e = d->peak;
            d->lp = d->hp = 0.0f;
        } else if (d->bt)
            d->bt--;
        d->env = e * d->dec;
        if (d->tone) {
            d->f += (d->ft - d->f) * d->drop;                 /* the kick drops; the shells hold */
            d->ph += d->f / SR;
            if (d->ph >= 1.0f)
                d->ph -= 1.0f;
            x = fm_sin_turns(d->ph) * d->bl * e;
            if (d->tone == 1)
                x = fm_tanhf(x * 3.2f) * 0.72f;               /* the beater's click off the head */
        }
        {                                       /* the noise, shaped: a band for the shells, a top for the metal */
            nz = rnd01() * 2.0f - 1.0f;
            if (d->shape == SHP_BAND) {
                d->lp += (nz - d->lp) * d->a;
                d->hp += (d->lp - d->hp) * d->b;
                x += (d->lp - d->hp) * d->nl * e;
            } else if (d->shape == SHP_CROSS) {
                d->lp += (nz - d->lp) * d->a;
                d->hp = nz - d->lp;               /* crossed: what the top end did not eat */
                x += d->hp * d->nl * e;
            } else if (d->shape == SHP_DULL) {
                d->lp += (nz - d->lp) * d->a;     /* the crash: no top end held, a wash */
                x += d->lp * d->nl * e;
            } else if (d->shape == SHP_METAL) {
                /* the metal: one phase, two inharmonic partials (a is the upper one's level)
                 * mixed with raw noise (b) -- partials give it a body, noise keeps it a cymbal.
                 * The lane's tone is 0: this shape advances the phase itself, and the pitch
                 * falls (ft, drop) so a strike settles instead of ringing like a bell. */
                d->f += (d->ft - d->f) * d->drop;
                d->ph += d->f / SR;
                if (d->ph >= 1.0f)
                    d->ph -= 1.0f;
                x += (fm_sin_turns(d->ph) + d->a * fm_sin_turns(d->ph * 2.1f) +
                      d->b * nz) * d->nl * e;
            } else
                x += nz * d->nl * e * e;          /* the kick's stick, only at the front */
        }
        out += x * d->lvl;                        /* the kit, against a stack of nine voices through
                                                   * the tube: the kick leads, the shells bite, the
                                                   * metal is a top end */
    }
    return out * drm_mix;
}
float eng_get(uint8_t id) { return id < NP ? par[id] : 0.0f; }

/* ---------------- the oscillators: PolyBLEP saw and square ---------------- */
/* the correction for a naive wave's jump of 2: over the ramp dt, first half up, second half down */
static inline __attribute__((always_inline)) float pblep(float t, float dt)
{
    if (t < dt) {
        t /= dt;
        return t + t - t * t - 1.0f;
    }
    if (t > 1.0f - dt) {
        t = (t - 1.0f) / dt;
        return t * t + t + t - 1.0f;
    }
    return 0.0f;
}

static inline __attribute__((always_inline)) float osc_saw(float ph, float dt) { return 2.0f * ph - 1.0f - pblep(ph, dt); }

/* the square: it jumps up at the wrap and down at the pulse width */
static inline __attribute__((always_inline)) float osc_sq(float ph, float dt, float pw)
{
    float u = ph - pw, v = ph < pw ? 1.0f : -1.0f;
    v += pblep(ph, dt);
    v -= pblep(u < 0.0f ? u + 1.0f : u, dt);
    return v;
}

/* ---------------- the voice ---------------- */
/* the frequencies for a note, from the parameters: DAVID a detune away, DEREK under it.
 * always_inline: its one caller from RAM (eng_render) may not reach an outlined copy in XIP */
static __attribute__((always_inline)) inline void voice_freqs(voice_t *v, float f)
{
    v->f1 = f;
    /* DAVID: a detune of up to a semitone at full dial, plus the unison's own spread */
    v->f2 = f * fm_exp2f((par[P_DETUNE] * 100.0f + v->spread * par[P_DETUNE] * 4.0f) / 1200.0f);
    /* DEREK: -1 octave, and -2 once the sub dial passes its middle */
    v->fs = par[P_SUB] > 0.5f ? f * 0.25f : f * 0.5f;
}

static void voice_strike(voice_t *v, int32_t note, uint32_t vel, int glide)
{
    float f = 440.0f * fm_exp2f((float)(note - 69) / 12.0f);
    if (!glide) {                       /* a fresh strike starts clean; a legato one aims and rides */
        v->p1 = v->p2 = v->ps = 0.0f;
        v->env = 0.0f;
    }
    v->note = note;
    v->age = ++age_cnt;
    v->held = 1;
    v->vel = (float)vel / 127.0f;
    v->ft = f;
    voice_freqs(v, glide && v->f1 > 0.0f ? v->f1 : f);   /* a legato strike keeps the pitch and rides to f */
    v->st = 0;
    {                                   /* page 4 ATTACK: 1 ms .. 1.5 s, exponential, linear ramp */
        float at = 0.001f * fm_powf(1500.0f, par[P_ATT]);
        v->env_a = 1.0f / (at * SR);
    }
    v->e2 = 0.0f; v->e2st = 0;          /* env 2: the pluck re-plucks with every strike */
    v->fc_t = 0;                        /* and the cutoff takes aim again on the first sample of the new pluck */
    v->e2a = 1.0f / (5.0e-3f * SR);     /* 5 ms to the top */
    if (!glide) {                        /* a fresh strike spends the armed pinch; a legato one rides on */
        v->pinch = arm_pinch;
        v->penv = arm_pinch ? 0.85f + 0.15f * v->vel : 0.0f;
        arm_pinch = 0;
    }
}

void eng_arm_pinch(void) { arm_pinch = 1; }

/* the struck note that rules the unison: the top of the held list */
static int32_t top_note(void) { return nheld ? held[nheld - 1] : -1; }

static void hold_push(int32_t note, uint32_t vel)
{
    int32_t i;
    if (vel > 127u)
        vel = 127u;
    for (i = 0; i < nheld; i++)
        if (held[i] == note) {
            held_vel[i] = (uint8_t)vel; /* already held: the latest landing is the one it keeps */
            return;
        }
    if (nheld < NK) {
        held[nheld] = note;
        held_vel[nheld] = (uint8_t)vel;
        nheld++;
    } else {
        held[NK - 1] = note;            /* more notes than slots: the top is what matters */
        held_vel[NK - 1] = (uint8_t)vel;
    }
}

void eng_note_on(int32_t note, uint32_t vel)
{
    voice_t *v = 0;
    int32_t i;
    if (note < 0 || note > 127)
        return;
    hold_push(note, vel);
    if (par[P_UNI] >= 0.25f && par[P_UNI] < 0.75f) {   /* LEAD: one voice, every note gliding into it */
        voice_t *lv = &vs[0];
        if (uni_on) {                  /* the unison group lets go when the face changes */
            uni_on = 0;
            for (i = 0; i < ENG_UNI; i++)
                if (vs[ENG_POLY + i].note >= 0)
                    vs[ENG_POLY + i].st = 3, vs[ENG_POLY + i].held = 0;
        }
        for (i = 1; i < ENG_POLY; i++)  /* and the rest of the poly group with it */
            if (vs[i].note >= 0 && vs[i].st != 3)
                vs[i].st = 3, vs[i].held = 0;
        if (lv->note == note && lv->st != 3)
            return;                    /* legato on the same note: nothing to do */
        voice_strike(lv, note, vel, (uint8_t)(lv->note >= 0));
        return;
    }
    if (par[P_UNI] >= 0.75f) {
        if (!uni_on) {                  /* the mode switched under playing notes: let go of the poly */
            for (i = 0; i < ENG_POLY; i++)
                if (vs[i].note >= 0)
                    vs[i].st = 3, vs[i].held = 0;
            uni_on = 1;
        }
        for (i = 0; i < ENG_UNI; i++)
            if (vs[ENG_POLY + i].note == note)
                v = &vs[ENG_POLY + i];  /* the unison is on it already */
        if (v && v->st != 3)
            return;                     /* and still riding it: legato, nothing to do */
        for (i = 0; i < ENG_UNI; i++) { /* else the group turns to the new note as one, gliding from the old */
            voice_t *u = &vs[ENG_POLY + i];
            voice_strike(u, note, vel, (uint8_t)(u->note >= 0));
        }
        return;
    }
    if (uni_on) {
        uni_on = 0;
        for (i = 0; i < ENG_UNI; i++)
            if (vs[ENG_POLY + i].note >= 0)
                vs[ENG_POLY + i].st = 3, vs[ENG_POLY + i].held = 0;
    }
    for (i = 0; i < ENG_POLY; i++)      /* the same note: re-trigger it where it stands */
        if (vs[i].note == note)
            v = &vs[i];
    if (v) {
        voice_strike(v, note, vel, 0);
        return;
    }
    for (i = 0; i < ENG_POLY; i++)      /* a free voice... */
        if (vs[i].note < 0)
            v = &vs[i];
    if (!v)
        for (i = 0; i < ENG_POLY; i++)  /* ...else the oldest released... */
            if (vs[i].st == 3 && (!v || vs[i].age < v->age))
                v = &vs[i];
    if (!v)
        for (i = 0; i < ENG_POLY; i++)  /* ...else the oldest held: the riff's own hand */
            if (!v || vs[i].age < v->age)
                v = &vs[i];
    voice_strike(v, note, vel, 0);
}

void eng_note_off(int32_t note)
{
    int32_t i, j;
    for (i = 0; i < nheld; i++)
        if (held[i] == note) {
            for (j = i; j + 1 < nheld; j++) {
                held[j] = held[j + 1];  /* the list closes up: the note above becomes the top */
                held_vel[j] = held_vel[j + 1];
            }
            nheld--;
            break;
        }
    for (i = 0; i < NK; i++)
        if (vs[i].note == note)
            vs[i].held = 0, vs[i].st = 3;
    if (nheld && par[P_UNI] >= 0.75f && vs[ENG_POLY].note != top_note()) {
        uint32_t tv = held_vel[nheld - 1];   /* the note that remains, at the velocity it was struck */
        for (i = 0; i < ENG_UNI; i++)
            voice_strike(&vs[ENG_POLY + i], top_note(), tv, (uint8_t)(vs[ENG_POLY + i].note >= 0));
    }
}

void eng_all_off(void)
{
    int32_t i;
    nheld = 0;
    for (i = 0; i < NK; i++)
        vs[i].st = 3, vs[i].held = 0;
    for (i = 0; i < DR_N; i++)
        drm[i].env = 0.0f;                  /* R5 the kit goes quiet with the stack (a panic is a panic) */
}

int eng_live(void)
{
    int32_t i, n = 0;
    for (i = 0; i < NK; i++)
        if (vs[i].note >= 0)
            n++;
    return n;
}

int eng_top_note(void) { return top_note(); }

/* ---------------- the render ---------------- */
/* one sample of one voice: the three oscillators and their modulations, before everything else */
static inline __attribute__((always_inline)) float voice_sample(voice_t *v, const float *pp)
{
    float d1 = v->f1 / SR, d2 = v->f2 / SR;
    float sh = pp[P_SHAPE], xm = pp[P_XMOD];
    float p = v->p1 + xm * 0.35f * fm_sin_turns(v->p2), s1, s2, ss;
    if (p >= 1.0f)
        p -= 1.0f;
    else if (p < 0.0f)
        p += 1.0f;                      /* the bend can leave 0..1; the wave wants it back inside */
    s1 = osc_saw(p, d1) + (osc_sq(p, d1, 0.5f) - osc_saw(p, d1)) * sh;
    s2 = osc_saw(v->p2, d2);
    ss = fm_sin_turns(v->ps);           /* DEREK reads as fat under all this: a plain sine is its own filter */
    return s1 * (1.0f - xm * 0.5f) + s1 * s2 * xm * 0.5f + ss * pp[P_SUB] * 0.7f;
}

/* R2 the stack, in order: the tube stage's asymmetric clip, the filter, the DC blocker.
 * The filter is a state-variable core (resonant, and self-oscillating near the top of RES) with
 * two further poles for the ladder mode: four in all, 24 dB down the page of it. */
static inline __attribute__((always_inline)) float voice_stack(voice_t *v, float x, const float *pp, float cutlfo)
{
    float hp, out, d = pp[P_DRIVE], f_;
    float res = pp[P_RES], damp;
    if (res > 0.82f)
        res = 0.82f;
    damp = 2.0f - 1.85f * res;
    if (!v->fc_t) {                     /* R5: the cutoff rides the pluck and the LFO's wah, so its
                                         * two expensive calls run every sixteenth of a millisecond, not
                                         * every sample. Same maths, held longer. */
        float e2amt = pp[P_E2] * (v->e2 - 0.6f) * 5.0f;
        float base = 1.0f + pp[P_CUT] * 8.0f + e2amt + cutlfo;   /* the one LFO's FILTER destination */
        float fc = 32.0f * fm_exp2f(fm_clampf(base, -1.5f, 8.6f));      /* 18 Hz .. 17.3 kHz */
        f_ = 2.0f * fm_sin_pi(FM_PI * fm_minf(fc, 0.215f * SR) / SR);
        if (f_ > 0.98f)
            f_ = 0.98f;                 /* the state-variable core wants this under one or it rings forever */
        v->fc_f = f_;
        v->fc_t = 16;
    }
    v->fc_t--;
    f_ = v->fc_f;
    if (d > 0.0f) {                     /* asymmetry first: the even harmonics from the square term,
                                           the odd ones and the soft top from the tanh */
        x = fm_tanhf(x * (1.0f + 6.0f * d) + 2.2f * d * x * x) * (1.0f - 0.45f * d);
        x += 0.12f * d * fm_tanhf(x * 3.0f);   /* a second, gentler stage: the sag of a pushed pair */
    }
    v->lo += f_ * v->bd;
    hp = x - v->lo - damp * v->bd;
    v->bd += f_ * hp;
    v->lo = fm_clampf(v->lo, -3.0f, 3.0f);   /* the states in the loop must be bounded or resonance at
                                               the top rings the whole output, not the cutoff */
    v->bd = fm_clampf(v->bd, -3.0f, 3.0f);
    if (pp[P_FMODE] < 0.34f) {          /* the 4-pole: the SVF's low passes two more poles */
        v->z3 += f_ * 0.8f * (v->lo - v->z3);
        v->z4 += f_ * 0.8f * (v->z3 - v->z4);
        v->z3 = fm_clampf(v->z3, -3.0f, 3.0f);
        out = v->z4 * 1.4f;
    } else if (pp[P_FMODE] < 0.67f)
        out = v->bd;                    /* the 2-pole band */
    else
        out = hp;                       /* the 2-pole high */
    v->dcs = out - v->dcp + 0.997f * v->dcs;   /* the tube's DC rides off before the mix */
    v->dcp = out;
    return fm_clampf(v->dcs, -2.5f, 2.5f);   /* limiter last, on the blocked signal: nothing upstream reaches the clamp */
}

/* R5 the gate's second probe: the render runs from RAM (.app_ram, copied at boot — the panel's numbers
 * said six voices cost the same at 360 MHz as at 396, which is the shape of code fetching, not of maths:
 * an -O2 render is a lot of instructions, and from XIP every cache miss is the flash's, not the CPU's.
 * It may call only RAM code: rnd01 and drum_sample are marked, voice_freqs is forced inline, the fastmath
 * polys are inlined at -O2, and the build's ramcode check over the disassembly keeps that honest. */
PLAT_RAM_CODE void eng_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    uint32_t i;
    int32_t vi;
    float pp[NP];
    float gain = (float)master_q12 / 4096.0f * 8300000.0f;
    float glide, e1a, lhz, linc, lfamt, lpamt, laamt, lfov, cutlfo, vib_c, vib_k, trem, dec_k, rel_k;
    int lrate_i, lsh;
    float vol11 = (float)master_q12 * (11.0f / 4096.0f);      /* the house scale: the pot at its end is 11 */
    float boost = fm_clampf(vol11 - 10.0f, 0.0f, 1.0f);       /* 10 to 11: one louder */
    uint32_t dtap = (uint32_t)fm_clampf(30.0f * SR / fm_maxf(bpm_now, 1.0f), 40.0f, (float)(DLN - 8));
    uint8_t live = 0, chor_on, del_on, rev_on;
    for (vi = 0; vi < NP; vi++)         /* one copy per block: the render never reads par again */
        pp[vi] = par[vi];
    /* R5 the stage skips: a dial at zero shuts its stage's READS off the bus — the six-voice cost
     * measured dead to the clock and to code placement, which is the arena's 139 KB of rings
     * cycling a 32 KB data cache, not maths. R6-D (D4) shut the WRITES too: a shut stage touches
     * no ring at all, so a dry patch pays nothing for the room. The rings were zeroed by the
     * gate's flush and stay so while shut; a dial opened later fills them with new audio and its
     * wet swells in over one ring, never an echo from before the shut. The stones idle fully. */
    chor_on = pp[P_CHOR] > 0.0f; del_on = pp[P_DEL] > 0.0f; rev_on = pp[P_REV] > 0.0f;
    glide = 4.5e-3f - pp[P_GLIDE] * 4.1e-3f;          /* the per-sample approach: ~36 ms .. ~490 ms */
    e1a = 4.0e-5f;                                    /* env 2's decay: ~300 ms to the floor */
    /* page 3's one LFO: every stop lives in a 0..1 param, recovered here once a block */
    lrate_i = (int)(pp[P_LRATE] * 11.0f + 0.5f);      /* the dial, 0..11 */
    lsh = (int)(pp[P_LSHAPE] * 4.0f + 0.5f);          /* five shapes */
    lfamt = pp[P_LFAMT];                             /* one amount per destination, all live at once */
    lpamt = pp[P_LPAMT];
    laamt = pp[P_LAAMT];
    if (lrate_i <= 0)      lhz = bpm_now / 240.0f;        /* whole bar */
    else if (lrate_i == 1) lhz = bpm_now / 120.0f;        /* half note — the old wah sweep */
    else if (lrate_i == 2) lhz = bpm_now / 60.0f;         /* beat */
    else if (lrate_i == 3) lhz = bpm_now / 30.0f;         /* eighth */
    else                   lhz = 2.0f * fm_powf(200.0f, (float)(lrate_i - 4) / 7.0f);  /* 2 .. 400 Hz */
    linc = lhz / SR;
    vib_c = lpamt * 100.0f;                           /* pitch depth, in cents */
    /* page 4's amp ADSR, as per-sample approaches; sustain is read live below */
    dec_k = 1.0f / (0.005f * fm_powf(600.0f, pp[P_DEC]) * SR);
    rel_k = 1.0f / (0.005f * fm_powf(120.0f, pp[P_REL]) * SR);   /* 5 ms .. 600 ms: long, but a voice still frees */
    if (dec_k > 1.0f) dec_k = 1.0f;
    if (rel_k > 1.0f) rel_k = 1.0f;
    for (i = 0; i < n; i++) {
        float mix = 0.0f;
        lph += linc;                                  /* one phase for every destination */
        if (lph >= 1.0f) {
            lph -= 1.0f;
            if (lsh == 4)                             /* S&H re-aims at the edge (the tempo edge when synced) */
                sh_val = rnd01() * 2.0f - 1.0f;
        }
        if (lsh == 4)      lfov = sh_val;
        else if (lsh == 0) lfov = fm_sin_turns(lph);
        else if (lsh == 1) lfov = 1.0f - 4.0f * fm_fabsf(lph - 0.5f);
        else if (lsh == 2) lfov = 2.0f * lph - 1.0f;
        else               lfov = lph < 0.5f ? 1.0f : -1.0f;
        cutlfo = lfamt * 3.0f * lfov;                              /* the filter's share */
        vib_k = lpamt > 0.0f ? fm_exp2f(lfov * vib_c / 1200.0f) : 1.0f;   /* the pitch's */
        trem  = 1.0f - laamt * 0.5f * (1.0f - lfov);               /* the amp's, per voice */
        for (vi = 0; vi < NK; vi++) {
            voice_t *v = &vs[vi];
            float dt, x;
            if (v->note < 0)
                continue;
            if (v->f1 != v->ft) {       /* the glide: exponential toward the struck note, per sample */
                v->f1 += (v->ft - v->f1) * glide;
                if (fm_fabsf(v->ft - v->f1) < v->ft * 1.0e-4f)
                    v->f1 = v->ft;      /* close enough: land, or the comparison runs the loop forever */
                voice_freqs(v, v->f1);
            }
            dt = v->f1 / SR;
            if (v->st == 0) {           /* ATTACK: linear up, the struck note's own step */
                v->env += v->env_a;
                if (v->env >= 1.0f)
                    v->env = 1.0f, v->st = 1;
            } else if (v->st == 1) {    /* DECAY: exponential down to SUSTAIN */
                float sus = pp[P_SUS];
                v->env += (sus - v->env) * dec_k;
                if (v->env <= sus + 0.001f)
                    v->env = sus, v->st = 2;
            } else if (v->st == 3) {    /* RELEASE: under 1/8192 the voice is free */
                v->env -= v->env * rel_k + 2.0e-6f;
                if (v->env < 1.0f / 8192.0f) {
                    v->env = 0.0f;
                    v->note = -1;
                    continue;
                }
            } else {                    /* SUSTAIN: the level holds, and walks to the dial if it moves
                                           * (~44 ms), so a held note hears the turn without a click */
                v->env += (pp[P_SUS] - v->env) * 1.0e-3f;
            }
            if (v->e2st == 0) {         /* env 2: the pluck, up in 5 ms and down in ~300 */
                v->e2 += v->e2a;
                if (v->e2 >= 1.0f)
                    v->e2 = 1.0f, v->e2st = 1;
            } else if (v->e2st == 1) {
                v->e2 -= v->e2 * e1a;
                if (v->e2 < 0.01f)
                    v->e2 = 0.0f, v->e2st = 2;
            }
            {                           /* the LFO's PITCH destination: NIGEL and DAVID bend together, DEREK holds.
                                         * The cents factor is the same for every voice, so it is aimed once a sample. */
                v->p1 += dt * vib_k;
                if (v->p1 >= 1.0f)
                    v->p1 -= 1.0f;
                v->p2 += v->f2 / SR * vib_k;
                if (v->p2 >= 1.0f) {
                    v->p2 -= 1.0f;
                    if (pp[P_SYNC] >= 0.5f)
                        v->p1 = 0.0f;   /* DAVID resets NIGEL each cycle: the sync lead */
                }
            }
            v->ps += v->fs / SR;
            if (v->ps >= 1.0f)
                v->ps -= 1.0f;
            x = voice_stack(v, voice_sample(v, pp), pp, cutlfo);
            x *= v->env * STRIKE_LVL;      /* one level a tap: velocity never scales the note */
            if (v->pinch) {                /* R4 the pinch: the third partial, its own quick life, over the stack */
                v->penv -= v->penv * 5.0e-4f + 3.0e-6f;
                if (v->penv < 1.0f / 4096.0f)
                    v->pinch = 0;
                else
                    x += fm_sin_turns(3.0f * v->p1) * v->penv * v->env * 0.45f;
            }
            mix += x * trem;              /* the LFO's AMP destination: per voice, like filter and pitch */
        }
        mix += drum_sample();             /* R5 the kit: it rides the stack into the arena, one room */
        mixbuf[i] = mix;                  /* R5: the stack waits while the gate decides */
        if (mix != 0.0f)
            live = 1;
    }
    if (live)
        arena_tail = ARENA_FLUSH;                         /* the room has 2.5 s since the last signal */
    if (arena_tail) {
        for (i = 0; i < n; i++) {
            float mix = mixbuf[i];
            gain_now += (gain - gain_now) * 2.0e-3f;      /* ~5 ms: turning MASTER does not click */
            {   /* -------------------------------------- the arena (R3) --------------------------------
         * The dry stack feeds the chorus, the ping-pong and the stones; the ears get dry + three
         * wets; past 10 the whole bus goes again through a fatter tanh and its side is pushed
         * wide; and the brickwall takes the last turn so 11 stays musical, never digital. */
            float dry = mix * 0.28f, cl, cr, ld, rd, rx, apx, rl, rr, L, R;
            uint32_t tp, s1, s2, s3;
            float m1, m2, apb;
            /* STEREO CHORUS: the ensemble — three swept taps of one ring, the outer pairs to the ears.
             * Shut, the ring is left alone: no write, no pointer. The gate's flush zeroed it, so the
             * first thing a dial opened later reads back is new audio (the wet swells in over one
             * ring) and never an echo from before the shut. */
            if (chor_on) {
                ch_ring[ch_p & (CHN - 1)] = dry;
                if (!ch_t) {                            /* R5: the 0.9 Hz ensemble, aimed at control rate */
                    ch_t = 16;
                    ch_lfo += 0.9f * 16.0f / SR;
                    if (ch_lfo >= 1.0f)
                        ch_lfo -= 1.0f;
                    m1 = fm_sin_turns(ch_lfo);
                    m2 = fm_sin_turns(ch_lfo + 0.37f);
                    cs1 = (uint32_t)(620.0f + 380.0f * m1);
                    cs2 = 850u + (uint32_t)(420.0f * m2);
                    cs3 = 1100u + (uint32_t)(460.0f * fm_sin_turns(ch_lfo + 0.71f));
                }
                ch_t--;
                s1 = cs1; s2 = cs2; s3 = cs3;
                {
                    float a = ch_ring[(ch_p - s1) & (CHN - 1)];
                    float b = ch_ring[(ch_p - s2) & (CHN - 1)];
                    float c = ch_ring[(ch_p - s3) & (CHN - 1)];
                    cl = (a + b) * 0.34f;
                    cr = (b + c) * 0.34f;
                }
                ch_p++;
            } else
                cl = cr = 0.0f;
            /* ARENA DELAY: eighths ping to pong and back, the tape's wear as a high-cut feedback.
             * Shut, the lines are left alone too (the same zeroed-at-the-flush argument); the
             * low-pass states come to rest so the wake starts clean. */
            if (del_on) {
                tp = dl_p + DLN - dtap; if (tp >= DLN) tp -= DLN;
                ld = dl_ring[tp]; rd = dr_ring[tp];
                dl_lp += (ld - dl_lp) * 0.18f;
                dr_lp += (rd - dr_lp) * 0.18f;
                dl_ring[dl_p] = dry + dr_lp * 0.42f;
                dr_ring[dl_p] = dl_lp * 0.42f;
                dl_p++; if (dl_p >= DLN) dl_p = 0;
            } else {
                dl_lp = dr_lp = 0.0f;
                ld = rd = 0.0f;
            }
            /* STONEHENGE: diffuse through two allpasses into four damped slabs, split by ear */
            if (rev_on) {
                float y;
                rx = dry * 0.15f + (ld + rd) * 0.06f * pp[P_DEL];
                apx = ap1[ap1_p]; y = apx - 0.5f * rx; ap1[ap1_p] = rx + 0.5f * y; rx = y;
                ap1_p = (ap1_p + 1) & (APN - 1);
                apb = ap2[ap2_p]; y = apb - 0.5f * rx; ap2[ap2_p] = rx + 0.5f * y; rx = y;
                ap2_p = (ap2_p + 1) & (APN - 1);
                rl = rr = 0.0f;
                for (vi = 0; vi < 4; vi++) {
                    float cd = cb[vi][cb_p[vi]];
                    cb_lp[vi] += (cd - cb_lp[vi]) * 0.22f;          /* the stone's damping */
                    cb[vi][cb_p[vi]] = rx + cb_lp[vi] * 0.78f;
                    cb_p[vi]++; if (cb_p[vi] >= (uint32_t)cb_t[vi]) cb_p[vi] = 0;
                    if (vi & 1)
                        rr += cd;
                    else
                        rl += cd;
                }
            } else
                rl = rr = 0.0f;                     /* the stones idle: reads and writes alike */
            /* the mix, the 11, and the wall: all of it in the float domain until the last step */
            L = R = dry;
            if (chor_on) {
                L += cl * pp[P_CHOR];
                R += cr * pp[P_CHOR];
            }
            if (del_on) {
                L += ld * pp[P_DEL];
                R += rd * pp[P_DEL];
            }
            if (rev_on) {
                L += rl * pp[P_REV] * 1.6f;
                R += rr * pp[P_REV] * 1.6f;
            }
            if (boost > 0.0f) {                     /* ONE LOUDER: a second, hungrier stage and a wider arena */
                float mid = (L + R) * 0.5f, side = (L - R) * 0.5f * (1.0f + 0.8f * boost);
                L = fm_tanhf((mid + side) * (1.0f + 1.1f * boost)) * (1.0f - 0.2f * boost);
                R = fm_tanhf((mid - side) * (1.0f + 1.1f * boost)) * (1.0f - 0.2f * boost);
            }
            L *= gain_now; R *= gain_now;           /* to Q23: the MASTER, glided, comes last */
            for (vi = 0; vi < 2; vi++) {
                float x = vi ? R : L, a = fm_fabsf(x), gt;
                lm_e[vi] = a > lm_e[vi] ? a : lm_e[vi] - lm_e[vi] * 1.2e-3f;   /* instant grab, ~19 ms sag */
                gt = lm_e[vi] > 7550000.0f ? 7550000.0f / lm_e[vi] : 1.0f;     /* the wall, at 0.9 of full scale */
                lm_g[vi] = gt < lm_g[vi] ? gt : lm_g[vi] + (1.0f - lm_g[vi]) * 5.0e-3f;
                if (vi)
                    R = x * lm_g[vi];
                else
                    L = x * lm_g[vi];
            }
            {
                int32_t o = (int32_t)L, q = (int32_t)R;
                lr[2 * i] = o > 8388607 ? 8388607 : o < -8388608 ? -8388608 : o;      /* the safety rail; the wall means it rests */
                lr[2 * i + 1] = q > 8388607 ? 8388607 : q < -8388608 ? -8388608 : q;
            }
        }
        }
        arena_tail = arena_tail > n ? arena_tail - n : 0u;
    } else {
        /* silence longer than the room takes to fall: the gate is shut. The glide still rides MASTER
         * through the quiet blocks, so the sound steps to nothing when it returns; the wall rests;
         * and the zeroes written here are where the maths itself had already come to rest — the
         * flush refilled every ring with silence before the gate ever closed. */
        gain_now += (gain - gain_now) * fm_minf(1.0f, 2.0e-3f * (float)n);
        lm_e[0] = lm_e[1] = 0.0f;
        lm_g[0] = lm_g[1] = 1.0f;
        for (i = 0; i < 2u * n; i++)
            lr[i] = 0;
    }
}
