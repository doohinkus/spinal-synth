#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 Charles Vestal
"""R8 slice 1: tools/track.py and the .spn format (spinal-synth/docs/RECORDS.md).

The STEPS grammar is spinal-synth/riff.h's, mirrored exactly (its riff_test.c tables are copied below);
the record round-trips text -> .spn -> text; the binary layout is pinned by a golden hex dump; bad
files and bad fields are refused with a message naming what is wrong; covers pack MSB-first, 1 = ink;
and the CLI builds, unpacks and checks in a temp dir.

    python3 tests/track_test.py"""
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import track  # noqa: E402

TOOL = ROOT / "tools" / "track.py"
SAMPLE = ROOT / "spinal-synth" / "tracks" / "01-the-riff.txt"

checks = 0
fails = 0


def ok(cond, what):
    global checks, fails
    checks += 1
    if not cond:
        fails += 1
        print(f"  FAIL {what}")


def raises(fn, what, needle=""):
    global fails
    try:
        fn()
    except track.TrackError as e:
        ok(needle in str(e), f"{what} (message names {needle!r}: {e})" if needle else f"{what} ({e})")
        return str(e)
    except Exception as e:  # noqa: BLE001
        ok(False, f"{what} (wrong exception {type(e).__name__}: {e})")
        return ""
    ok(False, f"{what} (no error raised)")
    return ""


def busy_steps():
    row = ["1", "1m", "1m", "1m", "1", "1", "1", "3^", "5r2", "5r2",
           "5r3", "5r3m", "5r4", "5", "C4+", "F#3r2"]
    return [row[i % len(row)] for i in range(64)]


def steps_text(tokens):
    return " ".join(tokens)


def full_text(cover_line=None):
    toks = ["1", "1m", "1m", "1m", "1", "1", "1", "3^",
            "5r2", "5r2", "5r3", "5r3m", "5r4", "5", "C4+", "F#3r2"]
    tokens = [toks[i % len(toks)] for i in range(64)]
    lines = [
        "NAME    SMOKED E STORM",
        "TAGLINE the artist is the FM-1",
    ]
    if cover_line:
        lines.append(f"COVER   {cover_line}")
    lines += [
        "TEMPO   168",
        "SWING   5",
        "GATE    6",
        "LOCK    ON E HARM MIN",
        "OCTAVE  -1",
        "BARS    2",
        "DRUMS   D-BEAT",
        "KIT     DISCO",
        "WAVE    LEAD",
        "FILTER  BAND",
        "PAGE1   CRUNCH 9 REZO 2 SHRED 3 VOLUME 11",
        "PAGE2   SHAPE 2 DETUNE 4 XMOD 3 BIG BOTTOM 3",
        "PAGE3   RATE 1 AMOUNT 4 SHAPE 0 DEST 0",
        "PAGE4   ATTACK 0 DECAY 3 SUSTAIN 9 RELEASE 1",
        "PAGE5   TEMPO 5 CHORUS 3 DELAY 2 REVERB 2",
        "LFO     4,0,0",
        "LFO SEL FILTER",
        "STEPS   " + steps_text(tokens),
    ]
    return "\n".join(lines) + "\n"


