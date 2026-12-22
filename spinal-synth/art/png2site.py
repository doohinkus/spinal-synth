#!/usr/bin/env python3
# art/png2site.py: the app's 1-bit art as the site's own, site/img/.
# Run after changing art/splash-stone.png or art/candle-flame-0.png: python3 art/png2site.py
#   mark.png     the boot splash's stones, white on the instrument's black, 240 x 240 (the panel's field)
#   favicon.png  the candle's flame, white on black, 32 x 32 (the flame's cel is 12 x 22, centred 1:1)
# Both keep their pixels exactly: these are the same drawings the FM-1 shows, not new ones.
from PIL import Image
import pathlib

ART = pathlib.Path(__file__).resolve().parent
OUT = ART.parent / "site" / "img"
FAVICON = 32


def on_black(ink, size):
    """a transparent 1-bit cel, its ink white on a black field of `size`."""
    ink = ink.convert("RGBA")
    out = Image.new("RGBA", size, (0, 0, 0, 255))
    out.paste(Image.new("RGBA", ink.size, (255, 255, 255, 255)), (0, 0), ink)
    return out


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    splash = Image.open(ART / "splash-stone.png")
    on_black(splash, splash.size).save(OUT / "mark.png")
    flame = Image.open(ART / "candle-flame-0.png").convert("RGBA")
    flame = flame.crop(flame.getchannel("A").getbbox())
    fav = Image.new("RGBA", (FAVICON, FAVICON), (0, 0, 0, 255))
    fav.paste(Image.new("RGBA", flame.size, (255, 255, 255, 255)),
              ((FAVICON - flame.width) // 2, (FAVICON - flame.height) // 2), flame)
    fav.save(OUT / "favicon.png")
    print(f"{OUT}: mark.png {splash.width} x {splash.height}, favicon.png {FAVICON} x {FAVICON}")


if __name__ == "__main__":
    main()
