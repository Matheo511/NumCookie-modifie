#!/usr/bin/env python3
"""NumCookie's art, all drawn in code (original shapes, no imported images).

Writes src/assets.h, src/assets_data.c, assets/icon.png and build/shots/contact_sheet.png.
Run with `make assets` (Python 3, numpy, Pillow). Never hand-edit the generated C files.
"""
import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from artlib import ICON_W, ICON_H, Atlas, Layer, save_icon  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# Colours the C code uses by name (COL(C_GOLD)). Order = enum order: append only.
RESERVED = [
    ("BLACK", "#000000"), ("WHITE", "#ffffff"), ("CREAM", "#fff1d0"), ("GOLD", "#ffc93c"),
    ("GOLDDK", "#b77b14"), ("RED", "#ff5b4d"), ("GREEN", "#5fe07d"), ("GREY", "#8b8478"),
    ("DKGREY", "#3b3542"), ("BG", "#2b1910"), ("BG2", "#47291a"), ("PANEL", "#1b1730"),
    ("PANEL2", "#2a2547"), ("SEL", "#4b3f86"), ("CYAN", "#72d9ff"), ("PINK", "#ff86c4"),
    ("PURPLE", "#a77bff"), ("NEARBLACK", "#100c14"), ("BROWN", "#9a6235"), ("ORANGE", "#ff9a3c"),
    ("DIM", "#6d6488"),
]

DOUGH, DOUGH_DK, DOUGH_LT, CHIP = "#d29a55", "#8f5627", "#f0c486", "#3b1f10"


def cookie(size, golden=False, bite=True, seed=7):
    """The cookie: round dough, a darker rim, chocolate chips and a bite on the right."""
    L = Layer(size, size)
    c = size / 2
    r = size / 2 - 1
    rim, body, hi, chip = (("#9a6a08", "#ffc93c", "#fff2a8", "#a8650a") if golden else (DOUGH_DK, DOUGH, DOUGH_LT, CHIP))
    L.circ(c, c, r, rim)
    L.circ(c - r * 0.03, c - r * 0.04, r * 0.9, body)
    L.ell(c - r * 0.75, c - r * 0.8, c + r * 0.15, c - r * 0.05, hi)
    L.circ(c - r * 0.05, c - r * 0.02, r * 0.78, body)
    rnd = random.Random(seed)
    placed = []
    for _ in range(200):
        if len(placed) >= (9 if size > 40 else 5):
            break
        a, d = rnd.uniform(0, 2 * math.pi), r * math.sqrt(rnd.uniform(0.02, 0.62))
        x, y = c + d * math.cos(a), c + d * math.sin(a)
        if any((x - px) ** 2 + (y - py) ** 2 < (r * 0.3) ** 2 for px, py in placed):
            continue
        placed.append((x, y))
        s = r * rnd.uniform(0.09, 0.13)
        pts = [(x + s * math.cos(t) * rnd.uniform(0.75, 1.2), y + s * math.sin(t) * rnd.uniform(0.75, 1.2))
               for t in [i * 2 * math.pi / 6 for i in range(6)]]
        L.poly(pts, chip)
        if size > 20:
            L.circ(x - s * 0.3, y - s * 0.35, s * 0.3, "#fff6c0" if golden else "#6b3a1c")
    if bite:  # three overlapping round cuts on the upper right
        for dx, dy, br in ((0.78, -0.55, 0.26), (0.92, -0.25, 0.22), (0.6, -0.8, 0.2)):
            L.circ(c + r * dx, c + r * dy, r * br, (0, 0, 0, 0))
    return L


def sparkle(L, x, y, s, col="#ffffff"):
    L.poly([(x, y - s), (x + s * 0.25, y - s * 0.25), (x + s, y), (x + s * 0.25, y + s * 0.25),
            (x, y + s), (x - s * 0.25, y + s * 0.25), (x - s, y), (x - s * 0.25, y - s * 0.25)], col)


# ----------------------------------------------------------- building icons (22x22)
S = 22