# -----------------------------------------------------------------------------------
# 1. the step grammar, parity with spinal-synth/tests/riff_test.c
# -----------------------------------------------------------------------------------
def test_grammar():
    good = [
        (".",           0,           0,                                      1),
        ("1",           1,           0,                                      1),
        ("7",           7,           0,                                      1),
        ("5m",          5,           track.R_MUTE,                           1),
        ("3^",          3,           track.R_TIE,                            1),
        ("6>",          6,           track.R_ACC,                            1),
        ("1+",          1,           track.R_FIFTH,                          1),
        ("2r2",         2,           1 << 3,                                 2),
        ("2r4",         2,           3 << 3,                                 4),
        ("C4",          0x80 | 60,  0,                                      1),
        ("C#4",         0x80 | 61,  0,                                      1),
        ("Bb2",         0x80 | 46,  0,                                      1),
        ("G9",          0x80 | 127, 0,                                      1),
        ("A0",          0x80 | 21,  0,                                      1),
        ("F#3r3m^>",   0x80 | 54,  track.R_MUTE | track.R_TIE | track.R_ACC | (2 << 3), 3),
        ("F#3r3m^>+",  0x80 | 54,  track.R_MUTE | track.R_TIE | track.R_ACC | track.R_FIFTH | (2 << 3), 3),
    ]
    for tok, pit, art, rat in good:
        try:
            got = track.parse_step_token(tok)
        except track.TrackError as e:
            ok(False, f"token {tok} parsed ({e})")
            continue
        ok(got == (pit, art), f"token {tok}: pitch {pit}, art {art:02X} (got {got})")
        ok(((got[1] >> 3) & 3) + 1 == rat, f"token {tok}: ratchet {rat}")
        ok(track.step_token(pit, art) == track.step_token(*got), f"token {tok} formats canonically")

    bad = ["..", ".m", ".>", "0", "8", "r5", "1r1", "1r5", "1r3r4",
           "mm", "1^^", "1++", ".+", "+1", "1+2", "H4", "C", "C#", "4C",
           "1x", "-3", "G#9", "c4", "1 "]
    for tok in bad:
        raises(lambda t=tok: track.parse_step_token(t), f"token {tok!r} is refused")

    # canonical order: pitch ratchet mute tie accent fifth
    pit, art = track.parse_step_token("5^m+>r2")
    ok(track.step_token(pit, art) == "5r2m^>+", "flags typed any way come back canonical (5r2m^>+)")
    ok(track.parse_step_token("5r2m^>+") == (pit, art), "and the canonical text is the same step")

    # sixty-four positional tokens, busy row, round trip
    parsed = track.parse_steps(busy_steps())
    ok(len(parsed) == 64, "64 tokens parse")
    ok(parsed[8][0] == 5 and ((parsed[8][1] >> 3) & 3) + 1 == 2, "step 9 is the ratchet of two")
    ok(parsed[11][0] == 5 and (parsed[11][1] & track.R_MUTE)
       and ((parsed[11][1] >> 3) & 3) + 1 == 3, "step 12 is r3 and muted")
    ok(parsed[12][0] == 5 and ((parsed[12][1] >> 3) & 3) + 1 == 4, "step 13 is the ratchet of four")
    ok(parsed[14][0] == (0x80 | 60) and (parsed[14][1] & track.R_FIFTH),
       "step 15 is C4 with the fifth")
    ok(track.parse_steps(track.format_steps(parsed).split()) == parsed,
       "a busy 64-step grid round-trips through its text")

    # counts, and where the refusal points
    e = raises(lambda: track.parse_steps(["1", "2", "3"]), "three steps is short", "3 tokens")
    ok("3 tokens" in e and "64" in e, "the short-grid error says how many it has and the target")
    raises(lambda: track.parse_steps(["1"] * 65), "sixty-five is one too many", "65 tokens")
    toks = ["1"] * 64
    toks[4] = ".m"
    e = raises(lambda: track.parse_steps(toks), "a muted rest names its step", "STEPS token 4")
    ok(".m" in e, "and names the token")
    toks = ["1"] * 64
    toks[63] = "1r9"
    raises(lambda: track.parse_steps(toks), "ratchet nine is refused at the last step", "STEPS token 63")
    toks = ["1"] * 64
    toks[0] = "1++"
    raises(lambda: track.parse_steps(toks), "a doubled flag is refused at the first step", "STEPS token 0")

    # the pitch bounds are riff.h's: 0 is a rest, 1..7 degrees, 0x80|midi absolute
    ok(track.parse_step_token("C0") == (0x80 | 12, 0), "C0 is MIDI 12")
    ok(track.parse_step_token("G9") == (0x80 | 127, 0), "G9 is MIDI 127")
    raises(lambda: track.parse_step_token("Cb0"),
           "Cb0 is below C0 and refused (no canonical text)", "outside C0..G9")
    raises(lambda: track.step_token(0x80 | 11, 0), "a below-C0 pitch has no token",
           "below C0")


