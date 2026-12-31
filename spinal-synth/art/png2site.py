#!/usr/bin/env python3
# art/png2site.py: the app's 1-bit art as the site's own, site/img/.
# Run after changing art/splash-stone.png, art/splash-text.png, art/candle-flame-0.png or stack.h:
#   python3 spinal-synth/art/png2site.py
#   mark.png      the boot splash: the stones and the words, white on the instrument's black, 240 x 240
#   favicon.png   the candle's flame, white on black, 32 x 32 (the flame's cel is 12 x 22, centred 1:1)
#   wordmark.png  the splash's words alone, white on transparency, cropped to their ink (149 x 75)
#   stones.png    the stones alone, white on transparency, cropped to their ink (179 x 101)
#   clown.png     stack.h STACK_CLOWN: the AMP STACK page's clown, 240 x 196, one bit per pixel
# The words over the stones are art/splash-text.png, set in Heorot Expanded (Iconian Fonts,
# free for personal use) -- the font itself is not shipped (it is not ours to redistribute).
# To set them again, with the font in hand:  python3 art/png2site.py --font HeorotExpanded.ttf
# Every image keeps its pixels exactly: these are the same drawings the FM-1 shows, not new ones.
import argparse
from PIL import Image, ImageDraw, ImageFont
import pathlib
import re

ART = pathlib.Path(__file__).resolve().parent
OUT = ART.parent / "site" / "img"
TEXT = ART / "splash-text.png"
STACK = ART.parent / "stack.h"
SAY = ("SPINAL", "SYNTH")      # two lines, in the splash's top half (the stones start at y 128)
SIZE, TOP, LEADING = 40, 12, 1.15
FAVICON = 32
CLOWN_W, CLOWN_H = 240, 196


def on_black(ink, size):
    """a transparent 1-bit cel, its ink white on a black field of `size`."""
    ink = ink.convert("RGBA")
    out = Image.new("RGBA", size, (0, 0, 0, 255))
    out.paste(Image.new("RGBA", ink.size, (255, 255, 255, 255)), (0, 0), ink)
    return out


def ink_crop(mask):
    """a 1-bit mask cropped to its ink, white on transparency."""
    box = mask.getbbox()
    if not box:
        raise SystemExit("png2site: empty ink")
    cut = mask.crop(box)
    out = Image.new("RGBA", cut.size, (0, 0, 0, 0))
    out.paste(Image.new("RGBA", cut.size, (255, 255, 255, 255)), (0, 0), cut)
    return out


def header_bits(path, name, w, h):
    """a generated C header's bit array as h rows of w bits (MSB first, 1 = ink)."""
    m = re.search(r"static const uint8_t " + name + r"\[[^=]*=\s*\{(.*?)\n\};",
                  path.read_text(), re.S)
    if not m:
        raise SystemExit(f"png2site: {name} not found in {path}")
    flat = [int(v, 16) for v in re.findall(r"0x([0-9A-Fa-f]{2})", m.group(1))]
    if len(flat) * 8 < w * h:
        raise SystemExit(f"png2site: {name} holds {len(flat) * 8} bits, needs {w * h}")
    return [[(flat[(y * w + x) >> 3] >> (7 - ((y * w + x) & 7))) & 1 for x in range(w)]
            for y in range(h)]


def set_text(font_path):
    """the splash's words, rendered from a font and cut to 1 bit (the panel has two colours)."""
    font = ImageFont.truetype(str(font_path), SIZE)
    layer = Image.new("L", (240, 240), 0)
    draw = ImageDraw.Draw(layer)
    for i, line in enumerate(SAY):
        w = draw.textlength(line, font=font)
        draw.text(((240 - w) // 2, TOP + round(i * SIZE * LEADING)), line, font=font, fill=255)
    layer.point(lambda p: 255 if p >= 128 else 0).save(TEXT)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--font", type=pathlib.Path, help=f"set the splash's words again ({TEXT.name} is kept)")
    a = ap.parse_args()
    if a.font:
        set_text(a.font)
    OUT.mkdir(parents=True, exist_ok=True)
    splash = Image.open(ART / "splash-stone.png")
    text = Image.open(TEXT)
    mark = on_black(splash, splash.size)
    mark.paste((255, 255, 255, 255), (0, 0), text)    # the words over the stones
    mark.save(OUT / "mark.png")
    wordmark = ink_crop(text.convert("L").point(lambda p: 255 if p >= 128 else 0))
    wordmark.save(OUT / "wordmark.png")
    stones = ink_crop(splash.convert("RGBA").getchannel("A"))
    stones.save(OUT / "stones.png")
    bits = header_bits(STACK, "STACK_CLOWN", CLOWN_W, CLOWN_H)
    clown = Image.new("L", (CLOWN_W, CLOWN_H), 0)
    px = clown.load()
    for y in range(CLOWN_H):
        for x in range(CLOWN_W):
            px[x, y] = 255 if bits[y][x] else 0
    clown.save(OUT / "clown.png")
    flame = Image.open(ART / "candle-flame-0.png").convert("RGBA")
    flame = flame.crop(flame.getchannel("A").getbbox())
    fav = Image.new("RGBA", (FAVICON, FAVICON), (0, 0, 0, 255))
    fav.paste(Image.new("RGBA", flame.size, (255, 255, 255, 255)),
              ((FAVICON - flame.width) // 2, (FAVICON - flame.height) // 2), flame)
    fav.save(OUT / "favicon.png")
    print(f"{OUT}: mark.png {splash.width} x {splash.height}, favicon.png {FAVICON} x {FAVICON}, "
          f"wordmark.png {wordmark.width} x {wordmark.height}, stones.png {stones.width} x {stones.height}, "
          f"clown.png {CLOWN_W} x {CLOWN_H}")


if __name__ == "__main__":
    main()
