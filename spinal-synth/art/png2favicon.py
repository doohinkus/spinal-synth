#!/usr/bin/env python3
# art/png2favicon.py: the candle's flame as the site's favicon, site/img/favicon.png.
# Run after changing art/candle-flame-0.png: python3 art/png2favicon.py
# The flame's own cel is 12 x 22, too tall for a 16-pixel tab, so it is centred at 1:1 on
# a 32 x 32 black field: white flame on black reads in a light or a dark tab bar, and the
# field is the instrument's own blackout. The flame keeps its pixels exactly.
from PIL import Image
import pathlib

ART = pathlib.Path(__file__).resolve().parent
SRC = ART / "candle-flame-0.png"
OUT = ART.parent / "site" / "img" / "favicon.png"
SIZE = 32


def main():
    flame = Image.open(SRC).convert("RGBA")
    flame = flame.crop(flame.getchannel("A").getbbox())
    out = Image.new("RGBA", (SIZE, SIZE), (0, 0, 0, 255))
    white = Image.new("RGBA", flame.size, (255, 255, 255, 255))
    out.paste(white, ((SIZE - flame.width) // 2, (SIZE - flame.height) // 2), flame)
    OUT.parent.mkdir(parents=True, exist_ok=True)
    out.save(OUT)
    print(f"{OUT}: {SIZE} x {SIZE}")


if __name__ == "__main__":
    main()
