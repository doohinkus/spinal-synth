#!/usr/bin/env python3
# art/jpg2stack.py: the AMP STACK page's portrait, three faces, to stack.h.
# Run after changing any reference: python3 art/jpg2stack.py
# The references are 1024 x 1024 halftone portraits of the same head --
# docs/img/references/amp-stack.jpeg (the face), amp-stack-skull.jpeg (the skull) and
# amp-stack-clown.jpeg (the clown). Each is cropped to the head and shoulders at the body
# band's 240 x 196 and cut at its own CUT, then the paper's dot gradient is cleaned away:
# the figure is the big ink (BIG and up), and only what touches its HALO grows is kept, so
# the field is black around the head while the face's own halftone survives. All three
# share one grid: the page dissolves the face into the skull and reveals the clown from
# the bottom up.
from PIL import Image, ImageFilter
from collections import deque
import pathlib

ART = pathlib.Path(__file__).resolve().parent
REF = ART.parent / "docs" / "img" / "references"
OUT = ART.parent / "stack.h"
W, H = 240, 196
BOX = (0, 60, 1024, 896)       # the head and shoulders, in every reference's 1024 x 1024 space
FACE = ("amp-stack.jpeg", 112)  # (the reference, its cut): the face's halftone, kept full
SKULL = ("amp-stack-skull.jpeg", 150)   # the bones are brighter: cut harder, or the hair eats the jaw
CLOWN = ("amp-stack-clown.jpeg", 128)   # the makeup's nose and eyes survive here; 145 loses the nose
BIG = 200                     # the figure's own ink: a component this big is not a paper dot
GROW = 3                      # how far the figure is grown before its inside is known
GRACE = 1                     # a dot this near the figure's inside edge is kept (the outline's own)


def reduce_cut(path, cut):
    im = Image.open(REF / path).convert("L")
    return im.crop(BOX).resize((W, H), Image.LANCZOS).point(lambda p: 255 if p >= cut else 0)


def components(im):
    """the lit cells, grouped 4-connected (no numpy, no labelling in PIL)."""
    px, w, h = im.load(), im.width, im.height
    seen = set()
    for y in range(h):
        for x in range(w):
            if px[x, y] and (x, y) not in seen:
                q, comp = deque([(x, y)]), []
                seen.add((x, y))
                while q:
                    cx, cy = q.popleft()
                    comp.append((cx, cy))
                    for nx, ny in ((cx + 1, cy), (cx - 1, cy), (cx, cy + 1), (cx, cy - 1)):
                        if 0 <= nx < w and 0 <= ny < h and px[nx, ny] and (nx, ny) not in seen:
                            seen.add((nx, ny))
                            q.append((nx, ny))
                yield comp


def clean(im):
    """the portrait without the paper's dot gradient: the figure grown by GROW, its holes
    filled (the face's own halftone is inside that shape), and every dot under it kept --
    plus GRACE around its edge. Dots on the open background (beside the chin, the
    shoulders) are outside it and go."""
    comps = list(components(im))
    figure = Image.new("L", im.size, 0)
    for comp in comps:
        if len(comp) >= BIG:
            for x, y in comp:
                figure.putpixel((x, y), 255)
    grown = figure.filter(ImageFilter.MaxFilter(GROW * 2 + 1))
    w, h, px = im.width, im.height, grown.load()
    outside, q = set(), deque()             # flood the open background from the border...
    for x in range(w):
        for y in (0, h - 1):
            if not px[x, y] and (x, y) not in outside:
                outside.add((x, y))
                q.append((x, y))
    for y in range(h):
        for x in (0, w - 1):
            if not px[x, y] and (x, y) not in outside:
                outside.add((x, y))
                q.append((x, y))
    while q:
        cx, cy = q.popleft()
        for nx, ny in ((cx + 1, cy), (cx - 1, cy), (cx, cy + 1), (cx, cy - 1)):
            if 0 <= nx < w and 0 <= ny < h and not px[nx, ny] and (nx, ny) not in outside:
                outside.add((nx, ny))
                q.append((nx, ny))
    mask = Image.new("L", im.size, 0)       # ...and what it could not reach is the figure's inside
    for y in range(h):
        for x in range(w):
            if (x, y) not in outside:
                mask.putpixel((x, y), 255)
    mask = mask.filter(ImageFilter.MaxFilter(GRACE * 2 + 1))
    out = Image.new("L", im.size, 0)
    for comp in comps:
        if any(mask.getpixel(p) for p in comp):
            for x, y in comp:
                out.putpixel((x, y), 255)
    return out


def rows(im):
    px = im.load()
    return [[sum(1 << (7 - (x - xb)) for x in range(xb, xb + 8) if px[x, y]) for xb in range(0, W, 8)]
            for y in range(H)]


def main():
    f = rows(clean(reduce_cut(*FACE)))
    s = rows(clean(reduce_cut(*SKULL)))
    k = rows(clean(reduce_cut(*CLOWN)))
    body = lambda r: "\n".join("    {" + ", ".join(f"0x{v:02X}" for v in row) + "}," for row in r)
    names = (("FACE", "amp-stack.jpeg, the starting picture", f),
             ("SKULL", "amp-stack-skull.jpeg, CRUNCH's", s),
             ("CLOWN", "amp-stack-clown.jpeg, K4's reveal (from the bottom up)", k))
    arrays = "\n".join(f"""static const uint8_t STACK_{n}[STACK_H][STACK_W / 8] = {{
{body(r)}
}};""" for n, _, r in names)
    OUT.write_text(f"""/* Generated by art/jpg2stack.py from art references: the AMP STACK page's portrait.
 * 240 x 196, one bit per pixel, MSB first, 1 = ink. Three cuts of the same head, on one
 * grid: FACE is amp-stack.jpeg, SKULL is amp-stack-skull.jpeg (CRUNCH dissolves it in),
 * CLOWN is amp-stack-clown.jpeg (K4 reveals it from the bottom up). Don't edit by hand. */
#pragma once
#include <stdint.h>

#define STACK_W {W}
#define STACK_H {H}
{arrays}
""")
    print("wrote", OUT)


if __name__ == "__main__":
    main()
