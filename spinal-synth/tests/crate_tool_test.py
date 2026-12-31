#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 Charles Vestal
"""R8 slice 3: the crate exchange (app_sysex in spinal-synth/app.c) through tools/crate.py.

Drives the host simulator (`spinal-synth/build/host/spinal-synth_host --serve OUTDIR`) as an FM-1 over
USB-MIDI, the way tests/companion_test.py drives the companion services. Checked: the INFO answer,
the factory bootleg pack a fresh unit boots with (slice 5), an empty crate, putting and getting
records of every cover envelope, the error statuses (no transfer, out of order, a bad record, a full
crate), burying and clearing the graveyard, and the crate.py CLI itself.

    python3 spinal-synth/tests/crate_tool_test.py"""
import pathlib
import shutil
import struct
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import crate          # noqa: E402
import fm1_companion as COMP   # noqa: E402
import track          # noqa: E402

HOST = ROOT / "spinal-synth" / "build" / "host" / "spinal-synth_host"
PACK_DIR = ROOT / "spinal-synth" / "tracks" / "pack"
PACK_N = 5                 # the factory bootleg pack: slots 0..4 on a fresh unit (pack.h, slice 5)
fails = 0


def check(what, ok, got=""):
    global fails
    print(f"  {'ok  ' if ok else 'FAIL'} {what}" + (f": {got}" if not ok and got != "" else ""))
    fails += not ok


