#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Check the LFO SHAPE icon strip against the generated table and the host screen.

    python3 spinal-synth/tests/lfo_shapes_check.py [--host HOST_BINARY] [--font FONT_HEADER]

1. spinal-synth/lfo_shapes.h must equal what art/png2shapes.py renders from art/lfo-shapes.png.
2. The host simulator walks mp[2][2] = 0..11 on page 3 (LFO 1/2), once in NONE MORE BLACK and
   once in NONE MORE BRIGHT, and the 16 x 16 icon beside LSHAPE_NAME must be that state's tile:
   white ink for 0..10 and the value-11 red for 11 (black ink under the invert), with every
   transparent pixel left as the page background.
3. On the same shots, the main waveform preview below must have no zero line and no vertical
   anchor at its left edge: every pixel is background or ink (never the dim zero-line colour), and
   the first ink column (x 6) holds exactly the first sample's two rows.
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
ART = APP / "art"
sys.path.insert(0, str(ART))
import png2shapes  # noqa: E402

NAMES = ["SINE", "TRIANGLE", "SAW", "SQUARE", "S&H"]
STOPS = [0, 0, 1, 1, 1, 2, 2, 3, 3, 3, 4, 4]     # lfo_shape_stop(0..11)
ICON_W = ICON_H = 16
NAME_Y = 68                                        # lfo_screen(): SHAPE K3 <name> line, body coords
HEADER_H = 28                                      # draw(): the header band above the body canvas
PREVIEW_X, PREVIEW_Y = 6, 88                      # lfo_screen(): lfo_preview(6 + dx, 88 + dy, 228, 96, 36, ...)
PREVIEW_W, PREVIEW_H = 228, 96
# where the first sample of each shape lands (screen row): mid 136 - (int)(v(0) * 36) + 28
FIRST_ROW = {"SINE": 164, "TRIANGLE": 200, "SAW": 200, "SQUARE": 128, "S&H": 178}


def font_advance(path, name="FONT_XS_ADV"):
    m = re.search(re.escape(name) + r"\[95\]\s*=\s*\{([^}]*)\}", path.read_text())
    if not m:
        raise SystemExit(f"lfo_shapes_check: {name} not found in {path}")
    return [int(v) for v in m.group(1).split(",")]


def text_w(adv, s):
    return sum(adv[ord(c) - 32] for c in s)


def host_script():
    lines = ["listen", "wait 2400", "tap EDIT", "wait 40", "tap EDIT", "wait 60", "expect page 3"]
    for p in range(12):
        lines.append(f"shot s{p:02d}.png")
        if p < 11:
            lines += ["spin K3 1", "wait 60"]
    lines += ["tap GLO", "wait 60", "expect page 6", "spin K1 1", "wait 60",
              "said COLOUR NONE MORE BRIGHT", "expect glove 1",
              "tap GLO", "wait 60", "tap EDIT", "wait 40", "tap EDIT", "wait 60",
              "expect page 3", "spin K3 1", "wait 60", "expect mac10 0"]
    for p in range(12):
        lines.append(f"shot g{p:02d}.png")
        if p < 11:
            lines += ["spin K3 1", "wait 60"]
    return "\n".join(lines) + "\n"


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--host", default=str(APP / "build/host/spinal-synth_host"))
    ap.add_argument("--font", default=str(APP / "build/gen/felucca_font.h"))
    args = ap.parse_args(argv)

    fails = 0
    checks = 0

    # 1. the header is the art, packed
    want = png2shapes.render()
    got = (APP / "lfo_shapes.h").read_text()
    checks += 1
    if got != want:
        print("FAIL lfo_shapes.h does not match art/lfo-shapes.png (run art/png2shapes.py)")
        fails += 1
    else:
        print("  ok lfo_shapes.h matches art/lfo-shapes.png")

    adv = font_advance(pathlib.Path(args.font))
    art = Image.open(ART / "lfo-shapes.png").convert("RGBA")

    # 2. the host screen, both colour modes
    with tempfile.TemporaryDirectory() as tmp:
        tmp = pathlib.Path(tmp)
        script = tmp / "shape_shots.txt"
        script.write_text(host_script())
        proc = subprocess.run([args.host, str(script), str(tmp)], capture_output=True, text=True,
                               cwd=str(APP.parent))
        checks += 1
        if proc.returncode != 0 or "FAIL" in proc.stdout:
            print(f"FAIL host simulator exit {proc.returncode}")
            for line in proc.stdout.splitlines():
                if "FAIL" in line:
                    print("   ", line)
            fails += 1
        else:
            print("  ok host simulator walk of mp[2][2] = 0..11, both colour modes")

        modes = [("NONE MORE BLACK", "s", (0, 0, 0), (255, 255, 255)),
                 ("NONE MORE BRIGHT", "g", (255, 255, 255), (0, 0, 0))]
        for mode, pre, bg, ink in modes:
            for p in range(12):
                name = NAMES[STOPS[p]]
                ix = 6 + text_w(adv, "SHAPE") + 5 + text_w(adv, "K3") + 5 + text_w(adv, name) + 6
                iy = HEADER_H + NAME_Y
                shot = Image.open(tmp / f"{pre}{p:02d}.png").convert("RGB")
                tile = art.crop((p * ICON_W, 0, (p + 1) * ICON_W, ICON_H))
                tp = tile.load()
                bad = 0
                for y in range(ICON_H):
                    for x in range(ICON_W):
                        r, g, b, a = tp[x, y]
                        got = shot.getpixel((ix + x, iy + y))
                        checks += 1
                        if a == 0:
                            if got != bg:
                                bad += 1
                        elif p == 11:
                            if not (got[0] > 150 and got[1] < 100 and got[2] < 100):
                                bad += 1
                        elif got != ink:
                            bad += 1
                if bad:
                    print(f"FAIL {mode} mp[2][2]={p} ({name}): {bad} pixel(s) wrong at ({ix},{iy})")
                    fails += 1
                else:
                    print(f"  ok {mode} mp[2][2]={p:2d} {name}")

                # 3. the main waveform preview below: no zero line, no left anchor
                px0, py0 = PREVIEW_X, HEADER_H + PREVIEW_Y
                stray = 0
                first_col = []
                for yy in range(PREVIEW_H):
                    for xx in range(PREVIEW_W):
                        c = shot.getpixel((px0 + xx, py0 + yy))
                        if c == bg:
                            continue
                        if c != ink:
                            stray += 1
                        if xx == 0:
                            first_col.append(py0 + yy)
                checks += 1
                want_col = [FIRST_ROW[name], FIRST_ROW[name] + 1]
                if stray:
                    print(f"FAIL {mode} preview mp[2][2]={p} ({name}): {stray} stray pixel(s) (zero line?)")
                    fails += 1
                elif first_col != want_col:
                    print(f"FAIL {mode} preview mp[2][2]={p} ({name}): first column rows {first_col}, want {want_col}")
                    fails += 1
                else:
                    print(f"  ok {mode} preview mp[2][2]={p:2d} {name}: no zero line, starts at y {want_col[0]}")

    print(f"lfo shapes: {checks} checks, {fails} failures")
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
