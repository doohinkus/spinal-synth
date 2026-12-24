/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal */
/* R5 the riff grid: 64 steps, and the text they serialize to.
 *
 * The format is the one docs/RECORDS.md settled for records (R8 reads what R5 writes), so every
 * bit of the grid has to survive a trip through it — no internal state that text cannot say.
 * Positional: one token per step, always sixty-four of them, so the text lines up with the
 * screen's grid and a diff of two riffs shows two riffs, not a re-encoding.
 *
 *   token  =  pitch [ratchet] [mute] [tie] [accent] [fifth]
 *   pitch  =  "." a rest | "1".."7" a degree of the locked scale | "C4" "F#3" "Bb2" an absolute note
 *   ratchet=  "r2" "r3" "r4"   how many hits the step is cut into (the gallop and the d-beat)
 *   mute   =  "m"              the palm is on it
 *   tie    =  "^"              no re-trigger: the note before holds through it
 *   accent =  ">"              struck harder
 *   fifth  =  "+"              power chord: playback adds the fifth (recorded from a chord key)
 *
 * Canonical order is pitch, ratchet, mute, tie, accent, fifth: riff_format() always writes that,
 * so a riff typed one way and a riff typed another are the same text after one pass, and
 * parse -> format -> parse is the identity. A rest takes no articulation: nothing to mute.
 *
 * The grid's own bars are fixed (sixteenths over four bars); a record that wants two plays its
 * first thirty-two steps and says so with BARS.
 *
 * Header-only statics: app.c holds the one grid (128 bytes) and its text buffer. Included by
 * app.c, part of the unity build; spinal-synth/tests/riff_test.c runs it on its own. */
#pragma once
#include <stdint.h>
/* The device build has no C library headers: memcpy and memset come from bsp's chip/libc.c in app.c's
 * unity TU, and strlen/strcmp link against the toolchain's, the way the rest of app.c already does.
 * So no <string.h> here; the host's tests include it themselves. */
#define RIFF_COPY(d, s, n) memcpy((d), (s), (unsigned)(n))

#define RIFF_STEPS 64                       /* four bars of sixteenths */
#define RIFF_BARS  4
#define RIFF_BEAT (RIFF_STEPS / (RIFF_BARS * 4))   /* four steps to the click */

enum { R_MUTE = 1, R_TIE = 2, R_ACC = 4, R_FIFTH = 32 };  /* art's flags; the ratchet rides at bits 3-4 */

typedef struct {
    uint8_t pit;                            /* 0 rest, 1..7 the degree, 0x80 | midi an absolute note */
    uint8_t art;                            /* R_* | (ratchet - 1) << 3 */
} riff_step;

static int riff_ratchet(const riff_step *s) { return (int)((s->art >> 3) & 3u) + 1; }

static void riff_set_ratchet(riff_step *s, int n)
{
    s->art = (uint8_t)((s->art & (uint8_t)~((uint32_t)3u << 3)) | (uint8_t)(((uint32_t)n - 1u) << 3));
}

/* the note a token's head names, MIDI 0..127, with *used set to the characters it took; -1 when
 * the head is not a note. Sharp with '#', flat with a lower-case 'b'; the octave is a single
 * digit (C4 = 60), which is what keeps "C4r3" from reading as an octave of forty-three. */
static int riff_note(const char *t, int len, int *used)
{
    int pc, i = 1;
    switch (t[0]) {
        case 'C': pc = 0; break;
        case 'D': pc = 2; break;
        case 'E': pc = 4; break;
        case 'F': pc = 5; break;
        case 'G': pc = 7; break;
        case 'A': pc = 9; break;
        case 'B': pc = 11; break;
        default: return -1;
    }
    if (i < len && (t[i] == '#' || t[i] == 'b')) {
        pc += t[i] == '#' ? 1 : -1;
        i++;
    }
    if (i >= len || t[i] < '0' || t[i] > '9')
        return -1;                          /* the octave is not optional */
    *used = i + 1;
    return 12 * (t[i] - '0' + 1) + pc;
}

