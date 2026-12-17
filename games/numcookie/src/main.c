/* Main loop: fixed TICK_HZ game logic, one frame rendered per iteration in
 * horizontal strips sent straight to the LCD (no full framebuffer).
 * Nothing in here is game-specific. */
#include "game.h"
#include "platform.h"

int g_sy;
int g_fps;
int g_prof_prepare, g_prof_draw, g_prof_push;
uint32_t g_rng = 0x9E3779B9u;

/* Frames drawn since start: tools/emu_check.py reads it from the emulated RAM to estimate the frame rate. */
__attribute__((used, externally_visible)) volatile uint32_t perf_frames;

static GameRam ram;
GameRam *g_ram = &ram;

static bool started;

bool loop_step(void) {
  static uint32_t prev, acc, pending, fps_start, frames, t_prep, t_draw, t_push;
  uint32_t now = platform_millis();
  if (!started) {
    started = true;
    prev = fps_start = now;
    acc = pending = frames = t_prep = t_draw = t_push = 0;
  }
  uint32_t elapsed = now - prev;
  prev = now;
  if (elapsed > 100) elapsed = 100; /* never jump further than the player could see */
  acc += elapsed * TICK_HZ;
  uint32_t keys = platform_keys();
  if (acc < 1000) {
    pending |= keys; /* no tick owed yet: keep taps for the next one */
  } else {
    keys |= pending;
    pending = 0;
    int n = 0;
    while (acc >= 1000) {
      if (!app_tick(keys)) return false;
      acc -= 1000;
      if (++n >= 6) { acc = 0; break; } /* slow frame: drop time rather than spiral */
    }
  }
  uint32_t t0 = platform_millis();
  app_prepare();
  t_prep += platform_millis() - t0;
  platform_frame_begin();
  for (int s = 0; s < STRIPS; s++) {
    g_sy = s * STRIP_H;
    uint32_t a = platform_millis();
    app_draw_strip();
    uint32_t b = platform_millis();
    platform_strip(g_sy, STRIP_H, g_strip);
    t_draw += b - a;
    t_push += platform_millis() - b;
  }
  platform_frame_end();
  frames++;
  perf_frames++;
  if (now - fps_start >= 1000) {
    g_fps = (int)(frames * 1000 / (now - fps_start));
    g_prof_prepare = (int)((t_prep + frames / 2) / frames);
    g_prof_draw = (int)((t_draw + frames / 2) / frames);
    g_prof_push = (int)((t_push + frames / 2) / frames);
    t_prep = t_draw = t_push = 0;
    frames = 0;
    fps_start = now;
  }
  return true;
}

/* Runs the game until it quits (Home). */
int game_run(void) {
  memset(g_ram, 0, sizeof *g_ram);
  started = false;
  platform_init();
  g_rng = platform_seed();
  app_init();
  while (loop_step()) {
  }
  return 0;
}

#if PLATFORM_DEVICE
#include <eadk.h>
#include "../../common/numgames_brand.h"
const char eadk_app_name[] __attribute__((section(".rodata.eadk_app_name"))) = GAME_TITLE;
const uint32_t eadk_api_level __attribute__((section(".rodata.eadk_api_level"))) = 0;

int main(int argc, char **argv) {
  (void)argc;
  (void)argv;
  platform_begin(); /* Home guard and RAM clean-up at the end: games/common/epsilon_app.h */
  numgames_intro(); /* Num Games intro card, brand/BRAND.md */
  game_run();
  return platform_end();
}
#endif
