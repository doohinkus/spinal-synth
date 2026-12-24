#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 Charles Vestal
"""R8 The Bootleg Crate: a record's text source and its `.spn` file (spinal-synth/docs/RECORDS.md).

    python3 tools/track.py build TEXT [-o OUT] [--cover IMAGE]
    python3 tools/track.py unpack FILE.spn [-o TEXT]
    python3 tools/track.py check FILE.spn

The text is the source of truth (reviewable, diffable); the `.spn` is what the crate carries. The STEPS
grammar is riff.h's, mirrored exactly (64 positional tokens, canonical order pitch ratchet mute tie
accent fifth). Everything is little-endian, packed, no padding; a zlib CRC-32 closes the file.

As a library: parse_text, format_text, build_record, pack, unpack, check, crc32, load_cover, step_token,
parse_step_token, format_steps, parse_steps. Exit codes: 0 done, 1 a bad record or bad file, 2 bad
arguments.
"""
import argparse
import os
import struct
import sys
import zlib

MAGIC = b"SPN8"
VERSION = 1
FIXED = 224                                 # bytes before the cover bits (228 with the trailing CRC-32)
NAME_LEN = 16                              # NUL-padded, at most 15 characters
TAGLINE_LEN = 32                           # NUL-padded, at most 31 characters
RIFF_STEPS = 64
R_MUTE, R_TIE, R_ACC, R_FIFTH = 1, 2, 4, 32
COVER_MAX_W = 240
COVER_MAX_H = 240
ENVELOPE_FILLER = 4096                     # the 4 KB crate filler envelope
ENVELOPE_SLEEVE = 8192                     # the 8 KB sleeve envelope (the largest a record may be)

NPAGES = 5
PAGE_N = 4
MAC_NAMES = [
    ["CRUNCH", "REZO", "SHRED", "VOLUME"],
    ["SHAPE", "DETUNE", "XMOD", "BIG BOTTOM"],
    ["RATE", "AMOUNT", "SHAPE", "DEST"],
    ["ATTACK", "DECAY", "SUSTAIN", "RELEASE"],
    ["TEMPO", "CHORUS", "DELAY", "REVERB"],
]
WAVE_NAMES = ["RIFF", "BOTTOM", "LEAD"]
FMODE_NAMES = ["LADDER", "BAND", "HIGH"]
KIT_NAMES = ["ANALOG", "PUNK", "BLAST", "DISCO", "666.8", "666.9", "666.6", "666.7"]
DRUMS_NAMES = ["NONE", "PUNK", "GALLOP", "D-BEAT", "BOOM", "HALF"]
MODE_NAMES = ["PENTA", "NAT MINOR", "PHRYG DOM", "HARM MIN", "DORIAN", "BLUES"]
LDEST_NAMES = ["FILTER", "PITCH", "AMP"]
KEY_NAMES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]
KEY_PC = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}
MODE_ALIASES = {
    "PENTA": 0, "PENTATONIC": 0, "MINOR PENTATONIC": 0,
    "NAT MINOR": 1, "NATURAL MINOR": 1,
    "PHRYG DOM": 2, "PHRYGIAN DOM": 2, "PHRYGIAN DOMINANT": 2,
    "HARM MIN": 3, "HARMONIC MIN": 3, "HARMONIC MINOR": 3,
    "DORIAN": 4,
    "BLUES": 5,
}
WAVE_ALIASES = {"RIFF": 0, "BOTTOM": 1, "BIG BOTTOM": 1, "LEAD": 2}

# the firmware's own defaults (app.c settings_defaults / mp): what a text file may leave out
DEFAULTS = {
    "name": "",
    "tagline": "",
    "mp": [[9, 2, 3, 9], [2, 4, 3, 3], [1, 4, 0, 0], [0, 3, 9, 1], [5, 3, 2, 2]],
    "wave": 0,
    "fmode": 0,
    "kit": 0,
    "pat": 2,                               # GALLOP
    "locked": 1,
    "tonic": 4,                             # E
    "mode": 0,                              # PENTA
    "octave": 0,
    "bpm": 155,
    "swing": 0,
    "gate": 6,
    "bars": 4,
    "lfo_amt": [4, 0, 0],
    "lfo_sel": 0,
}
REQUIRED = ("name", "steps")