def icon_cursor():
    L = Layer(S, S)
    L.poly([(5, 2), (5, 18), (9, 14.5), (12, 20.5), (15, 19), (12, 13), (17, 13)], "#ffffff")
    L.poly([(6.5, 5.5), (6.5, 14.5), (9, 12.5), (6.5, 5.5)], "#d9e6ff")
    return L.sprite()


def icon_assistant():
    L = Layer(S, S)
    L.circ(11, 15, 6, "#f2c49b")                 # face
    L.rect(5, 8, 17, 11, "#ffffff")              # hat band
    for x in (6.5, 11, 15.5):
        L.circ(x, 6, 3.6, "#ffffff")            # puffy hat
    L.circ(9, 15, 0.9, "#3b1f10")
    L.circ(13, 15, 0.9, "#3b1f10")
    L.line([(9, 17.6), (11, 18.6), (13, 17.6)], "#a0412a", 0.8)
    return L.sprite()


def icon_farm():
    L = Layer(S, S)
    L.rrect(1, 12, 21, 21, 2, "#7a4a24")
    for x in (4, 9, 14, 19):
        L.line([(x, 20), (x, 12)], "#5c3518", 1)
    for x, h in ((5, 6), (11, 3), (17, 7)):
        L.line([(x, 13), (x, h + 3)], "#3fa64a", 1.2)
        L.ell(x - 3.5, h + 3, x, h + 6, "#5fe07d")
        L.ell(x, h + 2, x + 3.5, h + 5, "#5fe07d")
    L.circ(11, 4.5, 3.4, DOUGH)
    L.circ(10.2, 4, 0.8, CHIP)
    L.circ(12, 5.4, 0.7, CHIP)
    return L.sprite()


def icon_mine():
    L = Layer(S, S)
    L.poly([(2, 10), (20, 10), (17, 18), (5, 18)], "#7b8496")
    L.rect(3, 10, 19, 12, "#a9b2c4")
    for x, y in ((5, 6), (9, 4), (13, 5.5), (8, 7.5), (12, 8), (16, 7)):
        L.rect(x, y, x + 3.2, y + 3.2, "#ffffff")
    L.circ(7, 19, 2, "#3b3542")
    L.circ(15, 19, 2, "#3b3542")
    return L.sprite()


def icon_factory():
    L = Layer(S, S)
    L.rect(2, 10, 20, 20, "#c4483c")
    L.poly([(2, 10), (8, 6), (8, 10)], "#e36a52")
    L.poly([(8, 10), (14, 6), (14, 10)], "#e36a52")
    L.rect(15, 3, 19, 10, "#8c3329")
    L.circ(17, 2.5, 1.6, "#d8d0e0")
    for x in (4, 9, 14):
        L.rect(x, 13, x + 3, 16, "#ffd36a")
    return L.sprite()


def icon_bank():
    L = Layer(S, S)
    L.poly([(1.5, 8), (11, 2), (20.5, 8)], "#e8dcc0")
    L.rect(2, 18, 20, 21, "#e8dcc0")
    for x in (3.5, 8, 12.5, 17):
        L.rect(x, 9, x + 2.4, 18, "#f5ecd6")
    L.circ(11, 6, 2, "#ffc93c")
    return L.sprite()


def icon_oven():
    L = Layer(S, S)
    L.ell(1, 4, 21, 26, "#8c7a6a")
    for x, y in ((4, 10), (9, 7), (14, 9), (6, 14), (16, 14)):
        L.rrect(x, y, x + 4, y + 2.5, 1, "#a8968a")
    L.ell(6, 13, 16, 26, "#2a1208")
    L.ell(8, 16, 14, 24, "#ff9a3c")
    L.ell(9.5, 18, 12.5, 23, "#ffe07a")
    L.rect(0, 20, 22, 22, "#5a4a40")
    return L.sprite()


def icon_lab():
    L = Layer(S, S)
    L.rect(8, 2, 14, 4, "#d9e6ff")
    L.poly([(9, 3), (13, 3), (13, 9), (19, 19), (3, 19), (9, 9)], "#d9e6ff")
    L.poly([(7.2, 12), (14.8, 12), (18.2, 18.2), (3.8, 18.2)], "#5fe07d")
    L.circ(9, 15, 1.2, "#c8ffd4")
    L.circ(13, 14, 0.9, "#c8ffd4")
    L.circ(14, 6, 1, "#c8ffd4")
    return L.sprite()


