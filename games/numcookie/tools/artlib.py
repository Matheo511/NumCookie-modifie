"""Shared art helpers for NumWorks games (merged from Bunker's gen_assets.py and
NumKark's artlib.py / gfxkit.py). Import it from tools/gen_assets.py; keep the
game-specific drawing there.

Conventions
- Colours are '#rrggbb' strings or float RGB arrays (0..255).
- `Layer` draws in output-pixel coordinates on a SS x supersampled canvas;
  `layer.sprite()` returns (rgb float HxWx3, mask bool HxW) ready for `Atlas.add`.
- `Atlas` collects sprites, builds one 256-colour palette (index 0 =
  transparent, then the RESERVED named colours, then quantized colours) and
  writes src/assets.h + src/assets_data.c in the format gfx.c expects.
"""
import os
import numpy as np
from PIL import Image, ImageDraw, ImageFont

SS = 4  # supersampling factor for vector drawing
FONTS = "C:/Windows/Fonts/"
OUTLINE = "#101014"


# ----------------------------------------------------------------- colours

def C(h):
    """'#rrggbb' -> float RGB array."""
    return np.array([int(h[i:i + 2], 16) for i in (1, 3, 5)], float)


def T(h, a=255):
    """'#rrggbb' -> RGBA tuple for PIL."""
    c = C(h)
    return (int(c[0]), int(c[1]), int(c[2]), int(a))


def mix(a, b, t):
    """Blend two '#rrggbb' colours, returns '#rrggbb'."""
    c = C(a) * (1 - t) + C(b) * t
    return "#%02x%02x%02x" % tuple(int(round(v)) for v in np.clip(c, 0, 255))


def clamp(a):
    return np.clip(a, 0, 255)


def smooth(t):
    t = np.clip(t, 0, 1)
    return t * t * (3 - 2 * t)


def rgb565(c):
    c = np.clip(np.round(np.asarray(c, float)), 0, 255).astype(int)
    return ((c[..., 0] >> 3) << 11) | ((c[..., 1] >> 2) << 5) | (c[..., 2] >> 3)


def font(name, size):
    """A Windows TrueType font by file name, or PIL's default if missing."""
    try:
        return ImageFont.truetype(FONTS + name, size)
    except OSError:
        return ImageFont.load_default(size=size)


# ------------------------------------------------------------------- noise

def _axis(n, c):
    xs = np.arange(n) * c / n
    i0 = np.floor(xs).astype(int)
    f = xs - i0
    return i0 % c, (i0 + 1) % c, f * f * (3 - 2 * f)


def vnoise(w, h, cx, cy, r):
    """Value noise that tiles over (w, h) with cx x cy lattice cells."""
    g = r.random((cy, cx))
    y0, y1, fy = _axis(h, cy)
    x0, x1, fx = _axis(w, cx)
    fy = fy[:, None]
    fx = fx[None, :]
    a, b = g[np.ix_(y0, x0)], g[np.ix_(y0, x1)]
    c, d = g[np.ix_(y1, x0)], g[np.ix_(y1, x1)]
    return (a * (1 - fx) + b * fx) * (1 - fy) + (c * (1 - fx) + d * fx) * fy


def fbm(w, h, r, base=4, octaves=4, gain=0.5):
    """Tileable fractal noise, roughly 0..1. r = np.random.default_rng(seed)."""
    s, amp, tot = 0, 1.0, 0
    for o in range(octaves):
        cx = max(1, min(base * 2 ** o, w))
        cy = max(1, min(int(round(cx * h / w)) or 1, h))
        s = s + vnoise(w, h, cx, cy, r) * amp
        tot += amp
        amp *= gain
    return s / tot


# ------------------------------------------------------------ vector layer

