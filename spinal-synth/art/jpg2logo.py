#!/usr/bin/env python3
# art/jpg2logo.py: the thrash logo reference to the site's header mark, site/img/logo.png.
# Run after changing docs/img/references/logo-spinal-synth.jpeg: python3 art/jpg2logo.py
# The reference (896 x 1200) is far too dense for a web mark, so it is reduced to a
# 240-pixel-wide 1-bit silhouette: crop to the bright ink, area-reduce, cut at CUT so the
# letters' white faces survive and the grey extrusion falls to the dither lines between
# them, then drop specks under MIN pixels (JPEG noise, not a stroke or a sparkle). Black
# ink on transparency, so the page's paper shows through.
from PIL import Image
from collections import deque
import pathlib

ART = pathlib.Path(__file__).resolve().parent
REF = ART.parent / "docs" / "img" / "references" / "logo-spinal-synth.jpeg"
OUT = ART.parent / "site" / "img" / "logo.png"
W = 240                     # the mark's native width; the page scales it down
CUT = 140                   # the ink is white on black; brighter cells alone are kept
MIN = 5                     # components smaller than this are noise


def components(px, w, h):
    """the lit cells, grouped 4-connected (PIL has no labelling and numpy is not a dependency)."""
    seen, out = set(), []
    for y in range(h):
        for x in range(w):
            if px[x, y] and (x, y) not in seen:
                q = deque([(x, y)])
                seen.add((x, y))
                comp = []
                while q:
                    cx, cy = q.popleft()
                    comp.append((cx, cy))
                    for nx, ny in ((cx + 1, cy), (cx - 1, cy), (cx, cy + 1), (cx, cy - 1)):
                        if 0 <= nx < w and 0 <= ny < h and px[nx, ny] and (nx, ny) not in seen:
                            seen.add((nx, ny))
                            q.append((nx, ny))
                out.append(comp)
    return out


def main():
    ref = Image.open(REF).convert("L")
    crop = ref.crop(ref.point(lambda p: 255 if p > 120 else 0).getbbox())
    h = round(crop.height * W / crop.width)
    small = crop.resize((W, h), Image.LANCZOS).point(lambda p: 255 if p >= CUT else 0)
    out = Image.new("RGBA", (W, h), (0, 0, 0, 0))
    kept = 0
    for comp in components(small.load(), W, h):
        if len(comp) >= MIN:
            kept += 1
            for x, y in comp:
                out.putpixel((x, y), (0, 0, 0, 255))
    OUT.parent.mkdir(parents=True, exist_ok=True)
    out.save(OUT)
    print(f"{OUT}: {W} x {h}, {kept} shapes")


if __name__ == "__main__":
    main()
