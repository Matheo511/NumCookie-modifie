/* Constants and small helpers shared by every file. Nothing here is specific
 * to one game: change the numbers, keep the shapes. */
#ifndef COMMON_H
#define COMMON_H
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include "assets.h"

#ifndef GAME_TITLE
#define GAME_TITLE "My Game" /* set by the Makefile (TITLE) */
#endif
#ifndef GAME_SLUG
#define GAME_SLUG "game" /* set by the Makefile (NAME): file names on the calculator (HIGHSCORES.md) */
#endif

#define SCREEN_W 320
#define SCREEN_H 240
/* The frame is drawn in STRIPS horizontal strips of STRIP_H rows; only one
 * strip of pixels exists in RAM. STRIP_H must divide SCREEN_H. */
#define STRIP_H 20
#define STRIPS (SCREEN_H / STRIP_H)
#define TICK_HZ 60
#define DT (1.0f / TICK_HZ)
#define PI_F 3.14159265f

/* Key bits. platform_eadk.c maps calculator keys to them, platform_pc.c maps
 * script names to them (see AGENT.md, "Keys"). */
enum {
  K_LEFT = 1u << 0, K_RIGHT = 1u << 1, K_UP = 1u << 2, K_DOWN = 1u << 3,
  K_OK = 1u << 4, K_EXE = 1u << 5, K_BACK = 1u << 6, K_HOME = 1u << 7,
  K_SHIFT = 1u << 8, K_ALPHA = 1u << 9, K_VAR = 1u << 10, K_ERASE = 1u << 11,
  K_D0 = 1u << 12, /* digits 0..9 use bits 12..21 */
  K_TOOL = 1u << 22
};
#define K_DIGIT(n) (K_D0 << (n))
#define K_DIGITS (K_DIGIT(10) - K_D0)
#define K_CONFIRM (K_OK | K_EXE)

#if PLATFORM_DEVICE
#define ASSERT(x) ((void)0)
#else
#include <stdio.h>
#include <stdlib.h>
#define ASSERT(x) do { if (!(x)) { fprintf(stderr, "ASSERT %s at %s:%d\n", #x, __FILE__, __LINE__); abort(); } } while (0)
#endif

/* The strip being composed holds rows g_sy .. g_sy+STRIP_H-1. */
extern int g_sy;
extern int g_fps;
extern int g_prof_prepare, g_prof_draw, g_prof_push; /* ms per frame, averaged over a second */

/* xorshift32; seeded from platform_seed() in app_init. */
extern uint32_t g_rng;
static inline uint32_t rnd(void) {
  g_rng ^= g_rng << 13;
  g_rng ^= g_rng >> 17;
  g_rng ^= g_rng << 5;
  return g_rng;
}
static inline float frand(void) { return (rnd() >> 8) * (1.0f / 16777216.0f); }
static inline int irand(int lo, int hi) { return lo + (int)(rnd() % (uint32_t)(hi - lo + 1)); }
static inline float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
static inline int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static inline float angle_wrap(float a) {
  while (a > PI_F) a -= 2 * PI_F;
  while (a < -PI_F) a += 2 * PI_F;
  return a;
}

/* RGB565 blend, t in 0..32 (0 = a, 32 = b). */
static inline uint16_t blend565(uint16_t a, uint16_t b, int t) {
  uint32_t A = (a | ((uint32_t)a << 16)) & 0x07E0F81Fu;
  uint32_t B = (b | ((uint32_t)b << 16)) & 0x07E0F81Fu;
  uint32_t R = ((A * (uint32_t)(32 - t) + B * (uint32_t)t) >> 5) & 0x07E0F81Fu;
  return (uint16_t)(R | (R >> 16));
}
#define RGB565(r, g, b) ((uint16_t)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3)))

#endif