# -----------------------------------------------------------------------------------
# 2. text -> record -> pack -> unpack -> text
# -----------------------------------------------------------------------------------
def test_round_trip():
    rec = track.parse_text(full_text())
    ok(rec["name"] == "SMOKED E STORM", "NAME keeps its spaces")
    ok(rec["tagline"] == "the artist is the FM-1", "TAGLINE keeps its text")
    ok(rec["bpm"] == 168 and rec["swing"] == 5 and rec["gate"] == 6, "TEMPO/SWING/GATE read")
    ok(rec["locked"] == 1 and rec["tonic"] == 4 and rec["mode"] == 3,
       "LOCK ON E HARM MIN reads")
    ok(rec["octave"] == -1 and rec["bars"] == 2, "OCTAVE and BARS read")
    ok(rec["pat"] == track.DRUMS_NAMES.index("D-BEAT") and rec["kit"] == track.KIT_NAMES.index("DISCO")
       and rec["wave"] == track.WAVE_NAMES.index("LEAD")
       and rec["fmode"] == track.FMODE_NAMES.index("BAND"), "DRUMS/KIT/WAVE/FILTER read")
    ok(rec["mp"][1][3] == 3, "PAGE2's two-word macro BIG BOTTOM reads")
    ok(rec["lfo_amt"] == [4, 0, 0] and rec["lfo_sel"] == 0, "LFO and LFO SEL read")

    # no cover in the text: canonical text is the identity
    rec2 = track.unpack(track.pack(rec))
    ok(rec2 == {k: v for k, v in rec.items() if k != "cover_path"},
       "a record with no cover survives pack/unpack whole")
    ok(track.format_text(rec2) == track.format_text(rec), "and its text is the identity")
    ok(track.pack(rec2) == track.pack(rec), "and repacking is byte-identical")

    # defaults: only NAME and STEPS are required, the rest is the firmware's own defaults
    tiny = "NAME    TINY\nSTEPS   " + " ".join(["."] * 64) + "\n"
    t = track.parse_text(tiny)
    for key, want in (("tagline", ""), ("bpm", 155), ("swing", 0), ("gate", 6), ("bars", 4),
                       ("pat", 2), ("kit", 0), ("wave", 0), ("fmode", 0), ("locked", 1),
                       ("tonic", 4), ("mode", 0), ("octave", 0), ("lfo_amt", [4, 0, 0]),
                       ("lfo_sel", 0)):
        ok(t[key] == want, f"default {key} is {want!r} (got {t[key]!r})")
    ok(t["mp"] == track.DEFAULTS["mp"], "default macros are the firmware's own")
    ok(len(t["steps"]) == 64 and all(s == (0, 0) for s in t["steps"]), "64 rests by default STEPS")

    # LOCK OFF shorthand and explicit forms
    t2 = track.parse_text(full_text().replace("LOCK    ON E HARM MIN", "LOCK    OFF"))
    ok(t2["locked"] == 0 and t2["tonic"] == 4 and t2["mode"] == 0, "LOCK OFF leaves E PENTA")
    ok(track.format_text(t2).find("LOCK    OFF E PENTA\n") >= 0,
       "and formats as LOCK OFF E PENTA")
    t3 = track.parse_text(full_text().replace("LOCK    ON E HARM MIN", "LOCK    C# PHRYG DOM"))
    ok(t3["locked"] == 1 and t3["tonic"] == 1 and t3["mode"] == 2,
       "LOCK KEY MODE shorthand is ON")

    # full record with a 96x96 cover, built from a relative COVER path
    with tempfile.TemporaryDirectory() as td:
        cover_path = Path(td) / "cover.png"
        make_cover(cover_path, 96, 96, [(0, 0), (1, 0), (0, 1), (95, 95)])
        text = full_text("cover.png")
        full = track.build_record(text, base_dir=td)
        ok(full["cover_w"] == 96 and full["cover_h"] == 96 and len(full["cover"]) == 1152,
           "a 96x96 cover is 1152 packed bytes")
        spn = track.pack(full)
        ok(len(spn) == 1380, "the record with a 96x96 cover is 1380 bytes")
        back = track.unpack(spn)
        a = {k: v for k, v in full.items() if k != "cover_path"}
        ok(back == a, "the full record with a cover survives pack/unpack whole")
        ok(track.format_text(back) == track.format_text(full, cover_path=None),
           "its canonical text (no path) round-trips")
        ok(track.format_text(back, cover_path="cover.png") == track.format_text(full),
           "with the COVER path passed back it is the input text")
        rebuilt = track.build_record(track.format_text(back, cover_path="cover.png"), base_dir=td)
        ok(track.pack(rebuilt) == spn, "and rebuilding from that text is byte-identical")

        # a 240x140 cover: the 8 KB sleeve envelope
        big = track.format_text(back, cover_path="big.png")
        make_cover(Path(td) / "big.png", 240, 140, [(0, 0), (239, 139)])
        bigrec = track.build_record(big, base_dir=td)
        bigspn = track.pack(bigrec)
        ok(len(bigrec["cover"]) == 4200, "a 240x140 cover is 4200 packed bytes")
        ok(len(bigspn) == 4428, "the record with a 240x140 cover is 4428 bytes")
        ok(track.unpack(bigspn) == {k: v for k, v in bigrec.items() if k != "cover_path"},
           "the 240x140 record round-trips")
        ok(track.envelope_name(len(spn)) == "4 KB filler"
           and track.envelope_name(len(bigspn)) == "8 KB sleeve",
           "the two envelopes are named")

    # the repo's sample track builds and round-trips
    ok(SAMPLE.exists(), f"the sample track exists at {SAMPLE}")
    sample_text = SAMPLE.read_text(encoding="ascii")
    srec = track.build_record(sample_text)
    ok(track.pack(track.unpack(track.pack(srec))) == track.pack(srec),
       "the sample track builds and round-trips byte for byte")
    ok(track.format_text(track.unpack(track.pack(srec))) == track.format_text(srec),
       "and its text round-trips")


