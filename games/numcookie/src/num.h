/* Large numbers for the economy.
 *
 * Cookie counts use IEEE 754 binary64 (`double`): 53-bit mantissa (about 15.9 significant digits), so adding one
 * cookie to a bank of 9e15 is still exact. The calculator FPU is single precision, so on the device every double
 * operation is done by libgcc's soft-float routines. Those are IEEE-exact for + - * / and comparisons, the same as the
 * host's SSE2, so the host tests and the calculator compute the same bits. Nothing in the economy calls pow, log, exp
 * or cbrt from libm (their last bits differ between libraries): num.c implements the few it needs with + - * / only.
 *
 * Every value the economy stores goes through big_sane(): NaN becomes 0, negative becomes 0, anything above BIG_CAP
 * (1e300) becomes BIG_CAP. Infinity can therefore never be stored, saved or displayed. */
#ifndef NUM_H
#define NUM_H
#include <stdint.h>

#define BIG_CAP 1e300

static inline double big_sane(double x) {
  if (x >= 0.0 && x <= BIG_CAP) return x;
  return x > BIG_CAP ? BIG_CAP : 0.0; /* NaN compares false everywhere: it lands on 0 */
}
static inline double big_min(double a, double b) { return a < b ? a : b; }
static inline double big_max(double a, double b) { return a > b ? a : b; }

double big_powi(double base, int n);   /* base^n, n >= 0, by squaring; saturates at BIG_CAP */
double big_floor(double x);            /* exact floor for 0 <= x < 2^52, x itself above (already an integer) */
double big_ceil(double x);
double big_cbrt_floor(double x);       /* largest integer y with y^3 <= x (x >= 0) */

/* Text for the screen (no printf on the device). Results are rounded DOWN, so a shown amount never exceeds the
 * real one. `out` needs 16 bytes.
 * fmt_big:   0..999 as integers ("999"), 1,000..999,999 with a comma ("12,345"), then 3 significant digits and a
 *            suffix: 1.23M 12.3B 123T 1.00Qa Qi Sx Sp Oc No Dc, then e-notation ("1.23e36").
 * fmt_rate:  like fmt_big, but below 100 it keeps one decimal ("0.1", "12.5"). */
void fmt_big(char *out, double x);
void fmt_rate(char *out, double x);
void fmt_u32(char *out, uint32_t v);
void fmt_time(char *out, uint32_t seconds); /* "45s", "12m 05s", "3h 04m", "12d 3h" */
#endif
