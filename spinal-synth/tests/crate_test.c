/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal */
/* R8 slice 2: crate.h on its own, no platform: the .spn parser/validator and the slot header.
 *   cc -O2 -Wall -Wextra -I spinal-synth -o /tmp/crate_test spinal-synth/tests/crate_test.c && /tmp/crate_test
 * Optional arguments: the .spn fixtures (defaults under build/records/, built by tools/track.py):
 *   crate_test [filler.spn] [sleeve96.spn] [max.spn] [tall.spn]
 * Exits 0 when every check passes, 1 otherwise. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "crate.h"

static int checks, fails;

static void ck(int cond, const char *what)
{
    checks++;
    if (!cond) {
        fails++;
        printf("FAIL %s\n", what);
    }
}

static void ck_eq(long got, long want, const char *what)
{
    checks++;
    if (got != want) {
        fails++;
        printf("FAIL %s: got %ld, want %ld\n", what, got, want);
    }
}

static uint32_t fix_crc(uint8_t *b, uint32_t len)
{
    uint32_t c = crate_crc32(b, len - 4u);
    b[len - 4] = (uint8_t)c;
    b[len - 3] = (uint8_t)(c >> 8);
    b[len - 2] = (uint8_t)(c >> 16);
    b[len - 1] = (uint8_t)(c >> 24);
    return c;
}

static uint32_t load(const char *path, uint8_t *buf, uint32_t cap)
{
    FILE *f = fopen(path, "rb");
    size_t n;
    if (!f) {
        printf("FAIL cannot open %s\n", path);
        fails++;
        return 0;
    }
    n = fread(buf, 1, cap, f);
    fclose(f);
    return (uint32_t)n;
}

static void field_check(const uint8_t *base, uint32_t len, uint32_t off, uint8_t v, int want, const char *what)
{
    uint8_t m[SPN_MAX];
    memcpy(m, base, len);
    m[off] = v;
    fix_crc(m, len);
    ck_eq(spn_check(m, len), want, what);
}

int main(int argc, char **argv)
{
    static const char *DEF[4] = {"build/records/01-the-riff.spn", "build/records/01-the-riff-96.spn",
                                   "build/records/01-the-riff-max.spn", "build/records/01-the-riff-tall.spn"};
    const char *path[4];
    static uint8_t filler[SPN_MAX], sleeve[SPN_MAX], maxrec[SPN_MAX], tall[SPN_MAX], m[SPN_MAX];
    uint32_t flen, slen, xlen, tlen;
    spn_rec_t r;
    int i;

    for (i = 0; i < 4; i++)
        path[i] = argc > i + 1 ? argv[i + 1] : DEF[i];
    flen = load(path[0], filler, sizeof filler);
    slen = load(path[1], sleeve, sizeof sleeve);
    xlen = load(path[2], maxrec, sizeof maxrec);
    tlen = load(path[3], tall, sizeof tall);
    if (!flen || !slen || !xlen || !tlen)
        return 1;

    /* ---- the sample record, field by field ---- */
    ck_eq(flen, 228, "filler length");
    ck_eq(spn_check(filler, flen), SPN_OK, "filler check");
    ck_eq(spn_read(filler, flen, &r), SPN_OK, "filler read");
    ck(!strcmp(r.name, "THE RIFF"), "name");
    ck(!strcmp(r.tagline, "the artist is the FM-1"), "tagline");
    ck_eq(r.mp[0][0], 9, "mp[0][0]");
    ck_eq(r.mp[0][1], 2, "mp[0][1]");
    ck_eq(r.mp[0][2], 3, "mp[0][2]");
    ck_eq(r.mp[0][3], 9, "mp[0][3]");
    ck_eq(r.mp[4][0], 5, "mp[4][0]");
    ck_eq(r.mp[4][3], 2, "mp[4][3]");
    ck_eq(r.wave, 0, "wave");
    ck_eq(r.fmode, 0, "fmode");
    ck_eq(r.kit, 0, "kit");
    ck_eq(r.pat, 2, "pat");
    ck_eq(r.locked, 1, "locked");
    ck_eq(r.tonic, 4, "tonic");
    ck_eq(r.mode, 0, "mode");
    ck_eq(r.octave, 0, "octave");
    ck_eq(r.bpm, 155, "bpm");
    ck_eq(r.swing, 0, "swing");
    ck_eq(r.gate, 6, "gate");
    ck_eq(r.bars, 4, "bars");
    ck_eq(r.lfo_amt[0], 4, "lfo_amt[0]");
    ck_eq(r.lfo_amt[1], 0, "lfo_amt[1]");
    ck_eq(r.lfo_amt[2], 0, "lfo_amt[2]");
    ck_eq(r.lfo_sel, 0, "lfo_sel");
    ck_eq(r.steps[0].pit, 1, "steps[0].pit");
    ck_eq(r.steps[0].art, 0, "steps[0].art");
    ck_eq(r.steps[13].pit, 3, "steps[13].pit");
    ck_eq(r.steps[13].art, R_TIE, "steps[13].art");
    ck_eq(r.steps[24].art, R_FIFTH, "steps[24].art");
    ck_eq(r.steps[63].pit, 1, "steps[63].pit");
    ck_eq(r.cover_w, 0, "cover_w");
    ck_eq(r.cover_h, 0, "cover_h");

    /* ---- every rejection family, one at a time ---- */
    ck_eq(spn_check(filler, 227), SPN_E_LEN, "len 227");
    ck_eq(spn_check(filler, 8193), SPN_E_LEN, "len 8193");
    memcpy(m, filler, flen);
    m[0] ^= 1u;
    fix_crc(m, flen);
    ck_eq(spn_check(m, flen), SPN_E_MAGIC, "magic");
    field_check(filler, flen, 4, 2, SPN_E_VERSION, "version 2");
    field_check(filler, flen, 6, 1, SPN_E_RSV, "reserved");
    memcpy(m, filler, flen);
    m[flen - 1] ^= 1u;
    ck_eq(spn_check(m, flen), SPN_E_CRC, "crc");
    {
        uint8_t n[SPN_MAX];
        memcpy(n, filler, flen);
        memset(n + SPN_NAME_OFF, 0, 16);
        fix_crc(n, flen);
        ck_eq(spn_check(n, flen), SPN_E_NAME, "empty name");
        memcpy(n, filler, flen);
        n[SPN_NAME_OFF] = 0x01u;
        fix_crc(n, flen);
        ck_eq(spn_check(n, flen), SPN_E_NAME, "non-printable name");
        memcpy(n, filler, flen);
        n[SPN_NAME_OFF + 12] = 'A';   /* past the NUL */
        fix_crc(n, flen);
        ck_eq(spn_check(n, flen), SPN_E_NAME, "junk after the name's NUL");
        memcpy(n, filler, flen);
        n[SPN_TAG_OFF + 31] = 'A';    /* junk past the tagline's NUL */
        fix_crc(n, flen);
        ck_eq(spn_check(n, flen), SPN_E_NAME, "junk after the tagline's NUL");
        memcpy(n, filler, flen);
        memset(n + SPN_TAG_OFF, 'A', 32);   /* 32 characters: one over tagline's 31 */
        fix_crc(n, flen);
        ck_eq(spn_check(n, flen), SPN_E_NAME, "32-char tagline");
        memcpy(n, filler, flen);
        memset(n + SPN_NAME_OFF, 'A', 16);  /* 16 characters: one over name's 15 */
        fix_crc(n, flen);
        ck_eq(spn_check(n, flen), SPN_E_NAME, "16-char name");
    }
    field_check(filler, flen, SPN_MP_OFF + 0, 12, SPN_E_FIELD, "mp 12");
    field_check(filler, flen, SPN_WAVE_OFF, 3, SPN_E_FIELD, "wave 3");
    field_check(filler, flen, SPN_FMODE_OFF, 3, SPN_E_FIELD, "fmode 3");
    field_check(filler, flen, SPN_KIT_OFF, 8, SPN_E_FIELD, "kit 8");
    field_check(filler, flen, SPN_PAT_OFF, 6, SPN_E_FIELD, "pat 6");
    field_check(filler, flen, SPN_LOCKED_OFF, 2, SPN_E_FIELD, "locked 2");
    field_check(filler, flen, SPN_TONIC_OFF, 12, SPN_E_FIELD, "tonic 12");
    field_check(filler, flen, SPN_MODE_OFF, 6, SPN_E_FIELD, "mode 6");
    field_check(filler, flen, SPN_OCTAVE_OFF, (uint8_t)-3, SPN_E_FIELD, "octave -3");
    field_check(filler, flen, SPN_OCTAVE_OFF, 3, SPN_E_FIELD, "octave 3");
    field_check(filler, flen, SPN_BPM_OFF, 39, SPN_E_FIELD, "bpm 39");
    field_check(filler, flen, SPN_BPM_OFF, 246, SPN_E_FIELD, "bpm 246");
    field_check(filler, flen, SPN_SWING_OFF, 12, SPN_E_FIELD, "swing 12");
    field_check(filler, flen, SPN_GATE_OFF, 12, SPN_E_FIELD, "gate 12");
    field_check(filler, flen, SPN_BARS_OFF, 0, SPN_E_FIELD, "bars 0");
    field_check(filler, flen, SPN_BARS_OFF, 5, SPN_E_FIELD, "bars 5");
    field_check(filler, flen, SPN_LFO_OFF + 2, 12, SPN_E_FIELD, "lfo_amt[2] 12");
    field_check(filler, flen, SPN_LFOSEL_OFF, 3, SPN_E_FIELD, "lfo_sel 3");
    field_check(filler, flen, SPN_CW_OFF, 241, SPN_E_COVER, "cover_w 241");
    field_check(filler, flen, SPN_CW_OFF, 1, SPN_E_COVER, "cover_w 1 with cover_h 0");
    field_check(filler, flen, SPN_CH_OFF, 241, SPN_E_COVER, "cover_h 241");
    field_check(filler, flen, SPN_STEPS_OFF + 0, 8, SPN_E_STEPS, "step pit 8");
    field_check(filler, flen, SPN_STEPS_OFF + 0, 0x85, SPN_E_STEPS, "step 0x85 below C0");
    field_check(filler, flen, SPN_STEPS_OFF + 1, 0x40, SPN_E_STEPS, "step art 0x40");
    {
        uint8_t n[SPN_MAX];
        memcpy(n, filler, flen);
        n[SPN_STEPS_OFF + 2] = 0;      /* step 1 a rest... */
        n[SPN_STEPS_OFF + 3] = 1;      /* ...with art */
        fix_crc(n, flen);
        ck_eq(spn_check(n, flen), SPN_E_STEPS, "rest with art");
    }

    /* ---- the cover envelopes ---- */
    ck_eq(slen, 1380, "96x96 length");
    ck_eq(spn_read(sleeve, slen, &r), SPN_OK, "96x96 read");
    ck_eq(r.cover_w, 96, "96x96 w");
    ck_eq(r.cover_h, 96, "96x96 h");
    ck_eq(xlen, 7428, "max length");
    ck_eq(spn_read(maxrec, xlen, &r), SPN_OK, "max read");
    ck_eq(r.cover_w, 240, "max w");
    ck_eq(r.cover_h, 240, "max h");
    ck_eq(tlen, 684, "24x152 length");
    ck_eq(spn_read(tall, tlen, &r), SPN_OK, "24x152 read");
    ck_eq(r.cover_w, 24, "24x152 w");
    ck_eq(r.cover_h, 152, "24x152 h");
    {
        uint8_t n[SPN_MAX];
        memcpy(n, sleeve, slen);
        n[SPN_CH_OFF] = 95;            /* dims no longer match the length */
        fix_crc(n, slen);
        ck_eq(spn_check(n, slen), SPN_E_COVER, "cover length mismatch");
    }

    /* ---- the slot header ---- */
    {
        uint8_t h[CRATE_HEAD], st;
        uint32_t seq, len, crc, crc0 = crate_crc32(filler, flen);
        crate_head_make(h, CRATE_STATE_LIVE, 7, flen, crc0);
        ck_eq(crate_head_read(h, &st, &seq, &len, &crc), 0, "header live read");
        ck_eq(st, CRATE_STATE_LIVE, "header live state");
        ck_eq(seq, 7, "header seq");
        ck_eq(len, flen, "header len");
        ck_eq(crc, crc0, "header crc");
        h[4] = CRATE_STATE_BURIED;     /* burying: one bit cleared, no rewrite of the checksum */
        ck_eq(crate_head_read(h, &st, &seq, &len, &crc), 0, "header buried read");
        ck_eq(st, CRATE_STATE_BURIED, "header buried state");
        crate_head_make(h, CRATE_STATE_LIVE, 1, flen, crc0);
        h[0] ^= 1u;
        ck(crate_head_read(h, 0, 0, 0, 0) < 0, "header bad magic");
        crate_head_make(h, CRATE_STATE_LIVE, 1, flen, crc0);
        h[5] = 2;
        ck(crate_head_read(h, 0, 0, 0, 0) < 0, "header bad version");
        crate_head_make(h, CRATE_STATE_LIVE, 1, flen, crc0);
        h[4] = 2;
        ck(crate_head_read(h, 0, 0, 0, 0) < 0, "header bad state");
        crate_head_make(h, CRATE_STATE_LIVE, 1, 227, crc0);
        ck(crate_head_read(h, 0, 0, 0, 0) < 0, "header len 227");
        crate_head_make(h, CRATE_STATE_LIVE, 1, 8161, crc0);
        ck(crate_head_read(h, 0, 0, 0, 0) < 0, "header len 8161");
        crate_head_make(h, CRATE_STATE_LIVE, 1, flen, crc0);
        h[24] ^= 1u;
        ck(crate_head_read(h, 0, 0, 0, 0) < 0, "header bad hcrc");
    }

    /* the standard CRC-32 check value: the table is zlib's */
    ck_eq(crate_crc32("123456789", 9), 0xCBF43926u, "crc32 check value");

    printf("crate: %d checks, %d failures\n", checks, fails);
    return fails ? 1 : 0;
}
