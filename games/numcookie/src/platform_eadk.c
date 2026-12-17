/* NumWorks device glue. Uses the documented EADK API for keys, screen and time, and games/common/epsilon_files.h
 * (NumPlay's code) for the save records. */
#include "common.h"
#include "platform.h"
#include <eadk.h>
#include "../../common/epsilon_files.h"

/* Strips at y < ALWAYS_PUSH_Y are always sent (set it to the height of a view
 * that changes every frame, e.g. a 3D view, to skip pointless hashing). Strips
 * below are hashed and skipped when unchanged (menus, HUD). */
#ifndef ALWAYS_PUSH_Y
#define ALWAYS_PUSH_Y 0
#endif

static uint32_t last_scan, captured;
static uint32_t strip_hash[STRIPS];
static uint32_t scan_keys(void);

/* Keys still held when the app starts do not count as fresh presses. */
void platform_init(void) {
  last_scan = scan_keys();
  captured = 0;
  for (int i = 0; i < STRIPS; i++) strip_hash[i] = 0;
}
void platform_begin(void) { np_app_begin(); }
int platform_end(void) { return np_app_end(); }

uint32_t platform_millis(void) { return (uint32_t)eadk_timing_millis(); }
uint32_t platform_seed(void) { return eadk_random() | 1; }

static uint32_t scan_keys(void) {
  eadk_keyboard_state_t k = eadk_keyboard_scan();
  static const struct { uint8_t key; uint32_t bit; } map[] = {
    {eadk_key_left, K_LEFT}, {eadk_key_right, K_RIGHT}, {eadk_key_up, K_UP}, {eadk_key_down, K_DOWN},
    {eadk_key_ok, K_OK}, {eadk_key_exe, K_EXE}, {eadk_key_back, K_BACK}, {eadk_key_home, K_HOME},
    {eadk_key_on_off, K_HOME}, {eadk_key_shift, K_SHIFT}, {eadk_key_alpha, K_ALPHA}, {eadk_key_var, K_VAR},
    {eadk_key_backspace, K_ERASE}, {eadk_key_toolbox, K_TOOL},
    {eadk_key_zero, K_DIGIT(0)}, {eadk_key_one, K_DIGIT(1)}, {eadk_key_two, K_DIGIT(2)},
    {eadk_key_three, K_DIGIT(3)}, {eadk_key_four, K_DIGIT(4)}, {eadk_key_five, K_DIGIT(5)},
    {eadk_key_six, K_DIGIT(6)}, {eadk_key_seven, K_DIGIT(7)}, {eadk_key_eight, K_DIGIT(8)},
    {eadk_key_nine, K_DIGIT(9)}};
  uint32_t out = 0;
  for (unsigned i = 0; i < sizeof(map) / sizeof(map[0]); i++)
    if (eadk_keyboard_key_down(k, (eadk_key_t)map[i].key)) out |= map[i].bit;
  return out;
}

/* Keys are also sampled between strip transfers so a quick tap made while a
 * frame is being sent is not lost. */
static void capture_keys(void) {
  uint32_t now = scan_keys();
  captured |= now & ~last_scan;
  last_scan = now;
}
uint32_t platform_keys(void) {
  capture_keys();
  uint32_t out = last_scan | captured;
  captured = 0;
  return out;
}

void platform_frame_begin(void) { capture_keys(); }

void platform_strip(int y, int h, const uint16_t *pixels) {
  int slot = y / h;
  if (y < ALWAYS_PUSH_Y) {
    eadk_display_push_rect((eadk_rect_t){0, (uint16_t)y, SCREEN_W, (uint16_t)h}, pixels);
    strip_hash[slot] = 0;
  } else {
    const uint32_t *w = (const uint32_t *)pixels;
    uint32_t hash = 2166136261u; /* FNV-1a over the strip */
    for (int i = 0, n = SCREEN_W * h / 2; i < n; i++) hash = (hash ^ w[i]) * 16777619u;
    if (strip_hash[slot] != hash) {
      strip_hash[slot] = hash;
      eadk_display_push_rect((eadk_rect_t){0, (uint16_t)y, SCREEN_W, (uint16_t)h}, pixels);
    }
  }
  capture_keys();
}
void platform_frame_end(void) { capture_keys(); }

/* Save records go through NumPlay's epsilon_files.h: a record of the same size is rewritten in place, a new one is
 * added at the end, and a write that does not fit fails and leaves the old record as it was. Epsilon's storage is a
 * RAM buffer (epsilon_storage() only accepts addresses in RAM), so these writes never touch flash. */
bool platform_file_save(const char *name, const void *data, uint32_t len) { return ef_write(name, data, len); }

int32_t platform_file_load(const char *name, void *data, uint32_t cap) {
  ef_fs_t fs;
  if (!ef_open(&fs) || ef_end(&fs) < 0) return PF_NO_STORAGE;
  uint32_t n = 0;
  const uint8_t *p = ef_read(name, &n);
  if (!p) return PF_MISSING;
  if (n > cap) return PF_TOO_BIG;
  uint8_t *d = (uint8_t *)data;
  for (uint32_t i = 0; i < n; i++) d[i] = p[i]; /* the record is not aligned */
  return (int32_t)n;
}
