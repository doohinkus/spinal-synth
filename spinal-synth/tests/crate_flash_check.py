#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 Charles Vestal
"""Check a host-simulator flash image's crate against tools/track.py (the .spn oracle).

    python3 spinal-synth/tests/crate_flash_check.py FLASH.bin [--expect SLOT:STATE:NAME:LEN]...

FLASH.bin is a 1 MiB image from the host simulator's `flash_dump` (host/plat_host.c). The crate
region is the one spinal-synth/app.h names: 32 slots of 8 KiB at 0x97000, each a 32-byte CRT1
header (spinal-synth/docs/RECORDS.md) followed by a complete .spn file. Every LIVE/BURIED header's
payload is validated with tools/track.py's check(); a header that says live whose payload does not
check is a failure. Exits 0 when every slot is clean (and every --expect holds), 1 otherwise.
"""
import argparse
import importlib.util
import pathlib
import struct
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import track  # noqa: E402  (the repo's own oracle)

CRATE_BASE = 0x97000
CRATE_SLOTS = 32
CRATE_SLOT_SIZE = 0x2000
CRATE_HEAD = 32
CRATE_MAGIC = b"CRT1"
CRATE_VERSION = 1
STATE_LIVE = 0x01
STATE_BURIED = 0x00


def crc32(data):
    return track.crc32(data)


def read_header(h):
    if h[:4] != CRATE_MAGIC:
        return None
    state, version, rsv = h[4], h[5], struct.unpack_from("<H", h, 6)[0]
    seq, length, crc, rsv2, hcrc, rsv3 = struct.unpack_from("<6I", h, 8)
    if version != CRATE_VERSION or state not in (STATE_LIVE, STATE_BURIED):
        return None
    if rsv != 0 or rsv2 != 0 or rsv3 != 0:
        return None
    tmp = bytearray(h[:24])
    tmp[4] = STATE_LIVE
    if crc32(tmp) != hcrc:
        return None
    if length < track.FIXED + 4 or length > CRATE_SLOT_SIZE - CRATE_HEAD:
        return None
    return {"state": state, "seq": seq, "len": length, "crc": crc}


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("flash", help="a 1 MiB flash image from the host simulator's flash_dump")
    ap.add_argument("--expect", action="append", default=[], metavar="SLOT:STATE:NAME:LEN",
                     help="assert a slot's state (live|buried|empty), name and length")
    args = ap.parse_args(argv)
    img = pathlib.Path(args.flash).read_bytes()
    if len(img) != 0x100000:
        print(f"crate_flash_check: {args.flash}: {len(img)} bytes, want a 1 MiB image")
        return 1
    fails = 0
    live = buried = 0
    seen = {}
    for slot in range(CRATE_SLOTS):
        at = CRATE_BASE + slot * CRATE_SLOT_SIZE
        h = img[at:at + CRATE_HEAD]
        hd = read_header(h)
        if hd is None:
            seen[slot] = ("empty", "", 0)
            continue
        payload = img[at + CRATE_HEAD:at + CRATE_HEAD + hd["len"]]
        state = "live" if hd["state"] == STATE_LIVE else "buried"
        try:
            rec = track.check(payload)
        except track.TrackError as e:
            print(f"FAIL slot {slot} {state}: track.py: {e}")
            fails += 1
            seen[slot] = ("bad", "", 0)
            continue
        if crc32(payload) != hd["crc"]:
            print(f"FAIL slot {slot} {state}: header crc {hd['crc']:08X} != payload {crc32(payload):08X}")
            fails += 1
            seen[slot] = ("bad", "", 0)
            continue
        cover = f"{rec['cover_w']}x{rec['cover_h']}" if rec["cover_w"] else "none"
        print(f"slot {slot} {state} '{rec['name']}' {len(payload)} B cover {cover} seq {hd['seq']}")
        seen[slot] = (state, rec["name"], len(payload))
        if state == "live":
            live += 1
        else:
            buried += 1
    for want in args.expect:
        try:
            s, state, name, length = want.split(":", 3)
            slot = int(s)
            if slot < 0 or slot >= CRATE_SLOTS:
                raise ValueError("slot out of range")
            got = seen.get(slot, ("empty", "", 0))
            ok = got == (state, name, int(length))
        except ValueError as e:
            print(f"FAIL --expect {want}: {e}")
            fails += 1
            continue
        if not ok:
            print(f"FAIL --expect {want}: got {got[0]}:{got[1]}:{got[2]}")
            fails += 1
    print(f"crate: {live} records, {buried} buried, {fails} failures")
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