def build_record(text_path, cover=None):
    text = pathlib.Path(text_path).read_text(encoding="ascii")
    rec = track.build_record(text, base_dir=str(pathlib.Path(text_path).resolve().parent))
    if cover == "checker96":
        w = h = 96
        bits = bytearray((w * h + 7) // 8)
        for y in range(h):
            for x in range(w):
                if ((x // 8) + (y // 8)) & 1:
                    i = y * w + x
                    bits[i >> 3] |= 0x80 >> (i & 7)
        rec["cover_w"], rec["cover_h"], rec["cover"] = w, h, bytes(bits)
    elif cover == "max240":
        w = h = 240
        bits = bytearray((w * h + 7) // 8)
        for y in range(h):
            for x in range(w):
                if ((x // 8) + (y // 8)) & 1:
                    i = y * w + x
                    bits[i >> 3] |= 0x80 >> (i & 7)
        rec["cover_w"], rec["cover_h"], rec["cover"] = w, h, bytes(bits)
    return track.pack(rec)


def start(out):
    link = COMP.ServeLink([str(HOST), "--serve", str(out)])
    link.run(300)
    return link, crate.Client(link, timeout=0.5, tries=3)


def empty_crate(c):
    """A fresh FM-1 boots with the factory pack in slots 0..4: bury them all and clear the graveyard."""
    for s in range(PACK_N):
        c.bury(s)
    c.clear()


def test_factory_pack(out):
    link, c = start(out)
    i = c.info()
    check("a fresh unit boots with the factory pack: 5 live, 0 buried", i["live"] == PACK_N and i["buried"] == 0, i)
    texts = sorted(PACK_DIR.glob("*.txt"))
    check("tracks/pack holds one text per factory record", len(texts) == PACK_N, len(texts))
    for s, path in enumerate(texts):
        data = build_record(path)
        rec = track.unpack(data)
        e = c.slot(s)
        check(f"slot {s} is '{rec['name']}', {len(data)} B, cover 240x140",
              e["state"] == "live" and e["name"] == rec["name"] and e["len"] == len(data)
              and (e["cover_w"], e["cover_h"]) == (240, 140), e)
        check(f"slot {s} reads back byte for byte as tracks/pack/{path.name}", c.get(s) == data)
    link.close()


def test_basics(out):
    link, c = start(out)
    empty_crate(c)
    i = c.info()
    check("protocol 1, 32 slots, empty", i["version"] == 1 and i["slots"] == 32 and i["live"] == 0
          and i["buried"] == 0, i)
    check("max record 7428 B, 512 B chunks", (i["max_record"], i["chunk"]) == (7428, 512), i)
    e = c.slot(0)
    check("empty slot 0", e["state"] == "empty" and e["len"] == 0 and e["name"] == "", e)

    filler = build_record(ROOT / "spinal-synth" / "tracks" / "01-the-riff.txt")
    sleeve = build_record(ROOT / "spinal-synth" / "tracks" / "01-the-riff.txt", "checker96")
    maxrec = build_record(ROOT / "spinal-synth" / "tracks" / "01-the-riff.txt", "max240")
    check("fixture sizes", (len(filler), len(sleeve), len(maxrec)) == (228, 1380, 7428),
          (len(filler), len(sleeve), len(maxrec)))

    slot = c.put(filler)
    check("put the filler record -> slot 0", slot == 0, slot)
    e = c.slot(0)
    check("list shows it live", e["state"] == "live" and e["len"] == 228 and e["name"] == "THE RIFF"
          and e["cover_w"] == 0 and e["cover_h"] == 0, e)
    check("device index agrees", link.cmd("expect crate_live 1")[-1].startswith("  ok"))
    check("get returns the exact bytes", c.get(0) == filler, len(c.get(0)))
    check("put the 96x96 sleeve -> slot 1", c.put(sleeve) == 1)
    check("get returns the 96x96 sleeve", c.get(1) == sleeve)
    e = c.slot(1)
    check("list shows 96x96", (e["cover_w"], e["cover_h"], e["len"]) == (96, 96, 1380), e)
    check("put the 240x240 record -> slot 2", c.put(maxrec) == 2)
    check("get returns the 240x240 record", c.get(2) == maxrec)
    e = c.slot(2)
    check("list shows 240x240", (e["cover_w"], e["cover_h"], e["len"]) == (240, 240, 7428), e)
    check("three live on the device", link.cmd("expect crate_live 3")[-1].startswith("  ok"))
    link.close()


def test_errors(out):
    link, c = start(out)
    empty_crate(c)
    # DATA with no transfer open
    st, _ = c.request(crate.OP_DATA, struct.pack("<HH", 0, 1) + b"\x00")
    check("DATA without BEGIN -> no transfer", st == 8, st)
    st, _ = c.request(crate.OP_COMMIT)
    check("COMMIT without BEGIN -> no transfer", st == 8, st)
    # BEGIN, wrong offset, abort
    st, pay = c.request(crate.OP_BEGIN, struct.pack("<H", 228))
    check("BEGIN opens slot 0", st == 0 and pay[0] == 0, (st, pay))
    st, _ = c.request(crate.OP_DATA, struct.pack("<HH", 4, 1) + b"\x00")
    check("DATA out of order -> status 7", st == 7, st)
    st, _ = c.request(crate.OP_COMMIT)
    check("COMMIT short -> bad length", st == 3, st)
    st, _ = c.request(crate.OP_ABORT)
    check("ABORT ok", st == 0, st)
    check("after ABORT the slot is empty", c.slot(0)["state"] == "empty", c.slot(0))
    # a full-length but invalid record: BEGIN, 228 bytes of junk, COMMIT -> bad record
    st, pay = c.request(crate.OP_BEGIN, struct.pack("<H", 228))
    slot = pay[0]
    off = 0
    while off < 228:
        part = b"\x55" * min(200, 228 - off)
        st, _ = c.request(crate.OP_DATA, struct.pack("<HH", off, len(part)) + part)
        if st != 0:
            break
        off += len(part)
    check("three DATA frames accepted", st == 0 and off == 228, (st, off))
    st, _ = c.request(crate.OP_COMMIT)
    check("COMMIT of junk -> bad record", st == 4, st)
    check("the slot stays empty", c.slot(slot)["state"] == "empty", c.slot(slot))
    # BEGIN with a bad length
    st, _ = c.request(crate.OP_BEGIN, struct.pack("<H", 227))
    check("BEGIN 227 -> bad length", st == 3, st)
    st, _ = c.request(crate.OP_BEGIN, struct.pack("<H", 7429))
    check("BEGIN 7429 -> bad length", st == 3, st)
    # LIST and BURY out of range
    st, _ = c.request(crate.OP_LIST, bytes([32]))
    check("LIST slot 32 -> bad slot", st == 2, st)
    st, _ = c.request(crate.OP_BURY, bytes([0]))
    check("BURY an empty slot -> bad slot", st == 2, st)
    link.close()


def test_grave_and_full(out):
    link, c = start(out)
    empty_crate(c)
    filler = build_record(ROOT / "spinal-synth" / "tracks" / "01-the-riff.txt")
    for k in range(32):
        c.put(filler)
    i = c.info()
    check("32 puts fill the crate", i["live"] == 32 and i["buried"] == 0, i)
    st, _ = c.request(crate.OP_BEGIN, struct.pack("<H", 228))
    check("BEGIN when full -> crate full", st == 5, st)
    c.bury(0)
    i = c.info()
    check("bury slot 0: 31 live, 1 buried", (i["live"], i["buried"]) == (31, 1), i)
    check("slot 0 is buried", c.slot(0)["state"] == "buried", c.slot(0))
    check("slot 1 is still live", c.slot(1)["state"] == "live", c.slot(1))
    st, _ = c.request(crate.OP_BEGIN, struct.pack("<H", 228))
    check("a buried slot is not free until the graveyard is cleared", st == 5, st)
    c.clear()
    i = c.info()
    check("clear the graveyard: 31 live, 0 buried", (i["live"], i["buried"]) == (31, 0), i)
    check("the freed slot is empty", c.slot(0)["state"] == "empty", c.slot(0))
    check("put now lands in the freed slot", c.put(filler) == 0)
    link.close()


def test_cli(out):
    sim = f"{HOST} --serve {out}"
    r = subprocess.run([sys.executable, str(ROOT / "tools" / "crate.py"), "--serve-cmd", sim, "info"],
                        capture_output=True, text=True)
    check("CLI info exits 0 and sees the factory pack",
          r.returncode == 0 and f"crate protocol 1: 32 slots, {PACK_N} live, 0 buried" in r.stdout,
          (r.returncode, r.stdout, r.stderr))
    r = subprocess.run([sys.executable, str(ROOT / "tools" / "crate.py"), "--serve-cmd", sim, "put",
                         str(ROOT / "spinal-synth" / "tracks" / "01-the-riff.txt")],
                        capture_output=True, text=True)
    check("CLI put of a track text exits 0, into the first slot after the pack",
          r.returncode == 0 and f"-> slot {PACK_N}" in r.stdout, (r.returncode, r.stdout, r.stderr))
    r = subprocess.run([sys.executable, str(ROOT / "tools" / "crate.py"), "--serve-cmd", sim, "list"],
                        capture_output=True, text=True)
    check("CLI list exits 0 and shows the pack",
          r.returncode == 0 and f"crate: {PACK_N} live, 0 buried, 32 slots" in r.stdout
          and "THE RIFF" in r.stdout and "SHREDDER" in r.stdout, (r.returncode, r.stdout, r.stderr))


def main():
    out = pathlib.Path(tempfile.mkdtemp(prefix="crate_tool_"))
    try:
        test_factory_pack(out)
        test_basics(out)
        test_errors(out)
        test_grave_and_full(out)
        test_cli(out)
    finally:
        shutil.rmtree(out, ignore_errors=True)
    print(f"crate tool: {'FAILED' if fails else 'ok'}, {fails} failures")
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
