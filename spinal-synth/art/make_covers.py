#!/usr/bin/env python3
# art/make_covers.py: the factory bootleg pack's five sleeves, to art/records/.
# Run after changing any source: python3 spinal-synth/art/make_covers.py
#
# Each sleeve is one of the app's own 1-bit panels, cut to the crate's 240 x 140 sleeve window
# (THE CRATE draws a cover 1:1, docs/RECORDS.md):
#   01-the-riff.png  band.h BAND_FACE      the three figures
#   02-big-bottom.png stack.h STACK_SKULL  the AMP STACK skull
#   03-goes-to-11.png past11.h PAST_BITS[2] the collapse: the stones come down
#   04-stonehenge.png art/splash-stone.png  the stones, standing
#   05-shredder.png  band.h BAND_SKULL     the band, down to the bone
#
# Writes 8-bit greyscale PNGs, 255 = ink, 0 = paper (tools/track.py reads > 127 as ink).
# Don't edit the PNGs in art/records/ by hand: change the source, run this, then tracks/pack2c.py.
from PIL import Image
import pathlib
import re

ART = pathlib.Path(__file__).resolve().parent
APP = ART.parent
OUT = ART / "records"
W, H = 240, 140


def header_bits(path, name, w, h):
    """A generated header's bit array as h rows of w bits (MSB first, 1 = ink)."""
    m = re.search(r"static const uint8_t " + name + r"\[[^=]*=\s*\{(.*?)\n\};",
                  path.read_text(), re.S)
    if not m:
        raise SystemExit(f"make_covers: {name} not found in {path}")
    flat = [int(v, 16) for v in re.findall(r"0x([0-9A-Fa-f]{2})", m.group(1))]
    if len(flat) * 8 < w * h:
        raise SystemExit(f"make_covers: {name} holds {len(flat) * 8} bits, needs {w * h}")
    return [[(flat[(y * w + x) >> 3] >> (7 - ((y * w + x) & 7))) & 1 for x in range(w)]
            for y in range(h)]


def png_ink(path):
    """A 1-bit PNG as rows of bits: bright, opaque pixels are ink."""
    im = Image.open(path).convert("RGBA")
    px = im.load()
    return [[1 if px[x, y][3] and sum(px[x, y][:3]) / 3 > 127 else 0 for x in range(im.size[0])]
            for y in range(im.size[1])]


def cut(bits, top):
    """Rows top..top+H-1 onto a 240 x 140 sheet (rows past the art stay paper)."""
    return [[bits[y][x] if 0 <= y < len(bits) and 0 <= x < len(bits[0]) else 0 for x in range(W)]
            for y in range(top, top + H)]


def render():
    """[(filename, PIL image)]: the five sleeves, ink 255 on paper 0."""
    band = APP / "band.h"
    stack = APP / "stack.h"
    past = APP / "past11.h"

    band_face = header_bits(band, "BAND_FACE", 240, 196)
    band_skull = header_bits(band, "BAND_SKULL", 240, 196)
    stack_skull = header_bits(stack, "STACK_SKULL", 240, 196)
    past_frames = header_bits(past, "PAST_BITS", 240, 152 * 4)
    past3 = past_frames[2 * 152:(2 + 1) * 152]
    stone = png_ink(ART / "splash-stone.png")

    covers = [
        ("01-the-riff.png", band_face, 28),
        ("02-big-bottom.png", stack_skull, 28),
        ("03-goes-to-11.png", past3, 6),
        ("04-stonehenge.png", stone, 108),
        ("05-shredder.png", band_skull, 28),
    ]
    out = []
    for name, bits, top in covers:
        im = Image.new("L", (W, H), 0)
        px = im.load()
        rows = cut(bits, top)
        for y in range(H):
            for x in range(W):
                px[x, y] = 255 if rows[y][x] else 0
        out.append((name, im))
    return out


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    for name, im in render():
        im.save(OUT / name)
        print("wrote", OUT / name)


if __name__ == "__main__":
    main()
