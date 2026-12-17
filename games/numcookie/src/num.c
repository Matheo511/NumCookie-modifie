/* Large numbers: saturating helpers and screen formatting (num.h). Only + - * / and comparisons on doubles. */
#include "num.h"

double big_powi(double base, int n) {
  double r = 1.0, b = base;
  if (n <= 0) return 1.0;
  while (n) {
    if (n & 1) {
      r *= b;
      if (!(r <= BIG_CAP)) return BIG_CAP;
    }
    n >>= 1;
    if (n) {
      b *= b;
      if (!(b <= BIG_CAP)) return BIG_CAP; /* base > 1 here: the remaining factor alone is over the cap */
    }
  }
  return big_sane(r);
}

#define TWO52 4503599627370496.0

double big_floor(double x) {
  if (!(x > 0.0)) return 0.0;
  if (x >= TWO52) return x; /* every double this large is already an integer */
  return (double)(int64_t)x;
}

double big_ceil(double x) {
  double f = big_floor(x);
  return f < x ? f + 1.0 : f;
}

double big_cbrt_floor(double x) {
  if (!(x >= 1.0)) return 0.0;
  if (x > BIG_CAP) x = BIG_CAP;
  /* start from a power of two close to the root, then Newton's iteration (+ - * / only) */
  double y = 1.0, c = 8.0;
  while (c <= x) { c *= 8.0; y *= 2.0; }
  for (int i = 0; i < 80; i++) {
    double ny = (2.0 * y + x / (y * y)) / 3.0;
    if (ny == y) break;
    y = ny;
  }
  if (y >= TWO52) return big_floor(y);
  y = big_floor(y);
  while (y > 0.0 && y * y * y > x) y -= 1.0;
  while ((y + 1.0) * (y + 1.0) * (y + 1.0) <= x) y += 1.0;
  return y;
}

void fmt_u32(char *out, uint32_t v) {
  char b[12];
  int n = 0;
  do { b[n++] = (char)('0' + v % 10); v /= 10; } while (v);
  for (int i = 0; i < n; i++) out[i] = b[n - 1 - i];
  out[n] = 0;
}

static char *put_u(char *o, uint32_t v) {
  fmt_u32(o, v);
  while (*o) o++;
  return o;
}

static const char *const SUFFIX[] = {"", "K", "M", "B", "T", "Qa", "Qi", "Sx", "Sp", "Oc", "No", "Dc"};
#define NSUFFIX ((int)(sizeof SUFFIX / sizeof SUFFIX[0]))

void fmt_big(char *out, double x) {
  x = big_floor(big_sane(x));
  if (x < 1000.0) { fmt_u32(out, (uint32_t)x); return; }
  if (x < 1000000.0) {
    uint32_t v = (uint32_t)x;
    char *o = put_u(out, v / 1000);
    *o++ = ',';
    uint32_t r = v % 1000;
    *o++ = (char)('0' + r / 100);
    *o++ = (char)('0' + r / 10 % 10);
    *o++ = (char)('0' + r % 10);
    *o = 0;
    return;
  }
  /* m in [1, 1000) and x = m * 1000^g; e10 counts the plain decimal exponent for e-notation */
  /* The divisions round: 1e33 / 1000^10 comes out a hair under 1000. A value within 1e-12 (relative) of the next
   * unit is shown in that unit, so 1e33 reads "1.00Dc", not "999No". */
  int g = 0;
  double m = x;
  while (m * (1.0 + 1e-12) >= 1000.0 && g < 120) { m /= 1000.0; g++; }
  if (m < 1.0) m = 1.0;
  if (g < NSUFFIX) {
    /* three significant digits, rounded down; the division above can leave m a hair under a power of ten */
    uint32_t d = (uint32_t)(m * 100.0 + 1e-7);
    if (d >= 100000) d = 99999;
    char *o;
    if (d < 1000) {        /* 1.23 */
      o = put_u(out, d / 100);
      *o++ = '.';
      *o++ = (char)('0' + d / 10 % 10);
      *o++ = (char)('0' + d % 10);
    } else if (d < 10000) { /* 12.3 */
      o = put_u(out, d / 100);
      *o++ = '.';
      *o++ = (char)('0' + d / 10 % 10);
    } else {               /* 123 */
      o = put_u(out, d / 100);
    }
    const char *s = SUFFIX[g];
    while (*s) *o++ = *s++;
    *o = 0;
    return;
  }
  /* e-notation: 1.23e36 */
  int e = 3 * g;
  while (m * (1.0 + 1e-12) >= 10.0) { m /= 10.0; e++; }
  if (m < 1.0) m = 1.0;
  uint32_t d = (uint32_t)(m * 100.0 + 1e-7);
  if (d > 999) d = 999;
  char *o = put_u(out, d / 100);
  *o++ = '.';
  *o++ = (char)('0' + d / 10 % 10);
  *o++ = (char)('0' + d % 10);
  *o++ = 'e';
  o = put_u(o, (uint32_t)e);
  *o = 0;
}

void fmt_rate(char *out, double x) {
  x = big_sane(x);
  if (x >= 100.0) { fmt_big(out, x); return; }
  uint32_t t = (uint32_t)(x * 10.0 + 1e-9); /* tenths, rounded down */
  char *o = put_u(out, t / 10);
  if (t % 10) {
    *o++ = '.';
    *o++ = (char)('0' + t % 10);
  }
  *o = 0;
}

void fmt_time(char *out, uint32_t s) {
  char *o = out;
  uint32_t d = s / 86400, h = s / 3600 % 24, m = s / 60 % 60, sec = s % 60;
  if (d) {
    o = put_u(o, d); *o++ = 'D'; *o++ = ' ';
    o = put_u(o, h); *o++ = 'H';
  } else if (h) {
    o = put_u(o, h); *o++ = 'H'; *o++ = ' ';
    *o++ = (char)('0' + m / 10); *o++ = (char)('0' + m % 10); *o++ = 'M';
  } else if (m) {
    o = put_u(o, m); *o++ = 'M'; *o++ = ' ';
    *o++ = (char)('0' + sec / 10); *o++ = (char)('0' + sec % 10); *o++ = 'S';
  } else {
    o = put_u(o, sec); *o++ = 'S';
  }
  *o = 0;
}
