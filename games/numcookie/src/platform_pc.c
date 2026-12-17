/* Headless PC simulator. Runs the real game loop with simulated time, driven
 * by a script file, and saves chosen frames as PPM screenshots.
 * Usage: sim script.txt [outdir]
 *
 * Script commands (one per line, '#' comments):
 *   hold KEY...      keys held from now on (LEFT RIGHT UP DOWN OK EXE BACK HOME
 *                    SHIFT ALPHA VAR ERASE TOOL 0-9, or NONE)
 *   tap KEY...       press for one frame then release for one frame
 *   run N            run N frames (1/30 s each)
 *   shot NAME        save outdir/NAME.ppm
 *   status           print game state (debug_status in game.c)
 *   monkey N SEED    N frames of random input
 *   expect_quit      fail unless the app has quit
 *   restart          relaunch the app (storage kept). After `tap HOME` it is a normal quit and relaunch; without it,
 *                    an abrupt stop (nothing saved on the way out)
 *   corrupt NAME     flip a byte in the middle of a stored file
 *   truncate NAME N  cut a stored file to N bytes
 *   delete NAME      remove a stored file
 *   fail_writes 0/1  every write fails (storage full)
 *   no_storage 0/1   the storage cannot be found at all
 *   interrupt_next N the next write stops after N bytes (follow with `restart`)
 *   anything else    passed to debug_command() in game.c (game-specific cheats/checks)
 * The script fails (exit 1) on an unknown command or a failed check. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "platform.h"

static uint16_t fb[SCREEN_W * SCREEN_H];
static uint32_t sim_ms, cur_keys;
static const char *outdir = ".";
static bool quit;
static uint32_t monkey_rng = 1;
static uint32_t monkey_next(void) {
  monkey_rng ^= monkey_rng << 13;
  monkey_rng ^= monkey_rng >> 17;
  monkey_rng ^= monkey_rng << 5;
  return monkey_rng;
}

void platform_init(void) {}
void platform_begin(void) {}
int platform_end(void) { return 0; }
uint32_t platform_millis(void) { return sim_ms; }
uint32_t platform_seed(void) { return 12345; } /* deterministic runs */
uint32_t platform_keys(void) { return cur_keys; }
void platform_frame_begin(void) {}
void platform_strip(int y, int h, const uint16_t *px) {
  ASSERT(y >= 0 && y + h <= SCREEN_H);
  memcpy(fb + y * SCREEN_W, px, (size_t)h * SCREEN_W * 2);
}
void platform_frame_end(void) {}

/* Files live in memory, so `restart` in a script acts like quitting and relaunching the app on a calculator whose
 * storage survives. Script commands can break the storage on purpose (see the list at the top). */
#define STORE_FILES 8
#define STORE_BYTES 2048
static struct { bool used; char name[32]; uint32_t len; uint8_t data[STORE_BYTES]; } store[STORE_FILES];
static bool fail_writes, no_storage;
static int interrupt_after = -1; /* the next write stops after this many bytes (a write cut short), then -1 */

static int store_find(const char *name, bool create) {
  for (int i = 0; i < STORE_FILES; i++)
    if (store[i].used && !strcmp(store[i].name, name)) return i;
  if (!create) return -1;
  for (int i = 0; i < STORE_FILES; i++) {
    if (store[i].used) continue;
    store[i].used = true;
    store[i].len = 0;
    strncpy(store[i].name, name, sizeof store[i].name - 1);
    store[i].name[sizeof store[i].name - 1] = 0;
    return i;
  }
  return -1;
}

bool platform_file_save(const char *name, const void *data, uint32_t len) {
  if (no_storage || fail_writes || len > STORE_BYTES) return false;
  int i = store_find(name, true);
  if (i < 0) return false;
  if (interrupt_after >= 0) { /* the record was being rewritten in place when the write stopped */
    uint32_t n = (uint32_t)interrupt_after < len ? (uint32_t)interrupt_after : len;
    memcpy(store[i].data, data, n);
    if (store[i].len < n) store[i].len = n;
    interrupt_after = -1;
    return true; /* as if the calculator stopped mid-write: scripts follow this with `restart` */
  }
  memcpy(store[i].data, data, len);
  store[i].len = len;
  return true;
}

int32_t platform_file_load(const char *name, void *data, uint32_t cap) {
  if (no_storage) return PF_NO_STORAGE;
  int i = store_find(name, false);
  if (i < 0) return PF_MISSING;
  if (store[i].len > cap) return PF_TOO_BIG;
  memcpy(data, store[i].data, store[i].len);
  return (int32_t)store[i].len;
}

static int store_need(const char *name) {
  int i = name ? store_find(name, false) : -1;
  if (i < 0) { fprintf(stderr, "no stored file %s\n", name ? name : "(none)"); exit(1); }
  return i;
}

