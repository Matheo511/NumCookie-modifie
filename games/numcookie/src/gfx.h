/* 2D drawing into the current strip. Every primitive clips itself to rows
 * g_sy..g_sy+STRIP_H-1, so draw code can simply draw the whole screen for
 * each strip: whatever falls outside the strip costs almost nothing. */
#ifndef GFX_H
#define GFX_H
#include <stdbool.h>
#include <stdint.h>
#include "assets.h"

/* Palette colour by index (C_* names from assets.h). */
#define COL(i) (pal565[(i)])

void gfx_fill(int x, int y, int w, int h, uint16_t c);
/* Blend c over the area, t in 0..32. */
void gfx_shade(int x, int y, int w, int h, uint16_t c, int t);
void gfx_frame(int x, int y, int w, int h, int thick, uint16_t c);
/* Vertical gradient from top to bottom colour. */
void gfx_vgrad(int x, int y, int w, int h, uint16_t top, uint16_t bottom);

/* 5x7 font, upper case (lower case is folded), 6*scale px per char. */
int gfx_text_w(const char *s, int scale);
void gfx_text(int x, int y, const char *s, uint16_t c, int scale);
void gfx_text_sh(int x, int y, const char *s, uint16_t c, int scale);    /* with 1-px shadow */
void gfx_text_c(int cx, int y, const char *s, uint16_t c, int scale);    /* centred, shadowed */
void gfx_text_r(int rx, int y, const char *s, uint16_t c, int scale);    /* right edge at rx, shadowed */
void gfx_fmt_int(char *out, int v);                                     /* v >= 0, no printf on device */

/* Palette sprites from assets.h; (x, y) is the top-left of the full canvas. */
void gfx_sprite(int spr, int x, int y);
void gfx_sprite_scaled(int spr, int x, int y, int scale);
static inline int gfx_sprite_w(int spr) { return spr_def[spr].cw; }
static inline int gfx_sprite_h(int spr) { return spr_def[spr].ch; }
#endif
