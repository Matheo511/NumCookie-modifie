#ifndef GAME_H
#define GAME_H
#include "common.h"
#include "gfx.h"

/* ------------------------------------------------------- big buffers */
/* Every large buffer lives in one block reached through g_ram (main.c owns the instance). */
typedef struct {
  uint16_t strip[SCREEN_W * STRIP_H];
} GameRam;
extern GameRam *g_ram;
#define g_strip (g_ram->strip)

/* ------------------------------------------------------- app interface */
/* Called by main.c (loop_step) and platform_pc.c. */
void app_init(void);
bool app_tick(uint32_t keys);   /* one logic step; return false to quit */
void app_prepare(void);         /* once per frame, before the strips: builds every string the strips draw */
void app_draw_strip(void);      /* draw rows g_sy..g_sy+STRIP_H-1 into g_strip */
int game_run(void);

/* Simulator hooks (platform_pc.c). Not compiled into the device build. */
#if !PLATFORM_DEVICE
void debug_status(void);
/* Game-specific script commands; return false if `cmd` is unknown. */
bool debug_command(const char *cmd, const char *arg);
#endif
#endif