static void shot(const char *name) {
  char path[512];
  snprintf(path, sizeof path, "%s/%s.ppm", outdir, name);
  FILE *f = fopen(path, "wb");
  if (!f) { perror(path); exit(1); }
  fprintf(f, "P6 %d %d 255\n", SCREEN_W, SCREEN_H);
  for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
    uint16_t c = fb[i];
    unsigned char rgb[3] = {(unsigned char)((c >> 11) << 3), (unsigned char)(((c >> 5) & 63) << 2),
                            (unsigned char)((c & 31) << 3)};
    fwrite(rgb, 1, 3, f);
  }
  fclose(f);
}

static uint32_t key_bit(const char *k) {
  static const struct { const char *n; uint32_t b; } t[] = {
    {"LEFT", K_LEFT}, {"RIGHT", K_RIGHT}, {"UP", K_UP}, {"DOWN", K_DOWN}, {"OK", K_OK}, {"EXE", K_EXE},
    {"BACK", K_BACK}, {"HOME", K_HOME}, {"SHIFT", K_SHIFT}, {"ALPHA", K_ALPHA}, {"VAR", K_VAR},
    {"ERASE", K_ERASE}, {"TOOL", K_TOOL}, {"NONE", 0}};
  for (unsigned i = 0; i < sizeof t / sizeof t[0]; i++)
    if (!strcmp(k, t[i].n)) return t[i].b;
  if (k[0] >= '0' && k[0] <= '9' && !k[1]) return K_DIGIT(k[0] - '0');
  fprintf(stderr, "unknown key %s\n", k);
  exit(1);
}

static bool frame(void) {
  if (quit) return false;
  sim_ms += 33;
  if (!loop_step()) quit = true;
  return !quit;
}

static const char *next_tok(void) { return strtok(0, " \t\r\n"); }
static int next_int(void) {
  const char *t = next_tok();
  if (!t) { fprintf(stderr, "missing number\n"); exit(1); }
  return atoi(t);
}

int main(int argc, char **argv) {
  if (argc < 2) {
    fprintf(stderr, "usage: %s script.txt [outdir]\n", argv[0]);
    return 2;
  }
  if (argc > 2) outdir = argv[2];
  FILE *f = fopen(argv[1], "r");
  if (!f) { perror(argv[1]); return 1; }
  memset(g_ram, 0, sizeof *g_ram);
  platform_init();
  g_rng = platform_seed();
  app_init();
  char line[256];
  while (fgets(line, sizeof line, f)) {
    char *tok = strtok(line, " \t\r\n");
    if (!tok || tok[0] == '#') continue;
    if (!strcmp(tok, "hold") || !strcmp(tok, "tap")) {
      bool tap = tok[0] == 't';
      uint32_t k = 0;
      const char *a;
      while ((a = next_tok())) k |= key_bit(a);
      cur_keys = k;
      if (tap) { frame(); cur_keys = 0; frame(); }
    } else if (!strcmp(tok, "run")) {
      int n = next_int();
      for (int i = 0; i < n && frame(); i++) {
      }
    } else if (!strcmp(tok, "shot")) {
      shot(next_tok());
    } else if (!strcmp(tok, "status")) {
      debug_status();
    } else if (!strcmp(tok, "restart")) {
      memset(g_ram, 0, sizeof *g_ram);
      quit = false;
      platform_init();
      g_rng = platform_seed();
      app_init();
    } else if (!strcmp(tok, "corrupt")) {
      int i = store_need(next_tok());
      store[i].data[store[i].len / 2] ^= 0x5A;
    } else if (!strcmp(tok, "truncate")) {
      int i = store_need(next_tok());
      uint32_t n = (uint32_t)next_int();
      if (n < store[i].len) store[i].len = n;
    } else if (!strcmp(tok, "delete")) {
      store[store_need(next_tok())].used = false;
    } else if (!strcmp(tok, "fail_writes")) {
      fail_writes = next_int() != 0;
    } else if (!strcmp(tok, "no_storage")) {
      no_storage = next_int() != 0;
    } else if (!strcmp(tok, "interrupt_next")) {
      interrupt_after = next_int();
    } else if (!strcmp(tok, "expect_quit")) {
      if (!quit) { printf("expected the app to have quit\n"); return 1; }
    } else if (!strcmp(tok, "monkey")) {
      int n = next_int();
      monkey_rng = (uint32_t)next_int() * 2654435761u | 1u; /* its own numbers: the game's rng must not see them */
      /* gameplay keys only: never HOME (would quit) nor BACK (opens the menu, where OK can quit) */
      static const uint32_t pool[] = {K_UP, K_DOWN, K_LEFT, K_RIGHT, K_UP | K_LEFT, K_DOWN | K_RIGHT,
                                      K_OK, K_OK, K_EXE, K_SHIFT, K_ALPHA, K_DIGIT(1), K_DIGIT(5), 0};
      for (int i = 0; i < n; i++) {
        if (i % 7 == 0) cur_keys = pool[monkey_next() % (sizeof pool / sizeof pool[0])];
        if (!frame()) break;
      }
      cur_keys = 0;
      debug_status();
    } else if (!debug_command(tok, next_tok())) {
      fprintf(stderr, "unknown command %s\n", tok);
      return 1;
    }
  }
  fclose(f);
  return 0;
}
