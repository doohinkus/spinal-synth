#!/usr/bin/env python3
# art/png2site.py: the app's 1-bit art as the site's own, site/img/.
# Run after changing art/splash-stone.png or art/candle-flame-0.png: python3 art/png2site.py
#   mark.png     the boot splash: the stones and the words, white on the instrument's black, 240 x 240
#   favicon.png  the candle's flame, white on black, 32 x 32 (the flame's cel is 12 x 22, centred 1:1)
# The words over the stones are art/splash-text.png, set in Heorot Expanded (Iconian Fonts,
# free for personal use) -- the font itself is not shipped (it is not ours to redistribute).
# To set them again, with the font in hand:  python3 art/png2site.py --font HeorotExpanded.ttf
# Both images keep their pixels exactly: these are the same drawings the FM-1 shows, not new ones.
import argparse
from PIL import Image, ImageDraw, ImageFont
import pathlib

ART = pathlib.Path(__file__).resolve().parent
OUT = ART.parent / "site" / "img"
TEXT = ART / "splash-text.png"
SAY = ("SPINAL", "SYNTH")      # two lines, in the splash's top half (the stones start at y 128)
SIZE, TOP, LEADING = 40, 12, 1.15
FAVICON = 32


def on_black(ink, size):
    """a transparent 1-bit cel, its ink white on a black field of `size`."""
    ink = ink.convert("RGBA")
    out = Image.new("RGBA", size, (0, 0, 0, 255))
    out.paste(Image.new("RGBA", ink.size, (255, 255, 255, 255)), (0, 0), ink)
    return out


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
    mark = on_black(splash, splash.size)
    mark.paste((255, 255, 255, 255), (0, 0), Image.open(TEXT))    # the words over the stones
    mark.save(OUT / "mark.png")
    flame = Image.open(ART / "candle-flame-0.png").convert("RGBA")
    flame = flame.crop(flame.getchannel("A").getbbox())
    fav = Image.new("RGBA", (FAVICON, FAVICON), (0, 0, 0, 255))
    fav.paste(Image.new("RGBA", flame.size, (255, 255, 255, 255)),
              ((FAVICON - flame.width) // 2, (FAVICON - flame.height) // 2), flame)
    fav.save(OUT / "favicon.png")
    print(f"{OUT}: mark.png {splash.width} x {splash.height}, favicon.png {FAVICON} x {FAVICON}")


if __name__ == "__main__":
    main()