/* one token into a step; 0 when it is not one */
static int riff_token(const char *t, int len, riff_step *s)
{
    riff_step v;
    int i;
    v.pit = 0;
    v.art = 0;
    if (!len)
        return 0;
    if (t[0] == '.') {
        if (len != 1)
            return 0;                       /* a rest carries nothing */
        *s = v;
        return 1;
    }
    if (t[0] >= '1' && t[0] <= '7') {
        v.pit = (uint8_t)(t[0] - '0');      /* a degree: one digit */
        i = 1;
    } else {
        int used = 0, note = len >= 2 && t[0] >= 'A' && t[0] <= 'G' ? riff_note(t, len, &used) : -1;
        if (note < 0 || note > 127)
            return 0;
        v.pit = (uint8_t)(0x80 | note);
        i = used;
    }
    while (i < len) {
        if (t[i] == 'r') {
            if (i + 1 >= len || t[i + 1] < '2' || t[i + 1] > '4' || (v.art >> 3) & 3u)
                return 0;
            riff_set_ratchet(&v, t[i + 1] - '0');
            i += 2;
        } else if (t[i] == 'm' || t[i] == '^' || t[i] == '>' || t[i] == '+') {
            uint8_t f = (uint8_t)(t[i] == 'm' ? R_MUTE : t[i] == '^' ? R_TIE
                                : t[i] == '>' ? R_ACC : R_FIFTH);
            if (v.art & f)
                return 0;                   /* a flag twice is not two of them */
            v.art |= f;
            i++;
        } else
            return 0;
    }
    *s = v;
    return 1;
}

/* the grid from its text: RIFF_STEPS when it is a grid, else -1 with *bad at the offending
 * token's index and its text in bad_tok (when there is room for it) */
static int riff_parse(const char *t, riff_step *g, int *bad, char *bad_tok, int tok_cap)
{
    riff_step tmp[RIFF_STEPS];
    int n = 0;
    for (;;) {
        const char *s;
        int k;
        while (*t == ' ' || *t == '\t' || *t == '\r' || *t == '\n')
            t++;
        if (!*t)
            break;
        s = t;
        while (*t && *t != ' ' && *t != '\t' && *t != '\r' && *t != '\n')
            t++;
        k = (int)(t - s);
        if (n >= RIFF_STEPS || !riff_token(s, k, &tmp[n])) {
            if (bad)
                *bad = n;
            if (bad_tok && k < tok_cap) {
                RIFF_COPY(bad_tok, s, k);
                bad_tok[k] = 0;
            }
            return -1;
        }
        n++;
    }
    if (n != RIFF_STEPS) {
        if (bad)
            *bad = n;                       /* short by that many */
        return -1;
    }
    RIFF_COPY(g, tmp, sizeof tmp);
    return n;
}

/* the grid as its text, canonical: the length written, or -1 when cap would not hold it (a busy
 * grid is 64 tokens of up to seven characters and a space) */
static int riff_format(const riff_step *g, char *out, int cap)
{
    static const char NM[12][3] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    char tok[10];
    int i, j, n = 0;
    for (i = 0; i < RIFF_STEPS; i++) {
        const riff_step *s = &g[i];
        int k = 0;
        if (!s->pit)
            tok[k++] = '.';
        else if (s->pit < 0x80)
            tok[k++] = (char)('0' + s->pit);
        else {
            int note = s->pit & 0x7F;
            const char *nm = NM[note % 12];
            for (j = 0; nm[j]; j++)
                tok[k++] = nm[j];
            tok[k++] = (char)('0' + note / 12 - 1);
        }
        if (s->pit && ((s->art >> 3) & 3u)) {
            tok[k++] = 'r';
            tok[k++] = (char)('0' + riff_ratchet(s));
        }
        if (s->pit && (s->art & R_MUTE))
            tok[k++] = 'm';
        if (s->pit && (s->art & R_TIE))
            tok[k++] = '^';
        if (s->pit && (s->art & R_ACC))
            tok[k++] = '>';
        if (s->pit && (s->art & R_FIFTH))
            tok[k++] = '+';
        if (n + k + 1 >= cap)
            return -1;
        if (i)
            out[n++] = ' ';
        RIFF_COPY(out + n, tok, k);
        n += k;
    }
    out[n] = 0;
    return n;
}
