/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal */
/* Spinal Synth, R4: the engine plays the stack (dsp/engine.h); this is the hand and the screen —
 * the scale lock (SEL the key SELECT, the modes under held HOME), one-finger power chords on the
 * low keys, palm mute (FX, the wave under held FX + PRESET) and pinch harmonic (ARP), five pages
 * of macros on K1..K4 (EDIT walks them, HOME returns), the band's page (GLO: colour, Bluetooth,
 * tempo, the kit's two names, the patch worn), SPONTANEOUS COMBUSTION on held SEL,
 * and the filter mode under held SEQ. MIDI in plays it, every note out goes to USB and
 * Bluetooth. REC punches the hand into the grid, and held a second it clears the bar first; GLO opens
 * the band's page — the colour, Bluetooth with its device list, the tempo with a tap, the kit and
 * the pattern (slice E). UI slice A: ALGO is the screen dial (nine stops, one ring either way:
 * AMP STACK ... SETTINGS, THE RIFF, THE CRATE, GRAVEYARD, back to AMP STACK),
 * SEQ jumps to the grid's own screen — page 7, the lens grown up: the bar as sixty-four columns at
 * their notes' heights, the kit and its tombstone under it, the cursor the beat. SAVE keeps the
 * settings, OCT-/OCT+ the octave, PRESET walks the sixty-four. Turn the pot past ten and the
 * stones come down (past11.h). The keys are struck with velocity and pressure (lib/touch.h).
 * Hold EDIT and the header shows the render's own load: the CPU gate PLAN.md has owed since R1.
 * Part of the unity build (device/unity.c,
 * host/plat_host.c), after the platform: gfx.c and announce.c are in scope. */
#include "fastmath.h"
#include "dsp/engine.h"
#include "riff.h"
#include "crate.h"
#include "pack.h"
#include "splash.h"
#include "past11.h"
#include "band.h"
#include "stack.h"
#include "meters.h"
#include "lfo_shapes.h"

#define SET_MAGIC 0x53504E37u            /* "SPN7": R8 slice 2 (2026-12-27) — the crate's worn slot and
                                         * the tune's bars joined the record (154 bytes). Another magic (or
                                         * size) loads defaults: nothing migrates, one reset is paid
                                         * knowingly, as each of SPN3..SPN6 was */
typedef struct {
    uint32_t magic;
    int8_t octave;                       /* -2 .. +2 */
    uint8_t wave;                        /* 0 RIFF, 1 BIG BOTTOM */
    uint8_t ble_off;                     /* Bluetooth switched off (REC held); 0, the default: on */
    uint8_t mode;                        /* R4 the scale: 0 penta .. 5 blues */
    uint8_t tonic;                       /* R4 the lock's root: 0 C .. 11 B */
    uint8_t locked;                      /* R4 the scale lock on (SEL) */
    uint8_t mute;                        /* R4 the palm mute (FX) */
    uint8_t pinch;                       /* R4 the pinch harmonic (ARP) */
    uint8_t glove;                       /* R4 SMELL THE GLOVE: the inverted screen (a settings row since E) */
    uint8_t page;                        /* R4 the visible screen: 1 .. 5 macros, 6 the band's page, 7 THE RIFF
                                          * (UI slice A: the lens became a page; the record's bound widened 6 to 7,
                                          * SPN4 itself unchanged — an old unit resets once on such a record) */
    uint8_t kit;                         /* R5 slice D: the kit's face (KIT_*, dsp/engine.h) ... */
    uint8_t pat;                         /* R5 slice D: ... and the drum pattern's name (DRUMS_*) */
    uint8_t patch;                       /* R6 slice A: the patch worn, 0 .. NPATCH_ALL-1 (0 THE RIFF, 1 BIG
                                          * BOTTOM; 64..71 the user bank, slice B) */
    uint8_t swing, gate;                 /* R6 slice A (amended with D): the two feels, in steps of eleven —
                                          * fields land now so SPN4 is the milestone's one and only reset;
                                          * D gives them rows and wires them into the clock */
    uint8_t lfo_amt[3];                  /* 2026-12-19 (SPN5): the LFO's amount per destination,
                                          * filter / pitch / amp, 0 .. 11 each */
    uint8_t lfo_sel;                     /* ... and which destination DEST pointed at (0..2) */
    uint8_t bpm;                         /* 2026-12-20 (SPN6): the clock, 40 .. 245. The TEMPO row is
                                         * its fine editor; the patch's TEMPO byte mirrors the nearest
                                         * knob stop. This byte was the pad: sizeof stayed 152 then */
    uint8_t bars;                       /* R8 slice 2 (SPN7): the tune's length, 1 .. 4 (a record's BARS) */
    uint8_t crate;                      /* R8 slice 2 (SPN7): the crate slot worn at boot, 0 .. 31, or
                                         * 0xFF = none (the Setlist patch and the record rule) */
    riff_step riff[RIFF_STEPS];          /* R5 slice D: the grid itself, the same 128 bytes the text
                                          * grammar writes (riff.h). */
    uint8_t pack;                       /* R8 slice 5: the factory bootleg pack was already given its one
                                          * chance (1) or this is a fresh unit / an old record (0). It
                                          * rides the two bytes of tail padding SPN7 already had, after
                                          * the grid (offset 154), so sizeof stays 156 and every saved
                                          * record keeps its grid byte for byte; an old record's
                                          * zeroed padding reads 0 */
} settings_t;
_Static_assert(sizeof(settings_t) == 156, "SPN7's record: slice 5's pack flag rides the tail padding, the size stands");
static settings_t set;
static uint8_t set_dirty;                /* changed since the last save: SAVE is lit */

/* The pattern ids, hoisted above the settings record because its defaults name one; the patterns'
 * names and their per-lane tables live with the kit, further down. */
enum { DRUMS_NONE, DRUMS_PUNK, DRUMS_GALLOP, DRUMS_DBEAT, DRUMS_BOOM, DRUMS_HALF, DRUMS_N };

#define NWAVE 3
static const char *const WAVE_NAME[NWAVE] = {"RIFF", "BOTTOM", "LEAD"};   /* the voice's three faces */
/* the controls by their names in plat.h, in its order */

/* R4 the scales: nothing can sound wrong. Six of them, and the lock snaps every key down to the
 * nearest tone of the chosen one from the chosen root. */
#define NMODES 6
static const char *const MODE_NAME[NMODES] = {"PENTA", "NAT MINOR", "PHRYG DOM", "HARM MIN", "DORIAN", "BLUES"};
static const uint8_t SCALE_DEG[NMODES][7] = {
    {0, 3, 5, 7, 10, 0, 0},              /* minor pentatonic */
    {0, 2, 3, 5, 7, 8, 10},              /* natural minor */
    {0, 1, 4, 5, 7, 8, 11},              /* phrygian dominant */
    {0, 2, 3, 5, 7, 8, 11},              /* harmonic minor */
    {0, 2, 3, 5, 7, 9, 10},              /* dorian */
    {0, 3, 4, 5, 7, 10, 0},              /* blues */
};
static const uint8_t SCALE_LEN[NMODES] = {5, 7, 7, 7, 7, 6};

static int in_scale(int32_t note, uint8_t pc)
{
    uint8_t m = set.mode < NMODES ? set.mode : 1, L = SCALE_LEN[m], i;
    int32_t d = (note - (int32_t)pc) % 12;
    if (d < 0)
        d += 12;
    for (i = 0; i < L; i++)
        if (SCALE_DEG[m][i] == (uint8_t)d)
            return 1;
    return 0;
}

/* the key's note: chromatic when the lock is off; snapped down to the scale when it is on
 * (BOTTOM is one gliding line: its notes go through as struck) */
static int32_t map_note(uint32_t k)
{
    int32_t n = 53 + (int32_t)k + 12 * set.octave;
    if (set.locked && set.wave != 1)        /* BOTTOM glides free; RIFF and LEAD snap */
        while (!in_scale(n, set.tonic))
            n--;
    return n;
}

/* R4 the macros: five pages of four, every one in steps of eleven. mp[page-1][slot]; apply_macro
 * pushes one onto the engine; apply_page pushes a page's four; patch_load seeds all twenty. */
#define NPAGES 5
#define NPAGE_SET (NPAGES + 1)              /* R5 slice E: the sixth screen, the band's own page. GLO opens
                                             * it; the EDIT walk stays inside the five macro pages */
#define NPAGE_RIFF (NPAGE_SET + 1)          /* UI slice A: THE RIFF screen, the lens grown up — page 7.
                                             * SEQ jumps here, ALGO dials to it, and the page rides the
                                             * record like any other (SPN4 stands: only the gate widens) */
#define NPAGE_CRATE (NPAGE_RIFF + 1)        /* R8 slice 2: THE CRATE, the record player — page 8 */
#define NPAGE_GRAVE (NPAGE_CRATE + 1)       /* R8 slice 2: GRAVEYARD, the buried records — page 9 */
#define NPAGE_LAST  NPAGE_GRAVE              /* the dial's last stop */
static const char *const PAGE_NAME[NPAGE_LAST] = {"AMP STACK", "OSCILLATORS", "LFO", "ENV",
                                                    "RIFF & FX", "SETTINGS", "THE RIFF", "THE CRATE",
                                                    "GRAVEYARD"};
static const char *const MAC_NAME[NPAGES][4] = {
    {"CRUNCH", "REZO", "SHRED", "VOLUME"},
    {"SHAPE", "DETUNE", "XMOD", "BIG BOTTOM"},
    {"RATE", "AMOUNT", "SHAPE", "DEST"},
    {"ATTACK", "DECAY", "SUSTAIN", "RELEASE"},
    {"TEMPO", "CHORUS", "DELAY", "REVERB"},
};
static int8_t mp[NPAGES][4] = { {9, 2, 3, 9}, {2, 4, 3, 3}, {1, 4, 0, 0}, {0, 3, 9, 1}, {5, 3, 2, 2} };
static const char *const LSHAPE_NAME[5] = {"SINE", "TRIANGLE", "SAW", "SQUARE", "S&H"};
static const char *const LDEST_NAME[3] = {"FILTER", "PITCH", "AMP"};
/* SHAPE and DEST are switches wearing a dial: the knob is still 0..11 (the record says so),
 * but the stop is what it means. One rounding for the screen and the voice. */
static int lfo_shape_stop(int p) { return clamp((int)((float)p * 4.0f / 11.0f + 0.5f), 0, 4); }
static int lfo_dest_stop(int p)  { return clamp((int)((float)p * 2.0f / 11.0f + 0.5f), 0, 2); }
static uint8_t lfo_amt[3] = {4, 0, 0};   /* the LFO's amount per destination: filter, pitch, amp */
static uint8_t lfo_dest;                 /* which one the DEST selector points at (0..2) */
static void lfo_apply(void)              /* all three to the engine; the AMOUNT slot mirrors the selected */
{
    eng_param(P_LFAMT, (float)lfo_amt[0] / 11.0f);
    eng_param(P_LPAMT, (float)lfo_amt[1] / 11.0f);
    eng_param(P_LAAMT, (float)lfo_amt[2] / 11.0f);
    mp[2][1] = (int8_t)lfo_amt[lfo_dest];
}
static uint8_t fmode;                    /* 0 ladder, 1 band, 2 high: worn by patches; the panel
                                          * speaks it on held SEQ + SELECT and the FILTER row */
static uint32_t bpm = 155;               /* TEMPO's, until R5's sequencer shares it */

/* One tempo truth (2026-12-20): every editor of the clock (the TEMPO row, page 5/7's K1, MIDI CC 36)
 * goes through tempo_set, so the live clock and the patch's TEMPO byte never disagree. The byte has
 * eleven stops (80 + 15p); the row's finer numbers quantize to the nearest one when a patch stores
 * them, and the record (SPN6) keeps the exact bpm. */
static int tempo_stop(uint32_t v)
{
    int p = ((int)v - 80 + 7) / 15;
    return p < 0 ? 0 : p > 11 ? 11 : p;
}
static void tempo_set(uint32_t v)
{
    if (v < 40u)
        v = 40u;
    if (v > 245u)
        v = 245u;
    bpm = v;
    eng_tempo((float)bpm);
    mp[4][0] = (int8_t)tempo_stop(bpm);
    set_dirty = 1;
}

/* the palm mute's duck: the cutoff comes down from whatever CRUNCH/CUTOFF asks */
static float eff_cut(int32_t pos)
{
    float base = (float)pos / 11.0f;
    return set.mute ? fm_minf(base, 0.3f + 0.25f * base) : base;
}

static void apply_macro(int32_t pg, int32_t slot)
{
    int32_t p = mp[pg][slot];
    float v = (float)p / 11.0f;
    /* pages that share an engine parameter keep their knob positions in step */
    switch (pg * 4 + slot) {
    case 0:  eng_param(P_CUT, eff_cut(p)); eng_param(P_DRIVE, 0.08f + 0.82f * v); break;  /* CRUNCH: the sole home of the bite and the heat */
    case 1:  eng_param(P_RES, 0.95f * v); eng_param(P_E2, 0.85f * v); break;               /* REZO: the sole home of resonance and env 2 */
    case 2:  mp[1][1] = (int8_t)p; eng_param(P_DETUNE, 0.9f * v); eng_param(P_XMOD, 0.6f * v); break;
    case 3:  break;                       /* VOLUME rides app_render's trim */
    case 4:  eng_param(P_SHAPE, v); break;
    case 5:  mp[0][2] = (int8_t)p; eng_param(P_DETUNE, v); break;
    case 6:  eng_param(P_XMOD, 0.8f * v); eng_param(P_SYNC, p >= 9 ? 1.0f : 0.0f); break;
    case 7:  eng_param(P_SUB, v); break;
    case 8:  eng_param(P_LRATE, v); break;                 /* page 3: one LFO — RATE */
    case 9:  lfo_amt[lfo_dest] = (uint8_t)clamp(p, 0, 11);  /* AMOUNT: the selected destination ... */
             lfo_apply(); break;                           /* ... and all three stay live in the engine */
    case 10: eng_param(P_LSHAPE, v); break;                /* SHAPE */
    case 11: lfo_dest = (uint8_t)clamp(p, 0, 2);            /* DEST: a three-way selector, no engine change */
             mp[2][1] = (int8_t)lfo_amt[lfo_dest]; break;
    case 12: eng_param(P_ATT, v); break;                   /* page 4: a real amp ADSR */
    case 13: eng_param(P_DEC, v); break;
    case 14: eng_param(P_SUS, v); break;
    case 15: eng_param(P_REL, v); break;
    case 16: tempo_set(80u + (uint32_t)p * 15u); break;
    case 17: eng_param(P_CHOR, v); break;
    case 18: eng_param(P_DEL, v); break;
    case 19: eng_param(P_REV, v); break;
    default: break;
    }
}

static void apply_page(int32_t pg)
{
    int32_t i;
    for (i = 0; i < 4; i++)
        apply_macro(pg, i);
}

/* ------------------------------------------------------------------ voice --- */
/* the sound is the engine's (dsp/engine.h): the app keeps the last-struck note for the screen,
 * the main loop and MIDI in strike notes, the audio interrupt renders blocks */
static volatile int32_t voice_note = -1;     /* MIDI note the header shows, -1 = nothing held */
static volatile uint32_t voice_vel = 127;    /* its velocity: shown on the key */
/* R6 slice A: The Setlist (docs/plan-drafts/R6-A-SETLIST.md). A patch is the whole face: twenty
 * macros, the wave, the filter mode, and — decided 2026-12-14 — the drum face too. Patches 0 and 1
 * are the two seeds the instrument came with, verbatim, so PRESET's world is untouched; 2..17 are
 * riffs, 18..33 leads, 34..45 basses, 46..63 the pads and oddities. The numbers are hand-set from
 * the engine — COMBUSTION is the random one. name[12] speaks itself: eleven characters and a NUL. */
#define NPATCH 64                            /* the factory Setlist */
#define NPATCH_SLOT 8                        /* R6 slice B: the user bank's writeable rows */
#define NPATCH_ALL (NPATCH + NPATCH_SLOT)     /* what the PATCH row and PRESET walk: 72 stops */
typedef struct {
    char name[12];
    uint8_t mp[NPAGES][4];               /* {CRUNCH REZO SHRED VOLUME, SHAPE DETUNE XMOD BOTTOM,
                                          * RATE DEPTH SHAPE DEST, ATTACK DECAY SUSTAIN RELEASE,
                                          * TEMPO CHORUS DELAY REVERB} — every one 0..11 */
    uint8_t wave;                        /* which face the engine wears: 0 RIFF, 1 BIG BOTTOM */
    uint8_t fmode;                       /* 0 ladder, 1 band, 2 high (SEQ's, worn from here) */
    uint8_t kit;                         /* the kit's face (KIT_*): the patch owns the drum face */
    uint8_t pat;                         /* ... and the pattern's name (DRUMS_*); rows stay live overrides */
    uint8_t lfo_amt[3];                 /* 2026-12-19: the LFO's amount per destination, filter / pitch /
                                         * amp. Old rows leave these zero and patch_load seeds the
                                         * selected one from the DEPTH slot, so their sound is kept */
} patch_t;
static const patch_t SETLIST[NPATCH] = {
    /* ---- the two faces the instrument came with: pages 1/2/5 verbatim; pages 3/4 re-set for
            the LFO and ENV redesign (the page-3/4 bytes of old records are re-read as these) ---- */
    {"THE RIFF",   {{9,2,3,9},{2,4,3,3}, {1,4,0,0}, {0,3,9,1}, {5,3,2,2}},  0, 0, KIT_ANALOG, DRUMS_GALLOP, {0, 0, 0}},
    {"BIG BOTTOM", {{6,4,4,9},{7,5,2,8}, {0,3,3,5}, {1,4,9,2}, {5,6,4,7}},  1, 0, KIT_ANALOG, DRUMS_GALLOP, {0, 0, 0}},
    /* ---- 2..17: riffs — the chugs, the charges, the anthems ---- */
    {"GOES TO 11", {{11,9,11,11},{9,9,11,6}, {1,6,0,0}, {0,3,10,1}, {11,9,9,9}}, 0, 0, KIT_ANALOG, DRUMS_GALLOP, {0, 0, 0}},
    {"NONE MORE",  {{2,2,1,7},{1,3,1,4}, {1,3,0,0}, {0,2,8,1}, {7,3,4,6}},  0, 0, KIT_ANALOG, DRUMS_GALLOP, {0, 0, 0}},
    {"STONEHENGE", {{8,4,4,9},{3,4,2,5}, {0,4,3,0}, {1,4,9,2}, {5,9,9,11}}, 0, 0, KIT_ANALOG, DRUMS_GALLOP, {0, 0, 0}},
    {"HOLY HAND",  {{10,3,5,10},{5,6,4,4}, {1,4,0,0}, {0,3,9,1}, {9,6,5,4}}, 0, 0, KIT_ANALOG, DRUMS_GALLOP, {0, 0, 0}},
    {"LOURD",      {{9,2,3,9},{2,4,3,3}, {1,3,0,0}, {0,2,9,1}, {6,4,3,3}},  0, 0, KIT_ANALOG, DRUMS_PUNK, {0, 0, 0}},
    {"SPAM GUT",   {{7,5,6,8},{6,2,3,2}, {2,4,0,0}, {0,3,9,1}, {4,2,3,4}},  0, 0, KIT_PUNK, DRUMS_PUNK, {0, 0, 0}},
    {"RUNAWAY",    {{10,4,9,10},{8,7,9,3}, {1,5,0,0}, {0,3,9,2}, {11,4,5,5}}, 0, 0, KIT_BLAST, DRUMS_GALLOP, {0, 0, 0}},
    {"BLACKDOG",   {{8,2,2,8},{2,3,1,7}, {1,3,0,0}, {0,2,9,1}, {3,4,5,6}},  0, 0, KIT_ANALOG, DRUMS_GALLOP, {0, 0, 0}},
    {"DAWN RAID",  {{9,3,7,9},{5,5,6,2}, {1,4,6,0}, {0,3,9,1}, {10,5,5,4}}, 0, 0, KIT_ANALOG, DRUMS_GALLOP, {0, 0, 0}},
    {"THE GRAIL",  {{4,6,4,8},{3,2,2,6}, {0,4,3,0}, {1,4,9,2}, {4,8,9,10}}, 0, 0, KIT_ANALOG, DRUMS_GALLOP, {0, 0, 0}},
    {"CAMELOT",    {{7,4,3,9},{4,3,4,5}, {1,3,0,0}, {0,3,9,1}, {6,5,4,5}},  0, 0, KIT_ANALOG, DRUMS_GALLOP, {0, 0, 0}},
    {"WELLINGTON", {{7,3,5,8},{5,4,4,4}, {1,4,0,0}, {0,3,9,1}, {7,3,7,5}},  0, 0, KIT_DISCO, DRUMS_DBEAT, {0, 0, 0}},
    {"FLESH WOUND",{{9,1,4,9},{3,5,2,3}, {2,5,8,0}, {0,2,8,1}, {8,1,1,2}},  0, 0, KIT_PUNK, DRUMS_PUNK, {0, 0, 0}},
    {"TIRE IRON",  {{10,2,6,9},{6,8,8,4}, {1,4,0,0}, {0,3,9,1}, {9,2,4,4}}, 0, 0, KIT_BLAST, DRUMS_DBEAT, {0, 0, 0}},
    {"GREEN PASTY",{{6,4,3,8},{3,3,2,4}, {1,3,0,0}, {0,2,9,1}, {5,5,4,6}},  0, 0, KIT_ANALOG, DRUMS_GALLOP, {0, 0, 0}},
    {"VIKING",     {{7,5,5,9},{4,4,3,6}, {2,4,0,0}, {0,3,9,2}, {5,9,7,8}},  0, 0, KIT_DISCO, DRUMS_GALLOP, {0, 0, 0}},
    /* ---- 18..33: leads — the ones that scream over the top ---- */
    {"SHREDDER",   {{11,3,11,9},{9,9,11,5}, {3,3,0,5}, {1,4,9,2}, {10,4,6,5}}, 0, 0, KIT_ANALOG, DRUMS_GALLOP, {0, 0, 0}},
    {"SQUEALER",   {{10,4,11,8},{10,8,11,2}, {2,4,0,5}, {1,3,9,2}, {9,3,5,4}}, 0, 1, KIT_ANALOG, DRUMS_PUNK, {0, 0, 0}},
    {"NI",         {{9,6,9,9},{8,6,10,3}, {3,3,3,5}, {2,4,9,3}, {7,4,6,4}},  0, 1, KIT_ANALOG, DRUMS_PUNK, {0, 0, 0}},
    {"ARMS OFF",   {{9,5,10,9},{9,7,10,4}, {2,3,0,5}, {1,4,9,2}, {8,4,5,5}}, 0, 0, KIT_PUNK, DRUMS_PUNK, {0, 0, 0}},
    {"LIGHTNING",  {{11,3,11,10},{10,7,11,4}, {3,4,0,5}, {1,3,9,2}, {11,5,7,5}}, 0, 0, KIT_BLAST, DRUMS_DBEAT, {0, 0, 0}},
    {"WITCH LEAD", {{10,4,11,9},{10,6,11,3}, {2,4,6,5}, {2,5,9,3}, {9,4,6,6}}, 0, 2, KIT_ANALOG, DRUMS_PUNK, {0, 0, 0}},
    {"SPAM LEAD",  {{9,5,10,8},{9,6,10,4}, {3,3,0,5}, {1,4,9,2}, {7,4,5,5}}, 0, 1, KIT_DISCO, DRUMS_PUNK, {0, 0, 0}},
    {"FATTY",      {{8,6,9,8},{8,5,9,3}, {2,3,0,5}, {1,4,10,2}, {6,5,5,6}},   0, 0, KIT_ANALOG, DRUMS_GALLOP, {0, 0, 0}},
    {"LUMBER",     {{9,4,8,9},{6,5,7,4}, {2,4,3,5}, {2,4,9,3}, {6,7,5,6}},   0, 0, KIT_DISCO, DRUMS_GALLOP, {0, 0, 0}},
    {"COCONUT",    {{7,7,10,8},{9,4,10,2}, {3,5,11,5}, {1,3,9,2}, {5,7,7,8}}, 0, 2, KIT_ANALOG, DRUMS_PUNK, {0, 0, 0}},
    {"SHRIMP",     {{8,6,9,8},{8,4,9,3}, {2,3,0,5}, {1,4,9,2}, {6,6,6,7}},   0, 1, KIT_ANALOG, DRUMS_GALLOP, {0, 0, 0}},
    {"MINSTREL",   {{9,4,9,9},{8,6,9,4}, {3,3,0,5}, {2,4,9,3}, {8,4,6,5}},   0, 0, KIT_ANALOG, DRUMS_GALLOP, {0, 0, 0}},
    {"GALAHAD",    {{10,3,10,9},{9,7,10,3}, {2,4,0,5}, {1,4,9,2}, {9,5,6,5}}, 0, 0, KIT_BLAST, DRUMS_GALLOP, {0, 0, 0}},
    {"ZOOT",       {{7,8,10,7},{10,3,10,2}, {3,5,6,5}, {2,5,9,3}, {4,8,8,9}}, 0, 2, KIT_ANALOG, DRUMS_PUNK, {0, 0, 0}},
    {"SWALLOW",    {{9,5,11,9},{9,8,11,3}, {2,3,0,5}, {1,4,10,2}, {8,5,6,6}}, 0, 1, KIT_ANALOG, DRUMS_GALLOP, {0, 0, 0}},
    {"CUSTARD",    {{6,8,9,8},{9,4,9,2}, {3,4,3,5}, {2,4,9,3}, {4,9,9,10}},  0, 2, KIT_DISCO, DRUMS_DBEAT, {0, 0, 0}},
    /* ---- 34..45: basses — the low half of the arena ---- */
    {"STADIUM",    {{4,2,1,8},{2,3,1,11}, {1,2,0,0}, {0,2,10,1}, {5,3,4,7}},  0, 0, KIT_ANALOG, DRUMS_GALLOP, {0, 0, 0}},
    {"DEREK",      {{3,1,1,8},{2,2,1,11}, {1,2,0,0}, {0,2,10,1}, {5,4,5,8}},  0, 0, KIT_ANALOG, DRUMS_GALLOP, {0, 0, 0}},
    {"DOOMBOOM",   {{2,1,1,7},{1,2,1,11}, {0,3,0,0}, {0,3,10,1}, {2,5,6,9}},  0, 0, KIT_ANALOG, DRUMS_GALLOP, {0, 0, 0}},
    {"MOZZARELLA", {{5,3,2,8},{3,4,2,11}, {1,2,0,0}, {0,2,10,1}, {6,4,4,6}},  0, 0, KIT_ANALOG, DRUMS_GALLOP, {0, 0, 0}},
    {"SEX FARM",   {{6,4,4,9},{4,6,3,10}, {2,3,0,0}, {0,3,10,1}, {6,5,4,5}},  0, 0, KIT_DISCO, DRUMS_GALLOP, {0, 0, 0}},
    {"SLAP DANCE", {{7,3,5,9},{5,7,4,10}, {2,3,8,0}, {0,2,9,1}, {7,4,4,5}},  0, 0, KIT_DISCO, DRUMS_PUNK, {0, 0, 0}},
    {"DREGS",      {{3,2,1,7},{2,3,1,11}, {1,2,0,0}, {0,2,10,1}, {4,4,5,7}},  0, 0, KIT_PUNK, DRUMS_PUNK, {0, 0, 0}},
    {"ARENA",      {{5,3,2,9},{3,4,2,11}, {1,2,0,0}, {0,2,10,1}, {6,5,6,8}},  0, 0, KIT_ANALOG, DRUMS_GALLOP, {0, 0, 0}},
    {"TARMAC",     {{4,1,2,8},{2,2,1,11}, {1,3,0,0}, {0,3,10,1}, {6,2,3,4}},  0, 0, KIT_BLAST, DRUMS_DBEAT, {0, 0, 0}},
    {"SLIME",      {{2,2,1,7},{1,3,2,11}, {2,3,0,0}, {0,2,10,1}, {3,5,6,8}},  0, 1, KIT_ANALOG, DRUMS_PUNK, {0, 0, 0}},
    {"CRUST",      {{7,2,4,8},{4,5,3,9}, {1,3,6,0}, {0,3,10,1}, {7,2,2,3}},   0, 0, KIT_PUNK, DRUMS_PUNK, {0, 0, 0}},
    {"GUTBUST",    {{8,1,3,8},{3,6,2,9}, {2,4,8,0}, {0,2,9,1}, {8,2,3,3}},   0, 0, KIT_BLAST, DRUMS_DBEAT, {0, 0, 0}},
    /* ---- 46..63: the pads, the oddities, the signature gestures ---- */
    {"SMELL GLOVE",{{1,9,2,6},{2,1,1,3}, {0,4,3,0}, {7,6,10,6}, {2,10,9,11}}, 1, 0, KIT_ANALOG, DRUMS_GALLOP, {0, 0, 0}},
    {"COMBUSTION", {{10,10,10,10},{10,10,10,10}, {10,10,10,10}, {10,10,10,10}, {10,10,10,10}}, 0, 0, KIT_BLAST, DRUMS_DBEAT, {0, 0, 0}},
    {"EXPLODER",   {{8,7,6,9},{6,5,5,6}, {11,9,11,11}, {9,6,8,6}, {7,4,6,6}},  0, 0, KIT_PUNK, DRUMS_PUNK, {0, 0, 0}},
    {"CLEVELAND",  {{6,8,5,8},{4,3,3,7}, {0,3,3,0}, {6,5,10,5}, {4,9,10,11}}, 1, 0, KIT_ANALOG, DRUMS_GALLOP, {0, 0, 0}},
    {"LOVE PUMP",  {{7,6,7,9},{6,6,5,8}, {1,4,0,11}, {5,5,10,5}, {7,6,6,7}},   1, 0, KIT_DISCO, DRUMS_GALLOP, {0, 0, 0}},
    {"MEGALITH",   {{2,3,1,7},{2,2,1,10}, {0,3,3,0}, {9,6,10,8}, {3,5,6,9}},   1, 0, KIT_ANALOG, DRUMS_DBEAT, {0, 0, 0}},
    {"DUSTY",      {{5,4,3,8},{4,4,2,7}, {0,3,0,0}, {5,5,10,5}, {5,5,5,6}},   0, 0, KIT_ANALOG, DRUMS_GALLOP, {0, 0, 0}},
    {"CARTWRIGHT", {{7,5,5,8},{5,5,4,6}, {0,3,3,0}, {5,5,10,5}, {7,5,5,6}},   0, 0, KIT_ANALOG, DRUMS_GALLOP, {0, 0, 0}},
    {"SHRUBBERY",  {{1,8,2,6},{2,2,1,4}, {0,5,11,0}, {8,6,10,7}, {2,11,10,11}}, 1, 1, KIT_ANALOG, DRUMS_DBEAT, {0, 0, 0}},
    {"RABBIT",     {{11,5,11,9},{11,9,11,2}, {3,4,6,5}, {2,4,9,3}, {11,3,4,4}}, 0, 2, KIT_BLAST, DRUMS_DBEAT, {0, 0, 0}},
    {"BRIDGE",     {{1,7,1,5},{1,2,1,2}, {0,3,3,0}, {9,6,10,8}, {1,9,10,11}}, 1, 1, KIT_ANALOG, DRUMS_DBEAT, {0, 0, 0}},
    {"CASTRATO",   {{8,7,9,8},{9,5,9,3}, {3,4,0,5}, {2,4,9,3}, {6,7,8,9}},  0, 1, KIT_ANALOG, DRUMS_PUNK, {0, 0, 0}},
    {"ENERVATION", {{2,6,2,6},{3,3,2,4}, {0,4,11,0}, {8,6,10,7}, {2,10,9,11}}, 1, 2, KIT_ANALOG, DRUMS_DBEAT, {0, 0, 0}},
    {"ALBATROSS",  {{4,6,3,7},{3,4,2,5}, {0,3,3,0}, {8,6,10,7}, {4,8,8,9}},   1, 0, KIT_ANALOG, DRUMS_DBEAT, {0, 0, 0}},
    {"FRUIT BOOST",{{6,5,4,8},{4,5,3,6}, {1,3,0,0}, {3,5,10,3}, {6,5,5,6}},   0, 0, KIT_DISCO, DRUMS_GALLOP, {0, 0, 0}},
    {"CUPID",      {{5,7,5,7},{5,4,4,5}, {1,3,3,5}, {5,5,10,5}, {5,8,8,9}},   1, 1, KIT_ANALOG, DRUMS_PUNK, {0, 0, 0}},
    {"ANIMOTO",    {{3,9,6,6},{7,2,8,3}, {0,5,11,11}, {8,6,10,7}, {2,11,11,11}}, 1, 2, KIT_ANALOG, DRUMS_DBEAT, {0, 0, 0}},
    {"ENCORE",     {{8,6,7,10},{6,6,5,8}, {1,4,0,0}, {2,4,10,3}, {8,8,9,10}}, 0, 0, KIT_ANALOG, DRUMS_GALLOP, {0, 0, 0}},
};

