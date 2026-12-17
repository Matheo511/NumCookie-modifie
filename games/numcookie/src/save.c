/* NumCookie's save records (save.h, docs/SAVE_FORMAT.md). Every field is written byte by byte in little endian,
 * so the layout does not depend on the compiler's struct padding. */
#include "save.h"
#include <string.h>
#include "platform.h"

const char *const SAVE_NAME[SAVE_SLOTS] = {"numcookie1.sav", "numcookie2.sav"};

#define UPG_BYTES_V1 10 /* NU = 79 bits */
#define ACH_BYTES_V1 6  /* NA = 43 bits */
#define RESERVED_V1 14
_Static_assert((NU + 7) / 8 <= UPG_BYTES_V1 && (NA + 7) / 8 <= ACH_BYTES_V1 && NH <= 16 && NB == 12 && NEFF == 4,
               "the version 1 layout has no room for this: add a version 2");

/* ------------------------------------------------------------ CRC-32 (IEEE 802.3, reflected) */
uint32_t save_crc32(const uint8_t *p, uint32_t n, uint32_t crc) {
  crc = ~crc;
  while (n--) {
    crc ^= *p++;
    for (int k = 0; k < 8; k++) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
  }
  return ~crc;
}

/* ------------------------------------------------------------ byte writer / reader */
typedef struct { uint8_t *p; } W;
static void w8(W *w, uint32_t v) { *w->p++ = (uint8_t)v; }
static void w16(W *w, uint32_t v) { w8(w, v); w8(w, v >> 8); }
static void w32(W *w, uint32_t v) { w16(w, v); w16(w, v >> 16); }
static void wf64(W *w, double d) {
  uint64_t u;
  memcpy(&u, &d, 8); /* IEEE 754 binary64 on both the calculator and the host */
  w32(w, (uint32_t)u);
  w32(w, (uint32_t)(u >> 32));
}

typedef struct { const uint8_t *p; } R;
static uint32_t r8(R *r) { return *r->p++; }
static uint32_t r16(R *r) { uint32_t v = r8(r); return v | r8(r) << 8; }
static uint32_t r32(R *r) { uint32_t v = r16(r); return v | r16(r) << 16; }
static double rf64(R *r) {
  uint64_t u = r32(r);
  u |= (uint64_t)r32(r) << 32;
  double d;
  memcpy(&d, &u, 8);
  return d;
}

static uint32_t record_crc(const uint8_t *rec, uint32_t payload_len) {
  uint32_t c = save_crc32(rec, 12, 0);                   /* magic, version, length, generation */
  return save_crc32(rec + SAVE_HDR, payload_len, c);     /* then the payload (the crc field itself is skipped) */
}

/* ------------------------------------------------------------ encode / decode */
int save_encode(const Econ *e, uint32_t gen, uint8_t *out) {
  W w = {out};
  w32(&w, SAVE_MAGIC);
  w16(&w, SAVE_VERSION);
  w16(&w, SAVE_PAYLOAD_V1);
  w32(&w, gen);
  w32(&w, 0); /* crc, filled below */
  wf64(&w, e->bank);
  wf64(&w, e->baked_run);
  wf64(&w, e->baked_all);
  wf64(&w, e->baked_click);
  wf64(&w, e->prestige);
  wf64(&w, e->chips_spent);
  w32(&w, e->clicks_run);
  w32(&w, e->clicks_all);
  w32(&w, e->golden_all);
  w32(&w, e->ascensions);
  w32(&w, e->ticks_run);
  w32(&w, e->ticks_all);
  for (int b = 0; b < NB; b++) w16(&w, e->owned[b]);
  for (int i = 0; i < UPG_BYTES_V1; i++) w8(&w, i < (int)sizeof e->upg ? e->upg[i] : 0);
  for (int i = 0; i < ACH_BYTES_V1; i++) w8(&w, i < (int)sizeof e->ach ? e->ach[i] : 0);
  w16(&w, e->heaven);
  w32(&w, e->rng);
  w32(&w, e->gold_wait);
  w32(&w, e->gold_life);
  w8(&w, e->gold_x);
  w8(&w, e->gold_y);
  for (int i = 0; i < NEFF; i++) w32(&w, e->eff[i]);
  w8(&w, e->buy_mode);
  w8(&w, e->flags);
  for (int i = 0; i < RESERVED_V1; i++) w8(&w, 0);
  int len = (int)(w.p - out);
  uint32_t c = record_crc(out, SAVE_PAYLOAD_V1);
  W cw = {out + 12};
  w32(&cw, c);
  return len;
}