class Layer:
    """Supersampled RGBA drawing surface; coordinates in output pixels."""

    def __init__(self, w, h):
        self.w, self.h = w, h
        self.im = Image.new("RGBA", (w * SS, h * SS), (0, 0, 0, 0))
        self.d = ImageDraw.Draw(self.im)

    def P(self, pts):
        return [(x * SS, y * SS) for x, y in pts]

    def rect(self, x0, y0, x1, y1, fill):
        self.d.rectangle([x0 * SS, y0 * SS, x1 * SS - 1, y1 * SS - 1], fill=T(fill) if isinstance(fill, str) else fill)

    def rrect(self, x0, y0, x1, y1, rad, fill):
        self.d.rounded_rectangle([x0 * SS, y0 * SS, x1 * SS - 1, y1 * SS - 1], rad * SS,
                                 fill=T(fill) if isinstance(fill, str) else fill)

    def ell(self, x0, y0, x1, y1, fill):
        self.d.ellipse([x0 * SS, y0 * SS, x1 * SS - 1, y1 * SS - 1], fill=T(fill) if isinstance(fill, str) else fill)

    def circ(self, cx, cy, r, fill):
        self.ell(cx - r, cy - r, cx + r, cy + r, fill)

    def poly(self, pts, fill):
        self.d.polygon(self.P(pts), fill=T(fill) if isinstance(fill, str) else fill)

    def line(self, pts, fill, width=1.0):
        fill = T(fill) if isinstance(fill, str) else fill
        self.d.line(self.P(pts), fill=fill, width=max(1, int(width * SS)), joint="curve")
        for x, y in (pts[0], pts[-1]):
            self.circ(x, y, width / 2, fill)

    def text(self, x, y, s, fill, fnt, anchor="mm"):
        """fnt: a font made at size * SS, e.g. font('impact.ttf', 20 * SS)."""
        self.d.text((x * SS, y * SS), s, fill=T(fill) if isinstance(fill, str) else fill, font=fnt, anchor=anchor)

    def get(self):
        """(premultiplied rgb, alpha) at output resolution."""
        return downsample(np.asarray(self.im).astype(float))

    def sprite(self, outline=True, light=True, thr=0.45):
        return finish(*self.get(), light=light, outline=outline, thr=thr)

    def rgba(self):
        prem, a = self.get()
        rgb = clamp(prem / np.maximum(a, 1e-6))
        return np.concatenate([rgb, a * 255], -1).astype(np.uint8)


def downsample(rgba, s=SS):
    """Premultiplied box filter: returns (premultiplied rgb, alpha)."""
    a = rgba[..., 3:4] / 255.0
    prem = rgba[..., :3] * a
    H, W = rgba.shape[:2]
    h, w = H // s, W // s
    prem = prem.reshape(h, s, w, s, 3).mean((1, 3))
    a = a.reshape(h, s, w, s, 1).mean((1, 3))
    return prem, a


def over(base, layer):
    """Composite a Layer (or (prem, a)) over a float RGB image."""
    prem, a = layer.get() if isinstance(layer, Layer) else layer
    return base * (1 - a) + prem


def dilate(m):
    d = m.copy()
    d[1:] |= m[:-1]
    d[:-1] |= m[1:]
    d[:, 1:] |= m[:, :-1]
    d[:, :-1] |= m[:, 1:]
    return d


def finish(prem, a, light=True, outline=True, thr=0.45):
    """Binary-alpha sprite: optional top-left lighting and a 1-px dark outline
    (reads well on the small, bright calculator screen)."""
    rgb = prem / np.maximum(a, 1e-6)
    m = a[..., 0] > thr
    H, W = m.shape
    if light:
        rgb = rgb * (np.linspace(1.12, .78, W)[None, :] * np.linspace(1.06, .9, H)[:, None])[..., None]
    if outline:
        d = dilate(m) & ~m
        rgb[d] = C(OUTLINE)
        m = m | d
    return clamp(rgb), m


# ------------------------------------------------------------------- icon

ICON_W, ICON_H = 55, 56  # the size the NumWorks home screen expects


def save_icon(layer, path):
    """Writes a 55x56 RGBA PNG from a Layer(ICON_W, ICON_H)."""
    assert (layer.w, layer.h) == (ICON_W, ICON_H)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    Image.fromarray(layer.rgba(), "RGBA").save(path)


def load_png(path, thr=128):
    """A PNG as (rgb, mask), e.g. to reuse the icon as a sprite."""
    a = np.asarray(Image.open(path).convert("RGBA")).astype(float)
    return clamp(a[..., :3]), a[..., 3] > thr


# --------------------------------------------------------------- 5x7 font