def make_cover(path, w, h, whites):
    """A black L image with the given (x, y) pixels white."""
    im = Image.new("L", (w, h), 0)
    px = im.load()
    for x, y in whites:
        px[x, y] = 255
    im.save(path)


# -----------------------------------------------------------------------------------
# 3. golden bytes: the layout is pinned exactly
# -----------------------------------------------------------------------------------
GOLDEN_HEX = (
    "53504e3801000000474f4c44454e000000000000000000007465737400000000"
    "0000000000000000000000000000000000000000000000000001020304050607"
    "08090a0b0b0a09080706050401020305000702ff78030402010203020100bc20"
    "073f000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "886ad2c3"
)
GOLDEN_CRC = 0xC3D26A88


def golden_record():
    rec = track.default_record()
    rec.update({
        "name": "GOLDEN", "tagline": "test",
        "mp": [[0, 1, 2, 3], [4, 5, 6, 7], [8, 9, 10, 11], [11, 10, 9, 8], [7, 6, 5, 4]],
        "wave": 1, "fmode": 2, "kit": 3, "pat": 5,
        "locked": 0, "tonic": 7, "mode": 2, "octave": -1,
        "bpm": 120, "swing": 3, "gate": 4, "bars": 2,
        "lfo_amt": [1, 2, 3], "lfo_sel": 2,
        "steps": [(0, 0)] * 64,
    })
    rec["steps"][0] = (1, 0)
    rec["steps"][1] = (0x80 | 60, track.R_FIFTH)
    rec["steps"][2] = (7, (3 << 3) | track.R_MUTE | track.R_TIE | track.R_ACC | track.R_FIFTH)
    return rec


def test_golden():
    data = track.pack(golden_record())
    ok(len(data) == 228, "the golden record is 228 bytes (224 fixed + 0 cover + 4 CRC)")
    ok(data.hex() == GOLDEN_HEX, "the golden bytes match the pinned layout")
    ok(track.crc32(data[:-4]) == GOLDEN_CRC, "the golden CRC-32 is C3D26A88")
    ok(struct.unpack_from("<I", data, 224)[0] == GOLDEN_CRC, "the CRC is little-endian last")
    ok(data[:4] == b"SPN8", "magic SPN8")
    ok(struct.unpack_from("<HH", data, 4) == (1, 0), "version 1, reserved 0")
    ok(data[8:24].rstrip(b"\0") == b"GOLDEN" and data[24:56].rstrip(b"\0") == b"test",
       "name and tagline are NUL-padded")
    ok(track.unpack(data) == golden_record(), "golden record unpacks to the same dict")
    ok(track.pack(track.unpack(data)) == data, "golden record repacks byte-identically")


