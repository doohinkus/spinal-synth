/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal */
/* R8 The Bootleg Crate: a record (.spn) and a crate slot, as the firmware reads them.
 *
 * The oracle is tools/track.py (docs/RECORDS.md); every constant and range below mirrors it
 * exactly. Header-only statics like riff.h: included by app.c (the unity build) and by
 * spinal-synth/tests/crate_test.c. The includer supplies memcpy/memset (app.c's platform does).
 *
 * A record is ONE .spn file, byte for byte: SPN8, version 1, the 224-byte fixed part (name,
 * tagline, the band, the 64-step tune, the cover's size), the cover bits, and a trailing zlib
 * CRC-32. A crate slot is a 32-byte crane header (crate_head_make / crate_head_read) followed by
 * that file; the header's state byte is outside hcrc so burying a record only clears a bit.
 *
 *   slot at APP_CRATE_BASE + i * APP_CRATE_SLOT_SIZE (app.h), 8192 bytes:
 *     0  4  magic    "CRT1"
 *     4  1  state    0x01 live, 0x00 buried (bit cleared in place), 0xFF erased
 *     5  1  version  1
 *     6  2  reserved 0
 *     8  4  seq      write counter (old + 1, 1 if none)
 *    12  4  len      the .spn's exact length
 *    16  4  crc      zlib CRC-32 of the .spn bytes (the whole payload, its trailing CRC included)
 *    20  4  reserved 0
 *    24  4  hcrc     zlib CRC-32 of header bytes 0..23 with byte 4 read as 0x01
 *    28  4  reserved 0
 *    32  len payload the complete .spn file
 */
#pragma once
#include <stdint.h>
#include "riff.h"

/* ------------------------------------------------------------ the .spn file --- */
#define SPN_MAGIC        0x384E5053u   /* "SPN8" little-endian */
#define SPN_VERSION      1u
#define SPN_FIXED        224u          /* bytes before the cover bits */
#define SPN_MIN          228u          /* fixed 224 + CRC 4 */
#define SPN_MAX          8192u         /* the 8 KB sleeve envelope */
#define SPN_MAX_RECORD   7428u         /* 224 + 240*240/8 + 4: the largest legal record */
#define SPN_NAME_OFF     8u
#define SPN_TAG_OFF      24u
#define SPN_MP_OFF       56u
#define SPN_WAVE_OFF     76u
#define SPN_FMODE_OFF    77u
#define SPN_KIT_OFF      78u
#define SPN_PAT_OFF      79u
#define SPN_LOCKED_OFF   80u
#define SPN_TONIC_OFF    81u
#define SPN_MODE_OFF     82u
#define SPN_OCTAVE_OFF   83u
#define SPN_BPM_OFF      84u
#define SPN_SWING_OFF    85u
#define SPN_GATE_OFF     86u
#define SPN_BARS_OFF     87u
#define SPN_LFO_OFF      88u
#define SPN_LFOSEL_OFF   91u
#define SPN_STEPS_OFF    92u
#define SPN_CW_OFF       220u
#define SPN_CH_OFF       222u
#define SPN_COVER_OFF    224u
#define SPN_COVER_MAX    240u

/* ------------------------------------------------------------ the crate slot --- */
#define CRATE_MAGIC        0x31545243u /* "CRT1" little-endian */
#define CRATE_VERSION      1u
#define CRATE_HEAD         32u
#define CRATE_PAYLOAD_MAX  8160u       /* APP_CRATE_SLOT_SIZE - CRATE_HEAD */
#define CRATE_STATE_LIVE   0x01u
#define CRATE_STATE_BURIED 0x00u

/* what the crate index in app.c keeps per slot (not the flash header's byte) */
enum { CRATE_EMPTY = 0, CRATE_LIVE = 1, CRATE_BURIED = 2 };

/* why spn_check said no: negative, one per family of fault */
enum {
    SPN_OK = 0,
    SPN_E_LEN = -1,     /* len < 228 or > 8192 */
    SPN_E_MAGIC = -2,
    SPN_E_VERSION = -3,
    SPN_E_RSV = -4,
    SPN_E_CRC = -5,
    SPN_E_NAME = -6,    /* name empty, non-printable, or non-zero after the NUL; same for tagline */
    SPN_E_FIELD = -7,   /* a band field out of range */
    SPN_E_COVER = -8,   /* dims > 240, exactly one zero, or len != 224 + (w*h+7)/8 + 4 */
    SPN_E_STEPS = -9    /* bad pit/art per riff.h + docs/RECORDS.md */
};

static uint32_t spn_rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}
static uint16_t spn_rd16(const uint8_t *p) { return (uint16_t)(p[0] | (uint16_t)p[1] << 8); }
static void spn_wr32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}
static void spn_wr16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

