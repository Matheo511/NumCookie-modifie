/* What the game needs from the machine. Two implementations:
 * platform_eadk.c (calculator) and platform_pc.c (headless script simulator). */
#ifndef PLATFORM_H
#define PLATFORM_H
#include <stdbool.h>
#include <stdint.h>

void platform_begin(void);       /* first thing in main (Home guard on the calculator) */
int platform_end(void);          /* last thing in main: `return platform_end();` */
void platform_init(void);
uint32_t platform_millis(void);
uint32_t platform_seed(void);
/* Held keys, plus any key tapped since the previous call. */
uint32_t platform_keys(void);
void platform_frame_begin(void);
void platform_strip(int y, int h, const uint16_t *pixels);
void platform_frame_end(void);

/* Small named files in the calculator's storage (the save records, save.c).
 * platform_file_save writes the whole record or nothing (false: no room, or no storage).
 * platform_file_load copies a record into data (at most cap bytes) and returns its length, or a PF_* code. */
enum { PF_MISSING = -1, PF_TOO_BIG = -2, PF_NO_STORAGE = -3 };
bool platform_file_save(const char *name, const void *data, uint32_t len);
int32_t platform_file_load(const char *name, void *data, uint32_t cap);

/* Shared main loop (main.c): one rendered frame plus the logic ticks it owes.
 * Returns false when the game wants to quit. */
bool loop_step(void);

#endif