# -----------------------------------------------------------------------------------
# 4. rejections: every bad file and every bad field has a message
# -----------------------------------------------------------------------------------
def test_rejections():
    golden = bytearray(track.pack(golden_record()))

    def mutated(off, val):
        b = bytearray(golden)
        b[off] = val
        b[-4:] = struct.pack("<I", track.crc32(b[:-4]))
        return bytes(b)

    raises(lambda: track.unpack(b"SPN7" + bytes(golden[4:])), "bad magic", "bad magic")
    raises(lambda: track.unpack(golden[:4] + b"\x02\x00" + bytes(golden[6:])),
           "wrong version", "unsupported version 2")
    raises(lambda: track.unpack(golden[:6] + b"\x01\x00" + bytes(golden[8:])),
           "nonzero reserved", "reserved field is 1")
    raises(lambda: track.unpack(bytes(golden[:-1])), "truncated by one byte", "shorter than")
    raises(lambda: track.unpack(bytes(golden[:100])), "short file", "shorter than")
    raises(lambda: track.unpack(bytes(golden[:-4])), "missing CRC", "shorter than")
    raises(lambda: track.unpack(bytes(golden) + b"\0"), "one byte too many", "CRC-32 mismatch")
    b = bytearray(golden)
    b[100] ^= 0x01
    raises(lambda: track.unpack(bytes(b)), "a flipped payload bit", "CRC-32 mismatch")
    b = bytearray(golden)
    b[-1] ^= 0x80
    raises(lambda: track.unpack(bytes(b)), "a flipped CRC bit", "CRC-32 mismatch")
    raises(lambda: track.unpack(mutated(84, 255)), "bpm 255 in a CRC-valid file",
           "bpm: 255 out of range 40..245")
    raises(lambda: track.unpack(mutated(56, 12)), "mp[0][0]=12 in a CRC-valid file",
           "mp[0][0]: 12 out of range 0..11")
    raises(lambda: track.unpack(mutated(76, 3)), "wave 3 in a CRC-valid file",
           "wave: 3 out of range 0..2")
    raises(lambda: track.unpack(mutated(83, 0x7F)), "octave +127 in a CRC-valid file",
           "octave: 127 out of range -2..2")
    raises(lambda: track.unpack(mutated(220, 1)), "cover 1x0 in a CRC-valid file",
           "width and height must both be 0 or both nonzero")
    b = bytearray(golden)
    b[220:224] = struct.pack("<HH", 241, 1)
    b[-4:] = struct.pack("<I", track.crc32(b[:-4]))
    raises(lambda: track.unpack(bytes(b)), "cover 241x1 in a CRC-valid file", "outside")

    # bad fields refused at pack time, naming the field
    cases = [
        ("mp 12", lambda r: r["mp"][2].__setitem__(1, 12), "mp[2][1]"),
        ("wave 3", lambda r: r.__setitem__("wave", 3), "wave"),
        ("fmode 3", lambda r: r.__setitem__("fmode", 3), "fmode"),
        ("kit 8", lambda r: r.__setitem__("kit", 8), "kit"),
        ("pat 6", lambda r: r.__setitem__("pat", 6), "pat"),
        ("locked 2", lambda r: r.__setitem__("locked", 2), "locked"),
        ("tonic 12", lambda r: r.__setitem__("tonic", 12), "tonic"),
        ("mode 6", lambda r: r.__setitem__("mode", 6), "mode"),
        ("octave 3", lambda r: r.__setitem__("octave", 3), "octave"),
        ("octave -3", lambda r: r.__setitem__("octave", -3), "octave"),
        ("bpm 39", lambda r: r.__setitem__("bpm", 39), "bpm"),
        ("bpm 246", lambda r: r.__setitem__("bpm", 246), "bpm"),
        ("swing 12", lambda r: r.__setitem__("swing", 12), "swing"),
        ("gate 12", lambda r: r.__setitem__("gate", 12), "gate"),
        ("bars 0", lambda r: r.__setitem__("bars", 0), "bars"),
        ("bars 5", lambda r: r.__setitem__("bars", 5), "bars"),
        ("lfo_amt 12", lambda r: r.__setitem__("lfo_amt", [4, 12, 0]), "lfo_amt[1]"),
        ("lfo_sel 3", lambda r: r.__setitem__("lfo_sel", 3), "lfo_sel"),
        ("name too long", lambda r: r.__setitem__("name", "SIXTEEN CHARACTERS"),
         "at most 15"),
        ("tagline too long", lambda r: r.__setitem__("tagline", "x" * 32), "at most 31"),
        ("empty name", lambda r: r.__setitem__("name", ""), "name"),
        ("non-ASCII name", lambda r: r.__setitem__("name", "CAF\u00c9"), "non-printable"),
        ("steps short", lambda r: r.__setitem__("steps", r["steps"][:63]), "64 steps"),
        ("rest with art", lambda r: r["steps"].__setitem__(0, (0, track.R_MUTE)), "rest carries no"),
        ("bad art bits", lambda r: r["steps"].__setitem__(0, (1, 0x40)), "outside R_*"),
        ("bad pit", lambda r: r["steps"].__setitem__(0, (8, 0)), "not a rest, a degree"),
        ("below C0", lambda r: r["steps"].__setitem__(0, (0x80 | 11, 0)), "below C0"),
        ("cover half-zero", lambda r: (r.__setitem__("cover_w", 1), r.__setitem__("cover_h", 0)),
         "both be 0 or both nonzero"),
        ("cover oversize", lambda r: (r.__setitem__("cover_w", 241), r.__setitem__("cover_h", 1)),
         "outside"),
        ("cover bits short", lambda r: (r.__setitem__("cover_w", 8), r.__setitem__("cover_h", 8),
                                          r.__setitem__("cover", b"\0")), "needs 8"),
    ]
    for what, mut, needle in cases:
        r = golden_record()
        mut(r)
        raises(lambda r=r: track.pack(r), f"pack refuses {what}", needle)

    # text errors name the line and the problem
    def bad_text(text, needle, what):
        raises(lambda: track.parse_text(text), what, needle)

    bad_text(full_text().replace("TEMPO   168", "TEMPO   300"), "line 3", "TEMPO out of range")
    bad_text(full_text().replace("TEMPO   168", "TEMPO   300"), "40..245", "TEMPO range named")
    bad_text(full_text().replace("SWING   5", "SWING   12"), "SWING: 12 out of range 0..11",
              "SWING out of range")
    bad_text(full_text().replace("DRUMS   D-BEAT", "DRUMS   WALTZ"), "unknown DRUMS",
              "unknown DRUMS")
    bad_text(full_text().replace("KIT     DISCO", "KIT     GLAM"), "unknown KIT", "unknown KIT")
    bad_text(full_text().replace("WAVE    LEAD", "WAVE   SPACE"), "unknown WAVE", "unknown WAVE")
    bad_text(full_text().replace("FILTER  BAND", "FILTER  NOTCH"), "unknown FILTER",
              "unknown FILTER")
    bad_text(full_text().replace("CRUNCH 9", "CRUNCH 12"), "CRUNCH: 12 out of range 0..11",
              "macro out of range")
    bad_text(full_text().replace("CRUNCH 9", "CRANK 9"), "unknown macro 'CRANK'",
              "unknown macro on a page")
    bad_text(full_text().replace("CRUNCH 9", "CRUNCH x"), "is not a number",
              "non-numeric macro value")
    bad_text(full_text().replace("LOCK    ON E HARM MIN", "LOCK    ON H DORIAN"),
              "unknown key 'H'", "unknown key")
    bad_text(full_text().replace("LOCK    ON E HARM MIN", "LOCK    ON E LYDIAN"),
              "unknown scale mode", "unknown scale mode")
    bad_text(full_text().replace("LFO     4,0,0", "LFO     4,0"), "needs three amounts",
              "LFO needs three amounts")
    bad_text(full_text().replace("LFO SEL FILTER", "LFO SEL SIDEWAYS"),
              "LFO SEL: 'SIDEWAYS' is not a number", "LFO SEL bad name")
    bad_text(full_text().replace(" 1m ", " .m ", 1),
              "line 20: STEPS token 1", "bad step names its line and token")
    bad_text(full_text() + "WHAT    1\n", "line 21: unknown keyword 'WHAT'",
              "unknown keyword")
    bad_text(full_text() + "NAME    AGAIN\n", "NAME appears twice", "duplicate line")
    bad_text("TEMPO 120\nSTEPS " + " ".join(["."] * 64) + "\n", "missing NAME", "missing NAME")
    bad_text("NAME X\n", "missing STEPS", "missing STEPS")
    bad_text(full_text().replace("PAGE1   CRUNCH 9 REZO 2 SHRED 3 VOLUME 11",
                                  "PAGE1   CRUNCH 9 REZO 2 SHRED 3"),
              "needs all four macros", "missing page macro")
    bad_text(full_text().replace("PAGE1   CRUNCH 9 REZO 2 SHRED 3 VOLUME 11",
                                  "PAGE1   CRUNCH 9 REZO 2 SHRED 3 SHRED 9"),
              "appears twice", "duplicate macro on a page")