FONT = {
    " ": "", "!": "4,4,4,4,4,0,4", '"': "10,10", "#": "10,31,10,10,31,10", "%": "25,26,2,4,8,11,19",
    "'": "4,4", "(": "2,4,8,8,8,4,2", ")": "8,4,2,2,2,4,8", "*": "0,4,21,14,21,4", "+": "0,4,4,31,4,4",
    ",": "0,0,0,0,0,4,4,8", "-": "0,0,0,31", ".": "0,0,0,0,0,0,4", "/": "1,1,2,4,8,16,16",
    "0": "14,17,19,21,25,17,14", "1": "4,12,4,4,4,4,14", "2": "14,17,1,2,4,8,31", "3": "31,2,4,2,1,17,14",
    "4": "2,6,10,18,31,2,2", "5": "31,16,30,1,1,17,14", "6": "6,8,16,30,17,17,14", "7": "31,1,2,4,8,8,8",
    "8": "14,17,17,14,17,17,14", "9": "14,17,17,15,1,2,12", ":": "0,0,4,0,0,4", ";": "0,0,4,0,0,4,4,8",
    "<": "2,4,8,16,8,4,2", "=": "0,0,31,0,31", ">": "8,4,2,1,2,4,8", "?": "14,17,1,2,4,0,4",
    "A": "14,17,17,31,17,17,17", "B": "30,17,17,30,17,17,30", "C": "14,17,16,16,16,17,14",
    "D": "28,18,17,17,17,18,28", "E": "31,16,16,30,16,16,31", "F": "31,16,16,30,16,16,16",
    "G": "14,17,16,23,17,17,15", "H": "17,17,17,31,17,17,17", "I": "14,4,4,4,4,4,14", "J": "7,2,2,2,2,18,12",
    "K": "17,18,20,24,20,18,17", "L": "16,16,16,16,16,16,31", "M": "17,27,21,21,17,17,17",
    "N": "17,17,25,21,19,17,17", "O": "14,17,17,17,17,17,14", "P": "30,17,17,30,16,16,16",
    "Q": "14,17,17,17,21,18,13", "R": "30,17,17,30,20,18,17", "S": "15,16,16,14,1,1,30",
    "T": "31,4,4,4,4,4,4", "U": "17,17,17,17,17,17,14", "V": "17,17,17,17,17,10,4", "W": "17,17,17,21,21,21,10",
    "X": "17,17,10,4,10,17,17", "Y": "17,17,17,10,4,4,4", "Z": "31,1,2,4,8,16,31", "[": "14,8,8,8,8,8,14",
    "]": "14,2,2,2,2,2,14", "_": "0,0,0,0,0,0,31", "@": "14,17,23,21,23,16,15", "$": "4,15,20,14,5,30,4",
    "&": "12,18,20,8,21,18,13", "^": "4,10,17", "\\": "16,16,8,4,2,1,1",
}


def font_rows():
    """64 glyphs (ASCII 32..95), 8 rows of 5 bits each; unknown glyphs are a box."""
    rows = []
    for code in range(32, 96):
        s = FONT.get(chr(code), "31,17,17,17,17,17,31")
        v = [int(x) for x in s.split(",")] if s else []
        rows.append((v + [0] * 8)[:8])
    return rows


# ------------------------------------------------------------------ atlas