class TrackError(ValueError):
    """A text source or a .spn that cannot be accepted, with a message saying where and why."""


def _copy_row(row):
    return [int(v) for v in row]


def default_record():
    r = {
        "name": "", "tagline": "", "mp": [_copy_row(row) for row in DEFAULTS["mp"]],
        "wave": 0, "fmode": 0, "kit": 0, "pat": 2,
        "locked": 1, "tonic": 4, "mode": 0, "octave": 0,
        "bpm": 155, "swing": 0, "gate": 6, "bars": 4,
        "lfo_amt": [4, 0, 0], "lfo_sel": 0,
        "steps": [(0, 0)] * RIFF_STEPS,
        "cover_w": 0, "cover_h": 0, "cover": b"",
    }
    return r


def crc32(data):
    """The record's CRC-32: zlib's, as an unsigned 32-bit int."""
    return zlib.crc32(bytes(data)) & 0xFFFFFFFF


# ------------------------------------------------------------------- the step grammar (riff.h) ---

def parse_step_token(tok):
    """One step token -> (pit, art), exactly riff_token() in spinal-synth/riff.h.
    Raises TrackError when it is not one."""
    if not tok:
        raise TrackError("empty step token")
    pit = 0
    art = 0
    if tok[0] == ".":
        if len(tok) != 1:
            raise TrackError(f"'{tok}': a rest carries no articulation")
        return (0, 0)
    if "1" <= tok[0] <= "7":
        pit = int(tok[0])
        i = 1
    else:
        note, i = _parse_note(tok)
        if note < 0 or note > 127:
            raise TrackError(f"'{tok}': note {note} out of MIDI range 0..127")
        pit = 0x80 | note
    while i < len(tok):
        c = tok[i]
        if c == "r":
            if i + 1 >= len(tok) or tok[i + 1] not in "234":
                raise TrackError(f"'{tok}': ratchet must be r2, r3 or r4")
            if (art >> 3) & 3:
                raise TrackError(f"'{tok}': a ratchet is written once")
            art = (art & ~(3 << 3)) | ((int(tok[i + 1]) - 1) << 3)
            i += 2
        elif c in "m^>+":
            flag = {"m": R_MUTE, "^": R_TIE, ">": R_ACC, "+": R_FIFTH}[c]
            if art & flag:
                raise TrackError(f"'{tok}': flag '{c}' appears twice")
            art |= flag
            i += 1
        else:
            raise TrackError(f"'{tok}': unknown flag '{c}'")
    return (pit, art)


def _parse_note(t):
    """The note a token's head names -> (MIDI note, characters used), riff_note() in riff.h."""
    if not t or t[0] not in KEY_PC:
        raise TrackError(f"'{t}': pitch must be '.', 1..7, or a note like C4 / F#3 / Bb2")
    pc = KEY_PC[t[0]]
    i = 1
    if i < len(t) and t[i] in "#b":
        pc += 1 if t[i] == "#" else -1
        i += 1
    if i >= len(t) or not t[i].isdigit():
        raise TrackError(f"'{t}': a note needs its octave digit (C4, F#3, Bb2)")
    used = i + 1
    note = 12 * (int(t[i]) + 1) + pc
    if note < 12 or note > 127:             # C0..G9: the canonical text's range (riff.h's own)
        raise TrackError(f"'{t}': note outside C0..G9 (MIDI 12..127)")
    return note, used


def _ratchet(art):
    return ((art >> 3) & 3) + 1