# -----------------------------------------------------------------------------------
# 5. covers: MSB-first, 1 = ink, bit counts and sizes
# -----------------------------------------------------------------------------------
def test_cover():
    with tempfile.TemporaryDirectory() as td:
        p = Path(td) / "c.png"
        make_cover(p, 96, 96, [(0, 0), (1, 0), (7, 0), (0, 1), (95, 95)])
        w, h, bits = track.load_cover(str(p))
        ok((w, h) == (96, 96), "load_cover reads 96x96")
        ok(len(bits) == 1152, "96x96 is 9216 bits = 1152 bytes")
        ok(bits[0] == 0xC1, f"row 0 bits 0,1,7 are MSB-first 11000001 (got {bits[0]:02X})")
        ok(bits[12] == 0x80, "pixel (0,1) is the MSB of byte 12")
        ok(bits[11] == 0 and bits[13] == 0, "no bits bleed between rows")
        ok(bits[-1] == 0x01, "pixel (95,95) is the last bit (LSB of the last byte)")
        ok(track.FIXED + len(bits) + 4 == 1380, "96x96 record is 1380 bytes")

        white = Path(td) / "w.png"
        Image.new("L", (96, 96), 255).save(white)
        _, _, wb = track.load_cover(str(white))
        ok(all(b == 0xFF for b in wb), "an all-white cover is all ink (1 bits)")

        black = Path(td) / "b.png"
        Image.new("L", (96, 96), 0).save(black)
        _, _, bb = track.load_cover(str(black))
        ok(all(b == 0x00 for b in bb), "an all-black cover is all 0 bits")

        rgba = Path(td) / "t.png"
        im = Image.new("RGBA", (8, 8), (255, 255, 255, 0))
        im.putpixel((0, 0), (255, 255, 255, 255))
        im.save(rgba)
        _, _, tb = track.load_cover(str(rgba))
        ok(tb[0] == 0x80, "transparent pixels are black; opaque white is ink")

        big = Path(td) / "big.png"
        make_cover(big, 240, 140, [(0, 0), (239, 139)])
        w, h, bits = track.load_cover(str(big))
        ok((w, h) == (240, 140) and len(bits) == 4200, "240x140 is 33600 bits = 4200 bytes")
        ok(track.FIXED + len(bits) + 4 == 4428, "240x140 record is 4428 bytes")

        # sizes outside 1..240 or not an image
        for what, path, needle in (
            ("too wide", Path(td) / "wide.png", "outside 1..240"),
            ("too tall", Path(td) / "tall.png", "outside 1..240"),
        ):
            size = (241, 1) if what == "too wide" else (1, 241)
            Image.new("L", size, 0).save(path)
            raises(lambda p=path: track.load_cover(str(p)), f"cover {what} is refused", needle)
        notimg = Path(td) / "not.txt"
        notimg.write_text("no")
        raises(lambda: track.load_cover(str(notimg)), "a non-image is refused", "cannot read cover")


