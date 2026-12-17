/* NumCookie's save: two records in the calculator's storage, written in turn (A/B), each with a generation counter,
 * a version, a length and a CRC-32. docs/SAVE_FORMAT.md describes the bytes and the guarantees.
 *
 * Loading takes the valid record with the highest generation. A damaged newest record therefore falls back to the
 * older one, and the next write goes over the damaged one, never over the copy that was just loaded. */
#ifndef SAVE_H
#define SAVE_H
#include <stdbool.h>
#include <stdint.h>
#include "econ.h"

#define SAVE_MAGIC 0x314B434Eu /* "NCK1" little endian */
#define SAVE_VERSION 1
#define SAVE_HDR 16
#define SAVE_PAYLOAD_V1 160
#define SAVE_BYTES_V1 (SAVE_HDR + SAVE_PAYLOAD_V1)
#define SAVE_MAX 1024          /* the largest record the loader reads (room for later versions) */
#define SAVE_SLOTS 2
extern const char *const SAVE_NAME[SAVE_SLOTS];

/* Result of decoding one record. */
enum { SD_OK, SD_MISSING, SD_TOO_SHORT, SD_BAD_MAGIC, SD_BAD_LENGTH, SD_BAD_CRC, SD_NEWER, SD_BAD_DATA, SD_NO_STORAGE };

/* What loading found. */
enum {
  SAVE_NONE,       /* no record at all: a first launch */
  SAVE_LOADED,     /* the newest record loaded */
  SAVE_RECOVERED,  /* a record was damaged; the other, valid one was loaded */
  SAVE_DAMAGED,    /* records exist but none is valid: nothing loaded, saving blocked until the player decides */
  SAVE_NEWER,      /* a record from a newer NumCookie: nothing loaded, saving blocked (never overwrite it) */
  SAVE_NO_STORAGE, /* the calculator's storage could not be found: play without saving */
};

typedef struct {
  int result;              /* SAVE_* from the last load */
  int slot_status[SAVE_SLOTS]; /* SD_* per record from the last load */
  uint32_t gen;            /* generation of the newest good record (0 = none yet) */
  int last_slot;           /* slot of that record, -1 = none */
  bool blocked;            /* saving refused (SAVE_DAMAGED / SAVE_NEWER) until save_unblock() */
  uint32_t writes, failures;
  int last_write_ok;       /* -1 never tried, 0 failed, 1 ok */
} SaveState;

/* Pure (de)serialisation: no storage. */
int save_encode(const Econ *e, uint32_t gen, uint8_t *out);                 /* returns the length (SAVE_BYTES_V1) */
int save_decode(const uint8_t *buf, int32_t len, Econ *out, uint32_t *gen); /* SD_*; `out` untouched unless SD_OK */
uint32_t save_crc32(const uint8_t *p, uint32_t n, uint32_t crc);            /* crc starts at 0 */

/* Through platform_file_save/load. */
int save_load(Econ *e, SaveState *s);   /* fills e only when a record loads; returns s->result */
bool save_write(const Econ *e, SaveState *s); /* writes the other slot, reads it back, checks it */
void save_unblock(SaveState *s);        /* the player chose to start over: the next write may replace the records */
#endif