/* zlib CRC-32 with the nibble table device/storage.c uses: the same value as Python's zlib.crc32 */
static uint32_t crate_crc32(const void *p, uint32_t n)
{
    static const uint32_t T[16] = {
        0x00000000u, 0x1DB71064u, 0x3B6E20C8u, 0x26D930ACu, 0x76DC4190u, 0x6B6B51F4u, 0x4DB26158u, 0x5005713Cu,
        0xEDB88320u, 0xF00F9344u, 0xD6D6A3E8u, 0xCB61B38Cu, 0x9B64C2B0u, 0x86D3D2D4u, 0xA00AE278u, 0xBDBDF21Cu};
    const uint8_t *b = p;
    uint32_t c = 0xFFFFFFFFu;
    while (n--) {
        c ^= *b++;
        c = (c >> 4) ^ T[c & 15u];
        c = (c >> 4) ^ T[c & 15u];
    }
    return ~c;
}

/* a NUL-terminated text field: at most cap - 1 printable bytes (0x20..0x7E), a NUL, only zeros after it.
 * track.py's NAME_LEN 16 / TAGLINE_LEN 32 hold at most 15 / 31 characters. */
static int spn_text_ok(const uint8_t *raw, uint32_t cap)
{
    uint32_t i = 0;
    while (i < cap && raw[i]) {
        if (raw[i] < 0x20u || raw[i] > 0x7Eu)
            return 0;
        i++;
    }
    if (i >= cap)
        return 0;                            /* no NUL: one character too long */
    for (; i < cap; i++)
        if (raw[i])
            return 0;
    return 1;
}

/* the whole record checked against tools/track.py: 0 = a valid record, else the SPN_E_* code */
static int spn_check(const uint8_t *p, uint32_t len)
{
    uint32_t i, cw, ch;
    if (!p || len < SPN_MIN || len > SPN_MAX)
        return SPN_E_LEN;
    if (spn_rd32(p) != SPN_MAGIC)
        return SPN_E_MAGIC;
    if (spn_rd16(p + 4) != SPN_VERSION)
        return SPN_E_VERSION;
    if (spn_rd16(p + 6) != 0)
        return SPN_E_RSV;
    if (crate_crc32(p, len - 4u) != spn_rd32(p + len - 4u))
        return SPN_E_CRC;
    if (!p[SPN_NAME_OFF] || !spn_text_ok(p + SPN_NAME_OFF, 16u) || !spn_text_ok(p + SPN_TAG_OFF, 32u))
        return SPN_E_NAME;
    for (i = 0; i < 20u; i++)
        if (p[SPN_MP_OFF + i] > 11u)
            return SPN_E_FIELD;
    if (p[SPN_WAVE_OFF] > 2u || p[SPN_FMODE_OFF] > 2u || p[SPN_KIT_OFF] > 7u || p[SPN_PAT_OFF] > 5u ||
        p[SPN_LOCKED_OFF] > 1u || p[SPN_TONIC_OFF] > 11u || p[SPN_MODE_OFF] > 5u ||
        (int8_t)p[SPN_OCTAVE_OFF] < -2 || (int8_t)p[SPN_OCTAVE_OFF] > 2 ||
        p[SPN_BPM_OFF] < 40u || p[SPN_BPM_OFF] > 245u || p[SPN_SWING_OFF] > 11u ||
        p[SPN_GATE_OFF] > 11u || p[SPN_BARS_OFF] < 1u || p[SPN_BARS_OFF] > 4u ||
        p[SPN_LFO_OFF] > 11u || p[SPN_LFO_OFF + 1] > 11u || p[SPN_LFO_OFF + 2] > 11u ||
        p[SPN_LFOSEL_OFF] > 2u)
        return SPN_E_FIELD;
    cw = spn_rd16(p + SPN_CW_OFF);
    ch = spn_rd16(p + SPN_CH_OFF);
    if (cw > SPN_COVER_MAX || ch > SPN_COVER_MAX || (cw == 0) != (ch == 0))
        return SPN_E_COVER;
    if (SPN_FIXED + (cw * ch + 7u) / 8u + 4u != len)
        return SPN_E_COVER;
    for (i = 0; i < RIFF_STEPS; i++) {
        uint8_t pit = p[SPN_STEPS_OFF + 2u * i], art = p[SPN_STEPS_OFF + 2u * i + 1u];
        if (!pit) {
            if (art)
                return SPN_E_STEPS;          /* a rest carries no articulation */
            continue;
        }
        if (!(pit <= 7u || pit >= 0x80u))
            return SPN_E_STEPS;
        if (pit >= 0x80u && (pit & 0x7Fu) < 12u)
            return SPN_E_STEPS;              /* a note below C0 */
        if (art & (uint8_t)~0x3Fu)
            return SPN_E_STEPS;
    }
    return SPN_OK;
}

/* a valid record's fields, copied out of the file (name/tagline NUL-terminated) */
typedef struct {
    char name[16];
    char tagline[32];
    uint8_t mp[5][4];
    uint8_t wave, fmode, kit, pat, locked, tonic, mode;
    int8_t octave;
    uint8_t bpm, swing, gate, bars;
    uint8_t lfo_amt[3], lfo_sel;
    riff_step steps[RIFF_STEPS];
    uint16_t cover_w, cover_h;
} spn_rec_t;

