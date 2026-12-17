/* 2D drawing into the current strip: rectangles, gradients, text and
 * palette sprites. Every primitive clips itself to rows g_sy..g_sy+STRIP_H. */
#include "game.h"

static inline bool clip(int *x, int *y, int *w, int *h) {
  int x0 = *x < 0 ? 0 : *x, y0 = *y < g_sy ? g_sy : *y;
  int x1 = *x + *w > SCREEN_W ? SCREEN_W : *x + *w;
  int y1 = *y + *h > g_sy + STRIP_H ? g_sy + STRIP_H : *y + *h;
  if (x0 >= x1 || y0 >= y1) return false;
  *x = x0; *y = y0; *w = x1 - x0; *h = y1 - y0;
  return true;
}

void gfx_fill(int x, int y, int w, int h, uint16_t c) {
  if (!clip(&x, &y, &w, &h)) return;
  for (int j = 0; j < h; j++) {
    uint16_t *o = g_strip + (y + j - g_sy) * SCREEN_W + x;
    for (int i = 0; i < w; i++) o[i] = c;
  }
}

void gfx_shade(int x, int y, int w, int h, uint16_t c, int t) {
  if (t <= 0 || !clip(&x, &y, &w, &h)) return;
  if (t > 32) t = 32;
  for (int j = 0; j < h; j++) {
    uint16_t *o = g_strip + (y + j - g_sy) * SCREEN_W + x;
    for (int i = 0; i < w; i++) o[i] = blend565(o[i], c, t);
  }
}

void gfx_frame(int x, int y, int w, int h, int t, uint16_t c) {
  gfx_fill(x, y, w, t, c);
  gfx_fill(x, y + h - t, w, t, c);
  gfx_fill(x, y + t, t, h - 2 * t, c);
  gfx_fill(x + w - t, y + t, t, h - 2 * t, c);
}

void gfx_vgrad(int x, int y, int w, int h, uint16_t top, uint16_t bottom) {
  int y0 = y < g_sy ? g_sy : y, y1 = y + h > g_sy + STRIP_H ? g_sy + STRIP_H : y + h;
  for (int r = y0; r < y1; r++) gfx_fill(x, r, w, 1, blend565(top, bottom, h > 1 ? (r - y) * 32 / (h - 1) : 0));
}

int gfx_text_w(const char *s, int scale) {
  int n = (int)strlen(s);
  return n ? (n * 6 - 1) * scale : 0;
}

void gfx_text(int x, int y, const char *s, uint16_t c, int scale) {
  if (y >= g_sy + STRIP_H || y + 8 * scale <= g_sy) return;
  for (; *s; s++, x += 6 * scale) {
    int ch = *s;
    if (ch >= 'a' && ch <= 'z') ch -= 32;
    if (ch < 32 || ch > 95) ch = '?';
    const uint8_t *g = font5x7[ch - 32];
    for (int r = 0; r < 8; r++) {
      uint8_t bits = g[r];
      if (!bits) continue;
      for (int b = 0; b < 5; b++)
        if (bits & (16 >> b)) gfx_fill(x + b * scale, y + r * scale, scale, scale, c);
    }
  }
}

void gfx_text_sh(int x, int y, const char *s, uint16_t c, int scale) {
  gfx_text(x + scale, y + scale, s, COL(C_BLACK), scale);
  gfx_text(x, y, s, c, scale);
}

void gfx_text_c(int cx, int y, const char *s, uint16_t c, int scale) {
  gfx_text_sh(cx - gfx_text_w(s, scale) / 2, y, s, c, scale);
}

void gfx_fmt_int(char *out, int v) {
  char b[12];
  int n = 0;
  if (v < 0) v = 0;
  do { b[n++] = (char)('0' + v % 10); v /= 10; } while (v);
  for (int i = 0; i < n; i++) out[i] = b[n - 1 - i];
  out[n] = 0;
}

/* Sprite pixels are stored row-major, cropped to their opaque box (w x h at
 * ox, oy inside a cw x ch canvas). Index 0 is transparent. */
void gfx_sprite(int spr, int x, int y) {
  const SpriteDef *sd = &spr_def[spr];
  int bx = x + sd->ox, by = y + sd->oy;
  int cx = bx, cy = by, w = sd->w, h = sd->h;
  if (!clip(&cx, &cy, &w, &h)) return;
  const uint8_t *pix = spr_pix + sd->off;
  for (int j = 0; j < h; j++) {
    uint16_t *o = g_strip + (cy + j - g_sy) * SCREEN_W + cx;
    const uint8_t *row = pix + (cy + j - by) * sd->w + (cx - bx);
    for (int i = 0; i < w; i++)
      if (row[i]) o[i] = pal565[row[i]];
  }
}

void gfx_sprite_scaled(int spr, int x, int y, int scale) {
  const SpriteDef *sd = &spr_def[spr];
  int bx = x + sd->ox * scale, by = y + sd->oy * scale;
  int cx = bx, cy = by, w = sd->w * scale, h = sd->h * scale;
  if (!clip(&cx, &cy, &w, &h)) return;
  const uint8_t *pix = spr_pix + sd->off;
  for (int j = 0; j < h; j++) {
    uint16_t *o = g_strip + (cy + j - g_sy) * SCREEN_W + cx;
    const uint8_t *row = pix + ((cy + j - by) / scale) * sd->w;
    for (int i = 0; i < w; i++) {
      uint8_t idx = row[(cx + i - bx) / scale];
      if (idx) o[i] = pal565[idx];
    }
  }
}

void gfx_text_r(int rx, int y, const char *s, uint16_t c, int scale) {
  gfx_text_sh(rx - gfx_text_w(s, scale), y, s, c, scale);
}