/* R6 slice B: the user bank (docs/plan-drafts/R6-B-PATCHES.md) — eight writeable rows beside the
 * 64 factory ones, the same patch_t shape, each with its own CRC-32 so a torn or empty slot loads
 * nothing and never bricks the walk. OBJ_PATCH is the store's object (app.h); the format's ceiling
 * is the store's 3840 bytes, far past eight, so growing later costs no format change. */
#define BANK_MAGIC 0x4E414250u              /* "PBAN" little-endian, like every record on this flash */
typedef struct {
    patch_t p;
    uint32_t crc;                           /* zlib's CRC-32 over the patch's bytes */
} patch_slot_t;
typedef struct {
    uint32_t magic;
    uint32_t n;                             /* slots present; the walk is fixed at NPATCH_SLOT */
    patch_slot_t slot[NPATCH_SLOT];
} patch_bank_t;
static patch_bank_t bank;
static uint8_t save_slot;                    /* the SAVE TO row's target: USER 1 .. USER 8 */

/* R8 slice 2: the Bootleg Crate's RAM index and its write staging (crate.h, docs/RECORDS.md). The flash is
 * the truth and crate_scan() rebuilds this from it; nothing here is persisted except through the slots. */
typedef struct {
    uint8_t state;                       /* CRATE_EMPTY / CRATE_LIVE / CRATE_BURIED */
    uint16_t len, cover_w, cover_h;      /* the .spn's length, and its cover's size */
    char name[16];                       /* the record's name, NUL-terminated */
} crate_ent_t;
static crate_ent_t crate_ent[APP_CRATE_SLOTS];
static uint8_t crate_live_n, crate_buried_n;
static int8_t crate_cur = -1;                 /* the slot worn (-1: none; a Setlist patch then rules) */
static uint8_t crate_buf[CRATE_PAYLOAD_MAX] PLAT_POOL;   /* 8160 B staging: build a record, write it */
_Static_assert(APP_CRATE_BASE >= PLAT_DATA_LO, "the crate lives in the flash data area");
_Static_assert(APP_CRATE_BASE + APP_CRATE_SLOTS * APP_CRATE_SLOT_SIZE <= 0xDA000u,
               "the crate keeps clear of OBJ_PATCH");
_Static_assert((APP_CRATE_BASE & 0xFFFu) == 0u && (APP_CRATE_SLOT_SIZE & 0xFFFu) == 0u,
               "the crate is whole 4 KiB sectors");

static uint32_t bank_crc(const void *p, uint32_t n)   /* zlib's CRC-32: the same check the platform makes of a file */
{
    return crate_crc32(p, n);
}

static void bank_clear(void)
{
    memset(&bank, 0, sizeof bank);
    bank.magic = BANK_MAGIC;
    bank.n = NPATCH_SLOT;
}

static int bank_slot_ok(int i)               /* a slot whose CRC still answers for its patch */
{
    return i >= 0 && i < NPATCH_SLOT && bank.magic == BANK_MAGIC
        && bank.slot[i].crc == bank_crc(&bank.slot[i].p, sizeof(patch_t));
}

static void bank_load(void)                  /* the saved bank, or an empty one: a bad file loads nothing */
{
    int i;
    bank_clear();
    if (plat_store_size(OBJ_PATCH) != (int)sizeof bank)
        return;
    if (plat_store_load(OBJ_PATCH, &bank, sizeof bank) != (int)sizeof bank
        || bank.magic != BANK_MAGIC || bank.n > NPATCH_SLOT) {
        bank_clear();
        return;
    }
    for (i = 0; i < NPATCH_SLOT; i++)
        if (bank_slot_ok(i))
            bank.slot[i].p.name[sizeof bank.slot[i].p.name - 1] = 0;   /* a file's name is never trusted to end */
}
static const char *const FMODE_NAME[3] = {"LADDER", "BAND", "HIGH"};   /* slice B: back on the panel,
                                                                        * on held SEQ + SELECT */
static uint32_t mut_rng = 0x5EED11u;         /* SPONTANEOUS COMBUSTION's state */

#ifdef PLAT_HOST
static int patch_violations(void)            /* the table answers for itself: named, in range, unique, never silent */
{
    int i, j, bad = 0;
    for (i = 0; i < NPATCH; i++) {
        const patch_t *p = &SETLIST[i];
        int32_t pg, slot, len = 0;
        while (len < (int32_t)sizeof p->name && p->name[len])
            len++;
        if (!len || len >= (int32_t)sizeof p->name)
            bad++;                           /* empty, or so long it never said its last letter */
        for (pg = 0; pg < NPAGES; pg++)
            for (slot = 0; slot < 4; slot++)
                if (p->mp[pg][slot] > 11u)
                    bad++;
        for (slot = 0; slot < 3; slot++)
            if (p->lfo_amt[slot] > 11u)
                bad++;
        if (p->wave >= NWAVE || p->fmode > 2u || p->kit >= KIT_N || p->pat >= DRUMS_N)
            bad++;
        if (p->pat == DRUMS_NONE)
            bad++;                           /* the Setlist always drums (the hand found the silent faces
                                              * the day PRESET became the walk, 2026-12-16): NONE is the
                                              * row's to give and the clock's to lose, never a patch's */
        for (j = 0; j < i; j++)
            if (!memcmp(p->name, SETLIST[j].name, sizeof p->name))
                bad++;
    }
    return bad;
}
#endif

/* the engine's face after a seed: the unison's own, every page pushed, the filter's mode worn.
 * every patch_load ends here; the held-FX wave combo comes here too, its macros left alone. */
static void patch_face(void)
{
    int32_t pg;
    if (set.wave == 1)
        eng_param(P_UNI, 1.0f);               /* the unison's own: strike-time glide, wide spread */
    else if (set.wave == 2)
        eng_param(P_UNI, 0.5f);               /* LEAD: one voice, the longest glide */
    else
        eng_param(P_UNI, 0.0f);               /* and back out when the RIFF takes over */
    eng_param(P_GLIDE, set.wave == 1 ? 0.6f : set.wave == 2 ? 0.95f : 0.3f);
    for (pg = 0; pg < NPAGES; pg++)
        apply_page(pg);
    eng_param(P_FMODE, (float)fmode / 2.0f);
}

static void note_on(int32_t note, uint32_t vel)
{
    voice_vel = vel;
    voice_note = note;
    eng_note_on(note, vel);
}
static void note_off(int32_t note)
{
    eng_note_off(note);
    voice_note = eng_top_note();
}

static volatile uint32_t midi_last, midi_last_port, midi_count;   /* the last message in (shown), and how many */

/* R6 slice C (docs/plan-drafts/R6-C-MIDI.md): the twenty macros as MIDI CCs, page-major like the
 * screen — page 1's four are 20..23, page 5's 36..39. In: a CC lands as the knob's detent would
 * (apply_macro is the single door for both hands). Out: a hand turn sends its own CC at once,
 * a patch load or combustion sweeps all twenty through a small ring, two a frame, so the 8-slot
 * out queue never overflows and the render is never touched. */
#define CC_MACRO 20
static int cc_macro_of(uint32_t cc, int *pg, int *slot)   /* CC -> page and slot, 0 if not one of the twenty */
{
    if (cc < CC_MACRO || cc >= CC_MACRO + NPAGES * 4)
        return 0;
    *pg = (int)(cc - CC_MACRO) / 4;
    *slot = (int)(cc - CC_MACRO) % 4;
    return 1;
}
static uint32_t cc_value(int p) { return (uint32_t)(p * 127 + 5) / 11u; }   /* 0..11 -> 0..127 */
static int cc_pos(uint32_t v) { return (int)((v * 11u + 63u) / 127u); }      /* and back */
#define CCQ_N 24                            /* a sweep is 20; one ring slot stays empty, head vs tail */
static uint8_t ccq[CCQ_N][2];                /* cc, value: the sweep's ring */
static uint8_t ccq_head, ccq_tail;
static void cc_push(int cc, int val)
{
    uint8_t next = (uint8_t)((ccq_head + 1u) % CCQ_N);
    if (next == ccq_tail)
        return;                             /* full: the newest word is dropped, the oldest still goes */
    ccq[ccq_head][0] = (uint8_t)cc;
    ccq[ccq_head][1] = (uint8_t)val;
    ccq_head = next;
}
static void cc_sweep(void)                   /* all twenty, in screen order */
{
    int pg, slot;
    for (pg = 0; pg < NPAGES; pg++)
        for (slot = 0; slot < 4; slot++)
            cc_push(CC_MACRO + pg * 4 + slot, (int)cc_value(mp[pg][slot]));
}
static void cc_service(void)                 /* the ring drains in the UI context: two a frame */
{
    int i;
    for (i = 0; i < 2 && ccq_tail != ccq_head; i++) {
        uint32_t to = 0;
        if (plat_midi_out_room(TO_USB))
            to |= TO_USB;
        if (plat_midi_out_room(TO_BLE))
            to |= TO_BLE;
        /* to = 0: nobody listens (or both queues are full) — the word is let go rather than
         * replayed stale when a cable arrives; a later turn or sweep carries the truth */
        plat_midi_send(0xB0u << 8 | (uint32_t)ccq[ccq_tail][0] << 16 | (uint32_t)ccq[ccq_tail][1] << 24, to);
        ccq_tail = (uint8_t)((ccq_tail + 1u) % CCQ_N);
    }
}

/* R5 the recorder (slice B, docs/plan-drafts/R5-B-RECORDER.md): REC in, the grid rolls, and the
 * hand writes steps. The state sits up here because midi_in, just below, strikes through the same
 * writer the keys do — an external controller records for free. The functions come with the
 * sequencer; the tie pass rides in seq_edge, where the step's edge is exactly known. Writes are
 * single bytes (pit, art): the audio interrupt reads the same grid, and the worst it can catch
 * mid-step is the value from before this take — which is what a punch-in over a rolling bar is. */
static volatile uint8_t rec_run;               /* REC in: every strike replaces its step, and only its step */
static int8_t rec_step_of[128];                /* per MIDI note: the step its strike holds, -1 = nothing struck */
static volatile uint32_t rec_edges;            /* steps gone by: two strikes, the same count, one step */
static int32_t rec_last_s = -1;                /* the step the last strike landed in ... */
static uint32_t rec_last_e;                    /* ... and the edge count it saw while standing there */
static uint32_t rec_instep;                    /* strikes inside that one step: two is a gallop, three a blast */
static void rec_strike(int32_t note, uint32_t vel, int fifth);
static void rec_release(int32_t note);

static void midi_in(void)                    /* audio interrupt: the packets that came in */
{
    uint32_t pkt;
    int port;
    while (plat_midi_in(&pkt, &port)) {
        uint32_t st = (pkt >> 8) & 0xFFu, d1 = (pkt >> 16) & 0x7Fu, d2 = (pkt >> 24) & 0x7Fu;
        if (st != 0xF8u && st != 0xFEu) {    /* (clock and active sensing would flood the screen) */
            midi_last = pkt;
            midi_last_port = (uint32_t)port;
            midi_count++;
        }
        if ((st & 0xF0u) == 0x90u && d2) {
            if ((st & 0x0Fu) == 9u) {           /* R5: channel 10 is percussion — it strikes the kit's
                                                 * lanes on the GM map, it never plays a keyboard note
                                                 * and it never writes a grid step */
                int lane = eng_drum_gm(d1);
                if (lane >= 0)
                    eng_drum(lane, d2);
            } else {
                note_on((int32_t)d1, d2);
                if (rec_run)
                    rec_strike((int32_t)d1, d2, 0);   /* R5: the cable's hand writes the grid too */
            }
        } else if ((st & 0xF0u) == 0x80u || (st & 0xF0u) == 0x90u) {
            if ((st & 0x0Fu) == 9u)
                continue;                       /* the kit takes no releases: drums fall on their own */
            note_off((int32_t)d1);
            if (rec_run)
                rec_release((int32_t)d1);
        } else if ((st & 0xF0u) == 0xB0u && (st & 0x0Fu) != 9u) {   /* slice C: a CC turns a macro;
                                                 * channel 10 stays percussion and nothing else */
            int pg, slot;
            if (cc_macro_of(d1, &pg, &slot)) {
                mp[pg][slot] = (int8_t)(pg == 2 && slot == 3 ? clamp(cc_pos(d2), 0, 2)   /* DEST: a switch */
                                                          : clamp(cc_pos(d2), 0, 11));
                apply_macro(pg, slot);
                if (pg == 3)
                    eng_env_refresh();          /* the envelope is live, as after a knob turn */
            }
        }
    }
}
/* R5 the grid, and the clock's few words the render and the boot need before the sequencer is
 * written out below with the hand that plays it (dsp/engine.h's kit, the same note_on the keys use). */
static void midi_note_on(int32_t note, uint32_t vel);
static void midi_note_off(int32_t note);
static void seq_walk(int32_t *lr, uint32_t n, uint32_t g);
static void seq_stop(void);
static riff_step riff[RIFF_STEPS];               /* the grid: sixty-four steps, the text's own */
static volatile uint8_t seq_run;                 /* PLAY has the grid going */
static uint32_t seq_bar;                         /* sixteenths since the top: the pattern's hand */
/* the boot riff: a wall of muted roots, the same under the lead, a walk up, a run home. Sixty-four
 * tokens, exactly as a record's text would carry them (riff.h reads it; riff_test.c is its proof). */
static const char RIFF_DEFAULT[] =
    "1m 1m 1m 1m 1m 1m 1m 1m 1m 1m 1m 1m 1m 1m 1m 1m"
    " 1m 1m 1m 1m 1m 1m 1m 1m 1m 1m 1m 1m 1m 1m 1m 1m"
    " 1 1 2 2 3 3 4 4 1 1 2 2 3 3 4 4"
    " 5r2 5r2 5 5 4r2 4r2 4 4 3 3 2 2 1^ . . .";

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    float f = 0.45f + 0.85f * (float)mp[0][3] / 11.0f;
    uint32_t g;
    if (f > 1.0f)
        f = 1.0f;                          /* VOLUME: eleven is the pot's own word, and only below it does it trim */
    g = (uint32_t)((float)master_q12 * f);
    midi_in();
    if (seq_run)
        seq_walk(lr, n, g);                /* R5: the grid, rendered up to each edge */
    else
        PLAT_FAR(eng_render)(lr, n, g);    /* the render lives in RAM (dsp/engine.c): the call goes through a pointer */
}

void app_panic(void)
{
    rec_run = 0;                           /* hands off the grid first, then the needle, then the voices */
    seq_stop();                            /* the grid's hand comes off first, or it would strike again next block */
    eng_all_off();
}

/* --------------------------------------------------------------- settings --- */
static void settings_apply(void);        /* the record becomes the instrument (defined with the kit it selects) */
static void patch_load(int n);           /* R6: a Setlist row worn whole (defined with the same kit, below) */
static void crate_scan(void);            /* R8 slice 2: the crate's slots into the RAM index (defined below) */
static int crate_wear(int slot, int say); /* a crate slot worn whole (defined with the Setlist, below) */
static void crate_detach(void);          /* back to the Setlist/settings rule */
static void crate_seed_pack(void);       /* R8 slice 5: an empty crate gets the factory bootleg pack */
static void settings_defaults(void)
{
    set.magic = SET_MAGIC;
    set.octave = 0;
    set.wave = 0;
    set.ble_off = 0;
    set.mode = 0;                        /* the promise is kept by default: E minor pentatonic */
    set.tonic = 4;
    set.locked = 1;
    set.mute = 0;
    set.pinch = 0;
    set.glove = 0;
    set.page = 1;
    set.kit = KIT_ANALOG;                /* what the unit boots wearing, and its pattern playing */
    set.pat = DRUMS_GALLOP;
    set.patch = 0;                       /* R6: THE RIFF — the face the instrument came with */
    set.swing = 0;
    set.gate = 6;                        /* the feels, as the clock has always run them (D gives them rows) */
    set.lfo_amt[0] = 4;                   /* the LFO's default: the old DEPTH 4 on the filter, others still */
    set.lfo_amt[1] = 0;
    set.lfo_amt[2] = 0;
    set.lfo_sel = 0;                     /* the LFO's selector: filter first */
    set.bpm = 155;                       /* the clock (SPN6), as it has always booted */
    set.bars = 4;                        /* R8 slice 2 (SPN7): the tune's length in bars */
    set.crate = 0xFFu;                  /* ... and no crate record worn */
    set.pack = 0;                        /* R8 slice 5: the factory pack not yet given */
    riff_parse(RIFF_DEFAULT, set.riff, 0, 0, 0);   /* an empty record carries the boot riff, so a
                                                    * unit with nothing saved shows the boot grid */
}

static void settings_load(void)          /* the saved settings, or the defaults when there are none or they are wrong */
{
    if (plat_store_load(OBJ_SETTINGS, &set, sizeof set) != (int)sizeof set || set.magic != SET_MAGIC
        || set.octave < -2 || set.octave > 2 || set.wave >= NWAVE || set.ble_off > 1u
        || set.mode >= NMODES || set.tonic >= 12u || set.locked > 1u || set.mute > 1u
        || set.pinch > 1u || set.glove > 1u || set.page < 1u || set.page > NPAGE_LAST
        || set.kit >= KIT_N || set.pat >= DRUMS_N
        || set.patch >= NPATCH_ALL || set.swing > 11u || set.gate > 11u    /* R6: SPN4's three new bytes */
        || set.lfo_amt[0] > 11u || set.lfo_amt[1] > 11u || set.lfo_amt[2] > 11u
        || set.lfo_sel > 2u                       /* SPN5's three amounts and the selector */
        || set.bpm < 40u || set.bpm > 245u        /* SPN6's clock */
        || set.bars < 1u || set.bars > 4u         /* SPN7: the tune's bars ... */
        || (set.crate != 0xFFu && set.crate >= APP_CRATE_SLOTS))   /* ... and the crate slot worn */
        settings_defaults();
    /* the palm mute (FX) and the pinch (ARP) are live switches, not saved state: the record still
     * carries their bytes, but power-on always starts with both off. A session that ended with FX
     * lit must not leave every later note choked (and every recording muted). */
    set.mute = 0;
    set.pinch = 0;
    /* the grid needs no gate: bytes the sixteenths cannot make of, seq_note_of clamps anyway
     * (degrees past the scale's last fold down to it, and nothing indexes off a step raw) */
}