def step_token(pit, art):
    """One step -> its canonical token, exactly riff_format() in spinal-synth/riff.h."""
    if not pit:
        return "."
    if pit < 0x80:
        tok = str(pit)
    else:
        note = pit & 0x7F
        if note < 12:
            raise TrackError(f"note {note} is below C0 (MIDI 12)")
        tok = KEY_NAMES[note % 12] + str(note // 12 - 1)
    rat = _ratchet(art)
    if rat > 1:
        tok += f"r{rat}"
    if art & R_MUTE:
        tok += "m"
    if art & R_TIE:
        tok += "^"
    if art & R_ACC:
        tok += ">"
    if art & R_FIFTH:
        tok += "+"
    return tok


def format_steps(steps):
    return " ".join(step_token(pit, art) for pit, art in steps)


def parse_steps(tokens):
    """A list of step tokens -> 64 (pit, art) steps; TrackError names the step it broke on."""
    if len(tokens) != RIFF_STEPS:
        raise TrackError(f"STEPS has {len(tokens)} tokens, needs exactly {RIFF_STEPS}")
    out = []
    for i, tok in enumerate(tokens):
        try:
            out.append(parse_step_token(tok))
        except TrackError as e:
            raise TrackError(f"STEPS token {i}: {e}") from None
    return out


# ----------------------------------------------------------------------------- the text source ---

def _parse_key(tok):
    t = tok.strip()
    if not t or t[0].upper() not in KEY_PC:
        raise TrackError(f"unknown key '{tok}' (C, C#, ..., B)")
    pc = KEY_PC[t[0].upper()]
    rest = t[1:]
    if rest.startswith("#"):
        pc += 1
        rest = rest[1:]
    elif rest.startswith("b"):
        pc -= 1
        rest = rest[1:]
    if rest:
        raise TrackError(f"unknown key '{tok}' (C, C#, ..., B)")
    return pc % 12


def _parse_mode(tok):
    t = " ".join(tok.upper().split())
    if t not in MODE_ALIASES:
        raise TrackError(f"unknown scale mode '{tok}' (PENTA, NAT MINOR, PHRYG DOM, HARM MIN, DORIAN, BLUES)")
    return MODE_ALIASES[t]


def _parse_int(text, lo, hi, what):
    try:
        v = int(text, 10)
    except ValueError:
        raise TrackError(f"{what}: '{text}' is not a number") from None
    if v < lo or v > hi:
        raise TrackError(f"{what}: {v} out of range {lo}..{hi}")
    return v


def parse_text(text):
    """The text source -> a record dict. NAME and STEPS are required; every other field defaults to the
    firmware's own defaults. A COVER line is kept as record['cover_path'] for build_record (the path is
    not part of the .spn). Raises TrackError naming the line."""
    rec = default_record()
    rec.pop("steps")
    rec["cover_path"] = None
    seen = set()
    steps_tokens = None
    steps_line = 0
    cover_path = None

    for lineno, raw in enumerate(text.splitlines(), 1):
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        parts = line.split(None, 1)
        key = parts[0].upper()
        rest = parts[1].strip() if len(parts) > 1 else ""

        def seen_once(k=key):
            if k in seen:
                raise TrackError(f"line {lineno}: {k} appears twice")
            seen.add(k)

        try:
            if key == "NAME":
                seen_once()
                if not rest:
                    raise TrackError("NAME needs a name")
                _check_text(rest, 15, "NAME")
                rec["name"] = rest
            elif key == "TAGLINE":
                seen_once()
                _check_text(rest, 31, "TAGLINE")
                rec["tagline"] = rest
            elif key == "COVER":
                seen_once()
                if not rest:
                    raise TrackError("COVER needs an image path")
                cover_path = rest
            elif key == "TEMPO":
                seen_once()
                rec["bpm"] = _parse_int(rest, 40, 245, "TEMPO")
            elif key == "SWING":
                seen_once()
                rec["swing"] = _parse_int(rest, 0, 11, "SWING")
            elif key == "GATE":
                seen_once()
                rec["gate"] = _parse_int(rest, 0, 11, "GATE")
            elif key == "OCTAVE":
                seen_once()
                rec["octave"] = _parse_int(rest, -2, 2, "OCTAVE")
            elif key == "BARS":
                seen_once()
                rec["bars"] = _parse_int(rest, 1, 4, "BARS")
            elif key == "DRUMS":
                seen_once()
                v = rest.upper()
                if v not in DRUMS_NAMES:
                    raise TrackError(f"unknown DRUMS '{rest}' ({', '.join(DRUMS_NAMES)})")
                rec["pat"] = DRUMS_NAMES.index(v)
            elif key == "KIT":
                seen_once()
                v = rest.upper()
                if v not in KIT_NAMES:
                    raise TrackError(f"unknown KIT '{rest}' ({', '.join(KIT_NAMES)})")
                rec["kit"] = KIT_NAMES.index(v)
            elif key == "WAVE":
                seen_once()
                v = " ".join(rest.upper().split())
                if v not in WAVE_ALIASES:
                    raise TrackError(f"unknown WAVE '{rest}' (RIFF, BOTTOM, LEAD)")
                rec["wave"] = WAVE_ALIASES[v]
            elif key == "FILTER":
                seen_once()
                v = rest.upper()
                if v not in FMODE_NAMES:
                    raise TrackError(f"unknown FILTER '{rest}' ({', '.join(FMODE_NAMES)})")
                rec["fmode"] = FMODE_NAMES.index(v)
            elif key == "LOCK":
                seen_once()
                toks = rest.split()
                if not toks:
                    raise TrackError("LOCK needs 'ON KEY MODE', 'OFF', or 'OFF KEY MODE'")
                first = toks[0].upper()
                if first in ("ON", "OFF"):
                    rec["locked"] = 1 if first == "ON" else 0
                    toks = toks[1:]
                else:
                    rec["locked"] = 1
                if not toks:
                    if rec["locked"]:
                        raise TrackError("LOCK ON needs a key and a mode")
                    rec["tonic"] = 4
                    rec["mode"] = 0
                else:
                    if len(toks) < 2:
                        raise TrackError("LOCK needs a key and a mode (e.g. LOCK ON E NAT MINOR)")
                    rec["tonic"] = _parse_key(toks[0])
                    rec["mode"] = _parse_mode(" ".join(toks[1:]))
            elif key.startswith("PAGE") and key[4:].isdigit() and 1 <= int(key[4:]) <= NPAGES:
                seen_once()
                pg = int(key[4:]) - 1
                toks = rest.split()
                row = [None] * PAGE_N
                i = 0
                while i < len(toks):
                    # macro names may be two words on the firmware ("BIG BOTTOM"): longest match first
                    nm = None
                    if i + 2 < len(toks) and f"{toks[i]} {toks[i + 1]}".upper() in MAC_NAMES[pg]:
                        nm = f"{toks[i]} {toks[i + 1]}".upper()
                    elif toks[i].upper() in MAC_NAMES[pg]:
                        nm = toks[i].upper()
                    if nm is None:
                        raise TrackError(f"unknown macro '{toks[i]}' on {key} "
                                         f"(expected {', '.join(MAC_NAMES[pg])})")
                    if i + (2 if " " in nm else 1) >= len(toks):
                        raise TrackError(f"macro '{nm}' on {key} needs a value 0..11")
                    val = toks[i + (2 if " " in nm else 1)]
                    i += 3 if " " in nm else 2
                    slot = MAC_NAMES[pg].index(nm)
                    if row[slot] is not None:
                        raise TrackError(f"macro '{nm}' appears twice on {key}")
                    row[slot] = _parse_int(val, 0, 11, f"{key} {nm}")
                if any(v is None for v in row):
                    raise TrackError(f"{key} needs all four macros "
                                     f"({', '.join(MAC_NAMES[pg])})")
                rec["mp"][pg] = row
            elif key == "LFO":
                toks = rest.split()
                if not toks:
                    raise TrackError("LFO needs three amounts (FILTER,PITCH,AMP) or 'LFO SEL FILTER|PITCH|AMP'")
                if toks[0].upper() == "SEL":
                    sel = toks[1] if len(toks) > 1 else ""
                    if sel.upper() in LDEST_NAMES:
                        rec["lfo_sel"] = LDEST_NAMES.index(sel.upper())
                    else:
                        rec["lfo_sel"] = _parse_int(sel, 0, 2, "LFO SEL")
                else:
                    seen_once("LFO")
                    nums = rest.replace(",", " ").split()
                    if len(nums) != 3:
                        raise TrackError("LFO needs three amounts: FILTER,PITCH,AMP (e.g. LFO 4,0,0)")
                    rec["lfo_amt"] = [_parse_int(n, 0, 11, f"LFO {w}")
                                       for n, w in zip(nums, ("FILTER", "PITCH", "AMP"))]
            elif key == "STEPS":
                seen_once()
                steps_tokens = rest.split()
                steps_line = lineno
            else:
                raise TrackError(f"unknown keyword '{parts[0]}'")
        except TrackError as e:
            raise TrackError(f"line {lineno}: {e}") from None

    if "NAME" not in seen:
        raise TrackError("missing NAME")
    if "STEPS" not in seen:
        raise TrackError("missing STEPS")
    try:
        rec["steps"] = parse_steps(steps_tokens)
    except TrackError as e:
        raise TrackError(f"line {steps_line}: {e}") from None
    rec["cover_path"] = cover_path
    return rec


def _check_text(s, max_len, what):
    if len(s) > max_len:
        raise TrackError(f"{what} is {len(s)} characters, at most {max_len}")
    for ch in s:
        if ord(ch) < 0x20 or ord(ch) > 0x7E:
            raise TrackError(f"{what} has a non-printable or non-ASCII character {ch!r}")


_UNSET = object()


def format_text(record, cover_path=_UNSET):
    """A record -> its canonical text source. The lines come in one fixed order; STEPS is riff.h's
    canonical form. A cover path is printed when record['cover_path'] holds one or cover_path is
    passed (None prints no COVER line; the .spn stores bits, not paths)."""
    rec = record
    path = rec.get("cover_path") if cover_path is _UNSET else cover_path
    out = []

    def line(key, val):
        out.append(f"{key:<8}{val}")

    line("NAME", rec["name"])
    line("TAGLINE", rec["tagline"])
    if path:
        line("COVER", path)
    line("TEMPO", str(rec["bpm"]))
    line("SWING", str(rec["swing"]))
    line("GATE", str(rec["gate"]))
    line("LOCK", f"{'ON' if rec['locked'] else 'OFF'} {KEY_NAMES[rec['tonic']]} "
                  f"{MODE_NAMES[rec['mode']]}")
    line("OCTAVE", str(rec["octave"]))
    line("BARS", str(rec["bars"]))
    line("DRUMS", DRUMS_NAMES[rec["pat"]])
    line("KIT", KIT_NAMES[rec["kit"]])
    line("WAVE", WAVE_NAMES[rec["wave"]])
    line("FILTER", FMODE_NAMES[rec["fmode"]])
    for pg in range(NPAGES):
        line(f"PAGE{pg + 1}", " ".join(f"{MAC_NAMES[pg][i]} {rec['mp'][pg][i]}" for i in range(PAGE_N)))
    line("LFO", ",".join(str(v) for v in rec["lfo_amt"]))
    out.append("LFO SEL " + LDEST_NAMES[rec["lfo_sel"]])
    line("STEPS", format_steps(rec["steps"]))
    return "\n".join(out) + "\n"


# ---------------------------------------------------------------------------------- the cover ---

def load_cover(path):
    """Read a 1-bit cover image -> (width, height, packed bits). Pixels brighter than mid-grey are ink
    (1); bits are row-major, MSB first, matching art/png2splash.py. Accepts any size up to 240 x 240."""
    from PIL import Image
    try:
        im = Image.open(path)
    except OSError as e:
        raise TrackError(f"cannot read cover {path}: {e}") from None
    w, h = im.size
    if w < 1 or h < 1 or w > COVER_MAX_W or h > COVER_MAX_H:
        raise TrackError(f"cover {path}: {w}x{h} outside 1..{COVER_MAX_W} x 1..{COVER_MAX_H}")
    if "A" in im.getbands():
        rgba = im.convert("RGBA")
        bg = Image.new("RGBA", rgba.size, (0, 0, 0, 255))
        im = Image.alpha_composite(bg, rgba).convert("L")
    else:
        im = im.convert("L")
    gray = im.tobytes()
    bits = bytearray((w * h + 7) // 8)
    for i, v in enumerate(gray):
        if v > 127:
            bits[i >> 3] |= 0x80 >> (i & 7)
    return w, h, bytes(bits)


def _cover_bits(w, h):
    return (w * h + 7) // 8


def build_record(text, base_dir=None, cover_path=None):
    """Text -> a complete record, loading its cover from COVER or the cover_path argument (which wins).
    A relative path is resolved against base_dir when one is given."""
    rec = parse_text(text)
    path = cover_path if cover_path is not None else rec.get("cover_path")
    if path:
        real = path if os.path.isabs(path) or not base_dir else os.path.join(base_dir, path)
        w, h, bits = load_cover(real)
        rec["cover_w"], rec["cover_h"], rec["cover"] = w, h, bits
        rec["cover_path"] = path
    return rec


# ---------------------------------------------------------------------------- validating/packing ---

def _validate(rec):
    """Every field against the firmware's own ranges; raises TrackError naming the field."""
    def int_range(key, lo, hi):
        v = rec.get(key)
        if not isinstance(v, int) or isinstance(v, bool) or v < lo or v > hi:
            raise TrackError(f"{key}: {v!r} out of range {lo}..{hi}")

    if not isinstance(rec.get("name"), str) or not rec["name"]:
        raise TrackError("name: must be a non-empty string")
    _check_text(rec["name"], 15, "name")
    if not isinstance(rec.get("tagline", ""), str):
        raise TrackError("tagline: must be a string")
    _check_text(rec.get("tagline", ""), 31, "tagline")
    mp = rec.get("mp")
    if not isinstance(mp, (list, tuple)) or len(mp) != NPAGES:
        raise TrackError(f"mp: needs {NPAGES} rows of {PAGE_N}")
    for pg, row in enumerate(mp):
        if not isinstance(row, (list, tuple)) or len(row) != PAGE_N:
            raise TrackError(f"mp[{pg}]: needs {PAGE_N} values")
        for slot, v in enumerate(row):
            if not isinstance(v, int) or isinstance(v, bool) or not 0 <= v <= 11:
                raise TrackError(f"mp[{pg}][{slot}]: {v!r} out of range 0..11")
    for key, limit in (("wave", len(WAVE_NAMES)), ("fmode", len(FMODE_NAMES)),
                        ("kit", len(KIT_NAMES)), ("pat", len(DRUMS_NAMES)),
                        ("mode", len(MODE_NAMES)), ("lfo_sel", len(LDEST_NAMES))):
        int_range(key, 0, limit - 1)
    int_range("locked", 0, 1)
    int_range("tonic", 0, 11)
    int_range("octave", -2, 2)
    int_range("bpm", 40, 245)
    int_range("swing", 0, 11)
    int_range("gate", 0, 11)
    int_range("bars", 1, 4)
    amt = rec.get("lfo_amt")
    if not isinstance(amt, (list, tuple)) or len(amt) != 3:
        raise TrackError("lfo_amt: needs three values")
    for i, v in enumerate(amt):
        if not isinstance(v, int) or isinstance(v, bool) or not 0 <= v <= 11:
            raise TrackError(f"lfo_amt[{i}]: {v!r} out of range 0..11")
    steps = rec.get("steps")
    if not isinstance(steps, (list, tuple)) or len(steps) != RIFF_STEPS:
        raise TrackError(f"steps: needs {RIFF_STEPS} steps")
    for i, s in enumerate(steps):
        if not isinstance(s, (list, tuple)) or len(s) != 2:
            raise TrackError(f"steps[{i}]: needs {{pit, art}}")
        pit, art = s
        if not isinstance(pit, int) or not isinstance(art, int):
            raise TrackError(f"steps[{i}]: pit and art must be ints")
        if not (pit == 0 or 1 <= pit <= 7 or 0x80 <= pit <= 0xFF):
            raise TrackError(f"steps[{i}]: pit {pit} is not a rest, a degree 1..7 or 0x80|midi")
        if 0x80 <= pit < 0x80 + 12:
            raise TrackError(f"steps[{i}]: note {pit & 0x7F} is below C0 (MIDI 12)")
        if art & ~0x3F:
            raise TrackError(f"steps[{i}]: art {art:#04x} has bits outside R_* and the ratchet")
        if pit == 0 and art:
            raise TrackError(f"steps[{i}]: a rest carries no articulation")
    cw, ch, bits = rec.get("cover_w", 0), rec.get("cover_h", 0), rec.get("cover", b"")
    if not isinstance(cw, int) or not isinstance(ch, int):
        raise TrackError("cover_w/cover_h must be ints")
    if cw < 0 or ch < 0 or cw > COVER_MAX_W or ch > COVER_MAX_H:
        raise TrackError(f"cover: {cw}x{ch} outside 0..{COVER_MAX_W} x 0..{COVER_MAX_H}")
    if (cw == 0) != (ch == 0):
        raise TrackError(f"cover: {cw}x{ch} — width and height must both be 0 or both nonzero")
    want = _cover_bits(cw, ch)
    if not isinstance(bits, (bytes, bytearray)) or len(bits) != want:
        raise TrackError(f"cover: {len(bits) if isinstance(bits, (bytes, bytearray)) else type(bits).__name__} "
                          f"bytes, {cw}x{ch} needs {want}")
    total = FIXED + want + 4
    if total > ENVELOPE_SLEEVE:
        raise TrackError(f"record is {total} bytes, over the {ENVELOPE_SLEEVE}-byte sleeve envelope")


def pack(record):
    """A record dict -> the .spn bytes (magic, version, reserved, name, tagline, band, tune, cover
    width/height and bits, zlib CRC-32 little-endian last)."""
    _validate(record)
    out = bytearray()
    out += MAGIC
    out += struct.pack("<HH", VERSION, 0)
    out += record["name"].encode("ascii").ljust(NAME_LEN, b"\0")
    out += record.get("tagline", "").encode("ascii").ljust(TAGLINE_LEN, b"\0")
    for row in record["mp"]:
        out += bytes(row)
    out += bytes([record["wave"], record["fmode"], record["kit"], record["pat"],
                   record["locked"], record["tonic"], record["mode"]])
    out += struct.pack("<b", record["octave"])
    out += bytes([record["bpm"], record["swing"], record["gate"], record["bars"]])
    out += bytes(record["lfo_amt"])
    out += bytes([record["lfo_sel"]])
    for pit, art in record["steps"]:
        out += bytes([pit, art])
    out += struct.pack("<HH", record["cover_w"], record["cover_h"])
    out += bytes(record["cover"])
    out += struct.pack("<I", crc32(out))
    return bytes(out)


def unpack(data):
    """The .spn bytes -> a record dict. Checks magic, version, reserved, every range, the exact length
    and the CRC-32; raises TrackError naming what is wrong."""
    data = bytes(data)
    if len(data) < FIXED + 4:
        raise TrackError(f"file is {len(data)} bytes, shorter than the {FIXED + 4}-byte minimum")
    if data[:4] != MAGIC:
        raise TrackError(f"bad magic {data[:4]!r}, expected {MAGIC!r}")
    version, reserved = struct.unpack_from("<HH", data, 4)
    if version != VERSION:
        raise TrackError(f"unsupported version {version}, expected {VERSION}")
    if reserved != 0:
        raise TrackError(f"reserved field is {reserved}, must be 0")
    got_crc = struct.unpack_from("<I", data, len(data) - 4)[0]
    want_crc = crc32(data[:-4])
    if got_crc != want_crc:
        raise TrackError(f"CRC-32 mismatch: file says {got_crc:08X}, bytes give {want_crc:08X}")

    rec = {}
    name_b = data[8:24]
    tag_b = data[24:56]
    rec["name"] = _unpad(name_b, "name", 15)
    rec["tagline"] = _unpad(tag_b, "tagline", 31)
    rec["mp"] = [[data[56 + pg * 4 + slot] for slot in range(4)] for pg in range(NPAGES)]
    rec["wave"] = data[76]
    rec["fmode"] = data[77]
    rec["kit"] = data[78]
    rec["pat"] = data[79]
    rec["locked"] = data[80]
    rec["tonic"] = data[81]
    rec["mode"] = data[82]
    rec["octave"] = struct.unpack_from("<b", data, 83)[0]
    rec["bpm"] = data[84]
    rec["swing"] = data[85]
    rec["gate"] = data[86]
    rec["bars"] = data[87]
    rec["lfo_amt"] = [data[88], data[89], data[90]]
    rec["lfo_sel"] = data[91]
    rec["steps"] = [(data[92 + i * 2], data[93 + i * 2]) for i in range(RIFF_STEPS)]
    cw, ch = struct.unpack_from("<HH", data, 220)
    want_len = FIXED + _cover_bits(cw, ch) + 4
    if cw > COVER_MAX_W or ch > COVER_MAX_H:
        raise TrackError(f"cover: {cw}x{ch} outside 0..{COVER_MAX_W} x 0..{COVER_MAX_H}")
    if (cw == 0) != (ch == 0):
        raise TrackError(f"cover: {cw}x{ch} — width and height must both be 0 or both nonzero")
    if len(data) != want_len:
        raise TrackError(f"file is {len(data)} bytes, {cw}x{ch} cover needs {want_len}")
    rec["cover_w"] = cw
    rec["cover_h"] = ch
    rec["cover"] = data[FIXED:FIXED + _cover_bits(cw, ch)]
    try:
        _validate(rec)
    except TrackError as e:
        raise TrackError(f"field out of range: {e}") from None
    return rec


def _unpad(raw, what, max_len):
    end = raw.find(b"\0")
    body = raw if end < 0 else raw[:end]
    if end >= 0 and any(raw[end:]):
        raise TrackError(f"{what}: non-zero bytes after the NUL terminator")
    for b in body:
        if b < 0x20 or b > 0x7E:
            raise TrackError(f"{what}: non-printable or non-ASCII byte {b:#04x}")
    return body.decode("ascii")


def check(data):
    """Validate .spn bytes; returns the unpacked record. Raises TrackError on any fault."""
    return unpack(data)


def envelope_name(size):
    if size <= ENVELOPE_FILLER:
        return "4 KB filler"
    if size <= ENVELOPE_SLEEVE:
        return "8 KB sleeve"
    return "oversize"


# ------------------------------------------------------------------------------------- the CLI ---

def main(argv=None, out=sys.stdout, err=sys.stderr):
    ap = argparse.ArgumentParser(description=__doc__,
                                 prog="track.py",
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)

    p_build = sub.add_parser("build", help="text source -> .spn")
    p_build.add_argument("text")
    p_build.add_argument("-o", "--output", default=None,
                          help="output .spn (default: build/records/<text stem>.spn)")
    p_build.add_argument("--cover", default=None,
                          help="cover image (overrides the text's COVER line)")

    p_unpack = sub.add_parser("unpack", help=".spn -> canonical text")
    p_unpack.add_argument("file")
    p_unpack.add_argument("-o", "--output", default=None, help="write the text here instead of stdout")

    p_check = sub.add_parser("check", help="validate a .spn")
    p_check.add_argument("file")

    args = ap.parse_args(argv)
    try:
        if args.cmd == "build":
            with open(args.text, "r", encoding="ascii") as f:
                text = f.read()
            rec = build_record(text, base_dir=os.path.dirname(os.path.abspath(args.text)),
                                cover_path=args.cover)
            data = pack(rec)
            out_path = args.output
            if out_path is None:
                stem = os.path.splitext(os.path.basename(args.text))[0]
                out_path = os.path.join("build", "records", stem + ".spn")
            parent = os.path.dirname(os.path.abspath(out_path))
            os.makedirs(parent, exist_ok=True)
            with open(out_path, "wb") as f:
                f.write(data)
            cover = f"{rec['cover_w']}x{rec['cover_h']}" if rec["cover_w"] else "none"
            print(f"built {out_path}: {len(data)} B, cover {cover}, {envelope_name(len(data))}",
                  file=out)
            return 0
        if args.cmd == "unpack":
            with open(args.file, "rb") as f:
                data = f.read()
            rec = unpack(data)
            text = format_text(rec)
            if args.output:
                with open(args.output, "w", encoding="ascii", newline="\n") as f:
                    f.write(text)
                print(f"wrote {args.output}", file=out)
            else:
                out.write(text)
            return 0
        if args.cmd == "check":
            with open(args.file, "rb") as f:
                data = f.read()
            rec = check(data)
            cover = f"{rec['cover_w']}x{rec['cover_h']}" if rec["cover_w"] else "none"
            print(f"ok {args.file}: {rec['name']!r}, {len(data)} B, cover {cover}, "
                  f"{envelope_name(len(data))}", file=out)
            return 0
    except (TrackError, OSError, UnicodeDecodeError) as e:
        print(f"track.py: {e}", file=err)
        return 1
    return 2


if __name__ == "__main__":
    sys.exit(main())