def icon_portal():
    L = Layer(S, S)
    for r, col in ((10, "#5a2fb0"), (8, "#a77bff"), (6, "#3a1a7a"), (4, "#d8b8ff"), (2.2, "#ffffff")):
        L.ell(11 - r, 11 - r * 0.95, 11 + r, 11 + r * 0.95, col)
    return L.sprite()


def icon_time():
    L = Layer(S, S)
    L.rect(4, 1.5, 18, 4, "#ffc93c")
    L.rect(4, 18, 18, 20.5, "#ffc93c")
    L.poly([(6, 4), (16, 4), (12, 11), (16, 18), (6, 18), (10, 11)], "#d9f2ff")
    L.poly([(7.5, 5.5), (14.5, 5.5), (11, 9.5)], "#f0c486")
    L.poly([(11, 13), (15, 17.5), (7, 17.5)], "#f0c486")
    return L.sprite()


def icon_quantum():
    L = Layer(S, S)
    for a in (0, 60, 120):
        t = math.radians(a)
        pts = [(11 + 9.5 * math.cos(u) * math.cos(t) - 3.6 * math.sin(u) * math.sin(t),
                11 + 9.5 * math.cos(u) * math.sin(t) + 3.6 * math.sin(u) * math.cos(t))
               for u in [i * 2 * math.pi / 40 for i in range(41)]]
        L.line(pts, "#72d9ff", 1.1)
    L.circ(11, 11, 3, "#ff86c4")
    L.circ(10, 10, 1, "#ffffff")
    return L.sprite()


def icon_cosmic():
    L = Layer(S, S)
    L.circ(11, 11, 6.5, "#ff9a3c")
    L.ell(6, 7, 13, 12, "#ffd07a")
    L.line([(1, 14), (8, 10.5)], "#ffe7a8", 1.4)
    L.line([(14, 11.5), (21, 8)], "#ffe7a8", 1.4)
    sparkle(L, 4, 4, 2.6)
    sparkle(L, 19, 18, 2.2)
    return L.sprite()


BUILDINGS = [icon_cursor, icon_assistant, icon_farm, icon_mine, icon_factory, icon_bank, icon_oven, icon_lab,
             icon_portal, icon_time, icon_quantum, icon_cosmic]


# ----------------------------------------------------------- upgrade and UI icons

def icon_click():
    L = Layer(S, S)
    L.poly([(4, 4), (4, 18), (8, 14.5), (11, 20.5), (14, 19), (11, 13), (16, 13)], "#ffc93c")
    sparkle(L, 17, 5, 3.5)
    return L.sprite()


def icon_flavor():
    L = cookie(S, bite=False, seed=3)
    sparkle(L, 17, 4, 3.5, "#fff1d0")
    return L.sprite()


def icon_hands():
    L = Layer(S, S)
    for ox, col in ((0, "#d9e6ff"), (6, "#ffffff")):
        L.poly([(2 + ox, 2), (2 + ox, 15), (5.5 + ox, 12), (8 + ox, 17.5), (10.5 + ox, 16.5), (8 + ox, 11),
                (12.5 + ox, 11)], col)
    return L.sprite()


def icon_golden_small():
    return cookie(S, golden=True, bite=False, seed=5).sprite()


def icon_tag():
    L = Layer(S, S)
    L.poly([(2, 10), (10, 2), (20, 2), (20, 12), (12, 20)], "#ff5b4d")
    L.circ(16, 6, 1.8, "#2b1910")
    L.line([(7, 12), (13, 9)], "#fff1d0", 1.2)
    return L.sprite()


def icon_synergy():
    L = Layer(S, S)
    L.circ(7.5, 11, 6, "#72d9ff")
    L.circ(14.5, 11, 6, "#ff86c4")
    L.circ(11, 11, 2.8, "#ffffff")
    return L.sprite()