void app_init(void)
{
    int32_t i;
    settings_load();
    bank_load();                         /* R6 slice B: the user bank before the patch that may live in it */
    eng_init();
    crate_scan();                        /* R8 slice 2: the crate's slots, header by header, CRC-checked */
    if (!set.pack) {                     /* R8 slice 5: the factory bootleg pack, once, into an empty crate */
        if (!crate_live_n && !crate_buried_n)
            crate_seed_pack();           /* slots 0..PACK_N-1 */
        set.pack = 1;
    }
    if (set.crate < APP_CRATE_SLOTS && crate_ent[set.crate].state == CRATE_LIVE)
        crate_wear(set.crate, 0);       /* the record worn at the last save is the instrument again */
    else {
        patch_load(set.patch);           /* R6: the patch worn comes first — every macro, the wave, the
                                            * filter, and its drum face... */
        settings_apply();                /* slice D: ... and the record's own grid, kit and pattern come
                                            * back over the top: SAVE's truth wins, patch and overrides alike */
    }
    for (i = 0; i < 128; i++)
        rec_step_of[i] = -1;                   /* nothing struck, nothing held: the recorder is empty */
    rec_last_s = -1;
    rec_instep = 0;
    set_dirty = 0;                       /* the flash's own words: nothing has changed since the save */
}

/* --------------------------------------------------------------------- UI --- */
static struct {
    char msg[2][24];                     /* a short message over the header */
    uint32_t msg_until;
    uint32_t keys, btn;                  /* held at the last input */
    uint8_t vel[NKEYS], prs[NKEYS];      /* each key's last velocity, and its pressure while held */
    int32_t last_key;                    /* the key pressed last: its numbers in the header */
    uint8_t looking;                     /* Bluetooth MIDI devices: REC pressed, the scan's list up (lib/btdev) */
    uint32_t rec_t;                      /* REC went down (0: not held, or its hold already acted) */
    uint8_t set_row;                     /* R5 slice E: the settings page's cursor, 0 .. NSET-1 */
    uint32_t hold_t[NB];                 /* UI slice B: the held-job buttons (SEL HOME FX SEQ) act on
                                          * release — this is the press's ms (0: not held) */
    uint32_t hold_acted;                 /* bit per button: the hold did something (combustion fired,
                                          * a combo turned a knob) — its release swallows the tap */
    uint32_t hold_asked;                 /* bit per button: the hold's prompt went up (COMBUSTION?) */
    int32_t turns[NE];                   /* detents since boot, per encoder */
    uint32_t turned_at[NE];              /* when each was last turned: it shows lit for a moment */
    uint32_t down_t[NKEYS];              /* R4 when each key fell: the palm mute's gate starts there */
    uint8_t gated[NKEYS];                /* R4 its note already let go while the key still holds */
    uint32_t shake_until;                /* R4 the past-11 and combustion shake, over at this ms */
    uint32_t modal_until;                /* R4 past eleven: the stones are coming down until this ms (0: standing) */
    int32_t modal_frame;                 /* which pose is up (PAST_BITS' row) */
    uint8_t modal_hot;                   /* it has fired at eleven: only the pot coming back off the top rearms it */
    uint32_t splash_until;               /* R7 the Stonehenge splash holds the screen until this ms (0: gone) */
    uint8_t redraw;
    uint8_t lfo_sub;                     /* the LFO page's half: 0 = 1/2 (RATE/DEPTH), 1 = 2/2 (SHAPE/DEST) */
    uint8_t last_page, prev_page;         /* one step of history: the LFO/ENV walk returns where it came from */
    uint8_t grave_row;                  /* R8 slice 2: the graveyard's cursor, 0 .. crate_buried_n-1 */
    uint8_t rec_asked;                   /* R8 slice 2: the held REC prompt went up (BURY? / CLEAR GRAVEYARD?):
                                           * the release from here swallows its tap */
} ui;
#define SPLASH_MS 2000u

static void text_cat(char *d, const char *s)
{
    while (*d)
        d++;
    while (*s)
        *d++ = *s++;
    *d = 0;
}

static void int_text(int32_t v, char *b)     /* signed, no padding */
{
    char t[12];
    int n = 0;
    uint32_t u = (uint32_t)(v < 0 ? -v : v);
    do
        t[n++] = (char)('0' + u % 10u);
    while ((u /= 10u) && n < 11);
    if (v < 0)
        *b++ = '-';
    while (n)
        *b++ = t[--n];
    *b = 0;
}

void app_say(const char *a, const char *b)
{
    uint32_t i;
    char t[48];
    for (i = 0; i < 23u && a && a[i]; i++)
        ui.msg[0][i] = a[i];
    ui.msg[0][i] = 0;
    for (i = 0; i < 23u && b && b[i]; i++)
        ui.msg[1][i] = b[i];
    ui.msg[1][i] = 0;
    ui.msg_until = plat_ms() + 1300u;
    ui.redraw = 1;
    if (ann_on()) {                          /* and to a screen reader (announce.c, fm1-reader) */
        t[0] = 0;
        text_cat(t, ui.msg[0]);
        if (ui.msg[1][0]) {
            text_cat(t, " ");
            text_cat(t, ui.msg[1]);
        }
        ann_say(t, 0, ANN_NOW);
    }
}

static void octave_text(char *t)
{
    t[0] = set.octave < 0 ? '-' : '+';
    t[1] = (char)('0' + (set.octave < 0 ? -set.octave : set.octave));
    t[2] = 0;
}

/* a screen reader that has just started listening (or asks) hears the whole screen */
static void speak(void)
{
    char t[128], o[4];
    if (ann_on() && ann_where()) {
        octave_text(o);
        t[0] = 0;
        text_cat(t, APP_NAME ". OCTAVE ");
        text_cat(t, o);
        text_cat(t, ". WAVE ");
        text_cat(t, WAVE_NAME[set.wave]);
        if (crate_cur >= 0) {                /* R8 slice 2: the record worn, when one is */
            text_cat(t, ". RECORD ");
            text_cat(t, crate_ent[crate_cur].name);
        }
        if (midi_count) {                    /* the last MIDI message in, as the screen shows it */
            static const char *const PORT[NPORTS] = {"USB", "BLE", "TRS"};
            static const char HEX[] = "0123456789ABCDEF";
            uint32_t m = midi_last, b;
            char h[10];
            for (b = 0; b < 3u; b++) {
                uint32_t v = (m >> (8u + 8u * b)) & 0xFFu;
                h[3 * b] = HEX[v >> 4];
                h[3 * b + 1] = HEX[v & 15u];
                h[3 * b + 2] = b < 2u ? ' ' : 0;
            }
            text_cat(t, ". MIDI IN ");
            text_cat(t, midi_last_port < NPORTS ? PORT[midi_last_port] : "");
            text_cat(t, " ");
            text_cat(t, h);
        }
        ann_say(t, 0, ANN_NOW);
    }
    ann_tick(plat_ms());
}