# -----------------------------------------------------------------------------------
# 6. the CLI: build / unpack / check in a temp dir
# -----------------------------------------------------------------------------------
def test_cli():
    with tempfile.TemporaryDirectory() as td:
        td = Path(td)
        make_cover(td / "cover.png", 96, 96, [(0, 0), (5, 7)])
        src = td / "01-smoke.txt"
        src.write_text(full_text("cover.png"), encoding="ascii")
        spn = td / "out" / "01-smoke.spn"

        r = subprocess.run([sys.executable, str(TOOL), "build", str(src), "-o", str(spn)],
                            capture_output=True, text=True)
        ok(r.returncode == 0, f"build exits 0 (got {r.returncode}: {r.stderr.strip()})")
        ok(spn.exists(), "build writes the .spn")
        data = spn.read_bytes()
        ok(data[:4] == b"SPN8" and len(data) == 1380, "built file is SPN8, 1380 bytes")
        ok("cover 96x96" in r.stdout and "4 KB filler" in r.stdout,
           "build reports the cover and envelope")

        # default output path: build/records/<stem>.spn under the cwd
        r = subprocess.run([sys.executable, str(TOOL), "build", str(src)],
                            capture_output=True, text=True, cwd=td)
        ok(r.returncode == 0 and (td / "build" / "records" / "01-smoke.spn").exists(),
           "build's default output is build/records/<stem>.spn")

        r = subprocess.run([sys.executable, str(TOOL), "check", str(spn)],
                            capture_output=True, text=True)
        ok(r.returncode == 0 and r.stdout.startswith("ok "), "check exits 0 and says ok")
        ok("SMOKED E STORM" in r.stdout and "1380 B" in r.stdout,
           "check reports the name and the size")

        r = subprocess.run([sys.executable, str(TOOL), "unpack", str(spn)],
                            capture_output=True, text=True)
        ok(r.returncode == 0, "unpack exits 0")
        expected = track.format_text(track.unpack(data))
        ok(r.stdout == expected, "unpack prints exactly the canonical text")
        out_txt = td / "unpacked.txt"
        r = subprocess.run([sys.executable, str(TOOL), "unpack", str(spn), "-o", str(out_txt)],
                            capture_output=True, text=True)
        ok(r.returncode == 0 and out_txt.read_text(encoding="ascii") == expected,
           "unpack -o writes the same text")

        # corrupt one byte: check and unpack both fail, naming the CRC
        corrupt = bytearray(data)
        corrupt[100] ^= 0x01
        bad = td / "bad.spn"
        bad.write_bytes(bytes(corrupt))
        r = subprocess.run([sys.executable, str(TOOL), "check", str(bad)],
                            capture_output=True, text=True)
        ok(r.returncode != 0 and "CRC-32 mismatch" in r.stderr,
           "a corrupted byte makes check exit non-zero and name the CRC")
        r = subprocess.run([sys.executable, str(TOOL), "unpack", str(bad)],
                            capture_output=True, text=True)
        ok(r.returncode != 0 and "CRC-32 mismatch" in r.stderr,
           "and unpack too")
        r = subprocess.run([sys.executable, str(TOOL), "check", str(td / "nope.spn")],
                            capture_output=True, text=True)
        ok(r.returncode != 0 and "track.py:" in r.stderr,
           "a missing file exits non-zero with a message")
        r = subprocess.run([sys.executable, str(TOOL), "check"],
                            capture_output=True, text=True)
        ok(r.returncode == 2, "missing arguments exit 2")

        # the repo's sample track through the CLI
        r = subprocess.run([sys.executable, str(TOOL), "build", str(SAMPLE),
                             "-o", str(td / "sample.spn")], capture_output=True, text=True)
        ok(r.returncode == 0 and (td / "sample.spn").stat().st_size == 228,
           "the repo's sample track builds by the CLI")


def main():
    for fn in (test_grammar, test_round_trip, test_golden, test_rejections, test_cover, test_cli):
        fn()
    print(f"track: {checks} checks, {fails} failures")
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