def icon_halo():
    L = Layer(S, S)
    L.ell(2, 3, 20, 10, "#fff1a8")
    L.ell(5, 4.8, 17, 8.2, (0, 0, 0, 0))
    L.poly([(11, 12), (2, 9), (4, 15), (1, 17), (8, 18)], "#ffffff")
    L.poly([(11, 12), (20, 9), (18, 15), (21, 17), (14, 18)], "#ffffff")
    L.circ(11, 15, 3.5, "#ffc93c")
    return L.sprite()


def trophy(col, dk):
    L = Layer(18, 18)
    L.poly([(3, 2), (15, 2), (14, 8), (11, 11), (7, 11), (4, 8)], col)
    L.ell(0, 3, 5, 9, col)
    L.ell(1.6, 4.4, 3.6, 7.6, (0, 0, 0, 0))
    L.ell(13, 3, 18, 9, col)
    L.ell(14.4, 4.4, 16.4, 7.6, (0, 0, 0, 0))
    L.rect(8, 10, 10, 14, dk)
    L.rect(5, 14, 13, 16.5, dk)
    return L.sprite()


def icon_unknown():
    L = Layer(S, S)
    L.rrect(1, 1, 21, 21, 4, "#3b3542")
    L.line([(8, 8), (8, 6.5), (11, 4.5), (14, 6.5), (14, 9), (11, 11), (11, 13.5)], "#8b8478", 2)
    L.circ(11, 17, 1.4, "#8b8478")
    return L.sprite(light=False)


def chip_icon():
    L = Layer(10, 10)
    L.poly([(5, 0.5), (9.5, 5), (5, 9.5), (0.5, 5)], "#bfe9ff")
    L.poly([(5, 2), (8, 5), (5, 5)], "#ffffff")
    return L.sprite(outline=False)


def icon():
    """55x56 home-screen icon: a bitten cookie with a golden spark on a warm tile."""
    L = Layer(ICON_W, ICON_H)
    L.rrect(0, 0, ICON_W, ICON_H, 10, "#2b1910")
    L.rrect(2, 2, ICON_W - 2, ICON_H - 2, 9, "#5a3420")
    ck = cookie(44, seed=7)
    prem, a = ck.get()
    import numpy as np
    from PIL import Image
    rgba = np.concatenate([np.clip(prem / np.maximum(a, 1e-6), 0, 255), a * 255], -1).astype(np.uint8)
    im = Image.fromarray(rgba, "RGBA").resize((44 * 4, 44 * 4), Image.LANCZOS)
    L.im.alpha_composite(im, (int(5.5 * 4), int(6 * 4)))
    sparkle(L, 44, 11, 7, "#ffe27a")
    sparkle(L, 44, 11, 3, "#ffffff")
    save_icon(L, os.path.join(ROOT, "assets", "icon.png"))


def main():
    icon()
    a = Atlas(RESERVED)
    a.add("COOKIE", cookie(84).sprite())
    a.add("COOKIE_PRESS", cookie(78).sprite())
    a.add("COOKIE_TINY", cookie(9, bite=False, seed=2).sprite(outline=False))
    a.add("GOLDEN", cookie(24, golden=True, bite=False, seed=9).sprite())
    for i, f in enumerate(BUILDINGS):
        a.add(f"BLD{i}", f())
    a.add("UP_CLICK", icon_click())
    a.add("UP_FLAVOR", icon_flavor())
    a.add("UP_HANDS", icon_hands())
    a.add("UP_GOLD", icon_golden_small())
    a.add("UP_TAG", icon_tag())
    a.add("UP_SYNERGY", icon_synergy())
    a.add("UP_HALO", icon_halo())
    a.add("TROPHY", trophy("#ffc93c", "#b77b14"))
    a.add("TROPHY_OFF", trophy("#4b4458", "#3b3542"))
    a.add("UNKNOWN", icon_unknown())
    a.add("CHIP", chip_icon())
    a.write(ROOT, sheet=os.path.join(ROOT, "build", "shots", "contact_sheet.png"))


if __name__ == "__main__":
    main()
