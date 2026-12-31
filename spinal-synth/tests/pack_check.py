#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Check the factory bootleg pack: art -> text -> pack.h -> the host simulator.

    python3 spinal-synth/tests/pack_check.py [--host HOST_BINARY]

1. art/records/*.png must be what art/make_covers.py renders (the five 240 x 140 sleeves).
2. spinal-synth/pack.h must equal what tracks/pack2c.py renders from tracks/pack/*.txt.
3. The records packed in pack.h are byte for byte tools/track.py's build of each text (PACK_N of
   them, each a valid SPN8 record with a 240 x 140 cover, its length in PACK_LEN).
4. tests/pack.txt runs in a fresh host simulator (erased flash, no settings record): the boot writes
   the pack into slots 0..4, THE CRATE wears and walks the five, saves one, and does not re-seed
   after the crate is emptied.
Exits 0 when every check passes, 1 otherwise.
"""
import argparse
import pathlib
import re
import subprocess
import sys
import tempfile

from PIL import Image

APP = pathlib.Path(__file__).resolve().parents[1]
ROOT = APP.parent
sys.path.insert(0, str(APP / "art"))
sys.path.insert(0, str(APP / "tracks"))
sys.path.insert(0, str(ROOT / "tools"))
import make_covers  # noqa: E402
import pack2c  # noqa: E402
import track  # noqa: E402

fails = 0
checks = 0


def ok(cond, what):
    global fails, checks
    checks += 1
    if cond:
        print(f"  ok {what}")
    else:
        print(f"FAIL {what}")
        fails += 1


def parse_header(path):
    txt = path.read_text()
    n = int(re.search(r"#define PACK_N (\d+)", txt).group(1))
    arrays = {m.group(1): bytes(int(v, 16) for v in re.findall(r"0x([0-9A-Fa-f]{2})", m.group(2)))
              for m in re.finditer(r"static const uint8_t (PACK_\d+)\[\d+\] = \{(.*?)\n\};", txt, re.S)}
    data = re.search(r"static const uint8_t \*const PACK_DATA\[PACK_N\] = \{(.*?)\};", txt, re.S).group(1)
    lens = re.search(r"static const uint16_t PACK_LEN\[PACK_N\] = \{(.*?)\};", txt, re.S).group(1)
    return n, arrays, re.findall(r"PACK_\d+", data), [int(v) for v in lens.replace(",", " ").split()]


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--host", default=str(APP / "build/host/spinal-synth_host"))
    args = ap.parse_args(argv)

    # 1. the covers are what art/make_covers.py renders
    for name, want in make_covers.render():
        path = make_covers.OUT / name
        ok(path.exists(), f"art/records/{name} exists")
        if path.exists():
            got = Image.open(path)
            ok(got.size == (240, 140) and got.mode == "L" and got.tobytes() == want.tobytes(),
               f"art/records/{name} is make_covers.py's 240x140 1-bit sleeve")

    # 2. the header is what tracks/pack2c.py renders
    header = APP / "pack.h"
    ok(header.read_text() == pack2c.render(), "pack.h matches tracks/pack2c.py over tracks/pack/*.txt")

    # 3. the header's records are track.py's build of the texts, and valid SPN8 records
    texts = sorted(pack2c.PACK_DIR.glob("*.txt"))
    n, arrays, ptrs, lens = parse_header(header)
    ok(n == len(texts) and n > 0, f"PACK_N is the number of texts in tracks/pack ({len(texts)})")
    ok(len(ptrs) == n and len(lens) == n, "PACK_DATA and PACK_LEN have PACK_N entries")
    for i, path in enumerate(texts):
        rec = track.build_record(path.read_text(encoding="ascii"), base_dir=str(path.parent))
        data = track.pack(rec)
        got = arrays.get(ptrs[i] if i < len(ptrs) else "", b"")
        ok(got == data and lens[i] == len(data),
           f"pack.h record {i} ({rec['name']}) is tools/track.py's build of {path.name}: {len(data)} B")
        try:
            back = track.check(got)
            ok(back["cover_w"] == 240 and back["cover_h"] == 140 and back["name"] == rec["name"],
               f"pack.h record {i} unpacks: '{back['name']}', cover 240x140")
        except track.TrackError as e:
            ok(False, f"pack.h record {i} unpacks: {e}")

    # 4. the host simulator on a fresh unit
    with tempfile.TemporaryDirectory() as tmp:
        proc = subprocess.run([args.host, str(APP / "tests" / "pack.txt"), tmp],
                               capture_output=True, text=True, cwd=str(ROOT))
        bad = [line for line in proc.stdout.splitlines() if "FAIL" in line]
        ok(proc.returncode == 0 and not bad, "tests/pack.txt in a fresh host simulator")
        for line in bad:
            print("   ", line)

    print(f"pack: {checks} checks, {fails} failures")
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