int save_decode(const uint8_t *buf, int32_t len, Econ *out, uint32_t *gen) {
  if (len < SAVE_HDR) return SD_TOO_SHORT;
  R r = {buf};
  uint32_t magic = r32(&r), version = r16(&r), plen = r16(&r), g = r32(&r), crc = r32(&r);
  if (magic != SAVE_MAGIC) return SD_BAD_MAGIC;
  if ((uint32_t)len != SAVE_HDR + plen) return SD_BAD_LENGTH; /* truncated, or trailing bytes */
  if (record_crc(buf, plen) != crc) return SD_BAD_CRC;
  if (version > SAVE_VERSION) return SD_NEWER;               /* checked after the crc: a real newer record */
  if (version != 1 || plen != SAVE_PAYLOAD_V1) return SD_BAD_DATA;
  Econ e;
  memset(&e, 0, sizeof e);
  e.bank = rf64(&r);
  e.baked_run = rf64(&r);
  e.baked_all = rf64(&r);
  e.baked_click = rf64(&r);
  e.prestige = rf64(&r);
  e.chips_spent = rf64(&r);
  e.clicks_run = r32(&r);
  e.clicks_all = r32(&r);
  e.golden_all = r32(&r);
  e.ascensions = r32(&r);
  e.ticks_run = r32(&r);
  e.ticks_all = r32(&r);
  for (int b = 0; b < NB; b++) e.owned[b] = (uint16_t)r16(&r);
  for (int i = 0; i < UPG_BYTES_V1; i++) {
    uint8_t v = (uint8_t)r8(&r);
    if (i < (int)sizeof e.upg) e.upg[i] = v;
    else if (v) return SD_BAD_DATA;
  }
  for (int i = 0; i < ACH_BYTES_V1; i++) {
    uint8_t v = (uint8_t)r8(&r);
    if (i < (int)sizeof e.ach) e.ach[i] = v;
    else if (v) return SD_BAD_DATA;
  }
  e.heaven = (uint16_t)r16(&r);
  e.rng = r32(&r);
  e.gold_wait = r32(&r);
  e.gold_life = r32(&r);
  e.gold_x = (uint8_t)r8(&r);
  e.gold_y = (uint8_t)r8(&r);
  for (int i = 0; i < NEFF; i++) e.eff[i] = r32(&r);
  e.buy_mode = (uint8_t)r8(&r);
  e.flags = (uint8_t)r8(&r);
  for (int i = 0; i < RESERVED_V1; i++)
    if (r8(&r)) return SD_BAD_DATA;
  /* the crc says the bytes are the ones written; the range checks say they make a possible game */
  if (!econ_valid(&e)) return SD_BAD_DATA;
  econ_refresh(&e);
  *out = e;
  if (gen) *gen = g;
  return SD_OK;
}

/* ------------------------------------------------------------ storage */
static uint8_t io_buf[SAVE_MAX];

int save_load(Econ *e, SaveState *s) {
  int best = -1, present = 0, newer = 0, damaged = 0;
  uint32_t best_gen = 0;
  Econ best_e, tmp;
  memset(&best_e, 0, sizeof best_e);
  s->last_write_ok = -1;
  for (int i = 0; i < SAVE_SLOTS; i++) {
    int32_t n = platform_file_load(SAVE_NAME[i], io_buf, SAVE_MAX);
    int st;
    uint32_t g = 0;
    if (n == PF_MISSING) st = SD_MISSING;
    else if (n == PF_NO_STORAGE) st = SD_NO_STORAGE;
    else if (n == PF_TOO_BIG) st = SD_BAD_LENGTH;
    else st = save_decode(io_buf, n, &tmp, &g);
    s->slot_status[i] = st;
    if (st == SD_NO_STORAGE) continue;
    if (st != SD_MISSING) present++;
    if (st == SD_NEWER) newer++;
    else if (st != SD_OK && st != SD_MISSING) damaged++;
    if (st == SD_OK && (best < 0 || g > best_gen)) {
      best = i;
      best_gen = g;
      best_e = tmp;
    }
  }
  s->blocked = false;
  s->gen = 0;
  s->last_slot = -1;
  if (s->slot_status[0] == SD_NO_STORAGE && s->slot_status[1] == SD_NO_STORAGE) {
    s->result = SAVE_NO_STORAGE;
  } else if (newer) {
    s->result = SAVE_NEWER; /* even with an older valid record: writing it back would destroy the newer one */
    s->blocked = true;
  } else if (best >= 0) {
    *e = best_e;
    s->gen = best_gen;
    s->last_slot = best;
    s->result = damaged ? SAVE_RECOVERED : SAVE_LOADED;
  } else if (present) {
    s->result = SAVE_DAMAGED;
    s->blocked = true;
  } else {
    s->result = SAVE_NONE;
  }
  return s->result;
}

bool save_write(const Econ *e, SaveState *s) {
  if (s->blocked || s->result == SAVE_NO_STORAGE) return false;
  int slot = s->last_slot < 0 ? 0 : 1 - s->last_slot; /* never the record we would fall back on */
  uint32_t gen = s->gen + 1;
  int len = save_encode(e, gen, io_buf);
  bool ok = platform_file_save(SAVE_NAME[slot], io_buf, (uint32_t)len);
  if (ok) { /* read it back: the record must decode to this generation */
    static uint8_t check[SAVE_MAX];
    Econ back;
    uint32_t g = 0;
    int32_t n = platform_file_load(SAVE_NAME[slot], check, SAVE_MAX);
    ok = n == len && !memcmp(check, io_buf, (uint32_t)len) && save_decode(check, n, &back, &g) == SD_OK && g == gen;
  }
  s->writes++;
  if (!ok) {
    s->failures++;
    s->last_write_ok = 0;
    return false; /* the other slot still holds the previous good record */
  }
  s->gen = gen;
  s->last_slot = slot;
  s->last_write_ok = 1;
  return true;
}

void save_unblock(SaveState *s) {
  s->blocked = false;
  if (s->result == SAVE_DAMAGED || s->result == SAVE_NEWER) s->result = SAVE_NONE;
  s->gen = 0;
  s->last_slot = -1;
}