static int spn_read(const uint8_t *p, uint32_t len, spn_rec_t *out)
{
    int rc;
    uint32_t i;
    if ((rc = spn_check(p, len)) != SPN_OK)
        return rc;
    if (!out)
        return SPN_OK;
    memcpy(out->name, p + SPN_NAME_OFF, 16);
    memcpy(out->tagline, p + SPN_TAG_OFF, 32);
    out->name[15] = 0;
    out->tagline[31] = 0;
    for (i = 0; i < 20u; i++)
        out->mp[i / 4u][i % 4u] = p[SPN_MP_OFF + i];
    out->wave = p[SPN_WAVE_OFF];
    out->fmode = p[SPN_FMODE_OFF];
    out->kit = p[SPN_KIT_OFF];
    out->pat = p[SPN_PAT_OFF];
    out->locked = p[SPN_LOCKED_OFF];
    out->tonic = p[SPN_TONIC_OFF];
    out->mode = p[SPN_MODE_OFF];
    out->octave = (int8_t)p[SPN_OCTAVE_OFF];
    out->bpm = p[SPN_BPM_OFF];
    out->swing = p[SPN_SWING_OFF];
    out->gate = p[SPN_GATE_OFF];
    out->bars = p[SPN_BARS_OFF];
    for (i = 0; i < 3u; i++)
        out->lfo_amt[i] = p[SPN_LFO_OFF + i];
    out->lfo_sel = p[SPN_LFOSEL_OFF];
    for (i = 0; i < RIFF_STEPS; i++) {
        out->steps[i].pit = p[SPN_STEPS_OFF + 2u * i];
        out->steps[i].art = p[SPN_STEPS_OFF + 2u * i + 1u];
    }
    out->cover_w = spn_rd16(p + SPN_CW_OFF);
    out->cover_h = spn_rd16(p + SPN_CH_OFF);
    return SPN_OK;
}

/* 7-bit packing for USB-MIDI SysEx: 8-bit bytes in, 7-bit bytes out; tools/fm1_install.py's pack7/unpack7
 * (crate.py) is the same arithmetic. Returns the bytes written, or 0 when out is too small. */
static uint32_t crate_pack7(const uint8_t *in, uint32_t n, uint8_t *out, uint32_t cap)
{
    uint32_t i, on = 0, acc = 0, nb = 0;
    for (i = 0; i < n; i++) {
        acc |= (uint32_t)in[i] << nb;
        nb += 8u;
        while (nb >= 7u) {
            if (on >= cap)
                return 0;
            out[on++] = (uint8_t)(acc & 0x7Fu);
            acc >>= 7;
            nb -= 7u;
        }
    }
    if (nb) {
        if (on >= cap)
            return 0;
        out[on++] = (uint8_t)(acc & 0x7Fu);
    }
    return on;
}

static uint32_t crate_unpack7(const uint8_t *in, uint32_t n, uint8_t *out, uint32_t cap)
{
    uint32_t i, on = 0, acc = 0, nb = 0;
    for (i = 0; i < n; i++) {
        acc |= (uint32_t)(in[i] & 0x7Fu) << nb;
        nb += 7u;
        while (nb >= 8u) {
            if (on >= cap)
                return 0;
            out[on++] = (uint8_t)(acc & 0xFFu);
            acc >>= 8;
            nb -= 8u;
        }
    }
    return on;
}

/* ------------------------------------------------------------ the slot header --- */
static void crate_head_make(uint8_t *h, uint8_t state, uint32_t seq, uint32_t len, uint32_t crc)
{
    uint8_t tmp[24];
    memset(h, 0, CRATE_HEAD);
    spn_wr32(h, CRATE_MAGIC);
    h[4] = state;
    h[5] = CRATE_VERSION;
    spn_wr32(h + 8, seq);
    spn_wr32(h + 12, len);
    spn_wr32(h + 16, crc);
    memcpy(tmp, h, 24);
    tmp[4] = CRATE_STATE_LIVE;              /* the state byte is outside the checksum */
    spn_wr32(h + 24, crate_crc32(tmp, 24));
}

/* 0 = a valid header (state LIVE or BURIED); else -1. Any output pointer may be 0 */
static int crate_head_read(const uint8_t *h, uint8_t *state, uint32_t *seq, uint32_t *len, uint32_t *crc)
{
    uint8_t tmp[24];
    uint32_t l;
    if (!h || spn_rd32(h) != CRATE_MAGIC || h[5] != CRATE_VERSION)
        return -1;
    if (h[4] != CRATE_STATE_LIVE && h[4] != CRATE_STATE_BURIED)
        return -1;
    if (spn_rd16(h + 6) != 0 || spn_rd32(h + 20) != 0 || spn_rd32(h + 28) != 0)
        return -1;
    memcpy(tmp, h, 24);
    tmp[4] = CRATE_STATE_LIVE;
    if (crate_crc32(tmp, 24) != spn_rd32(h + 24))
        return -1;
    l = spn_rd32(h + 12);
    if (l < SPN_MIN || l > CRATE_PAYLOAD_MAX)
        return -1;
    if (state)
        *state = h[4];
    if (seq)
        *seq = spn_rd32(h + 8);
    if (len)
        *len = l;
    if (crc)
        *crc = spn_rd32(h + 16);
    return 0;
}