class Atlas:
    """Collects sprites and emits src/assets.h + src/assets_data.c.

    reserved: list of (NAME, '#rrggbb') that get fixed palette slots 1..n and
    a C_NAME enum (index 0 is C_TRANSPARENT). Use them for UI colours that C
    code picks by name, e.g. COL(C_YELLOW)."""

    def __init__(self, reserved):
        assert len(reserved) < 255
        self.reserved = reserved
        self.sprites = []  # (NAME, rgb, mask)

    def add(self, name, img):
        rgb, mask = img
        assert rgb.shape[:2] == mask.shape, name
        self.sprites.append((name.upper(), np.asarray(rgb, float), mask))

    def _palette(self):
        res = np.array([C(h) for _, h in self.reserved])
        free = 255 - len(res)
        pix = [rgb[m] for _, rgb, m in self.sprites if m.any()]
        if pix and free > 0:
            allpix = np.concatenate(pix).astype(np.uint8)
            r = np.random.default_rng(0)
            sample = allpix[r.choice(len(allpix), min(len(allpix), 200000), replace=False)]
            q = Image.fromarray(sample.reshape(1, -1, 3), "RGB").quantize(
                colors=free, method=Image.Quantize.MEDIANCUT, kmeans=4)
            qp = np.array(q.getpalette()[:3 * free], float).reshape(-1, 3)
            qp = np.concatenate([qp, np.zeros((free - len(qp), 3))]) if len(qp) < free else qp
        else:
            qp = np.zeros((free, 3))
        pal = np.concatenate([np.zeros((1, 3)), res, qp])
        assert len(pal) == 256
        return pal

    def _index(self, pal, rgb):
        flat = rgb.reshape(-1, 3).astype(float)
        out = np.empty(len(flat), np.uint8)
        P = pal[1:]
        for i in range(0, len(flat), 4096):
            ch = flat[i:i + 4096]
            dd = ((ch[:, None, :] - P[None]) ** 2 * np.array([.3, .59, .11])).sum(-1)
            out[i:i + 4096] = dd.argmin(1) + 1
        return out.reshape(rgb.shape[:2])

    def write(self, root, sheet=None):
        pal = self._palette()
        blob, defs, off = [], [], 0
        for name, rgb, m in self.sprites:
            H, W = m.shape
            ys, xs = np.nonzero(m)
            if len(ys) == 0:
                y0 = x0 = 0
                y1 = x1 = 1
            else:
                y0, y1, x0, x1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
            idx = self._index(pal, rgb)
            idx[~m] = 0
            crop = idx[y0:y1, x0:x1]
            blob.append(crop.ravel())  # row-major, cropped to the opaque box
            defs.append(f"{{{W},{H},{x0},{y0},{x1 - x0},{y1 - y0},{off}}}")
            off += crop.size

        def arr(decl, data, per=32):
            data = [str(int(v)) for v in data]
            lines = [",".join(data[i:i + per]) for i in range(0, len(data), per)]
            return f"const {decl} = {{\n" + ",\n".join(lines) + "};\n"

        p565 = rgb565(pal)
        p565[0] = 0
        out = ["/* Generated by tools/gen_assets.py - do not edit. */\n#include \"assets.h\"\n\n",
               arr("uint16_t pal565[256]", p565, 16),
               arr(f"uint8_t spr_pix[{max(off, 1)}]", np.concatenate(blob) if blob else [0], 64),
               f"const SpriteDef spr_def[{max(len(defs), 1)}] = {{\n" + (",\n".join(defs) or "{0}") + "};\n",
               "const uint8_t font5x7[64][8] = {\n" + ",\n".join(
                   "{" + ",".join(map(str, row)) + "}" for row in font_rows()) + "};\n"]
        with open(os.path.join(root, "src", "assets_data.c"), "w", newline="\n") as f:
            f.write("".join(out))

        names = ["TRANSPARENT"] + [n.upper() for n, _ in self.reserved]
        h = ["/* Generated by tools/gen_assets.py - do not edit. */\n#ifndef ASSETS_H\n#define ASSETS_H\n#include <stdint.h>\n\n",
             "/* Canvas cw x ch; the stored pixels are the w x h opaque box at (ox, oy). */\n",
             "typedef struct { uint16_t cw, ch, ox, oy, w, h; uint32_t off; } SpriteDef;\n\n",
             "enum {\n" + "".join(f"  SPR_{n},\n" for n, *_ in self.sprites) + "  NUM_SPRITES\n};\n\n",
             "enum {\n" + "".join(f"  C_{n},\n" for n in names) + "  NUM_NAMED_COLORS\n};\n\n",
             "extern const uint16_t pal565[256];\nextern const uint8_t spr_pix[];\n",
             "extern const SpriteDef spr_def[];\nextern const uint8_t font5x7[64][8];\n#endif\n"]
        with open(os.path.join(root, "src", "assets.h"), "w", newline="\n") as f:
            f.write("".join(h))

        if sheet:
            self.contact_sheet(sheet)
        print(f"sprites={len(self.sprites)} sprite_bytes={off} palette_free={255 - len(self.reserved)}")

    def contact_sheet(self, path, cell=64, cols=8, scale=2):
        """Every sprite on a magenta background, for a quick visual check."""
        n = max(1, len(self.sprites))
        rows = (n + cols - 1) // cols
        sheet = Image.new("RGB", (cols * cell * scale, rows * cell * scale), (90, 0, 90))
        for i, (_, rgb, m) in enumerate(self.sprites):
            im = np.where(m[..., None], rgb, np.array([90, 0, 90])).astype(np.uint8)
            im = Image.fromarray(im[:cell, :cell]).resize((min(cell, m.shape[1]) * scale, min(cell, m.shape[0]) * scale),
                                                          Image.NEAREST)
            sheet.paste(im, ((i % cols) * cell * scale, (i // cols) * cell * scale))
        os.makedirs(os.path.dirname(path), exist_ok=True)
        sheet.save(path)