static void note_name(int32_t note, char *b)
{
    static const char *const N[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    char o[12];
    b[0] = 0;
    text_cat(b, N[note % 12]);
    int_text(note / 12 - 1, o);
    text_cat(b, o);
}

static void octave_step(int32_t d)
{
    int32_t o = clamp(set.octave + d, -2, 2);
    char t[4];
    if (o == set.octave)
        return;
    eng_all_off();                       /* a key held across the change would not find its note off */
    voice_note = -1;
    set.octave = (int8_t)o;
    set_dirty = 1;
    octave_text(t);
    app_say("OCTAVE", t);
}

int template_ble_off(void) { return set.ble_off; }

/* The settings page's BLUETOOTH row: off or on (kept with the settings, so it stays so at the next
 * power-on). Slice E took the switch off the REC hold and put it on the row; REC's own tap on that
 * row is the device list below */
static void ble_toggle(void)
{
    set.ble_off = (uint8_t)!set.ble_off;
    set_dirty = 1;
    plat_ble_enable(!set.ble_off);
    app_say("BLUETOOTH", set.ble_off ? "OFF" : "ON");
}

/* REC: a Bluetooth MIDI device (FM1B_BLE_CENTRAL, lib/btdev): look for devices, then connect to the one SELECT
 * picks, then let it go */
static void ble_device_say(void)
{
    char name[21];
    if (btdev_found(btdev_pick(), name, 0))
        app_say("DEVICE", name);
    else
        app_say("BLE", "SCANNING");
}
static void ble_device_button(void)
{
    int ev;
    if (!btdev_busy() && !ui.looking) {
        ui.looking = 1;
        app_say("BLE", "SCANNING");
        return;
    }
    ev = btdev_save();
    ui.looking = 0;
    app_say(ev == BTDEV_CONNECTING ? btdev_word(ev) : "BLE", ev == BTDEV_CONNECTING ? btdev_name() : btdev_word(ev));
}

/* R4 the hand: one key, and what it means. Low RIFF keys are one-finger power chords; the palm
 * mute holds the note for a pick's stroke whatever the finger does after; the pinch arms the
 * engine's squeal for the next strike. MIDI out plays the chord in full, so the band follows. */
static void midi_note_on(int32_t note, uint32_t vel)
{
    plat_midi_send(0x09u | 0x90u << 8 | (uint32_t)note << 16 | vel << 24, TO_USB | TO_BLE);
}
static void midi_note_off(int32_t note)
{
    plat_midi_send(0x08u | 0x80u << 8 | (uint32_t)note << 16, TO_USB | TO_BLE);
}
static int is_chord_key(uint32_t k)
{
    return !set.wave && k < 10;           /* F3 .. A#3: the bottom third of the board is chords */
}
static void key_strike(uint32_t k, uint32_t vel)
{
    int32_t root = map_note(k);
    if (set.pinch)
        eng_arm_pinch();
    note_on(root, vel);
    midi_note_on(root, vel);
    if (is_chord_key(k)) {
        eng_note_on(root + 7, vel);
        midi_note_on(root + 7, vel);
    }
    ui.down_t[k] = plat_ms();
    ui.gated[k] = 0;
    if (rec_run)
        rec_strike(root, vel, is_chord_key(k));   /* R5: the hand, on the grid — the root, plus the fifth's flag */
}
static void key_gate(uint32_t k)          /* the palm's mute: the note ends, the key need not */
{
    int32_t root = map_note(k);
    if (is_chord_key(k)) {
        eng_note_off(root + 7);           /* the fifth first: the header is left on the root's release */
        midi_note_off(root + 7);
    }
    note_off(root);
    midi_note_off(root);
}
static void key_release(uint32_t k)
{
    if (ui.gated[k])
        ui.gated[k] = 0;                  /* already let go with the gate: nothing left to send */
    else
        key_gate(k);
}

/* R5 the sequencer: the grid, walking itself. The clock lives in the audio interrupt — the only
 * place the beat is exactly on time — and it renders up to each edge, strikes, and carries on, so
 * a step lands on its sample instead of on its block. Nothing here touches the screen's state,
 * nothing allocates, and the grid is read-only while it runs: it is the same 128 bytes the text
 * grammar writes (riff.h), so a record and a live riff cannot drift apart. */
static const char *const DRUMS_NAME[DRUMS_N] = {"NONE", "PUNK", "GALLOP", "D-BEAT", "BOOM", "HALF"};
static const char *const KIT_NAME[KIT_N] = {"ANALOG", "PUNK", "BLAST", "DISCO",
                                            "666.8", "666.9", "666.6", "666.7"};
/* R5 slice C: the pattern is a per-lane table over the grid's whole four bars, not three one-bar
 * masks — which is what lets a fill live in bar four (the last sixteen bits) without the format
 * growing a per-step drum lane. Written bar over bar: the fill bar's field is leftmost. */
static const uint64_t DRUM_L[DRUMS_N][DR_N] = {
    {/* NONE */  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
    {/* PUNK */  0x0101010101010101ull,                 /* kick on 1 and 3, every bar */
               0xF010101010101010ull,                   /* snare backbeat; four-roll into bar 4 */
               0u, 0u,
               0x5555555555555555ull, 0u, 0u,           /* eighth hats the whole way */
               0x0000000000000001ull},                  /* crash tops the loop */
    {/* GALLOP */ 0x0001090909090909ull,                /* 1, the 'and', 3, the 'and'; bar 4: just 1 */
               0x1010101010101010ull,                   /* snare on 2 and 4 */
               0u,
               0xF000000000000000ull,                   /* the fill: tom sixteenths over the bar 4 walk */
               0x5555555555555555ull, 0u, 0u,
               0x0000000000000001ull},
    {/* D-BEAT */ 0x0401040104010401ull,                /* kick on 1 and the 'and' of 3, every bar */
               0xF010501050105010ull,                   /* snare on 2, 4 and the 'a' of 4; roll into bar 4 */
               0u,
               0xC000000000000000ull,                   /* the fill's last two, under the snare roll */
               0u, 0u, 0u,
               0x0000000000000001ull},
    {/* BOOM */  0x4101010101010101ull,                  /* 1 and 3, a pickup on 15 of bar 4 */
               0x5550101010101010ull,                  /* 2 and 4, a roll over bar 4 */
               0x1010101010101010ull,                  /* the hands stack on the snare */
               0u,
               0xFFFF000000000000ull,                  /* bar 4: sixteenths into the loop top */
               0x4444444444444444ull,                  /* offbeat eighths: the open hat's breath */
               0u,
               0x0000000000000001ull},
    {/* HALF */  0x2441044104410441ull,                  /* half-time: 1, 7, 11; a pickup in bar 4 */
               0x1100010001000100ull,                  /* the 3, once a bar: the backbeat waits */
               0x0100010001000100ull,
               0u,
               0xFFFFAAAAAAAAAAAAull,                  /* 'e' and 'a' taps, then bar 4's roll */
               0x4040404040404040ull,                  /* the open hat on 7 and 15 */
               0u,
               0x0000000000000001ull},
};
static const uint8_t DRUM_V[DR_N] = {120u, 112u, 110u, 104u, 90u, 96u, 84u, 118u};   /* a lane's plain strike */
static uint8_t seq_pat = DRUMS_GALLOP;           /* the named pattern, and it follows TEMPO by itself */
static uint8_t seq_kit_sel = KIT_ANALOG;         /* the face the kit wears (slice E gives it a knob) */
static volatile uint8_t seq_pos;                 /* the step about to sound: seq_here is the one that did */
static volatile uint32_t seq_next;               /* frames to the next edge */
static uint32_t seq_off;                         /* frames to the note letting go (0: none held) */
static uint32_t seq_sub;                         /* the hit within a ratcheted step, and its spacing */
static uint32_t seq_subf;
static uint32_t seq_swung;                       /* the swing, in steps of eleven (0: straight) */
static uint32_t seq_gated = 6;                   /* the gate, in steps of eleven: how long a step holds */
static uint8_t seq_bars = 4;                     /* R8 slice 2: the loop's bars, 1 .. 4 (a record's BARS) */
#define seq_steps() ((uint32_t)seq_bars * 16u)   /* the loop's length in sixteenths: 16 .. 64 */
#define seq_here() (seq_run && seq_struck ? (uint8_t)((seq_pos + seq_steps() - 1u) % seq_steps()) : 0)   /* the step now audible */
static int32_t seq_held = -1;                    /* the note the grid is holding */
static int32_t seq_held5 = -1;                   /* its power-chord fifth, when the step carried R_FIFTH */
static volatile uint32_t seq_struck;             /* pitched hits since the top: the tests count these */
static volatile uint32_t seq_beat;               /* the kit's hits likewise, so a pattern can be checked by number */

/* Slice D: the record's words become the instrument's — the grid, the pattern, the face. Run at
 * boot and again when the computer sends a settings file: type a riff on the keyboard, hand it
 * over, and the board holds it. That is R8's cheapest part falling out of R5, no new protocol. */
static void settings_apply(void)
{
    RIFF_COPY(riff, set.riff, sizeof riff);
    seq_pat = set.pat;
    seq_kit_sel = set.kit;
    eng_kit(set.kit);
    seq_swung = set.swing;                 /* D2 (slice C): the feels ride the record too — the SPN4
                                            * bytes the patch grew have waited for this wiring */
    seq_gated = set.gate ? set.gate : 1u;  /* the clock's own floor: a closed gate chokes every step */
    lfo_amt[0] = set.lfo_amt[0];           /* SPN5: the LFO's three amounts, SAVE's truth over the patch's */
    lfo_amt[1] = set.lfo_amt[1];
    lfo_amt[2] = set.lfo_amt[2];
    lfo_dest = (uint8_t)clamp(set.lfo_sel, 0, 2);
    mp[2][3] = (int8_t)lfo_dest;
    lfo_apply();
    bpm = set.bpm;                        /* SPN6: the clock, the record's truth over the patch's byte */
    eng_tempo((float)bpm);
    mp[4][0] = (int8_t)tempo_stop(bpm);    /* the page's TEMPO macro shows the stop the clock is near */
    seq_bars = set.bars;                  /* R8 slice 2 (SPN7): the tune's length */
}

/* SAVE's settings half (the record): the live rows and grid into `set`. Slice B's SAVE TO row takes
 * the button instead (save_to_slot), so the two never both fire; R8 slice 2's SAVE on a worn crate
 * record writes the record first and this record beside it. */
static void settings_capture(void)
{
    RIFF_COPY(set.riff, riff, sizeof riff);  /* slice D: the record takes what the hand left —
                                              * the grid moves here, not with every strike */
    set.pat = seq_pat;
    set.kit = seq_kit_sel;
    set.swing = (uint8_t)seq_swung;          /* D2 (slice C): and the feels come too */
    set.gate = (uint8_t)seq_gated;
    set.lfo_amt[0] = lfo_amt[0];             /* and the LFO's three amounts (SPN5) */
    set.lfo_amt[1] = lfo_amt[1];
    set.lfo_amt[2] = lfo_amt[2];
    set.lfo_sel = lfo_dest;
    set.bpm = (uint8_t)bpm;                  /* SPN6: and the clock */
    set.bars = seq_bars;                     /* SPN7: and the tune's bars ... */
    set.crate = crate_cur < 0 ? 0xFFu : (uint8_t)crate_cur;   /* ... and the record worn, if any */
}

static int settings_store(void)
{
    settings_capture();
    return plat_store_save(OBJ_SETTINGS, &set, sizeof set) == 0 ? 0 : -1;
}

static void settings_save(void)
{
    if (settings_store() == 0) {
        set_dirty = 0;
        app_say("SAVED", "");
    } else {
        app_say("SAVE", "FAILED");
    }
}

/* R6: the full load — twenty macros, the wave, the filter mode, the kit and its pattern. The PATCH
 * row turns through it and the boot wears it; the record's own kit/pat come back over the top at
 * settings_apply (which runs after this at boot), so what the hand last saved is what power
 * restores — the patch is the starting face, the rows are live from there. Slice B: n past the
 * factory table is a user slot; an empty one (its CRC says nothing is there) loads the RIFF seed
 * face but keeps its number worn, so the row still says where the walk is and SAVE TO can fill it. */
/* "USER n" into t (n = 0..7 for USER 1..8): the bank's rows have no names of their own until saved */
static char *user_name(char *t, int i)
{
    t[0] = 'U'; t[1] = 'S'; t[2] = 'E'; t[3] = 'R'; t[4] = ' ';
    t[5] = (char)('1' + i);
    t[6] = 0;
    return t;
}

static const char *patch_name(int n)          /* the row's and the voice's name for patch n */
{
    static char empty[8];
    if (n >= NPATCH && n < NPATCH_ALL) {
        int i = n - NPATCH;
        if (bank_slot_ok(i) && bank.slot[i].p.name[0])
            return bank.slot[i].p.name;
        return user_name(empty, i);
    }
    return SETLIST[n >= 0 && n < NPATCH ? n : 0].name;
}

static void patch_load(int n)
{
    const patch_t *p;
    int32_t pg, slot, i;
    if (n < 0 || n >= NPATCH_ALL)
        n = 0;
    crate_detach();                      /* R8 slice 2: a Setlist/user patch takes the face back */
    if (n < NPATCH)
        p = &SETLIST[n];
    else if (bank_slot_ok(n - NPATCH))
        p = &bank.slot[n - NPATCH].p;
    else
        p = &SETLIST[0];
    set.patch = (uint8_t)n;
    for (pg = 0; pg < NPAGES; pg++)
        for (slot = 0; slot < 4; slot++)
            mp[pg][slot] = (int8_t)clamp((int)p->mp[pg][slot], 0, 11);   /* a file's numbers are clamped */
    lfo_dest = (uint8_t)clamp(lfo_dest_stop(mp[2][3]), 0, 2);
    for (i = 0; i < 3; i++)
        lfo_amt[i] = (uint8_t)clamp((int)p->lfo_amt[i], 0, 11);
    if (!lfo_amt[0] && !lfo_amt[1] && !lfo_amt[2])
        lfo_amt[lfo_dest] = (uint8_t)mp[2][1];   /* an old row: its one DEPTH becomes the selected amount */
    mp[2][3] = (int8_t)lfo_dest;
    mp[2][1] = (int8_t)lfo_amt[lfo_dest];
    set.wave = p->wave < NWAVE ? p->wave : 0;
    fmode = p->fmode < 3u ? p->fmode : 0;
    if (p->kit < KIT_N) {
        seq_kit_sel = p->kit;
        eng_kit(p->kit);
    }
    if (p->pat < DRUMS_N)
        seq_pat = p->pat;
    patch_face();
}

/* R6 slice B: SAVE on the SAVE TO row writes the worn face into the chosen slot, then wears it. A
 * patch save, not a settings save: the bank writes on the spot, and the record learns the number at
 * the next SAVE (the dirty lamp says so). The name is the one the face came in with. */
static void save_to_slot(void)
{
    patch_slot_t *s = &bank.slot[save_slot];
    const char *nm = patch_name(set.patch);
    char t[8];
    int j = 0;
    memset(s, 0, sizeof *s);
    while (j < (int)sizeof s->p.name - 1 && nm[j])
        s->p.name[j] = nm[j], j++;
    memcpy(s->p.mp, mp, sizeof s->p.mp);
    s->p.wave = set.wave;
    s->p.fmode = fmode;
    s->p.kit = seq_kit_sel;
    s->p.pat = seq_pat;
    memcpy(s->p.lfo_amt, lfo_amt, sizeof s->p.lfo_amt);
    s->crc = bank_crc(&s->p, sizeof s->p);
    if (plat_store_save(OBJ_PATCH, &bank, sizeof bank) == 0) {
        patch_load(NPATCH + save_slot);
        set_dirty = 1;
        app_say("SAVED", user_name(t, save_slot));
    } else
        app_say("SAVE", "FAILED");
}

/* ---------------------------------------------------------------- the crate (R8 slice 2) --- */
/* The Bootleg Crate (docs/RECORDS.md): 32 slots of 8 KiB in the flash data area, each a 32-byte
 * CRT1 header (crate.h) and a complete .spn file. Browsing wears a record whole; SAVE rebuilds the
 * .spn's fixed part from the live instrument (name, tagline and cover kept byte for byte) and writes
 * it back beside the SPN7 settings record; burying clears one bit of the header, and the graveyard
 * lists the tombstones until it is cleared. */
static uint32_t crate_off(int i) { return APP_CRATE_BASE + (uint32_t)i * APP_CRATE_SLOT_SIZE; }
static const uint8_t *crate_payload(int i) { return plat_data(crate_off(i) + CRATE_HEAD); }

static void crate_detach(void)
{
    crate_cur = -1;
    set.crate = 0xFFu;
}

static void crate_scan(void)          /* the flash headers into the RAM index, every payload CRC-checked */
{
    int i;
    crate_live_n = 0;
    crate_buried_n = 0;
    memset(crate_ent, 0, sizeof crate_ent);
    for (i = 0; i < (int)APP_CRATE_SLOTS; i++) {
        const uint8_t *h = plat_data(crate_off(i)), *p;
        uint8_t st;
        uint32_t seq, len, crc;
        crate_ent[i].state = CRATE_EMPTY;
        if (!h || crate_head_read(h, &st, &seq, &len, &crc))
            continue;
        p = h + CRATE_HEAD;
        if (spn_check(p, len) != SPN_OK || crate_crc32(p, len) != crc)
            continue;                       /* a torn or foreign payload is not a record */
        crate_ent[i].state = st == CRATE_STATE_LIVE ? CRATE_LIVE : CRATE_BURIED;
        crate_ent[i].len = (uint16_t)len;
        crate_ent[i].cover_w = spn_rd16(p + SPN_CW_OFF);
        crate_ent[i].cover_h = spn_rd16(p + SPN_CH_OFF);
        memcpy(crate_ent[i].name, p + SPN_NAME_OFF, 16);
        crate_ent[i].name[15] = 0;
        if (crate_ent[i].state == CRATE_LIVE)
            crate_live_n++;
        else
            crate_buried_n++;
    }
    if (crate_cur >= 0 && (crate_cur >= (int8_t)APP_CRATE_SLOTS || crate_ent[crate_cur].state != CRATE_LIVE))
        crate_detach();
}

static int crate_next_live(int from, int dir)   /* the next (dir > 0) or previous (dir < 0) LIVE slot, wrapping */
{
    int n;
    if (!crate_live_n)
        return -1;
    if (from < 0)
        from = dir > 0 ? (int)APP_CRATE_SLOTS - 1 : 0;
    for (n = 1; n <= (int)APP_CRATE_SLOTS; n++) {
        int i = (from + dir * n) % (int)APP_CRATE_SLOTS;
        if (i < 0)
            i += (int)APP_CRATE_SLOTS;
        if (crate_ent[i].state == CRATE_LIVE)
            return i;
    }
    return -1;
}

static int crate_pos(int slot)        /* 1-based position among the live records, in slot order */
{
    int i, n = 0;
    if (slot < 0 || slot >= (int)APP_CRATE_SLOTS || crate_ent[slot].state != CRATE_LIVE)
        return 0;
    for (i = 0; i <= slot; i++)
        if (crate_ent[i].state == CRATE_LIVE)
            n++;
    return n;
}

static int grave_slot_at(int k)      /* the k-th BURIED slot in slot order, -1 if none */
{
    int i;
    if (k < 0)
        return -1;
    for (i = 0; i < (int)APP_CRATE_SLOTS; i++)
        if (crate_ent[i].state == CRATE_BURIED && k-- == 0)
            return i;
    return -1;
}

static void grave_step(int e)
{
    int r, s;
    if (!crate_buried_n) {
        app_say("GRAVEYARD", "EMPTY");
        return;
    }
    r = (int)ui.grave_row + (e > 0 ? 1 : -1);
    if (r < 0)
        r = (int)crate_buried_n - 1;
    if (r >= (int)crate_buried_n)
        r = 0;
    ui.grave_row = (uint8_t)r;
    s = grave_slot_at(r);
    app_say("BURIED", s >= 0 ? crate_ent[s].name : "");
    ui.redraw = 1;
}

/* a record worn whole: the band, the lock, the clock, the LFO, the grid. Same order as app_init's
 * patch then settings, so the record's own clock and LFO amounts are the truth over the macros' mirrors */
static int crate_wear(int slot, int say)
{
    const uint8_t *p;
    spn_rec_t r;
    int32_t pg, i;
    if (slot < 0 || slot >= (int)APP_CRATE_SLOTS || crate_ent[slot].state != CRATE_LIVE)
        return -1;
    p = crate_payload(slot);
    if (!p || spn_read(p, crate_ent[slot].len, &r) != SPN_OK)
        return -1;
    if (seq_run)
        seq_stop();                      /* changing records lifts the needle */
    for (pg = 0; pg < NPAGES; pg++)
        for (i = 0; i < 4; i++)
            mp[pg][i] = (int8_t)clamp((int)r.mp[pg][i], 0, 11);
    set.wave = r.wave;
    fmode = r.fmode;
    seq_kit_sel = r.kit;
    eng_kit(r.kit);
    seq_pat = r.pat;
    set.locked = r.locked;
    set.tonic = r.tonic;
    set.mode = r.mode;
    set.octave = r.octave;
    lfo_dest = (uint8_t)clamp((int)r.lfo_sel, 0, 2);
    for (i = 0; i < 3; i++)
        lfo_amt[i] = (uint8_t)clamp((int)r.lfo_amt[i], 0, 11);
    RIFF_COPY(riff, r.steps, sizeof riff);
    patch_face();                        /* wave/unison/glide, the 20 macros, the filter mode */
    /* the record's own LFO amounts and clock win over the macros' mirrors (as settings_apply does) */
    for (i = 0; i < 3; i++)
        lfo_amt[i] = (uint8_t)clamp((int)r.lfo_amt[i], 0, 11);
    mp[2][3] = (int8_t)lfo_dest;
    mp[2][1] = (int8_t)lfo_amt[lfo_dest];
    lfo_apply();
    seq_swung = r.swing;
    seq_gated = r.gate ? r.gate : 1u;    /* the clock's floor, as settings_apply */
    seq_bars = r.bars;
    bpm = r.bpm;
    eng_tempo((float)bpm);
    mp[4][0] = (int8_t)tempo_stop(bpm);
    crate_cur = (int8_t)slot;
    set.crate = (uint8_t)slot;
    set_dirty = 0;                       /* wearing a record is not an edit */
    ui.redraw = 1;
    if (say) {
        app_say("RECORD", r.name);
        cc_sweep();                       /* the controller hears the new face, as on a patch load */
    }
    return 0;
}

static void crate_step(int e)          /* browse: the next/previous live record, worn at once */
{
    int slot;
    if (!crate_live_n) {
        app_say("CRATE", "EMPTY");
        return;
    }
    slot = crate_next_live(crate_cur, e > 0 ? 1 : -1);
    if (slot < 0) {
        app_say("CRATE", "EMPTY");
        return;
    }
    if (crate_wear(slot, 1))
        app_say("RECORD", "BAD");
}

/* the live instrument into crate_buf as a .spn. slot >= 0: name/tagline/cover come from that slot's old
 * payload, byte for byte; slot < 0: a new record from name/tag, no cover. Returns the record's length, -1 no */
static int crate_build(int slot, const char *name, const char *tag)
{
    const uint8_t *old = 0;
    uint32_t old_len = 0, cw = 0, ch = 0, cbits = 0, len, i;
    if (slot >= 0) {
        if (slot >= (int)APP_CRATE_SLOTS || crate_ent[slot].state == CRATE_EMPTY)
            return -1;
        old = crate_payload(slot);
        old_len = crate_ent[slot].len;
        if (!old || spn_check(old, old_len) != SPN_OK)
            return -1;
        cw = spn_rd16(old + SPN_CW_OFF);
        ch = spn_rd16(old + SPN_CH_OFF);
        cbits = (cw * ch + 7u) / 8u;
    }
    len = SPN_FIXED + cbits + 4u;
    if (len > sizeof crate_buf || len > CRATE_PAYLOAD_MAX)
        return -1;
    memset(crate_buf, 0, len);
    spn_wr32(crate_buf, SPN_MAGIC);
    spn_wr16(crate_buf + 4, (uint16_t)SPN_VERSION);
    spn_wr16(crate_buf + 6, 0);
    if (old) {
        memcpy(crate_buf + SPN_NAME_OFF, old + SPN_NAME_OFF, 16);
        memcpy(crate_buf + SPN_TAG_OFF, old + SPN_TAG_OFF, 32);
    } else {
        for (i = 0; name && name[i] && i < 15u; i++)
            crate_buf[SPN_NAME_OFF + i] = (uint8_t)name[i];
        for (i = 0; tag && tag[i] && i < 31u; i++)
            crate_buf[SPN_TAG_OFF + i] = (uint8_t)tag[i];
    }
    for (i = 0; i < 20u; i++)
        crate_buf[SPN_MP_OFF + i] = (uint8_t)clamp((int)mp[i / 4u][i % 4u], 0, 11);
    crate_buf[SPN_WAVE_OFF] = set.wave < NWAVE ? set.wave : 0;
    crate_buf[SPN_FMODE_OFF] = fmode < 3u ? fmode : 0;
    crate_buf[SPN_KIT_OFF] = seq_kit_sel < KIT_N ? seq_kit_sel : 0;
    crate_buf[SPN_PAT_OFF] = seq_pat < DRUMS_N ? seq_pat : 0;
    crate_buf[SPN_LOCKED_OFF] = set.locked;
    crate_buf[SPN_TONIC_OFF] = set.tonic;
    crate_buf[SPN_MODE_OFF] = set.mode;
    crate_buf[SPN_OCTAVE_OFF] = (uint8_t)set.octave;
    crate_buf[SPN_BPM_OFF] = (uint8_t)bpm;
    crate_buf[SPN_SWING_OFF] = (uint8_t)seq_swung;
    crate_buf[SPN_GATE_OFF] = (uint8_t)seq_gated;
    crate_buf[SPN_BARS_OFF] = seq_bars;
    for (i = 0; i < 3u; i++)
        crate_buf[SPN_LFO_OFF + i] = (uint8_t)clamp((int)lfo_amt[i], 0, 11);
    crate_buf[SPN_LFOSEL_OFF] = (uint8_t)clamp((int)lfo_dest, 0, 2);
    for (i = 0; i < RIFF_STEPS; i++) {
        crate_buf[SPN_STEPS_OFF + 2u * i] = riff[i].pit;
        crate_buf[SPN_STEPS_OFF + 2u * i + 1u] = riff[i].art;
    }
    spn_wr16(crate_buf + SPN_CW_OFF, (uint16_t)cw);
    spn_wr16(crate_buf + SPN_CH_OFF, (uint16_t)ch);
    if (old && cbits)
        memcpy(crate_buf + SPN_COVER_OFF, old + SPN_COVER_OFF, cbits);
    spn_wr32(crate_buf + len - 4u, crate_crc32(crate_buf, len - 4u));
    return spn_check(crate_buf, len) == SPN_OK ? (int)len : -1;
}

/* erase the slot's two sectors, write the payload, then the header (the commit record) last; read back */
static int crate_write_slot(int slot, const uint8_t *spn, uint32_t len)
{
    uint32_t base = crate_off(slot), seq = 1u, olen = 0, ocrc = 0, c;
    uint8_t hdr[CRATE_HEAD], st;
    const uint8_t *h;
    if (slot < 0 || slot >= (int)APP_CRATE_SLOTS || len < SPN_MIN || len > CRATE_PAYLOAD_MAX)
        return -1;
    if (spn_check(spn, len) != SPN_OK)
        return -1;
    c = crate_crc32(spn, len);
    h = plat_data(base);
    if (h && crate_head_read(h, &st, &seq, &olen, &ocrc) == 0)
        seq++;
    if (plat_data_erase(base) || plat_data_erase(base + 0x1000u))
        return -1;
    if (plat_data_write(base + CRATE_HEAD, spn, len))
        return -1;
    crate_head_make(hdr, CRATE_STATE_LIVE, seq, len, c);
    if (plat_data_write(base, hdr, CRATE_HEAD))
        return -1;
    h = plat_data(base);                  /* the device drops the sector's cache lines on write (fl_inval) */
    if (!h || crate_head_read(h, &st, &seq, &olen, &ocrc) || st != CRATE_STATE_LIVE || olen != len ||
        ocrc != c || spn_check(h + CRATE_HEAD, len) != SPN_OK)
        return -1;
    return 0;
}

/* R8 slice 5: the factory bootleg pack (pack.h, generated by tracks/pack2c.py from the text files in
 * tracks/pack/ and the sleeves in art/records/). A fresh unit -- no settings record, and a crate with
 * nothing in it -- gets the pack in slots 0..PACK_N-1 at boot, before anything is worn, once:
 * set.pack records it was given (app_init), so clearing the crate later leaves it empty. Each record
 * is copied through crate_buf first: plat_data_write reads its source from RAM (fl_write's
 * FL_RAM_OK) and the pack is const flash beside the code. A slot the write refuses stays empty and
 * the boot goes on (crate_scan below sees what really landed). */
static void crate_seed_pack(void)
{
    int i;
    for (i = 0; i < PACK_N && i < (int)APP_CRATE_SLOTS; i++) {
        uint32_t len = PACK_LEN[i];
        if (len < SPN_MIN || len > sizeof crate_buf)
            continue;
        memcpy(crate_buf, PACK_DATA[i], len);
        crate_write_slot(i, crate_buf, len);
    }
    crate_scan();
}

/* SAVE on a worn record: the record's fixed part rewritten from live state, then the SPN7 settings
 * record beside it (so power-off returns to the same record and face) */
static void crate_save(void)
{
    char name[16];
    int n;
    if (crate_cur < 0 || crate_cur >= (int)APP_CRATE_SLOTS || crate_ent[crate_cur].state != CRATE_LIVE) {
        app_say("SAVE", "FAILED");
        return;
    }
    memcpy(name, crate_ent[crate_cur].name, 16);
    name[15] = 0;
    n = crate_build(crate_cur, 0, 0);
    if (n < 0 || crate_write_slot(crate_cur, crate_buf, (uint32_t)n)) {
        app_say("SAVE", "FAILED");
        return;
    }
    crate_scan();
    set_dirty = 0;
    if (settings_store()) {
        app_say("SAVE", "FAILED");
        return;
    }
    app_say("SAVED", name);
}

/* bury: clear the state bit in place (the payload stays for the tombstone's name) */
static void crate_bury(int slot)
{
    char name[16];
    const uint8_t *h;
    uint8_t st, z = 0;
    uint32_t seq, len, crc;
    if (slot < 0 || slot >= (int)APP_CRATE_SLOTS || crate_ent[slot].state != CRATE_LIVE)
        return;
    memcpy(name, crate_ent[slot].name, 16);
    name[15] = 0;
    if (seq_run)
        seq_stop();
    h = plat_data(crate_off(slot));
    if (!h || crate_head_read(h, &st, &seq, &len, &crc)) {
        app_say("BURY", "FAILED");
        return;
    }
    if (plat_data_write(crate_off(slot) + 4u, &z, 1u)) {
        app_say("BURY", "FAILED");
        return;
    }
    crate_scan();
    if (crate_cur < 0 && crate_live_n) {
        int nxt = crate_next_live(slot, 1);
        if (nxt >= 0)
            crate_wear(nxt, 0);
    }
    set_dirty = 0;                       /* what is worn is what was written */
    settings_store();
    app_say("BURIED", name);
}

/* clear the graveyard: erase every BURIED slot's sectors so the slots are free again */
static void crate_clear_grave(void)
{
    int i, bad = 0;
    for (i = 0; i < (int)APP_CRATE_SLOTS; i++)
        if (crate_ent[i].state == CRATE_BURIED) {
            uint32_t base = crate_off(i);
            if (plat_data_erase(base) || plat_data_erase(base + 0x1000u))
                bad = 1;
        }
    crate_scan();
    settings_store();
    if (bad)
        app_say("CLEAR", "FAILED");
    else
        app_say("GRAVEYARD", "CLEARED");
}

/* commit a raw .spn already sitting at slot's payload area (the host test's `data FILE OFFSET`, and
 * what a received file will be once the exchange lands): validate it, copy it through crate_buf, write */
static int crate_adopt(int slot)
{
    const uint8_t *p;
    uint32_t cw, ch, len;
    if (slot < 0 || slot >= (int)APP_CRATE_SLOTS)
        return -1;
    p = crate_payload(slot);
    if (!p || spn_rd32(p) != SPN_MAGIC || spn_rd16(p + 4) != SPN_VERSION || spn_rd16(p + 6) != 0)
        return -1;
    cw = spn_rd16(p + SPN_CW_OFF);
    ch = spn_rd16(p + SPN_CH_OFF);
    if (cw > SPN_COVER_MAX || ch > SPN_COVER_MAX || (cw == 0) != (ch == 0))
        return -1;
    len = SPN_FIXED + (cw * ch + 7u) / 8u + 4u;
    if (len > sizeof crate_buf || len > CRATE_PAYLOAD_MAX || spn_check(p, len) != SPN_OK)
        return -1;
    memcpy(crate_buf, p, len);
    if (crate_write_slot(slot, crate_buf, len))
        return -1;
    crate_scan();
    return slot;
}

/* a new record from the live instrument (name given, empty tagline, no cover) into the first EMPTY slot */
static int crate_put_new(const char *name)
{
    int slot = -1, i, n;
    for (i = 0; i < (int)APP_CRATE_SLOTS; i++)
        if (crate_ent[i].state == CRATE_EMPTY) {
            slot = i;
            break;
        }
    if (slot < 0) {
        app_say("CRATE", "FULL");
        return -1;
    }
    n = crate_build(-1, name, "");
    if (n < 0)
        return -1;
    if (crate_write_slot(slot, crate_buf, (uint32_t)n))
        return -1;
    crate_scan();
    return slot;
}

/* ------------------------------------------------- the crate over USB-MIDI (R8 slice 3) --- */
/* F0 + pack7(7D 53 43 <op> <args...>) + F7 in; F0 + pack7(7D 53 43 <op> <status> <payload>) + F7 out.
 * See docs/RECORDS.md "The crate exchange" and tools/crate.py. Status 0 is ok; the rest name the fault. */
#define SC_OP_INFO   1u     /* -> version, slots, live, buried, max record (u16), chunk (u16) */
#define SC_OP_LIST   2u     /* slot -> state, len (u16), cover_w, cover_h, name[16] */
#define SC_OP_READ   3u     /* slot, off (u16), n (u16) -> off, n, n bytes of the .spn */
#define SC_OP_BEGIN  4u     /* len (u16) -> slot: erases it and opens the receive */
#define SC_OP_DATA   5u     /* off (u16), n (u16), n bytes -> got (u16) */
#define SC_OP_COMMIT 6u     /* -> slot, len (u16): validates the .spn, writes the header, rescans */
#define SC_OP_ABORT  7u     /* -> abandons the receive and erases the slot */
#define SC_OP_BURY   8u     /* slot -> marks it buried */
#define SC_OP_CLEAR  9u     /* -> erases the graveyard */
#define SC_OK       0u
#define SC_E_FRAME 1u
#define SC_E_SLOT  2u
#define SC_E_LEN   3u
#define SC_E_SPN   4u
#define SC_E_FULL  5u
#define SC_E_FLASH 6u
#define SC_E_ORDER 7u
#define SC_E_NONE  8u
#define SC_CHUNK   512u
static struct { uint8_t on; int slot; uint32_t len, got; } crate_rx;

int app_sysex(const uint8_t *p, uint32_t n)
{
    uint8_t rx[600], body[640], wire[700];
    uint32_t rn, bl, wn;
    uint8_t op, st = SC_OK;
    if (!p || n < 4u || n > 640u)
        return 0;
    rn = crate_unpack7(p, n, rx, sizeof rx);
    if (rn < 4u || rx[0] != 0x7Du || rx[1] != 0x53u || rx[2] != 0x43u)
        return 0;                          /* not ours: leave it to the platform and the companion */
    op = rx[3];
    body[0] = 0x7Du;
    body[1] = 0x53u;
    body[2] = 0x43u;
    body[3] = op;
    body[4] = 0;                          /* status filled in at the end */
    bl = 5u;
    switch (op) {
    case SC_OP_INFO:
        body[bl++] = 1u;                  /* protocol version */
        body[bl++] = (uint8_t)APP_CRATE_SLOTS;
        body[bl++] = crate_live_n;
        body[bl++] = crate_buried_n;
        spn_wr16(body + bl, (uint16_t)SPN_MAX_RECORD);
        bl += 2u;
        spn_wr16(body + bl, (uint16_t)SC_CHUNK);
        bl += 2u;
        break;
    case SC_OP_LIST: {
        int slot = rn >= 5u ? rx[4] : -1;
        if (slot < 0 || slot >= (int)APP_CRATE_SLOTS) {
            st = SC_E_SLOT;
            break;
        }
        body[bl++] = crate_ent[slot].state;
        spn_wr16(body + bl, crate_ent[slot].len);
        bl += 2u;
        body[bl++] = (uint8_t)crate_ent[slot].cover_w;
        body[bl++] = (uint8_t)crate_ent[slot].cover_h;
        memcpy(body + bl, crate_ent[slot].name, 16);
        bl += 16u;
        break; }
    case SC_OP_READ: {
        int slot;
        uint32_t off, k;
        const uint8_t *pay;
        if (rn < 9u) {
            st = SC_E_FRAME;
            break;
        }
        slot = rx[4];
        off = rx[5] | (uint32_t)rx[6] << 8;
        k = rx[7] | (uint32_t)rx[8] << 8;
        if (slot < 0 || slot >= (int)APP_CRATE_SLOTS || crate_ent[slot].state != CRATE_LIVE) {
            st = SC_E_SLOT;
            break;
        }
        if (k > SC_CHUNK)
            k = SC_CHUNK;
        if (off > crate_ent[slot].len || k > crate_ent[slot].len - off) {
            st = SC_E_LEN;
            break;
        }
        pay = crate_payload(slot);
        if (!pay) {
            st = SC_E_FLASH;
            break;
        }
        spn_wr16(body + bl, (uint16_t)off);
        bl += 2u;
        spn_wr16(body + bl, (uint16_t)k);
        bl += 2u;
        memcpy(body + bl, pay + off, k);
        bl += k;
        break; }
    case SC_OP_BEGIN: {
        uint32_t len;
        int slot = -1, i;
        if (rn < 6u) {
            st = SC_E_FRAME;
            break;
        }
        len = rx[4] | (uint32_t)rx[5] << 8;
        if (len < SPN_MIN || len > SPN_MAX_RECORD) {
            st = SC_E_LEN;
            break;
        }
        for (i = 0; i < (int)APP_CRATE_SLOTS; i++)
            if (crate_ent[i].state == CRATE_EMPTY) {
                slot = i;
                break;
            }
        if (slot < 0) {
            st = SC_E_FULL;
            break;
        }
        if (plat_data_erase(crate_off(slot)) || plat_data_erase(crate_off(slot) + 0x1000u)) {
            st = SC_E_FLASH;
            break;
        }
        crate_rx.on = 1;
        crate_rx.slot = slot;
        crate_rx.len = len;
        crate_rx.got = 0;
        body[bl++] = (uint8_t)slot;
        break; }
    case SC_OP_DATA: {
        uint32_t off, k;
        if (!crate_rx.on) {
            st = SC_E_NONE;
            break;
        }
        if (rn < 8u) {
            st = SC_E_FRAME;
            break;
        }
        off = rx[4] | (uint32_t)rx[5] << 8;
        k = rx[6] | (uint32_t)rx[7] << 8;
        if (k > rn - 8u) {
            st = SC_E_FRAME;
            break;
        }
        if (off != crate_rx.got) {
            st = SC_E_ORDER;
            break;
        }
        if (off + k > crate_rx.len) {
            st = SC_E_LEN;
            break;
        }
        if (plat_data_write(crate_off(crate_rx.slot) + CRATE_HEAD + off, rx + 8, k)) {
            st = SC_E_FLASH;
            break;
        }
        crate_rx.got += k;
        spn_wr16(body + bl, (uint16_t)crate_rx.got);
        bl += 2u;
        break; }
    case SC_OP_COMMIT: {
        int slot;
        uint32_t len, crc, seq = 1u;
        uint8_t hdr[CRATE_HEAD];
        const uint8_t *pay;
        if (!crate_rx.on) {
            st = SC_E_NONE;
            break;
        }
        slot = crate_rx.slot;
        len = crate_rx.len;
        crate_rx.on = 0;
        if (crate_rx.got != len) {
            st = SC_E_LEN;
            break;
        }
        pay = crate_payload(slot);
        if (!pay || spn_check(pay, len) != SPN_OK) {
            st = SC_E_SPN;
            break;
        }
        crc = crate_crc32(pay, len);
        crate_head_make(hdr, CRATE_STATE_LIVE, seq, len, crc);
        if (plat_data_write(crate_off(slot), hdr, CRATE_HEAD)) {
            st = SC_E_FLASH;
            break;
        }
        crate_scan();
        if (crate_ent[slot].state != CRATE_LIVE) {
            st = SC_E_FLASH;
            break;
        }
        settings_store();
        body[bl++] = (uint8_t)slot;
        spn_wr16(body + bl, (uint16_t)len);
        bl += 2u;
        app_say("SAVED", crate_ent[slot].name);
        break; }
    case SC_OP_ABORT:
        if (crate_rx.on) {
            plat_data_erase(crate_off(crate_rx.slot));
            plat_data_erase(crate_off(crate_rx.slot) + 0x1000u);
            crate_rx.on = 0;
        }
        break;
    case SC_OP_BURY: {
        int slot = rn >= 5u ? rx[4] : -1;
        if (slot < 0 || slot >= (int)APP_CRATE_SLOTS || crate_ent[slot].state != CRATE_LIVE) {
            st = SC_E_SLOT;
            break;
        }
        crate_bury(slot);
        if (crate_ent[slot].state != CRATE_BURIED)
            st = SC_E_FLASH;
        break; }
    case SC_OP_CLEAR:
        crate_clear_grave();
        if (crate_buried_n)
            st = SC_E_FLASH;
        break;
    default:
        st = SC_E_FRAME;
        break;
    }
    body[4] = st;
    wn = crate_pack7(body, bl, wire + 1, sizeof wire - 1u);
    if (!wn)
        return 1;
    wire[0] = 0xF0u;
    wire[wn + 1u] = 0xF7u;
    plat_sysex_send(wire, wn + 2u);
    return 1;
}

/* R5 slice E: the band's page — the band's own switches, now twelve deep (slice C): the screen's
 * colour, Bluetooth, the clock, the kit's two names, the patch worn, the three faces the grammar
 * displaced (wave, scale mode, filter — each the row-half of a combo's two homes), the two feels
 * (swing, gate, D2 landed with them), and the recorder's undo last (its trigger is a held REC, so
 * it costs no new control). SELECT walks the rows (and picks Bluetooth devices while scanning),
 * K1..K4 turn the one under the cursor, ALGO leaves the page, PRESET walks the patches, and on
 * TEMPO, PLAY keeps time. Thirteen lines, eight to a screen: the list windows under its cursor. */
enum { SET_COLOUR, SET_BT, SET_TEMPO, SET_KIT, SET_DRUMS, SET_PATCH, SET_SAVE_TO, SET_WAVE, SET_MODE,
       SET_FILTER, SET_SWING, SET_GATE, SET_CLEAR, NSET };
static const char *const SET_NAME[NSET] = {"COLOUR", "BLUETOOTH", "TEMPO", "KIT", "DRUMS", "PATCH",
                                           "SAVE TO", "WAVE", "MODE", "FILTER", "SWING", "GATE", "CLEAR RIFF"};

static const char *settings_value(char *t, int row)   /* what the row shows, on the screen and in the voice */
{
    switch (row) {
    case SET_COLOUR:
        return set.glove ? "NONE MORE BRIGHT" : "NONE MORE BLACK";
    case SET_BT:
        if (ui.looking)
            return btdev_found(btdev_pick(), t, 0) ? t : "SCANNING";
        return set.ble_off ? "OFF" : "ON";
    case SET_TEMPO:
        int_text((int32_t)bpm, t);
        return t;
    case SET_KIT:
        return KIT_NAME[seq_kit_sel < KIT_N ? seq_kit_sel : 0];
    case SET_DRUMS:
        return DRUMS_NAME[seq_pat < DRUMS_N ? seq_pat : 0];
    case SET_PATCH:
        return crate_cur >= 0 ? crate_ent[crate_cur].name : patch_name(set.patch);   /* a worn record names itself */
    case SET_SAVE_TO:
        return user_name(t, save_slot);
    case SET_WAVE:
        return WAVE_NAME[set.wave < NWAVE ? set.wave : 0u];
    case SET_MODE:
        return MODE_NAME[set.mode < NMODES ? set.mode : 0];
    case SET_FILTER:
        return FMODE_NAME[fmode < 3u ? fmode : 0];
    case SET_SWING:
        int_text((int32_t)seq_swung, t);
        return t;
    case SET_GATE:
        int_text((int32_t)seq_gated, t);
        return t;
    default:
        return "HOLD REC";
    }
}

static void settings_say(void)
{
    char t[24];
    app_say(SET_NAME[ui.set_row], settings_value(t, ui.set_row));
}

static void settings_turn(int e)
{
    char t[12];
    switch (ui.set_row) {
    case SET_COLOUR:
        set.glove ^= 1u;
        set_dirty = 1;
        lcd_fill(0, 0, 240, 240, set.glove ? C_WHITE : C_BLACK);   /* the invert lands whole, as it always did */
        app_say("COLOUR", set.glove ? "NONE MORE BRIGHT" : "NONE MORE BLACK");
        break;
    case SET_BT:
        ble_toggle();
        break;
    case SET_TEMPO: {
        tempo_set((uint32_t)clamp((int32_t)bpm + e, 40, 245));
        int_text((int32_t)bpm, t);
        app_say("TEMPO", t);
        break; }
    case SET_KIT: {
        int i = ((int)seq_kit_sel + e) % KIT_N;
        if (i < 0)
            i += KIT_N;
        eng_kit(i);
        seq_kit_sel = (uint8_t)i;
        set_dirty = 1;                       /* the face rides in the record (slice D) */
        app_say("KIT", KIT_NAME[i]);
        break; }
    case SET_DRUMS: {
        int i = ((int)seq_pat + e) % DRUMS_N;
        if (i < 0)
            i += DRUMS_N;
        seq_pat = (uint8_t)i;
        set_dirty = 1;
        app_say("DRUMS", DRUMS_NAME[i]);
        break; }
    case SET_PATCH: {                       /* R6: seventy-two stops now, wrapping, each one the whole face */
        int i = ((int)set.patch + e) % NPATCH_ALL;
        if (i < 0)
            i += NPATCH_ALL;
        patch_load(i);
        set_dirty = 1;
        cc_sweep();                         /* slice C: a patch load tells the controller all twenty */
        app_say("PATCH", patch_name(i));
        break; }
    case SET_SAVE_TO: {                     /* slice B: the target only; the press (SAVE) does the write */
        int i = ((int)save_slot + e) % NPATCH_SLOT;
        if (i < 0)
            i += NPATCH_SLOT;
        save_slot = (uint8_t)i;
        app_say("SAVE TO", user_name(t, save_slot));
        break; }
    case SET_WAVE: {                        /* the row's half of the wave's two homes: three faces,
                                              * cycling, exactly as held FX + PRESET does it */
        int w = ((int)set.wave + e) % NWAVE;
        if (w < 0)
            w += NWAVE;
        if (w != (int)set.wave) {
            set.wave = (uint8_t)w;
            set_dirty = 1;
            patch_face();
        }
        app_say("WAVE", WAVE_NAME[set.wave]);
        break; }
    case SET_MODE: {                        /* the six scales, wrapping — the row under held HOME */
        int m = ((int)set.mode + e) % NMODES;
        if (m < 0)
            m += NMODES;
        set.mode = (uint8_t)m;
        set_dirty = 1;
        app_say("MODE", MODE_NAME[set.mode]);
        break; }
    case SET_FILTER: {                      /* the three filter faces — the row under held SEQ;
                                              * fmode rides no record, so this turn marks no dirty */
        int f = ((int)fmode + e) % 3;
        if (f < 0)
            f += 3;
        fmode = (uint8_t)f;
        eng_param(P_FMODE, (float)fmode / 2.0f);
        if (crate_cur >= 0)
            set_dirty = 1;                       /* a record carries fmode; a patch does not */
        app_say("FILTER", FMODE_NAME[fmode]);
        break; }
    case SET_SWING: {                       /* D2 at last: the feels get rows, and the SPN4 bytes */
        int32_t s = clamp((int32_t)seq_swung + e, 0, 11);
        if (s != (int32_t)seq_swung) {
            seq_swung = (uint32_t)s;
            set_dirty = 1;
        }
        int_text(s, t);
        app_say("SWING", t);
        break; }
    case SET_GATE: {                        /* one short of the pair: the gate keeps its min (the
                                              * clock reads 1..11; 0 would choke every step) */
        int32_t g = clamp((int32_t)seq_gated + e, 1, 11);
        if (g != (int32_t)seq_gated) {
            seq_gated = (uint32_t)g;
            set_dirty = 1;
        }
        int_text(g, t);
        app_say("GATE", t);
        break; }
    default:
        app_say("CLEAR RIFF", "HOLD REC");   /* the row explains its own undo; held REC does the deed */
        break;
    }
    ui.redraw = 1;
}

/* a sixteenth at the tempo, in frames */
static uint32_t seq_span(void)
{
    return (uint32_t)(60.0f * 44100.0f / (float)(bpm ? bpm : 140u) / 4.0f);
}

/* the swing's share: a pair of sixteenths stays exactly two sixteenths long, so the tempo holds and
 * only where the "e" and the "a" land moves (at eleven it is a near-triplet shuffle) */
static uint32_t seq_len(uint32_t i)
{
    float s = (float)seq_swung / 11.0f * 0.4f;
    float d = (float)seq_span();
    return (uint32_t)(d * (i & 1u ? 1.0f - s : 1.0f + s));
}

/* the palm-mute choke: a fifth of a step at the clock's tempo, the same length the grid's m chokes
 * to. The live FX toggle and playback both read it, so a muted note recorded from the hand plays
 * back as long as it sounded. (The live palm gate was a fixed 90 ms while m was a fifth of a step:
 * at 155 bpm a recorded chug lasted a fifth as long as the hand's note.) */
static uint32_t palm_frames(void)
{
    return seq_span() / 5u;
}
static uint32_t palm_ms(void)
{
    uint32_t ms = (palm_frames() * 1000u) / 44100u;
    return ms ? ms : 1u;
}

/* how long a step's note is held: its own length, plus every step tied onto it after it. The tie
 * reads forward rather than waiting to be asked, because the let-go has to be scheduled when the
 * note is struck — by the time the tied step's edge arrives, the envelope would be gone. */
static uint32_t seq_hold(uint32_t at, uint32_t first)
{
    uint32_t len = first, j = at, guard = 0, n = seq_steps();
    for (;;) {
        uint8_t nx = (uint8_t)((j + 1u) % n);
        if (!riff[nx].pit || !(riff[nx].art & R_TIE) || ++guard > n)
            break;
        len += seq_len(nx);
        j = nx;
    }
    return len;
}

/* what a step's pitch means: an absolute note as struck, or a degree of the mode the board is in,
 * counted up from the tonic in the OCT's octave — no octave games: the seventh degree sits a
 * tenth above the root, and a riff that climbs should climb */
static int32_t seq_note_of(uint8_t pit)
{
    uint8_t m = set.mode < NMODES ? set.mode : 1, L = SCALE_LEN[m], d;
    int32_t n;
    if (!pit)
        return -1;
    if (pit & 0x80u)
        return (int32_t)(pit & 0x7Fu);
    d = (uint8_t)(pit - 1);
    if (d >= L)
        d = (uint8_t)(L - 1);                    /* the pentatonic's sixth is its fifth */
    n = 60 + 12 * (int32_t)set.octave + (int32_t)set.tonic + (int32_t)SCALE_DEG[m][d];
    return n < 0 ? 0 : n > 127 ? 127 : n;
}

static void seq_hush(void)
{
    if (seq_held >= 0) {
        eng_note_off(seq_held);
        midi_note_off(seq_held);
    }
    if (seq_held5 >= 0) {
        eng_note_off(seq_held5);
        midi_note_off(seq_held5);
    }
    seq_held = -1;
    seq_held5 = -1;
}

/* the grid's own strike: the note, and the power-chord fifth when the step was recorded from a
 * chord key (R_FIFTH) — the same two voices key_strike plays by hand */
static void seq_strike(int32_t n, uint32_t vel, int fifth)
{
    note_on(n, vel);
    midi_note_on(n, vel);
    if (fifth && n + 7 <= 127) {
        eng_note_on(n + 7, vel);
        midi_note_on(n + 7, vel);
    }
    seq_held = n;
    seq_held5 = fifth && n + 7 <= 127 ? n + 7 : -1;
    seq_struck++;
}

/* the kit on this sixteenth, if the pattern says so. seq_beat counts the sixteenths the kit
 * played (a step with a kick, a snare and a hat is one): the pattern's shape, by number. */
static void seq_kit(void)
{
    uint32_t b = seq_bar % seq_steps(), i, any = 0;   /* a record's bars loop the first bars of the masks */
    if (!seq_pat)
        return;
    for (i = 0; i < DR_N; i++) {
        uint32_t v = DRUM_V[i];
        int gm;
        if (!(DRUM_L[seq_pat][i] >> b & 1u))
            continue;
        any = 1;
        if (i == DR_KICK && (b & 3u))
            v = 94u;                            /* the gallop's pickups ride lighter than the beats */
        else if (i == DR_CHAT)
            v = (b & 1u) ? 64u : 90u;           /* a tap off the eighth, a strike on it */
        eng_drum((int)i, v);
        gm = eng_drum_note((int)i);             /* slice C: and the kit goes out on channel 10, the
                                                 * GM map's own numbers, so a DAW hears the grid */
        if (gm >= 0 && v)
            plat_midi_send(0x09u | 0x99u << 8 | (uint32_t)gm << 16 | v << 24, TO_USB | TO_BLE);
    }
    seq_beat += any;
}

/* the front edge of a hit: the kit, the note, and when each of them lets go */
static void seq_edge(void)
{
    int hand_tie = 0;
    if (rec_run) {
        /* R5 the tie watcher: a recorded note still down as its step ends says let it ring.
         * It writes before this edge reads the step — onto the step now sounding (the one after
         * the note's own), with the pitch the grammar demands (seq_hold reads pit && R_TIE) —
         * and re-arms, so a long hold chains ties down the bar. The hand's own note is already
         * sounding: a tie written for it is not a reason to strike it again. */
        uint8_t end = (uint8_t)((seq_pos + seq_steps() - 1u) % seq_steps());
        uint32_t i;
        for (i = 0; i < 128; i++)
            if (rec_step_of[i] == (int8_t)end) {
                if (riff[end].art & R_MUTE) {
                    /* a chug does not tie: the palm let go at its stroke, however long the finger
                     * stayed. A tie written here would replay as a gap then an un-muted re-strike */
                    rec_step_of[i] = -1;
                    continue;
                }
                riff[seq_pos].pit = riff[end].pit;
                riff[seq_pos].art = R_TIE;
                rec_step_of[i] = (int8_t)seq_pos;
                hand_tie = 1;
            }
    }
    const riff_step *s = &riff[seq_pos];
    uint32_t len = seq_subf ? seq_subf : seq_len(seq_pos);
    uint32_t gate = len * (2u + seq_gated) / 26u;         /* 1/13 .. 8/13 of the step: never overlapping */
    int32_t n = seq_note_of(s->pit);
    if (!seq_sub)
        seq_kit();                                        /* the pattern is per sixteenth, not per ratchet hit */
    if (s->art & R_TIE) {
        /* tied on: the note before was scheduled to hold across this step already, so there is
         * nothing to strike and nothing to let go of. A tie with nothing under it is a rest with a grudge. */
        if (seq_held < 0 && n >= 0 && !hand_tie) {
            uint32_t vel = (s->art & R_ACC) ? 122u : 100u;
            seq_strike(n, vel, (s->art & R_FIFTH) != 0);
            seq_off = (s->art & R_MUTE) ? len / 5u : seq_hold(seq_pos, len);
        } else if (seq_held == n && n >= 0) {
            seq_off = (s->art & R_MUTE) ? len / 5u : seq_hold(seq_pos, len);
        }
    } else if (n < 0) {
        seq_hush();                                       /* the rest is a rest: whatever was holding is through */
        seq_off = 0;
    } else {
        uint32_t vel = (s->art & R_ACC) ? 122u : 100u;
        int fifth = (s->art & R_FIFTH) != 0;
        if (seq_held >= 0 && (seq_held != n || (seq_held5 >= 0) != fifth))
            seq_hush();
        seq_strike(n, vel, fifth);                       /* the voice's own: the header shows it too */
        /* the palm is on it: a choke. Otherwise the gate, grown by every step tied onto this one. */
        seq_off = (s->art & R_MUTE) ? len / 5u : seq_hold(seq_pos, gate);
    }
    if (seq_off < 1u)
        seq_off = 1u;
    /* the next edge: the rest of a ratchet, or the next step */
    {
        uint32_t r = (uint32_t)riff_ratchet(s);
        if (s->pit && seq_sub + 1u < r) {
            seq_sub++;
            seq_subf = len / r;                           /* the hits are even inside the step */
            seq_next = seq_subf;
        } else {
            uint8_t nx = (uint8_t)((seq_pos + 1u) % seq_steps());
            rec_edges++;                           /* this step's window is closed: a strike now is the next one's */
            seq_sub = 0;
            seq_subf = 0;
            seq_pos = nx;
            seq_bar++;
            seq_next = seq_len(nx);
        }
    }
    if (!seq_next)
        seq_next = 1u;
}

/* render the block in runs that end on the edges, so the grid is sample-accurate (a step is a
 * frame, not a five-millisecond block: at 168 the sixteenth is 88 frames and the chugs must not smear) */
static void seq_walk(int32_t *lr, uint32_t n, uint32_t g)
{
    uint32_t done = 0;
    while (done < n) {
        uint32_t run = n - done, ev = seq_next;
        if (seq_off && seq_off < ev)
            ev = seq_off;
        if (ev > run)
            ev = run;
        if (!ev)
            ev = 1;                                       /* a tempo so slow it cannot divide: never stall */
        PLAT_FAR(eng_render)(lr + 2 * done, ev, g);   /* RAM code, called through a pointer (dsp/engine.c) */
        done += ev;
        if (seq_off) {
            if (seq_off <= ev) {
                seq_off = 0;
                /* the hand still holds this pitch and is recording it: let the tie watcher
                 * decide at the step edge instead of cutting the note and re-striking it there */
                if (!(rec_run && seq_held >= 0 && rec_step_of[seq_held] >= 0))
                    seq_hush();
            } else
                seq_off -= ev;
        }
        if (seq_next <= ev) {
            seq_next = 0;
            seq_edge();
        } else
            seq_next -= ev;
    }
}

static void seq_start(void)
{
    seq_struck = 0;
    seq_beat = 0;
    seq_pos = 0;
    seq_bar = 0;
    seq_sub = 0;
    seq_subf = 0;
    seq_off = 0;
    seq_held = -1;
    seq_held5 = -1;
    seq_next = 1u;                             /* the first step sounds now, not one sixteenth late */
    seq_run = 1;
    eng_drum_level(1.0f);
}

static void seq_stop(void)
{
    seq_run = 0;
    seq_struck = 0;
    seq_beat = 0;
    seq_off = 0;
    seq_hush();
    seq_pos = 0;
    seq_bar = 0;
    seq_sub = 0;
    seq_subf = 0;
}

static void seq_toggle(void)
{
    if (seq_run) {
        seq_stop();
        app_say("SEQ", "STOP");
    } else {
        seq_start();
        app_say("SEQ", DRUMS_NAME[seq_pat]);
    }
    ui.redraw = 1;
}

/* the pattern by name (the script's "drums", later the grid screen's own knob) */
static int seq_pat_of(const char *n)
{
    int i;
    for (i = 0; i < DRUMS_N; i++)
        if (!strcmp(n, DRUMS_NAME[i]))
            return i;
    return -1;
}

/* R5 the recorder's hand (slice B): what a strike writes, and what a release adds. One pitch rule
 * (degrees while the lock is on and the note is inside the tonic octave's scale window, the note
 * as struck otherwise), one window (the step sounding now), one replacement (a punch-in owns the
 * step it lands in and nothing else — a mistake is fixed by playing over it, and the clock is the
 * metronome you hear it against). */
static uint8_t rec_pitch(int32_t note)
{
    uint8_t m = set.mode < NMODES ? set.mode : 1, L = SCALE_LEN[m], d, pick = 0;
    int32_t base = 60 + 12 * (int32_t)set.octave + (int32_t)set.tonic;
    if (note < 0)
        note = 0;
    if (note > 127)
        note = 127;
    if (set.locked && set.wave != 1
        && note >= base && note <= base + (int32_t)SCALE_DEG[m][L - 1u]) {
        for (d = 0; d < L; d++)
            if (base + (int32_t)SCALE_DEG[m][d] <= note)
                pick = d;                            /* the degree at or under: the grid cannot write a wrong note */
        return (uint8_t)(pick + 1u);
    }
    return (uint8_t)(0x80u | (uint8_t)note);        /* the free board, the gliding BOTTOM, or outside the octave: as struck */
}

static void rec_strike(int32_t note, uint32_t vel, int fifth)
{
    uint8_t s = (uint8_t)((seq_pos + seq_steps() - 1u) % seq_steps());   /* the step sounding: the last one struck */
    uint8_t art;
    if (!seq_run || note < 0 || note > 127)
        return;                                   /* no clock, no grid: there is no step to land in */
    if ((int32_t)s == rec_last_s && rec_edges == rec_last_e && rec_instep < 4u)
        rec_instep++;                             /* another pick inside the same step: r2, r3, r4 */
    else {
        rec_last_s = (int32_t)s;
        rec_last_e = rec_edges;
        rec_instep = 1;
    }
    art = (uint8_t)(((rec_instep - 1u) & 3u) << 3);
    if (vel >= 110u)
        art |= R_ACC;                             /* struck hard: the hand's own accent */
    if (set.mute)
        art |= R_MUTE;                            /* the toggle was already on when the pick fell */
    if (fifth)
        art |= R_FIFTH;                           /* a chord key: the fifth comes back on playback */
    riff[s].pit = rec_pitch(note);                /* the step is this take's now, whole */
    riff[s].art = art;
    rec_step_of[note] = (int8_t)s;                /* held down: the tie watcher reads this at the edge */
    set_dirty = 1;                                /* SAVE lights: the bar has new ink */
}

static void rec_release(int32_t note)
{
    if (note < 0 || note > 127)
        return;
    rec_step_of[note] = -1;                       /* the key is up: no more ties (m is the toggle's, never the release's) */
}

static void rec_clear(void)                       /* the held REC of the decisions: the bar, emptied */
{
    int32_t i;
    for (i = 0; i < RIFF_STEPS; i++) {
        riff[i].pit = 0;
        riff[i].art = 0;
    }
    for (i = 0; i < 128; i++)
        rec_step_of[i] = -1;
    rec_last_s = -1;
    rec_instep = 0;
    set_dirty = 1;
    app_say("REC", "CLEARED");
}

static void rec_in(void)                          /* punch in: from the top, over what is already there */
{
    rec_run = 1;
    if (!seq_run)
        seq_start();                              /* REC in means the grid rolls: the clock is the metronome */
    app_say("REC", "IN");
    ui.redraw = 1;
}

static void rec_out(void)                         /* and out: it plays on, and the hand comes off */
{
    rec_run = 0;
    app_say("REC", "OUT");
    ui.redraw = 1;
}


/* R4 SPONTANEOUS COMBUSTION: every dial to a random step of eleven, the volume never below 7
 * (this is Spinal Tap), and the pages push what they say. UI slice B fires it from held SEL:
 * the header asks a third of a second in, the deed at seven-tenths — a flinch, not an undo
 * (REC keeps its second). The dwell length is the hand's to keep, on the panel. */
#define COMBUST_ASK_MS 300u
#define COMBUST_MS 700u
static void mutate(void)
{
    int32_t pg, slot;
    for (pg = 0; pg < NPAGES; pg++)
        for (slot = 0; slot < 4; slot++) {
            mut_rng ^= mut_rng << 13;
            mut_rng ^= mut_rng >> 17;
            mut_rng ^= mut_rng << 5;
            mp[pg][slot] = (int8_t)(mut_rng % 12u);
        }
    if (mp[0][3] < 7)
        mp[0][3] = 7;
    for (pg = 0; pg < NPAGES; pg++)
        apply_page(pg);
    cc_sweep();                            /* slice C: the fire's new face goes out too */
    ui.shake_until = plat_ms() + 250u;
    app_say("COMBUSTION", "");
}

static void input(void)
{
    uint32_t keys, btn = plat_buttons(), k;
    int32_t e;
    touch_poll();                            /* the sensed keys' presses, velocities and pressure */
    keys = touch_keys();
    for (k = 0; k < NKEYS; k++) {            /* key 0 is F3 (MIDI 53) */
        uint32_t bit = 1u << k, v;
        int32_t note = map_note(k);
        if ((keys & bit) && !(ui.keys & bit)) {
            /* the analog rows land a real velocity. The top row's probe is still rising when the
             * press is first seen — a one-shot read there is a lottery between taps — so those
             * seven play and send one velocity. The voice's level does not follow either way. */
            v = touch_sensed(k) ? touch_vel(k) : 100u;
            ui.vel[k] = (uint8_t)v;
            ui.prs[k] = 0;
            ui.last_key = (int32_t)k;
            key_strike(k, v);
        } else if (!(keys & bit) && (ui.keys & bit)) {
            ui.prs[k] = 0;
            key_release(k);
            if (rec_run)
                rec_release(note);                 /* R5: the key is up: the tie watcher stops here */
        } else if ((keys & bit) && set.mute && !ui.gated[k] && plat_ms() - ui.down_t[k] >= palm_ms()) {
            ui.gated[k] = 1;                 /* chug: the stroke was the pick's, the finger can keep holding */
            key_gate(k);
            if (rec_run)
                rec_release(note);                 /* the pick let go at its stroke even if the finger did not: a chug does not tie */
            ui.redraw = 1;
        } else if ((keys & bit) && touch_pressure(k) != ui.prs[k]) {   /* pressure: poly aftertouch */
            ui.prs[k] = touch_pressure(k);
            ui.redraw = 1;
            plat_midi_send(0x0Au | 0xA0u << 8 | (uint32_t)note << 16 | (uint32_t)ui.prs[k] << 24, TO_USB | TO_BLE);
        }
    }
    for (k = 0; k < NB; k++) {               /* a button pressed: its name, and what it does here */
        uint32_t bit = 1u << k;
        if (!(btn & bit) || (ui.btn & bit))
            continue;
        if (k == B_OCTDN)
            octave_step(-1);
        else if (k == B_OCTUP)
            octave_step(1);
        else if (k == B_REC)
            ui.rec_t = plat_ms();                /* slice E: the tap or the hold acts on release, below */
        else if (k == B_SAVE) {
            if (set.page == NPAGE_SET && ui.set_row == SET_SAVE_TO)
                save_to_slot();                 /* slice B: the row states the target, the press writes it */
            else if (crate_cur >= 0)
                crate_save();                   /* R8 slice 2: a worn record is what SAVE writes */
            else
                settings_save();
        } else if (k == B_SEL || k == B_HOME || k == B_FX || k == B_SEQ) {
            ui.hold_t[k] = plat_ms();            /* UI slice B: these four act on release (below) —
                                                  * held, each does one more thing; a hold that acted
                                                  * swallows its tap. REC's rule, generalized */
        } else if (k == B_ENV) {                   /* the envelope screen, a toggle now: press in, press out */
            set.page = set.page == 4 ? (ui.prev_page ? ui.prev_page : 1u) : 4u;
            ui.lfo_sub = 0;
            set_dirty = 1;
            app_say("PAGE", PAGE_NAME[set.page - 1]);
        } else if (k == B_ARP) {
            set.pinch ^= 1u;
            set_dirty = 1;
            app_say("PINCH", set.pinch ? "ON" : "OFF");
        } else if (k == B_GLO) {                  /* slice E: GLO opens and shuts the band's page — the
                                                  * invert moved to the page's COLOUR row, and its light too */
            set.page = (uint8_t)(set.page == NPAGE_SET ? 1u : NPAGE_SET);
            ui.set_row = 0;
            set_dirty = 1;
            ui.redraw = 1;
            app_say("PAGE", PAGE_NAME[set.page - 1]);
        } else if (k == B_EDIT) {
            set.page = (uint8_t)(set.page >= NPAGES ? 1 : set.page + 1);
            set_dirty = 1;
            app_say("PAGE", PAGE_NAME[set.page - 1]);
        } else if (k == B_LFO) {                  /* the LFO walks its two pages and back out: 1/2, 2/2,
                                                  * where you came from (combustion waits in held SEL) */
            if (set.page != 3) {
                ui.lfo_sub = 0;
                set.page = 3;
            } else if (!ui.lfo_sub) {
                ui.lfo_sub = 1;
            } else {
                set.page = ui.prev_page ? ui.prev_page : 1u;
                ui.lfo_sub = 0;
            }
            set_dirty = 1;
            app_say("PAGE", PAGE_NAME[set.page - 1]);
        } else if (k == B_PLAY) {
            seq_toggle();                /* R5: the needle down, the needle up */
        }
    }
    if (ui.rec_t) {                          /* R5 slice E: held a second, REC clears the bar first — the whole
                                             * undo story, and it costs no new control. A tap is the recorder,
                                             * in and out; on the settings page's BLUETOOTH row it keeps its old
                                             * job, the device list, and holds do nothing there. R8 slice 2: on
                                             * THE CRATE a hold buries the worn record, on GRAVEYARD it clears
                                             * the tombstones — asked at 300 ms, done at 1000 ms, and once
                                             * asked the release swallows its tap */
        if (btn >> B_REC & 1u) {
            uint32_t held = plat_ms() - ui.rec_t;
            if (set.page == NPAGE_CRATE && crate_cur >= 0) {
                if (held >= 300u && !ui.rec_asked) {
                    ui.rec_asked = 1;
                    app_say("BURY?", crate_ent[crate_cur].name);
                }
                if (held >= 1000u) {
                    ui.rec_t = 0;
                    ui.rec_asked = 0;
                    crate_bury(crate_cur);
                }
            } else if (set.page == NPAGE_GRAVE && crate_buried_n) {
                if (held >= 300u && !ui.rec_asked) {
                    ui.rec_asked = 1;
                    app_say("CLEAR GRAVEYARD?", "");
                }
                if (held >= 1000u) {
                    ui.rec_t = 0;
                    ui.rec_asked = 0;
                    crate_clear_grave();
                }
            } else if (held >= 1000u) {
                ui.rec_t = 0;
                if (!(set.page == NPAGE_SET && ui.set_row == SET_BT))
                    rec_clear();
            }
        } else {
            uint8_t asked = ui.rec_asked;
            ui.rec_t = 0;
            ui.rec_asked = 0;
            if (!asked) {                     /* a hold whose prompt showed is not also the recorder's tap */
                if (set.page == NPAGE_SET && ui.set_row == SET_BT) {
                    if (FM1B_BLE_CENTRAL && !set.ble_off)
                        ble_device_button();
                    else
                        app_say("BLUETOOTH", set.ble_off ? "OFF" : "ON");
                } else if (rec_run)
                    rec_out();
                else
                    rec_in();
            }
        }
    }
    /* UI slice B: the four held buttons' release. A plain hold releases as its tap; a hold that
     * did something — combustion fired, a combo turned a knob (marked in the encoder loop, below)
     * — swallows the tap it displaced. SEL is the destructive one and the only one that acts
     * mid-hold: the header asks at COMBUST_ASK_MS, the deed at COMBUST_MS, the thumb still down.
     * (The dwell is REC's story told again: a second is the house's undo, this is a flinch.) */
    for (k = 0; k < NB; k++) {
        uint32_t bit = 1u << k;
        if (!ui.hold_t[k])
            continue;
        if (btn & bit) {
            if (k == B_SEL && !(ui.hold_acted & bit)) {
                if (plat_ms() - ui.hold_t[k] >= COMBUST_MS) {
                    ui.hold_acted |= bit;
                    mutate();                          /* the shake and the words are the fire's own */
                } else if (!(ui.hold_asked & bit) && plat_ms() - ui.hold_t[k] >= COMBUST_ASK_MS) {
                    ui.hold_asked |= bit;
                    app_say("COMBUSTION?", "");        /* the header asks while the thumb keeps sitting */
                }
            }
            continue;
        }
        ui.hold_t[k] = 0;
        {
            uint32_t acted = ui.hold_acted & bit;
            ui.hold_acted &= ~bit;
            ui.hold_asked &= ~bit;
            if (acted)
                continue;                              /* the hold already spoke for itself */
        }
        if (k == B_SEL) {
            set.locked ^= 1u;
            set_dirty = 1;
            app_say("SCALE", set.locked ? MODE_NAME[set.mode] : "OFF");
        } else if (k == B_HOME) {
            set.page = 1;
            set_dirty = 1;
            app_say("PAGE", PAGE_NAME[0]);
        } else if (k == B_FX) {
            set.mute ^= 1u;
            set_dirty = 1;
            eng_param(P_CUT, eff_cut(mp[0][0]));       /* CRUNCH is the sole home of cutoff now */
            app_say("MUTE", set.mute ? "ON" : "OFF");
        } else if (k == B_SEQ) {                       /* the sequencer's screen, from any page */
            set.page = NPAGE_RIFF;
            set_dirty = 1;
            app_say("PAGE", PAGE_NAME[NPAGE_RIFF - 1]);
        }
    }
    for (k = 0; k < NE; k++) {               /* an encoder turned: its count; PRESET the patch, SELECT the key */
        char t[12];
        if ((e = plat_enc((int)k)) == 0)
            continue;
        ui.turns[k] += e;
        ui.turned_at[k] = plat_ms();
        ui.redraw = 1;
        if (k == EN_SELECT && (btn >> B_HOME & 1u) && ui.hold_t[B_HOME]) {   /* UI slice B: the mode
                                           * wheel back on the panel, under held HOME: six stops, wrapping.
                                           * One modifier at a time — HOME outranks SEQ by this order */
            int m = ((int)set.mode + e) % NMODES;
            if (m < 0)
                m += NMODES;
            set.mode = (uint8_t)m;
            set_dirty = 1;
            ui.hold_acted |= 1u << B_HOME;             /* and the release will not also jump */
            app_say("MODE", MODE_NAME[set.mode]);
        } else if (k == EN_SELECT && (btn >> B_SEQ & 1u) && ui.hold_t[B_SEQ]) {     /* the filter, same way:
                                           * three stops under held SEQ (fmode rides no record — patches
                                           * wear their own, and this is the live override of them) */
            int f = ((int)fmode + e) % 3;
            if (f < 0)
                f += 3;
            fmode = (uint8_t)f;
            eng_param(P_FMODE, (float)fmode / 2.0f);
            if (crate_cur >= 0)
                set_dirty = 1;                   /* the record carries fmode (the patch does not) */
            ui.hold_acted |= 1u << B_SEQ;
            app_say("FILTER", FMODE_NAME[fmode]);
        } else if (k == EN_PRESET && (btn >> B_FX & 1u) && ui.hold_t[B_FX]) {       /* the wave, cycling:
                                           * RIFF -> BOTTOM -> LEAD, either direction. patch_face pushes
                                           * the face; the macros stay the band's */
            int w = ((int)set.wave + e) % NWAVE;
            ui.hold_acted |= 1u << B_FX;
            if (w < 0)
                w += NWAVE;
            if (w != (int)set.wave) {
                set.wave = (uint8_t)w;
                set_dirty = 1;
                patch_face();
            }
            app_say("WAVE", WAVE_NAME[set.wave]);
        } else if (k == EN_SELECT && FM1B_BLE_CENTRAL && ui.looking &&
            set.page == NPAGE_SET && ui.set_row == SET_BT) {   /* D1 (slice C): the picker lives on the
                                            * BLUETOOTH row and nowhere else — while scanning, SELECT
                                            * picks the device; the invariant below ends the scan when
                                            * the hand leaves, so ALGO is the dial again */
            btdev_choose(btdev_pick() + e);
            ble_device_say();
        } else if (set.page == NPAGE_SET && k == EN_SELECT) {   /* slice E: on the band's page, SELECT walks the rows */
            int r = ((int)ui.set_row + e) % NSET;
            if (r < 0)
                r += NSET;
            ui.set_row = (uint8_t)r;
            settings_say();
            ui.redraw = 1;
        } else if (set.page == NPAGE_SET && (k >= EN_K1 && k <= EN_K4)) {
            settings_turn(e);              /* slice E: K1..K4 turn the row the cursor is on */
        } else if (k == EN_ALGO) {         /* UI slice A: the screen dial — nine stops since R8 slice 2,
                                           * the detent is the destination, one ring either way:
                                           * 1 AMP STACK .. 6 SETTINGS, 7 THE RIFF, 8 THE CRATE,
                                           * 9 GRAVEYARD, wrapping back to 1. (2026-12-28 made
                                           * SETTINGS exit clockwise to 1 and counter-clockwise to 9,
                                           * which split the dial in two loops and hid pages 7-9 from
                                           * a forward scroll — fixed 2026-12-30 on the hand's
                                           * report.) ALGO never acts on SETTINGS's rows: K1-K4 do. */
            int p = ((int)set.page - 1 + e) % NPAGE_LAST;
            if (p < 0)
                p += NPAGE_LAST;
            set.page = (uint8_t)(p + 1);
            set_dirty = 1;
            app_say("PAGE", PAGE_NAME[set.page - 1]);
        } else if (k == EN_PRESET && set.page == NPAGE_CRATE) {
            crate_step(e);                 /* R8 slice 2: PRESET browses the crate on its page */
        } else if (k == EN_PRESET && set.page == NPAGE_GRAVE) {
            grave_step(e);
        } else if (k == EN_PRESET) {         /* UI slice B: the Setlist under the thumb — sixty-four stops,
                                           * wrapping, each one the whole face (macros, wave, filter, the
                                           * drum pair). The same number the PATCH row wears and the record
                                           * keeps; the wave toggle this knob used to do rides held FX now */
            int i = ((int)set.patch + e) % NPATCH_ALL;
            if (i < 0)
                i += NPATCH_ALL;
            patch_load(i);
            set_dirty = 1;
            cc_sweep();                     /* slice C: the whole face goes out, paced */
            app_say("PATCH", patch_name(i));
        } else if (set.page == NPAGE_RIFF && k == EN_SELECT) {   /* slice A: on the sequencer's own screen
                                           * SELECT walks the pattern — the live name here (D7's lesson: the
                                           * kit's face is silent without a pattern, so the groove keeps the
                                           * knob and the face rides its row) */
            int i = ((int)seq_pat + e) % DRUMS_N;
            if (i < 0)
                i += DRUMS_N;
            seq_pat = (uint8_t)i;
            set_dirty = 1;
            app_say("DRUMS", DRUMS_NAME[i]);
        } else if (set.page == NPAGE_CRATE && k == EN_SELECT) {
            crate_step(e);                 /* R8 slice 2: SELECT browses too */
        } else if (set.page == NPAGE_GRAVE && k == EN_SELECT) {
            grave_step(e);
        } else if (k == EN_SELECT) {
            set.tonic = (uint8_t)(((int32_t)set.tonic + e) % 12);
            set_dirty = 1;
            note_name(60 + (int32_t)set.tonic, t);
            app_say("KEY", t);
        } else if (k >= EN_K1 && k <= EN_K4) {
            /* UI slice A: THE RIFF page wears page 5's four — TEMPO, CHORUS, DELAY, REVERB: the
             * sequencer's own family, the same slots, so the two screens always agree. R8 slice 2:
             * THE CRATE wears the same four; GRAVEYARD has no macros of its own */
            int32_t pg = (set.page == NPAGE_RIFF || set.page == NPAGE_CRATE) ? NPAGES - 1
                        : set.page == NPAGE_GRAVE ? -1 : (int32_t)set.page - 1, slot = (int32_t)k - EN_K1;
            if (pg < 0) {
                /* the graveyard is a list, not a macro page */
            } else if (pg == 2 && (slot & 1) != (int32_t)ui.lfo_sub) {
                /* the LFO's other half is not on screen: its knobs wait for their page */
            } else {
                mp[pg][slot] = pg == 2 && slot == 2
                    ? (int8_t)((((int)mp[pg][slot] + e) % 12 + 12) % 12)   /* SHAPE: wraps 11 -> 0 and 0 -> 11 */
                    : pg == 2 && slot == 3
                    ? (int8_t)clamp(mp[pg][slot] + e, 0, 2)     /* DEST: three stops, not a dial */
                    : (int8_t)clamp(mp[pg][slot] + e, 0, 11);
                apply_macro(pg, slot);
                if (pg == 3)
                    eng_env_refresh();    /* the envelope is live: a held note hears the turn */
                if (crate_cur >= 0)
                    set_dirty = 1;        /* a record carries the twenty macros (a patch's are const) */
                cc_push(CC_MACRO + (int)pg * 4 + (int)slot, (int)cc_value(mp[pg][slot]));   /* slice C: the controller hears the turn */
                int_text(mp[pg][slot], t);
                if (pg == 2 && slot == 2)      /* LFO SHAPE: the stop has a name, not just a number */
                    app_say("SHAPE", LSHAPE_NAME[lfo_shape_stop(mp[pg][slot])]);
                else if (pg == 2 && slot == 3) /* LFO DEST: three stops, named */
                    app_say("DEST", LDEST_NAME[clamp(mp[pg][slot], 0, 2)]);
                else
                    app_say(MAC_NAME[pg][slot], t);
                if (mp[pg][slot] >= 11 && !(pg == 2 && (slot == 2 || slot == 3)))
                    ui.shake_until = plat_ms() + 160u;   /* ONE LOUDER: the screen admits it (a switch has no louder) */
            }
        }
    }
    /* D1 (slice C): the scan is the BLUETOOTH row's own. Leave the row, leave the page — the frame
     * ends the look; the dial comes back, and a device already connecting or connected rides on
     * (btdev keeps its own link; only the scanning is the row's). */
    if (ui.looking && (set.page != NPAGE_SET || ui.set_row != SET_BT))
        ui.looking = 0;
    /* R8 slice 2: landing on THE CRATE with no record worn wears the first live one, silently. On the
     * edge only: a Setlist patch loaded while the page is up must not be put away again the next frame */
    if (set.page == NPAGE_CRATE && ui.last_page != NPAGE_CRATE && crate_cur < 0 && crate_live_n) {
        int s = crate_next_live(-1, 1);
        if (s >= 0)
            crate_wear(s, 0);
    }
    if (set.page != ui.last_page) {          /* one step of history: LFO/ENV's walk returns where it came from */
        if (ui.last_page)
            ui.prev_page = ui.last_page;
        ui.last_page = set.page;
    }
    if (set.page != 3)
        ui.lfo_sub = 0;                     /* the LFO's half belongs to the LFO page alone */
    if (keys != ui.keys || btn != ui.btn)
        ui.redraw = 1;
    if (btn >> B_EDIT & 1u) {                /* EDIT held: the load meter ticks over (the gate PLAN.md owes) */
        static uint32_t cpu_t;
        if (plat_ms() >= cpu_t) {
            cpu_t = plat_ms() + 250u;
            ui.redraw = 1;
        }
    }
    ui.keys = keys;
    ui.btn = btn;
    plat_glow(1);                            /* the unlit buttons glow, readable in the dark */
    plat_leds(btn | (set_dirty ? 1u << B_SAVE : 0u)
                  | (rec_run ? 1u << B_REC : 0u)          /* R5: lit means the grid is taking punches */
                  | (set.locked ? 1u << B_SEL : 0u) | (set.mute ? 1u << B_FX : 0u)
                  | (set.pinch ? 1u << B_ARP : 0u) | (set.page == NPAGE_SET ? 1u << B_GLO : 0u), keys);
}

void app_input_only(void) { input(); }

#ifdef PLAT_HOST
static char riff_txt[RIFF_STEPS * 8];               /* the grid as text, and what the script asked about it */
static int riff_len, riff_bad = -1, riff_match;

/* the script's line after its command word (host/plat_host.c: plat_host_line, an app's own commands),
 * with the line's newline taken off: the names on it strcmp against the tables */
static const char *host_arg(void)
{
    static char arg[1024];
    const char *p = plat_host_line;
    int n = 0;
    while (*p == ' ' || *p == '\t')
        p++;
    while (*p && *p != ' ' && *p != '\t')
        p++;
    while (*p == ' ' || *p == '\t')
        p++;
    while (p[n] && p[n] != '\r' && p[n] != '\n' && n < (int)sizeof arg - 1) {
        arg[n] = p[n];
        n++;
    }
    while (n > 0 && (arg[n - 1] == ' ' || arg[n - 1] == '\t'))
        n--;
    arg[n] = 0;
    return arg;
}

static int host_same(const char *t)                  /* t and the line's text, bar the trailing whitespace */
{
    int n = (int)strlen(t);
    while (n > 0 && (t[n - 1] == ' ' || t[n - 1] == '\t' || t[n - 1] == '\r' || t[n - 1] == '\n'))
        n--;
    return riff_len == n && !memcmp(riff_txt, t, (size_t)n);
}

int app_host_cmd(const char *cmd, const char *a, const char *b, const char *c, const char *d)
{
    (void)a; (void)b; (void)c; (void)d;
    if (!strcmp(cmd, "riff")) {                      /* the grid in: TEXT is the sixty-four tokens */
        const char *t = host_arg();
        riff_bad = -1;
        riff_match = 0;
        if (riff_parse(t, riff, &riff_bad, NULL, 0) == RIFF_STEPS) {
            riff_len = riff_format(riff, riff_txt, (int)sizeof riff_txt);
            set_dirty = 1;                           /* slice D: typed ink is ink: SAVE lights, and it belongs in the record */
        } else
            riff_len = -1;
        return 1;
    }
    if (!strcmp(cmd, "riff_eq")) {                   /* and back out again, the same text? */
        riff_match = host_same(host_arg());
        return 1;
    }
    if (!strcmp(cmd, "riff_now")) {                  /* the grid as it stands (a take the hand wrote), as text */
        riff_match = 0;
        riff_len = riff_format(riff, riff_txt, (int)sizeof riff_txt);
        return 1;
    }
    if (!strcmp(cmd, "seq")) {                       /* the clock, run by hand: start, stop, at what step */
        const char *t = host_arg();
        if (!strcmp(t, "start"))
            seq_start();
        else if (!strcmp(t, "stop"))
            seq_stop();
        else if (!strcmp(t, "at"))
            seq_pos = (uint8_t)(atoi(t + 2 + (t[2] == ' ')) % (int)seq_steps());
        else
            seq_toggle();
        return 1;
    }
    if (!strcmp(cmd, "panic")) {                     /* R5 slice C: app_panic through the script: every
                                                     * envelope to nothing, so a kit tail cannot blur a measure */
        app_panic();
        ui.redraw = 1;
        return 1;
    }
    if (!strcmp(cmd, "rec")) {                       /* the recorder, run by hand from the script (slice E gives it the button) */
        const char *t = host_arg();
        if (!strcmp(t, "on"))
            rec_in();
        else if (!strcmp(t, "off"))
            rec_out();
        else if (!strcmp(t, "clear"))
            rec_clear();
        return 1;
    }
    if (!strcmp(cmd, "drums")) {                     /* the kit's pattern, by the name the text uses */
        int p = seq_pat_of(host_arg());
        if (p >= 0) {
            seq_pat = (uint8_t)p;
            set_dirty = 1;                           /* slice D: the pattern rides in the record */
        }
        return 1;
    }
    if (!strcmp(cmd, "drum")) {                      /* one drum, on its own: so its level can be measured */
        static const char *const LANE[DR_N] = {"kick", "snare", "clap", "tom", "closed", "open", "ride", "crash"};
        const char *t = host_arg();
        int v = 127, sp = 0, i, hit = -1;
        while (t[sp] && t[sp] != ' ')
            sp++;
        if (t[sp] == ' ')
            v = atoi(t + sp + 1);
        for (i = 0; i < DR_N; i++)
            if (!strncmp(t, LANE[i], (size_t)sp) || (i == DR_CHAT && !strncmp(t, "hat", (size_t)sp)))
                hit = i;                            /* "hat" still means the closed one, as it did */
        if (hit >= 0)
            eng_drum(hit, (uint32_t)v);
        return 1;
    }
    if (!strcmp(cmd, "mode")) {                       /* the scale mode by number (the panel walks it
                                                       * on held HOME + SELECT, and the MODE row) */
        int m = atoi(host_arg());
        if (m >= 0 && m < NMODES) {
            set.mode = (uint8_t)m;
            set_dirty = 1;
        }
        return 1;
    }
    if (!strcmp(cmd, "patch")) {                     /* R6: a Setlist row, loaded whole (the row's own turn);
                                                      * slice B: the user slots are rows too */
        int n = atoi(host_arg());
        if (n >= 0 && n < NPATCH_ALL) {
            patch_load(n);
            set_dirty = 1;                           /* the number rides the record at SAVE (slice A) */
        }
        return 1;
    }
    if (!strcmp(cmd, "bank_bad")) {                  /* slice B: corrupt a saved slot's bytes, its CRC left
                                                      * as it was — the torn/empty slot the loader must refuse */
        int i = atoi(host_arg());
        if (i >= 0 && i < NPATCH_SLOT && bank_slot_ok(i)) {
            bank.slot[i].p.name[0] ^= 0x01;
            plat_store_save(OBJ_PATCH, &bank, sizeof bank);
        }
        return 1;
    }
    if (!strcmp(cmd, "bank_file")) {                 /* slice B: the computer wrote the bank file (the platform's
                                                      * part is tested in the template's companion test; this is
                                                      * the app's handler, app_file_changed, and its reload) */
        patch_bank_t b;
        memset(&b, 0, sizeof b);
        b.magic = BANK_MAGIC;
        b.n = NPATCH_SLOT;
        b.slot[0].p = SETLIST[1];                    /* BIG BOTTOM: a face the tests can recognise */
        b.slot[0].crc = bank_crc(&b.slot[0].p, sizeof b.slot[0].p);
        plat_store_save(OBJ_PATCH, &b, sizeof b);
        app_file_changed(OBJ_PATCH);
        return 1;
    }
    if (!strcmp(cmd, "oldrec")) {                    /* the old SPN6 record (2026-12-20: the clock's byte;
                                                      * 152 bytes before R8 slice 2's bars and crate):
                                                      * old magic, so the boot's magic gate is proven,
                                                      * not asserted */
        uint8_t buf[sizeof set];
        uint32_t old = 0x53504E36u;                  /* "SPN6", the record before bars + crate */
        memcpy(buf, &set, sizeof buf);
        memcpy(buf, &old, 4);
        plat_store_save(OBJ_SETTINGS, buf, sizeof buf);
        return 1;
    }
    if (!strcmp(cmd, "oldpack")) {                   /* an SPN7 settings record from before R8 slice 5:
                                                      * the pack flag (the tail padding byte) is 0 */
        settings_t tmp = set;
        tmp.pack = 0;
        plat_store_save(OBJ_SETTINGS, &tmp, sizeof tmp);
        return 1;
    }
    if (!strcmp(cmd, "crate")) {                    /* R8 slice 2: the crate driven by the script.
                                                      * Sub-commands: adopt N, put NAME, load N, bury N,
                                                      * clear, wipe, scan, bad N (the whole line in
                                                      * host_arg, see the header comment) */
        const char *t = host_arg();
        int n;
        if (!strncmp(t, "adopt", 5)) {
            n = atoi(t + 5);
            crate_adopt(n);
        } else if (!strncmp(t, "put", 3)) {
            const char *nm = t + 3;
            char name[16];
            int i;
            while (*nm == ' ')
                nm++;
            for (i = 0; i < 15 && nm[i]; i++)
                name[i] = nm[i];
            name[i] = 0;
            if (!name[0]) {
                memcpy(name, "UNTITLED", 9);
            }
            crate_put_new(name);
        } else if (!strncmp(t, "load", 4)) {
            n = atoi(t + 4);
            if (n >= 0 && n < (int)APP_CRATE_SLOTS)
                crate_wear(n, 0);
        } else if (!strncmp(t, "bury", 4)) {
            n = atoi(t + 4);
            crate_bury(n);
        } else if (!strncmp(t, "clear", 5)) {
            crate_clear_grave();
        } else if (!strncmp(t, "wipe", 4)) {   /* erase every slot (live or buried) in place, no settings store */
            int i;
            for (i = 0; i < (int)APP_CRATE_SLOTS; i++)
                if (crate_ent[i].state != CRATE_EMPTY) {
                    plat_data_erase(crate_off(i));
                    plat_data_erase(crate_off(i) + 0x1000u);
                }
            crate_scan();
        } else if (!strncmp(t, "scan", 4)) {
            crate_scan();
        } else if (!strncmp(t, "bad", 3)) {          /* clear a bit in a payload: the header holds, the CRC does not */
            n = atoi(t + 3);
            if (n >= 0 && n < (int)APP_CRATE_SLOTS && crate_ent[n].state != CRATE_EMPTY) {
                uint8_t z = 0;
                plat_data_write(crate_off(n) + CRATE_HEAD + SPN_NAME_OFF, &z, 1u);
                crate_scan();
            }
        }
        return 1;
    }
    if (!strcmp(cmd, "kit")) {                       /* the kit's face: what the next strikes wear */
        const char *t = host_arg();
        int sp = 0, i;
        while (t[sp] && t[sp] != ' ')
            sp++;
        for (i = 0; i < KIT_N; i++)
            if (!strncmp(t, KIT_NAME[i], (size_t)sp)) {
                eng_kit(i);
                seq_kit_sel = (uint8_t)i;
                set_dirty = 1;                       /* slice D: the face rides in the record */
                break;
            }
        return 1;
    }
    if (!strcmp(cmd, "swing")) {                     /* and the two feels, in steps of eleven — slice C
                                                      * wired them to the record, so the word dirties */
        seq_swung = (uint32_t)atoi(host_arg()) % 12u;
        set_dirty = 1;
        return 1;
    }
    if (!strcmp(cmd, "gate")) {
        seq_gated = (uint32_t)atoi(host_arg()) % 12u;
        if (!seq_gated)
            seq_gated = 1;
        set_dirty = 1;
        return 1;
    }
    return 0;
}

#ifdef APP_HOST_REBOOT
/* What real RAM forgets at power-off, forgotten here too: the simulator's statics otherwise walk
 * across a "reboot", and a persistence test would pass on a grid that never left RAM. With this,
 * slice D's test means what it says — the unit comes back holding a bar because the record said so. */
void app_host_reboot(void)
{
    int32_t i;
    seq_hush();                            /* the grid's held note dies with the power */
    seq_run = 0;
    seq_bar = 0;
    seq_pos = 0;
    seq_off = 0;
    seq_sub = 0;
    seq_struck = 0;
    seq_beat = 0;
    rec_run = 0;
    for (i = 0; i < RIFF_STEPS; i++) {
        riff[i].pit = 0;
        riff[i].art = 0;
    }
    for (i = 0; i < 128; i++)
        rec_step_of[i] = -1;
    rec_last_s = -1;
    rec_last_e = 0;
    rec_instep = 0;
    ui.set_row = 0;                      /* slice E: the page's cursor is RAM's too */
    ui.rec_t = 0;
    ui.rec_asked = 0;
    ui.grave_row = 0;
    ui.last_page = 0;
    ui.prev_page = 0;
    memset(crate_ent, 0, sizeof crate_ent);   /* R8 slice 2: the crate's RAM index dies with power; boot rescans */
    crate_live_n = 0;
    crate_buried_n = 0;
    crate_cur = -1;
    crate_rx.on = 0;
    crate_rx.slot = -1;
    crate_rx.len = 0;
    crate_rx.got = 0;
    seq_bars = 4;
    for (i = 0; i < NB; i++)             /* slice B: a thumb that died with the power owes no release */
        ui.hold_t[i] = 0;
    ui.hold_acted = 0;
    ui.hold_asked = 0;
    ui.looking = 0;
    seq_pat = DRUMS_NONE;                  /* zeroed RAM: no pattern, the ANALOG face */
    eng_kit(KIT_ANALOG);
    bank_clear();                         /* slice B: the bank's RAM mirror dies with power; the flash copy
                                           * (if the test saved one) is what the boot reads back */
    save_slot = 0;
}
#endif
#endif

/* one row of a 1-bit mask (MSB is the left pixel) as runs of ink */
static void bits_row(int32_t x, int32_t y, uint8_t bits, uint16_t c)
{
    int32_t b = 0;
    while (b < 8) {
        int32_t s;
        while (b < 8 && !(bits >> (7 - b) & 1u))
            b++;
        s = b;
        while (b < 8 && (bits >> (7 - b) & 1u))
            b++;
        if (b > s)
            cv_rect(x + s, y, b - s, 1, c);
    }
}

/* R4 the stage past eleven: one pose of past11.h, already at panel scale */
static void past_stage(int32_t x0, int32_t y0, int32_t f, uint16_t c)
{
    int32_t y, b;
    for (y = 0; y < PAST_H; y++)
        for (b = 0; b < PAST_W / 8; b++)
            if (PAST_BITS[f][y][b])
                bits_row(x0 + 8 * b, y0 + y, PAST_BITS[f][y][b], c);
}

/* which pose is showing t ms into the collapse (the tag's own dwell: hold, lift, drop, dust) */
static int32_t past_frame(uint32_t t)
{
    int32_t i;
    for (i = 0; i + 1 < PAST_FRAMES; i++) {
        if (t < PAST_MS[i])
            return i;
        t -= PAST_MS[i];
    }
    return PAST_FRAMES - 1;
}

/* THE RIFF, page 7 (re-faced 2026-12-21): the band as a 1-bit portrait. The step grid, its
 * cursor and the kit's tombstone are gone; the three figures turn skull by K1-K3 (tempo,
 * chorus, delay) and K4 (reverb) hangs a field of twinkling sparkles over the band.
 * band.h holds both bitmaps on one grid; the change is a meter, not a dissolve: each
 * figure's skull fills from the top down to a hard line set by its knob (forehead first,
 * the chin last), face below. No dither, no blend row. The header carries the transport at
 * its far right; the strip keeps the rest. */
/* the sparkle field: fixed spots on the portrait's clean background (picked against band.h:
 * no ink within five pixels, so a four-pixel arm never fights a figure's edge). K4 sets how
 * many are lit and how long their arms grow; each twinkles on its own phase, a triangle wave
 * short enough to read as a twinkle at the page's repaint rate. */
#define SPARK_N 47
static const uint8_t SPARK_X[SPARK_N] = {
    110, 132, 102, 182, 208, 149, 216, 91, 167, 150, 225, 149, 93, 168, 229, 58, 99, 149,
    173, 73, 228, 179, 158, 10, 105, 31, 82, 171, 49, 115, 230, 69, 10, 183, 208, 163,
    57, 76, 122, 231, 55, 167, 185, 203, 220, 74, 120
};
static const uint8_t SPARK_Y[SPARK_N] = {
    18, 19, 41, 41, 42, 52, 57, 61, 63, 68, 75, 88, 89, 92, 104, 109, 109, 109, 109, 120,
    122, 125, 126, 127, 127, 131, 136, 139, 140, 140, 143, 147, 149, 159, 161, 162, 163,
    166, 171, 171, 179, 179, 180, 182, 183, 186, 187
};
static void riff_screen(int32_t dx, int32_t dy, uint16_t fg, uint16_t dim, uint16_t hi)
{
    uint8_t rf[BAND_W / 8];
    int32_t x, y, b, level[3];
    uint32_t now = plat_ms();
    (void)hi;
    (void)dim;
    level[0] = (bpm > 80u ? (int32_t)(bpm - 80u) : 0) * (BAND_H + 1) / 165;   /* tempo (left):
                                        * clean at the knob's bottom (80), full skull at 245 */
    for (b = 0; b < 2; b++) {
        int32_t m = mp[4][b + 1];
        level[b + 1] = (m < 0 ? 0 : m > 11 ? 11 : m) * (BAND_H + 1) / 11;     /* chorus, delay */
    }
    for (y = 0; y < BAND_H; y++) {
        for (b = 0; b < BAND_W / 8; b++)
            rf[b] = 0;
        for (x = 0; x < BAND_W; x++) {
            int32_t r = x / (BAND_W / 3);
            int32_t on = y < level[r]                              /* above the line: skull... */
                ? (BAND_SKULL[y][x >> 3] >> (7 - (x & 7))) & 1u
                : (BAND_FACE[y][x >> 3] >> (7 - (x & 7))) & 1u;   /* ...below it: face */
            if (on)
                rf[x >> 3] |= (uint8_t)(0x80u >> (x & 7));
        }
        for (b = 0; b < BAND_W / 8; b++)
            if (rf[b])
                bits_row(dx + 8 * b, y + dy, rf[b], fg);
    }
    if (mp[4][3] > 0) {                       /* K4: the sparkles - count and reach from the knob */
        int32_t n = SPARK_N * mp[4][3] / 11, arm_max = 1 + mp[4][3] / 4;
        for (b = 0; b < n; b++) {
            uint32_t tw = (now / (18u + (uint32_t)(b & 3) * 6u) + (uint32_t)b * 5u) % 18u;
            int32_t br = tw < 9u ? (int32_t)tw : 18 - (int32_t)tw;   /* 0..9, a triangle */
            int32_t a = 1 + br * arm_max / 9;
            if (br < 2)
                continue;                    /* dark half of its twinkle */
            x = SPARK_X[b] + dx;
            y = SPARK_Y[b] + dy;
            cv_rect(x, y, 1, 1, fg);          /* a four-point star: centre and four arms */
            cv_rect(x - a, y, a, 1, fg);
            cv_rect(x + 1, y, a, 1, fg);
            cv_rect(x, y - a, 1, a, fg);
            cv_rect(x, y + 1, 1, a, fg);
        }
    }
}

/* AMP STACK, page 1 (re-faced 2026-12-22, face removed and CRUNCH re-cut 2026-12-23): the
 * portrait is the page. The skull is the picture and K1 tears its ten-pixel diagonal bands (the
 * odd bands slide ±c/3 px along their normal), K2 and K3 tear the picture vertically and
 * horizontally, K4 reveals the clown from the bottom up - all hard cuts and shifted bands, no
 * dither. stack.h holds the two cuts on one grid. The four macro bars retire from this page
 * only: the picture is their meter. */
static void amp_screen(int32_t dx, int32_t dy, uint16_t fg, uint16_t dim, uint16_t hi)
{
    uint8_t rf[STACK_W / 8];
    int32_t x, y, b, c = mp[0][0], r = mp[0][1], sh = mp[0][2], v = mp[0][3];
    int32_t cline = STACK_H - v * STACK_H / 11;  /* K4: the clown, rising from the foot */
    int32_t vtear = r / 3, htear = sh / 3, dtear = c / 3;
    (void)dim;
    (void)hi;
    for (y = 0; y < STACK_H; y++) {
        int32_t off = 0;
        if (htear > 0) {                            /* K3: ten-row bands pulled sideways, alternating */
            int32_t band = y / 10;
            if (band & 1)
                off = (band & 2) ? -htear : htear;
        }
        for (b = 0; b < STACK_W / 8; b++)
            rf[b] = 0;
        for (x = 0; x < STACK_W; x++) {
            /* K1: ten-pixel diagonal bands along x+y; the odd bands slide along their normal
             * (x and y together), alternating direction and flipping every two */
            int32_t dband = (x + y) / 10;
            int32_t d = 0;
            if (dband & 1)
                d = (dband & 2) ? -dtear : dtear;
            int32_t sx = x + d;
            int32_t sy = y + d;                     /* K2: ten-column bands pulled up or down, alternating */
            if (vtear > 0) {
                int32_t band = x / 10;
                if (band & 1)
                    sy += (band & 2) ? -vtear : vtear;
            }
            sx = sx < 0 ? 0 : sx >= STACK_W ? STACK_W - 1 : sx;
            sy = sy < 0 ? 0 : sy >= STACK_H ? STACK_H - 1 : sy;
            int32_t on = sy >= cline
                ? (STACK_CLOWN[sy][sx >> 3] >> (7 - (sx & 7))) & 1u       /* K4's reveal: the clown... */
                : (STACK_SKULL[sy][sx >> 3] >> (7 - (sx & 7))) & 1u;      /* ...else the skull, torn by K1 */
            if (on)
                rf[x >> 3] |= (uint8_t)(0x80u >> (x & 7));
        }
        for (b = 0; b < STACK_W / 8; b++)
            if (rf[b])
                bits_row(dx + 8 * b + off, y + dy, rf[b], fg);
    }
}

/* the keys band retired with R6: no key_cell, no mirror of the keyboard — the header's note and the
 * reader are the trace of what the hand holds. key_cell lives on nowhere; the cells lived nowhere else. */

/* ------------------------------------------------- the LFO and ENV page graphics --- */
/* the shape as the engine sees it (-1..1): stop 0..4, p any phase (wrapped) */
static float lfo_shape_at(int stop, float p)
{
    p -= (float)(int32_t)p;
    switch (stop) {
    case 0: {                                  /* sine-ish: the two parabola halves */
        float x = p < 0.5f ? p * 2.0f : (p - 0.5f) * 2.0f;
        float s = 4.0f * x * (1.0f - x);
        return p < 0.5f ? s : -s;
    }
    case 1:                                    /* triangle */
        return 1.0f - 4.0f * (p < 0.5f ? 0.5f - p : p - 0.5f);
    case 2:
        return 2.0f * p - 1.0f;                 /* saw */
    case 3:
        return p < 0.5f ? 1.0f : -1.0f;         /* square */
    default: {                                 /* S&H: a step an eighth, deterministic */
        int32_t i = (int32_t)(p * 8.0f);
        return (float)((i * 7 + 3) % 11) / 5.0f - 1.0f;
    }
    }
}

/* the preview: `cycles` of the shape at the depth, a solid column where the value jumps; no
 * zero line, and the first column starts at its own sample (no line back to the centre) */
static void lfo_preview(int32_t x, int32_t y, int32_t w, int32_t h, int32_t amp, float cycles,
                        int stop, uint16_t ink)
{
    int32_t i, mid = y + h / 2, py = 0;
    for (i = 0; i < w; i++) {
        float p = (float)i / (float)w * cycles;
        float v = lfo_shape_at(stop, p - (float)(int32_t)p);
        int32_t yy = mid - (int32_t)(v * (float)amp);
        int32_t a = i ? (yy < py ? yy : py) : yy, b = i ? (yy < py ? py : yy) : yy;
        cv_rect(x + i, a, 1, b - a + 2, ink);   /* the jump between columns stays unbroken */
        py = yy;
    }
}

/* the three LFO destinations, 16 x 16 in ASCII ink, drawn at 2x: a gas mask, an ear with its
 * spike, a speaker cab. Authored here because Aseprite was not attached; the shape is the point. */
#define ICON_N 16
static const char *const LFO_ICON[3][ICON_N] = {
    {   /* FILTER: the gas mask (art/lfo-icons.aseprite, cell 1) */
        "................",
        "................",
        "...##########...",
        "..#..........#..",
        "..#.##....##.#..",
        "..#.##....##.#..",
        "..#..........#..",
        "..#....##....#..",
        "..#...####...#..",
        "...#..####..#...",
        "...#..####..#...",
        "....########....",
        ".....######.....",
        ".....#....#.....",
        ".....######.....",
        "................",
    },
    {   /* PITCH: the ear and its spike (cell 2) */
        "................",
        "................",
        "....######......",
        "...########.....",
        "..####..####....",
        "..###....###.##.",
        "..##..##..##.##.",
        "..##.####.###...",
        "..##.#..#.##....",
        "..###.##.###....",
        "...##....##.....",
        "....######......",
        ".....####.......",
        "................",
        "................",
        "................",
    },
    {   /* AMP: the speaker cab (cell 3) */
        "................",
        "................",
        "..############..",
        "..#..........#..",
        "..#..######..#..",
        "..#.#......#.#..",
        "..#.#.####.#.#..",
        "..#.#.#..#.#.#..",
        "..#.#.#..#.#.#..",
        "..#.#.####.#.#..",
        "..#.#......#.#..",
        "..#..######..#..",
        "..#..........#..",
        "..############..",
        "................",
        "................",
    },
};

static void icon_draw(int32_t x, int32_t y, int which, int32_t s, uint16_t ink)
{
    int32_t r, c;
    for (r = 0; r < ICON_N; r++)
        for (c = 0; c < ICON_N && LFO_ICON[which][r][c]; c++)
            if (LFO_ICON[which][r][c] == '#')
                cv_rect(x + c * s, y + r * s, s, s, ink);
}

/* the 16 x 16 waveform icon for mp[2][2] (lfo_shapes.h): the shape it wears, red at eleven */
static void shape_icon(int32_t x, int32_t y, int32_t p, uint16_t ink)
{
    int32_t row, b;
    p = p < 0 ? 0 : p > SHAPE_N - 1 ? SHAPE_N - 1 : p;
    for (row = 0; row < SHAPE_H; row++)
        for (b = 0; b < SHAPE_W / 8; b++)
            bits_row(x + 8 * b, y + row, SHAPE_BITS[p][row][b], ink);
}

/* one icon-led macro meter row: the 24 x 24 motif at x, its label, eleven chunky segments and the
 * value right-aligned. Shared by the standard macro pages (draw) and the LFO page's K1/K2. */
static void meter_row(int32_t x, int32_t y, int which, int32_t p, const char *label,
                       uint16_t fg, uint16_t dim, uint16_t hi, uint16_t red)
{
    char t[8];
    int32_t row, b;
    uint16_t empty = set.glove ? C_GRAY : dim;   /* NONE MORE BRIGHT: a light track under the black fill */
    for (row = 0; row < METER_H; row++)
        for (b = 0; b < METER_W / 8; b++)
            if (METER_BITS[which][row][b])
                bits_row(x + 8 * b, y + 8 + row, METER_BITS[which][row][b], p >= 11 ? red : hi);
    cv_text(x + 32, y, &FONT_XS, label, dim);
    for (b = 0; b < 11; b++)
        cv_rect(x + 32 + b * 18, y + 14, 16, 12, b < p ? (p >= 11 ? red : hi) : empty);
    int_text(p, t);
    cv_text(x + 228 - text_w(&FONT_XS, t), y + 2, &FONT_XS, t, p >= 11 ? red : fg);
}

/* the LFO page in its two halves: 1/2 RATE + SHAPE over the wave, 2/2 AMOUNT + the three
 * destination cells (the selected one framed, each with its own meter) */
static void lfo_screen(int32_t dx, int32_t dy, uint16_t fg, uint16_t dim, uint16_t hi, uint16_t red)
{
    int32_t i, b, x, y, p;
    uint16_t empty = set.glove ? C_GRAY : dim;
    if (!ui.lfo_sub) {
        p = mp[2][0];                          /* K1 RATE */
        y = 8 + dy;
        meter_row(6 + dx, y, METER_SWORD, p, "K1 RATE", fg, dim, hi, red);
        i = lfo_shape_stop(mp[2][2]);           /* K3 SHAPE: its label over the wave, no bar */
        x = 6;
        cv_text(x + dx, 68 + dy, &FONT_XS, "SHAPE", dim);
        x += text_w(&FONT_XS, "SHAPE") + 5;
        cv_text(x + dx, 68 + dy, &FONT_XS, "K3", hi);
        x += text_w(&FONT_XS, "K3") + 5;
        cv_text(x + dx, 68 + dy, &FONT_XS, LSHAPE_NAME[i], fg);
        x += text_w(&FONT_XS, LSHAPE_NAME[i]) + 6;
        shape_icon(x + dx, 68 + dy, mp[2][2], mp[2][2] >= 11 ? red : hi);
        lfo_preview(6 + dx, 88 + dy, 228, 96, 36, 1.0f + (float)(mp[2][0] / 4), i, hi);
    } else {
        p = mp[2][1];                          /* K2 AMOUNT: the selected destination's */
        y = 8 + dy;
        meter_row(6 + dx, y, METER_SWORD, p, "K2 AMOUNT", fg, dim, hi, red);
        cv_text(6 + dx, 48 + dy, &FONT_XS, "K4 DEST", dim);
        for (i = 0; i < 3; i++) {               /* the three destinations, all live, one edited */
            int sel = i == (int32_t)lfo_dest;
            x = 6 + i * 78 + dx;
            if (sel) {                         /* the frame is the selector's ink */
                cv_line(x, 64 + dy, x + 71, 64 + dy, hi);
                cv_line(x, 142 + dy, x + 71, 142 + dy, hi);
                cv_line(x, 64 + dy, x, 142 + dy, hi);
                cv_line(x + 71, 64 + dy, x + 71, 142 + dy, hi);
            }
            icon_draw(x + 20, 70 + dy, i, 2, sel ? hi : dim);
            cv_text(x + (72 - text_w(&FONT_XS, LDEST_NAME[i])) / 2, 108 + dy, &FONT_XS,
                    LDEST_NAME[i], sel ? hi : dim);
            for (b = 0; b < 11; b++)            /* its amount, a small meter */
                cv_rect(x + 14 + b * 4, 126 + dy, 3, 6, b < lfo_amt[i] ? (sel ? hi : fg) : empty);
        }
    }
}

/* ENV: four frames in our ink, a block meter each: the stock layout, drawn Spinal Synth */
static void env_screen(int32_t dx, int32_t dy, uint16_t fg, uint16_t dim, uint16_t hi, uint16_t red)
{
    int32_t i, b;
    char t[8];
    uint16_t empty = set.glove ? C_GRAY : dim;   /* NONE MORE BRIGHT: a light track under the black fill */
    for (i = 0; i < 4; i++) {
        int32_t x = 6 + (i & 1) * 117 + dx, y = 8 + (i >> 1) * 94 + dy;
        int32_t p = mp[3][i];
        cv_line(x, y, x + 110, y, dim);         /* the frame */
        cv_line(x, y + 85, x + 110, y + 85, dim);
        cv_line(x, y, x, y + 85, dim);
        cv_line(x + 110, y, x + 110, y + 85, dim);
        cv_text(x + 5, y + 5, &FONT_XS, MAC_NAME[3][i], fg);
        int_text(p, t);
        cv_text(x + 105 - text_w(&FONT_XS, t), y + 5, &FONT_XS, t, p >= 11 ? red : dim);
        for (b = 0; b < 12; b++)                /* the meter: twelve blocks, six over six */
            cv_rect(x + 23 + (b % 6) * 11, y + 34 + (b / 6) * 20, 9, 14, b < p ? hi : empty);
    }
}

/* ------------------------------------------------- the crate and graveyard screens --- */
/* the tombstone, 16 x 20, drawn 1x in the graveyard's list and 2x when it is empty */
#define TOMB_W 16
#define TOMB_H 20
static const char *const TOMB_ICON[TOMB_H] = {
    "................",
    ".....######.....",
    "...##########...",
    "..############..",
    "..###......###..",
    "..###......###..",
    "..###..##..###..",
    "..###..##..###..",
    "..###..##..###..",
    "..###......###..",
    "..###..##..###..",
    "..###..##..###..",
    "..###......###..",
    "..############..",
    "..############..",
    "..############..",
    "..############..",
    ".##############.",
    ".##############.",
    "................",
};
static void tomb_draw(int32_t x, int32_t y, int32_t s, uint16_t ink)
{
    int32_t r, c;
    for (r = 0; r < TOMB_H; r++)
        for (c = 0; c < TOMB_W && TOMB_ICON[r][c]; c++)
            if (TOMB_ICON[r][c] == '#')
                cv_rect(x + c * s, y + r * s, s, s, ink);
}

/* THE CRATE, page 8: the sleeve window (240 x 140, the cover 1:1 and centred, clipped past 140 rows),
 * then name, tagline, counter, envelope/slot (or EDITED) and the bar cursor while playing */
static void crate_screen(int32_t dx, int32_t dy, uint16_t fg, uint16_t dim, uint16_t hi)
{
    const uint8_t *p;
    char t[24];
    int32_t x, y, b;
    if (crate_cur < 0 || crate_cur >= (int)APP_CRATE_SLOTS || crate_ent[crate_cur].state != CRATE_LIVE) {
        cv_text((240 - text_w(&FONT_B, "CRATE EMPTY")) / 2 + dx, 76 + dy, &FONT_B, "CRATE EMPTY", hi);
        if (crate_buried_n) {
            int_text((int32_t)crate_buried_n, t);
            text_cat(t, " BURIED");
            cv_text((240 - text_w(&FONT_XS, t)) / 2 + dx, 104 + dy, &FONT_XS, t, dim);
        } else
            cv_text((240 - text_w(&FONT_XS, "NO RECORDS")) / 2 + dx, 104 + dy, &FONT_XS, "NO RECORDS", dim);
        return;
    }
    p = crate_payload(crate_cur);
    if (!p) {
        cv_text((240 - text_w(&FONT_B, "BAD RECORD")) / 2 + dx, 76 + dy, &FONT_B, "BAD RECORD", hi);
        return;
    }
    if (crate_ent[crate_cur].cover_w && crate_ent[crate_cur].cover_h) {
        int32_t cw = crate_ent[crate_cur].cover_w, ch = crate_ent[crate_cur].cover_h;
        const uint8_t *bits = p + SPN_COVER_OFF;
        int32_t x0 = cw < 240 ? (240 - cw) / 2 : 0, y0 = ch < 140 ? (140 - ch) / 2 : 0;
        for (y = 0; y < ch && y0 + y < 140; y++) {
            uint8_t row[SPN_COVER_MAX / 8];
            memset(row, 0, sizeof row);
            for (x = 0; x < cw; x++) {
                uint32_t bit = (uint32_t)(y * cw + x);
                if (bits[bit >> 3] >> (7u - (bit & 7u)) & 1u)
                    row[x >> 3] |= (uint8_t)(0x80u >> (x & 7));
            }
            for (b = 0; b < (cw + 7) / 8; b++)
                if (row[b])
                    bits_row(dx + x0 + 8 * b, dy + y0 + y, row[b], fg);
        }
    }
    cv_text(6 + dx, 142 + dy, &FONT_B, crate_ent[crate_cur].name, hi);
    int_text(crate_pos(crate_cur), t);
    text_cat(t, "/");
    {
        char u[8];
        int_text((int32_t)crate_live_n, u);
        text_cat(t, u);
    }
    cv_text(234 - text_w(&FONT_XS, t) + dx, 144 + dy, &FONT_XS, t, dim);
    cv_text(6 + dx, 160 + dy, &FONT_XS, (const char *)(p + SPN_TAG_OFF), dim);
    cv_text(6 + dx, 176 + dy, &FONT_XS, crate_ent[crate_cur].len <= 4096u ? "4 KB FILLER" : "8 KB SLEEVE", dim);
    if (set_dirty) {
        cv_text(234 - text_w(&FONT_XS, "EDITED") + dx, 176 + dy, &FONT_XS, "EDITED", hi);
    } else {
        t[0] = 'S'; t[1] = 'L'; t[2] = 'O'; t[3] = 'T'; t[4] = ' ';
        int_text(crate_cur + 1, t + 5);
        cv_text(234 - text_w(&FONT_XS, t) + dx, 176 + dy, &FONT_XS, t, dim);
    }
    if (seq_run)
        for (x = 0; x < 16; x++)
            cv_rect(6 + x * 8 + dx, 190 + dy, 6, 4, (seq_here() & 15u) == (uint32_t)x ? hi : C_GRAY);
}

/* GRAVEYARD, page 9: one tombstone per buried slot, windowed like the settings list */
static void grave_screen(int32_t dx, int32_t dy, uint16_t fg, uint16_t dim, uint16_t hi)
{
    char t[24];
    int32_t i, top;
    if (!crate_buried_n) {
        tomb_draw(120 - TOMB_W + dx, 40 + dy, 2, dim);
        cv_text((240 - text_w(&FONT_B, "GRAVEYARD EMPTY")) / 2 + dx, 108 + dy, &FONT_B, "GRAVEYARD EMPTY", hi);
        return;
    }
    top = (int32_t)ui.grave_row - 3;
    if (top > (int32_t)crate_buried_n - 8)
        top = (int32_t)crate_buried_n - 8;
    if (top < 0)
        top = 0;
    for (i = 0; i < 8; i++) {
        int32_t r = top + i, y = 4 + i * 22 + dy;
        int slot = grave_slot_at((int)r), cur = r == (int32_t)ui.grave_row;
        if (slot < 0)
            continue;
        if (cur)
            cv_rect(0, y + 4, 3, 10, hi);
        tomb_draw(8 + dx, y, 1, cur ? hi : dim);
        cv_text(30 + dx, y + 2, &FONT_XS, crate_ent[slot].name, cur ? hi : fg);
        t[0] = 'S'; t[1] = 'L'; t[2] = 'O'; t[3] = 'T'; t[4] = ' ';
        int_text(slot + 1, t + 5);
        cv_text(234 - text_w(&FONT_XS, t) + dx, y + 2, &FONT_XS, t, dim);
    }
    for (i = 0; i < (int32_t)crate_buried_n; i++) {
        int32_t ty = crate_buried_n > 1 ? 4 + i * 164 / (int32_t)(crate_buried_n - 1) : 4;
        int in = i >= top && i < top + 8;
        cv_rect(236, ty, 2, in ? 10 : 5, in ? hi : dim);
    }
    cv_text(6 + dx, 182 + dy, &FONT_XS, "HOLD REC TO CLEAR", dim);
}

static void draw(void)
{
    char t[24];
    ui.splash_until = 0;                        /* the UI is on the screen: the splash is done */
    int32_t note = voice_note;
    uint32_t i, now = plat_ms(), pct = plat_master() * 100u / 4096u;
    uint16_t bg = set.glove ? C_WHITE : C_BLACK;         /* SMELL THE GLOVE: none more bright */
    uint16_t fg = set.glove ? C_BLACK : C_WHITE;
    uint16_t hi = fg;                                    /* the ink is the accent: strict black-and-white... */
    uint16_t dim = set.glove ? C_LINE : C_DIM;
    uint16_t red = RGB(210, 40, 40);                     /* ...and the one red belongs to eleven */
    if (set.page == 1 || set.page == NPAGE_RIFF || set.page == NPAGE_CRATE || set.page == NPAGE_GRAVE) {
        /* the picture pages keep the blackout: an inverted halftone reads as mud, so GLO's
         * NONE MORE BRIGHT does not reach them (the hand's word, 2026-12-22) */
        bg = C_BLACK;
        fg = C_WHITE;
        hi = fg;
        dim = C_DIM;
    }
    float vol11 = (float)plat_master() * 11.0f / 4096.0f;
    int32_t dx = 0, dy = 0;                               /* the shake: a few pixels of admission */
    if (now < ui.shake_until) {
        uint32_t r = (now / 30u) % 3u;
        dx = r == 0u ? -2 : r == 1u ? 2 : 0;
        dy = (now / 40u) % 3u == 0u ? 2 : 0;
        ui.redraw = 1;                                    /* while it lasts, it moves */
    }
    /* the header: the page, or a message for a moment; the note and the 11 on the right */
    cv_begin(240, 28, bg);
    if (now < ui.msg_until) {
        int32_t x = cv_text(6 + dx, 4 + dy, &FONT_B, ui.msg[0], fg);
        cv_text(x + 6, 4 + dy, &FONT_B, ui.msg[1], vol11 > 10.0f ? red : hi);
    } else {
        if (plat_buttons() >> B_EDIT & 1u) {   /* R5 the gate: hold EDIT and the load meter takes the wave's row
                                                * (y 17 was tried and its digits clipped the band's foot) */
            char u[16];
            u[0] = 0;
            text_cat(u, "CPU ");
            int_text((int32_t)plat_cpu_pct(), t);
            text_cat(u, t);
            if (plat_xruns()) {                /* dropped blocks would say the truth the % cannot */
                text_cat(u, " X");
                int_text((int32_t)plat_xruns(), t);
                text_cat(u, t);
            }
            if (plat_cpu_khz() >= 1000u) {     /* the clock the start left: 360 stock, 396 when the raise held */
                text_cat(u, "@");
                int_text((int32_t)(plat_cpu_khz() / 1000u), t);
                text_cat(u, t);
            }
            cv_text(6 + dx, 4 + dy, &FONT_XS, PAGE_NAME[set.page - 1], dim);
            cv_text(6 + dx, 13 + dy, &FONT_XS, u, hi);
        } else if (ui.modal_until) {
            cv_text(6 + dx, 4 + dy, &FONT_B, "ONE LOUDER", fg);      /* the caption; the meter keeps the red */
        } else {
            cv_text(6 + dx, 4 + dy, &FONT_XS, PAGE_NAME[set.page - 1], dim);
            if (set.page == 3) {                /* the LFO's half, where the stock panel puts it: by the mode's name */
                char sub[4];
                sub[0] = (char)('1' + ui.lfo_sub);
                sub[1] = '/';
                sub[2] = '2';
                sub[3] = 0;
                cv_text(6 + dx + text_w(&FONT_XS, PAGE_NAME[2]) + 6, 4 + dy, &FONT_XS, sub, dim);
            }
            cv_text(6 + dx, 13 + dy, &FONT_XS, WAVE_NAME[set.wave], dim);
        }
        if (set.page == NPAGE_RIFF || set.page == NPAGE_CRATE) {   /* the transport, at the header's far right */
            if (seq_run) {
                cv_rect(229 + dx, 8 + dy, 2, 10, hi);
                cv_rect(234 + dx, 8 + dy, 2, 10, hi);
            } else {
                for (i = 0; i < 5; i++)
                    cv_rect(229 + dx + (int32_t)i, 8 + dy + (int32_t)i, 1, 10 - 2 * (int32_t)i, hi);
            }
        }
        if (note >= 0) {
            note_name(note, t);
            i = ((set.page == NPAGE_RIFF || set.page == NPAGE_CRATE) ? 223 : 234) - text_w(&FONT_B, t);
            cv_text((int32_t)i + dx, 6 + dy, &FONT_B, t, hi);
        }
    }
    if (vol11 > 10.0f)
        cv_text(234 - text_w(&FONT_XS, "11") + dx, 4 + dy, &FONT_XS, "11", red);
    cv_blit(0, 0);
    /* the body: four macro rows across the width — or the stones coming down, which is all there is.
     * R6: the keys band retired — the hand has a real keyboard under the screen and the mirror only
     * ate sixty rows — so this band is 212 tall, and a thin status strip lives along its own foot. */
    cv_begin(240, 212, bg);
    if (ui.modal_until) {
        past_stage((240 - PAST_W) / 2, 30, ui.modal_frame, fg);   /* the stones, centred in the taller band */
    } else if (set.page == NPAGE_SET) {
        char v[24];
        int32_t top = (int32_t)ui.set_row - 3;    /* UI slice C: twelve lines, eight fit under the
                                                   * band — the window centres on the cursor and
                                                   * clamps at both ends, so the head and the foot
                                                   * of the list always sit true */
        if (top < 0)
            top = 0;
        if (top > NSET - 8)
            top = NSET - 8;
        for (i = 0; i < 8; i++) {                 /* one cursor, room to breathe, scrolled */
            int32_t r = top + i, y = 2 + i * 24 + dy, cur = r == (int32_t)ui.set_row;
            if (cur)
                cv_rect(0, y + 1, 3, 10, hi);
            cv_text(8 + dx, y, &FONT_XS, SET_NAME[r], cur ? hi : dim);
            cv_text(126 + dx, y, &FONT_XS, settings_value(v, (int)r), cur ? hi : fg);
        }
        /* the position ink: a tick down the right edge per line, the window's span lit — twelve
         * rows told without a number stealing a cell (D5: this ink is for the panel to judge) */
        for (i = 0; i < NSET; i++)
            cv_rect(236, 2 + (int32_t)i * 15, 2, 10,
                    (int32_t)i >= top && (int32_t)i < top + 8 ? hi : dim);
        if (seq_run) {                                 /* the bar still says it is rolling, under the list */
            for (i = 0; i < 16; i++)
                cv_rect(6 + (int32_t)i * 8, 187, 6, 5, (seq_here() & 15u) == (uint32_t)i ? hi : C_GRAY);
        }
    } else if (set.page == NPAGE_RIFF) {                   /* UI slice A: the lens grown up — page 7 */
        riff_screen(dx, dy, fg, dim, hi);
    } else if (set.page == NPAGE_CRATE) {                 /* R8 slice 2: the record player — page 8 */
        crate_screen(dx, dy, fg, dim, hi);
    } else if (set.page == NPAGE_GRAVE) {                 /* ... and its graveyard — page 9 */
        grave_screen(dx, dy, fg, dim, hi);
    } else if (set.page == 1) {                            /* page 1: the portrait, its knobs the transformations */
        amp_screen(dx, dy, fg, dim, hi);
    } else {
        if (set.page == 4) {                                /* ENV: the stock's four frames, our ink */
            env_screen(dx, dy, fg, dim, hi, red);
        } else if (set.page == 3) {                         /* LFO: its two halves, our ink */
            lfo_screen(dx, dy, fg, dim, hi, red);
        } else {
            for (i = 0; i < 4u; i++) {
                int32_t y = 8 + (int32_t)i * 42 + dy, p = mp[set.page - 1][i];   /* forty-two apart: the band grew */
                int32_t which = (set.page == 2 ? 0 : 4) + (int32_t)i;
                meter_row(6 + dx, y, which, p, MAC_NAME[set.page - 1][i], fg, dim, hi, red);
            }
        }
        if (seq_run) {                                   /* the bar's cursor, along the band's foot */
            for (i = 0; i < 16; i++)
                cv_rect(6 + (int32_t)i * 8, 187, 6, 5, (seq_here() & 15u) == (uint32_t)i ? hi : C_GRAY);
        }
    }
    /* the status strip: one thin line along the band's foot — what the keys band knew, kept.
     * OCT, the lock, the hand's switches, the last cable's bytes, the pot's number: measured widths,
     * drawn left to right, VOL pinned right; the MIDI group keeps just its port when the line runs
     * short (the reader still speaks the whole message). */
    if (!ui.modal_until) {
        static const char *const PORT[NPORTS] = {"USB", "BLE", "TRS"};
        static const char HEX[] = "0123456789ABCDEF";
        int32_t x = 4, sy = 198 + dy, vx, room;
        char h[12];
        octave_text(t);
        cv_text(x + dx, sy, &FONT_XS, "OCT", dim);
        x += text_w(&FONT_XS, "OCT") + 4;
        cv_text(x + dx, sy, &FONT_XS, t, hi);
        x += text_w(&FONT_XS, t) + 10;
        if (set.locked && set.wave != 1) {
            char kname[8];
            note_name(60 + (int32_t)set.tonic, kname);
            cv_text(x + dx, sy, &FONT_XS, kname, hi);
            x += text_w(&FONT_XS, kname) + 4;
            cv_text(x + dx, sy, &FONT_XS, MODE_NAME[set.mode], hi);
            x += text_w(&FONT_XS, MODE_NAME[set.mode]) + 10;
        } else {
            cv_text(x + dx, sy, &FONT_XS, "FREE", dim);
            x += text_w(&FONT_XS, "FREE") + 10;
        }
        if (set.mute) {
            cv_text(x + dx, sy, &FONT_XS, "MUTE", hi);
            x += text_w(&FONT_XS, "MUTE") + 8;
        }
        if (set.pinch) {
            cv_text(x + dx, sy, &FONT_XS, "PINCH", hi);
            x += text_w(&FONT_XS, "PINCH") + 8;
        }
        int_text((int32_t)pct, h);
        text_cat(h, "%");
        if (vol11 > 10.0f) {
            h[0] = '1';
            h[1] = '1';
            h[2] = 0;
            vx = 236 - text_w(&FONT_XS, h);
            cv_text(vx + dx, sy, &FONT_XS, h, red);
        } else {
            vx = 236 - text_w(&FONT_XS, h);
            cv_text(vx + dx, sy, &FONT_XS, h, hi);
        }
        room = vx - x - 8;
        if (midi_count && room > 0) {          /* the last cable's word, as much of it as fits */
            uint32_t m = midi_last, b;
            const char *pp = midi_last_port < NPORTS ? PORT[midi_last_port] : "";
            int32_t wp = text_w(&FONT_XS, pp);
            for (b = 0; b < 3u; b++) {         /* the three bytes, tight: 903C64 */
                uint32_t v = (m >> (8u + 8u * b)) & 0xFFu;
                h[2 * b] = HEX[v >> 4];
                h[2 * b + 1] = HEX[v & 15u];
            }
            h[6] = 0;
            cv_text(x + dx, sy, &FONT_XS, pp, hi);
            if (room >= wp + text_w(&FONT_XS, h) + 4)
                cv_text(x + wp + 4 + dx, sy, &FONT_XS, h, dim);
        }
    }
    cv_blit(0, 28);
}

/* R4/R7 the splash: the Stonehenge scene (splash.h, from art/png2splash.py). White runs
 * painted down the screen in twenty-row bands; it holds for SPLASH_MS, and anything the
 * player does sooner (a key, a message) hands the screen to the UI, which is fine: they're here. */
static void splash_show(void)
{
    int32_t band, y, x;
    for (band = 0; band < SPLASH_H; band += 20) {
        cv_begin(240, 20, C_BLACK);
        for (y = band; y < band + 20; y++) {
            x = 0;
            while (x < SPLASH_W) {
                int32_t run;
                if (!(SPLASH_BITS[y][x >> 3] >> (7 - (x & 7)) & 1u)) {
                    x++;
                    continue;
                }
                for (run = 0; x + run < SPLASH_W && (SPLASH_BITS[y][x + run >> 3] >> (7 - ((x + run) & 7)) & 1u); run++);
                cv_rect(x, y - band, run, 1, C_WHITE);
                x += run;
            }
        }
        cv_blit(0, band);
    }
}

void app_ui_init(void)
{
    touch_on(1);                             /* velocity and pressure: the keys' readings on */
    lcd_fill(0, 0, 240, 240, C_BLACK);
    splash_show();                           /* the stones: held until SPLASH_MS, the UI takes over after */
    ui.splash_until = plat_ms() + SPLASH_MS;
}

/* the mirror's call (app.h APP_REDRAW): rows were lost or asked for whole — the next app_frame paints
 * the panel again, and the mirror captures the blits (device/mirror.c) */
void app_redraw(void) { ui.redraw = 1; }

void app_frame(void)
{
    static uint32_t last_pct, lit_until, last_ble, last_midi;
    uint32_t i, now = plat_ms(), pct = plat_master() * 100u / 4096u;
    if (ui.splash_until && now >= ui.splash_until) {   /* the stones gave way: paint the UI */
        ui.splash_until = 0;
        ui.redraw = 1;
    }
    input();
    cc_service();                          /* slice C: the CC ring drains here, two a frame */
    /* R4 eleven: the pot crossing past ten brings the stones down, once. Only backing the pot off
     * the top rearms them, so riding eleven shakes the dust rather than replaying the gag. */
    {
        uint32_t m = plat_master();
        if (m > 3723u && !ui.modal_hot) {                 /* 3724 of 4096 is 10.0 on the house scale */
            ui.modal_hot = 1;
            ui.modal_until = now + PAST_TOTAL_MS;
            ui.modal_frame = -1;
            app_say("ONE LOUDER", "");
        } else if (m < 3538u)                            /* and 9.5 has been reached again */
            ui.modal_hot = 0;
        if (ui.modal_until) {
            if (now >= ui.modal_until) {
                ui.modal_until = 0;
                ui.redraw = 1;                           /* the dust settles: the meters come back */
            } else {
                int32_t f = past_frame(PAST_TOTAL_MS - (ui.modal_until - now));
                if (f != ui.modal_frame) {               /* one redraw a pose, not one a frame */
                    ui.modal_frame = f;
                    ui.redraw = 1;
                }
            }
        }
    }
    speak();
    for (i = 0; i < NE; i++)                 /* an encoder's light goes out */
        if (ui.turned_at[i] && now - ui.turned_at[i] < 400u && now > lit_until)
            lit_until = ui.turned_at[i] + 300u;
    if (lit_until && now >= lit_until) {
        lit_until = 0;
        ui.redraw = 1;
    }
    if (FM1B_BLE_CENTRAL) {                  /* looking: a device found is named at once (REC connects to it) */
        static int found;
        int n = ui.looking ? btdev_count() : 0, ev;
        btdev_page(ui.looking && !set.ble_off);
        if (n > found && btdev_pick() < n)
            ble_device_say();
        found = n;
        while ((ev = btdev_event()) != BTDEV_NONE)   /* a device connected, given up or lost */
            if (ev == BTDEV_CONNECTED || ev == BTDEV_NO_ANSWER || ev == BTDEV_LOST)
                app_say("DEVICE", btdev_word(ev));
    }
    if (midi_count != last_midi) {
        last_midi = midi_count;
        ui.redraw = 1;
    }
    if (ui.shake_until && now >= ui.shake_until) {   /* the shake is over: one last still frame */
        ui.shake_until = 0;
        ui.redraw = 1;
    }
    if (pct != last_pct || (uint32_t)(plat_ble_connected() | plat_ble_device() << 1) != last_ble ||
        (ui.msg_until && now >= ui.msg_until)) {
        last_pct = pct;
        last_ble = (uint32_t)(plat_ble_connected() | plat_ble_device() << 1);
        if (now >= ui.msg_until)
            ui.msg_until = 0;
        ui.redraw = 1;
    }
    if (seq_run) {                         /* R5 the cursor ticks with the clock — but throttled: the strip and
                                          * the lens want a moving beat, not a repaint every edge. A full panel
                                          * paint at 16 Hz on top of an 80 % render starved the UI context on
                                          * the device (buttons went dead seconds at a time, slice F's hardware
                                          * pass: "the drums don't stop"). Four a second reads as moving and
                                          * leaves the panel answering the hand. The audio is sample-accurate
                                          * anyway: this is only the picture of the beat. */
        static uint32_t last_bar, tick_t;
        if (seq_bar != last_bar && now - tick_t >= 250u) {
            last_bar = seq_bar;
            tick_t = now;
            ui.redraw = 1;
        }
    }
    if (set.page == NPAGE_RIFF && mp[4][3] > 0 && !ui.modal_until) {   /* the sparkles twinkle:
                                        * the riff page repaints ~11 times a second, and only while
                                        * K4 (reverb) asks for it. The same panel-starvation rule
                                        * as the beat's cursor: a slow paint, never a frame's. */
        static uint32_t pulse_t;
        if (now - pulse_t >= 90u) {
            pulse_t = now;
            ui.redraw = 1;
        }
    }
    if (ui.redraw) {
        if (ui.splash_until) return;           /* the stones hold the screen; the UI paints when they leave */
        ui.redraw = 0;
        draw();
    }
}

/* ------------------------------------------------------------ companion --- */
/* the computer's side (fm1.toml companion = true: docs/COMPANION.md): the saved settings are a file a page can
 * download and send back (app.h APP_FILE_OBJS); the platform checks a file whole before it saves it */
int app_file_busy(void) { return 0; }   /* (nothing plays on its own here: a file may come at any time) */
void app_file_changed(uint32_t obj)      /* the computer replaced a file: use it */
{
    if (obj == OBJ_SETTINGS) {
        crate_detach();                   /* R8 slice 2: a settings file from the computer replaces the worn record */
        settings_load();
        settings_apply();                /* slice D: the sent record is the instrument now, grid and all */
        set_dirty = 0;
        if (set.crate < APP_CRATE_SLOTS && crate_ent[set.crate].state == CRATE_LIVE)
            crate_wear(set.crate, 0);   /* the file names a live crate slot: wear it, as boot does */
        else
            set.crate = 0xFFu;
    } else if (obj == OBJ_PATCH) {        /* slice B: the user bank, names included (the panel has no keys) */
        bank_load();
        if (set.patch >= NPATCH)
            patch_load(set.patch);       /* the worn slot may be the one the computer just rewrote */
    } else {
        return;
    }
    ui.redraw = 1;
}

#ifdef PLAT_HOST
int app_expect(const char *what, int *got)
{
    if (!strcmp(what, "octave"))
        *got = set.octave;
    else if (!strcmp(what, "wave"))
        *got = set.wave;
    else if (!strcmp(what, "note"))
        *got = voice_note;
    else if (!strcmp(what, "dirty"))
        *got = set_dirty;
    else if (!strcmp(what, "live"))          /* voices the engine holds: poly 6, unison 3 */
        *got = eng_live();
    else if (!strcmp(what, "uni"))
        *got = eng_get(P_UNI) >= 0.75f;
    else if (!strcmp(what, "splash"))
        *got = ui.splash_until != 0;            /* the stones still own the screen */
    else if (!strcmp(what, "cut"))
        *got = mp[0][0];                     /* CRUNCH is the sole home of cutoff now */
    else if (!strcmp(what, "reso"))
        *got = mp[0][1];                     /* REZO: resonance and env 2 */
    else if (!strcmp(what, "drv"))
        *got = mp[0][3];
    else if (!strcmp(what, "att"))           /* page 4's live engine parameters, not just the dials */
        *got = (int)(eng_get(P_ATT) * 11.0f + 0.5f);
    else if (!strcmp(what, "dec"))
        *got = (int)(eng_get(P_DEC) * 11.0f + 0.5f);
    else if (!strcmp(what, "sus"))
        *got = (int)(eng_get(P_SUS) * 11.0f + 0.5f);
    else if (!strcmp(what, "rel"))
        *got = (int)(eng_get(P_REL) * 11.0f + 0.5f);
    else if (!strcmp(what, "fmode"))
        *got = (int)fmode;
    else if (!strcmp(what, "chor"))
        *got = mp[4][1];                     /* RIFF & FX is page 5 */
    else if (!strcmp(what, "del"))
        *got = mp[4][2];
    else if (!strcmp(what, "rev"))
        *got = mp[4][3];
    else if (!strcmp(what, "wah"))
        *got = mp[3][1];
    else if (!strcmp(what, "tempo"))
        *got = (int)bpm;
    else if (!strcmp(what, "page"))
        *got = set.page;
    else if (!strcmp(what, "lock"))
        *got = set.locked;
    else if (!strcmp(what, "mode"))
        *got = set.mode;
    else if (!strcmp(what, "tonic"))
        *got = set.tonic;
    else if (!strcmp(what, "mute"))
        *got = set.mute;
    else if (!strcmp(what, "pinch"))
        *got = set.pinch;
    else if (!strcmp(what, "glove"))
        *got = set.glove;
    else if (!strcmp(what, "vol11"))
        *got = (int)(plat_master() * 11u / 4096u);   /* the house scale: 11 when the pot is at its end */
    else if (!strcmp(what, "modal"))
        *got = ui.modal_until != 0;                   /* the stones are coming down over the screen */
    else if (!strcmp(what, "modalf"))
        *got = ui.modal_until ? ui.modal_frame + 1 : 0;   /* which pose is up: 1 .. 4, 0 none */
    else if (!strcmp(what, "vel"))           /* the last key's velocity and pressure */
        *got = ui.vel[ui.last_key];
    else if (!strcmp(what, "prs"))
        *got = ui.prs[ui.last_key];
    else if (!strncmp(what, "turns", 5))    /* turnsN: encoder N's count (plat.h EN_*) */
        *got = ui.turns[atoi(what + 5) % NE];
#ifdef PLAT_HOST
    else if (!strcmp(what, "riff_bad"))     /* the script's "riff TEXT": -1 when it was a grid */
        *got = riff_bad;
    else if (!strcmp(what, "riff_len"))
        *got = riff_len;                    /* the text back out, in characters */
    else if (!strcmp(what, "riff_match"))   /* "riff_eq TEXT": the same text, or the untidy one? */
        *got = riff_match;
    else if (!strncmp(what, "riff_step", 9))    /* riff_stepN: the step as pitch | art << 8 */
        *got = riff[atoi(what + 9) % RIFF_STEPS].pit | (riff[atoi(what + 9) % RIFF_STEPS].art << 8);
    else if (!strncmp(what, "riff_rat", 8))     /* riff_ratN: how many hits step N is cut into */
        *got = riff_ratchet(&riff[atoi(what + 8) % RIFF_STEPS]);
    else if (!strcmp(what, "seq"))         /* R5 the clock: running, and where it is */
        *got = seq_run;
    else if (!strcmp(what, "rec"))         /* R5 the recorder: punching in over the grid */
        *got = (int)rec_run;
    else if (!strcmp(what, "cpu"))         /* the load meter itself (real numbers come from the unit) */
        *got = (int)plat_cpu_pct();
    else if (!strcmp(what, "seqpos"))
        *got = seq_here();
    else if (!strcmp(what, "seqbar"))
        *got = (int)(seq_bar / 16u) + 1;
    else if (!strcmp(what, "seqpat"))
        *got = (int)seq_pat;
    else if (!strcmp(what, "setsize"))   /* R5 slice D: the settings record, bytes and all (SPN4 took 144 to 148) */
        *got = (int)sizeof set;
    else if (!strcmp(what, "patch"))     /* R6 slice A: the Setlist row worn */
        *got = (int)set.patch;
    else if (!strncmp(what, "mac", 3))   /* macN: macro N (page*4+slot), the table's own number */
        *got = (int)mp[atoi(what + 3) / 4 % NPAGES][atoi(what + 3) % 4];
    else if (!strcmp(what, "patchbad"))  /* the table's integrity, counted: zero is the only pass */
        *got = patch_violations();
    else if (!strcmp(what, "row"))       /* R5 slice E: the settings page's cursor row */
        *got = (int)ui.set_row;
    else if (!strcmp(what, "look"))      /* slice C (D1): the Bluetooth scan lives on its row and nowhere else */
        *got = (int)ui.looking;
    else if (!strcmp(what, "swing"))     /* D2: the feels, live — and through the record at that */
        *got = (int)seq_swung;
    else if (!strcmp(what, "gate"))
        *got = (int)seq_gated;
    else if (!strcmp(what, "kit"))         /* R5 slice C: the face the kit wears */
        *got = eng_kit_now();
    else if (!strncmp(what, "gm", 2))      /* gmN: the GM map's answer, one up (-1 unmapped reads 0) */
        *got = eng_drum_gm((uint32_t)atoi(what + 2)) + 1;
    else if (!strcmp(what, "seqdrums"))    /* the kit sounding now: 0 .. 8 envelopes open */
        *got = eng_drum_live();
    else if (!strcmp(what, "seqhits"))     /* pitched hits since the top (ratchets count as hits) */
        *got = (int)seq_struck;
    else if (!strcmp(what, "seqbeats"))    /* and the kit's */
        *got = (int)seq_beat;
    else if (!strcmp(what, "crate_live"))  /* R8 slice 2: the crate's live records */
        *got = (int)crate_live_n;
    else if (!strcmp(what, "crate_buried"))
        *got = (int)crate_buried_n;
    else if (!strcmp(what, "crate_cur"))   /* the slot worn, -1 none */
        *got = (int)crate_cur;
    else if (!strcmp(what, "crate_len"))   /* the worn record's .spn length */
        *got = crate_cur >= 0 ? (int)crate_ent[crate_cur].len : -1;
    else if (!strcmp(what, "crate_cw"))
        *got = crate_cur >= 0 ? (int)crate_ent[crate_cur].cover_w : -1;
    else if (!strcmp(what, "crate_ch"))
        *got = crate_cur >= 0 ? (int)crate_ent[crate_cur].cover_h : -1;
    else if (!strcmp(what, "bars"))       /* the tune's length in bars, 1 .. 4 */
        *got = (int)seq_bars;
    else if (!strcmp(what, "seqsteps"))
        *got = (int)seq_steps();
    else if (!strcmp(what, "lfamt0"))
        *got = (int)lfo_amt[0];
    else if (!strcmp(what, "lfamt1"))
        *got = (int)lfo_amt[1];
    else if (!strcmp(what, "lfamt2"))
        *got = (int)lfo_amt[2];
    else if (!strcmp(what, "lfsel"))
        *got = (int)lfo_dest;
#endif
    else
        return 0;
    return 1;
}
#endif
