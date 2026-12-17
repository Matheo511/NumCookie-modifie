/* NumCookie's rules (econ.h). Deterministic: + - * / on doubles, integer ticks, Econ.rng for chance. */
#include "econ.h"
#include <string.h>

static uint32_t erand(Econ *e) {
  uint32_t x = e->rng ? e->rng : 0x9E3779B9u;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  e->rng = x;
  return x;
}
static uint32_t erange(Econ *e, uint32_t lo, uint32_t hi) { return hi <= lo ? lo : lo + erand(e) % (hi - lo + 1); }
static uint32_t sat_add(uint32_t a, uint32_t b) { return a > 0xFFFFFFFFu - b ? 0xFFFFFFFFu : a + b; }

/* ------------------------------------------------------------ modifiers */
static double gold_wait_factor(const Econ *e) {
  double f = 1.0;
  for (int u = 0; u < NU; u++)
    if (UPG[u].eff == UE_GOLD_FREQ && econ_has_upg(e, u)) f *= UPG[u].value;
  for (int h = 0; h < NH; h++)
    if (HEAVEN[h].eff == HE_GOLD_FREQ && econ_has_heaven(e, h)) f *= HEAVEN[h].value;
  return f;
}
static double gold_dur_factor(const Econ *e) {
  double f = 1.0;
  for (int u = 0; u < NU; u++)
    if (UPG[u].eff == UE_GOLD_DUR && econ_has_upg(e, u)) f *= UPG[u].value;
  for (int h = 0; h < NH; h++)
    if (HEAVEN[h].eff == HE_GOLD_DUR && econ_has_heaven(e, h)) f *= HEAVEN[h].value;
  return f;
}
static double lucky_factor(const Econ *e) {
  double f = 1.0;
  for (int u = 0; u < NU; u++)
    if (UPG[u].eff == UE_GOLD_LUCKY && econ_has_upg(e, u)) f *= UPG[u].value;
  for (int h = 0; h < NH; h++)
    if (HEAVEN[h].eff == HE_LUCKY && econ_has_heaven(e, h)) f *= HEAVEN[h].value;
  return f;
}
static double prestige_power(const Econ *e) {
  double f = 1.0;
  for (int u = 0; u < NU; u++)
    if (UPG[u].eff == UE_PRESTIGE && econ_has_upg(e, u)) f *= UPG[u].value;
  return f;
}

static void new_gold_wait(Econ *e, bool first) {
  double f = gold_wait_factor(e);
  uint32_t lo = first ? GOLD_FIRST_MIN : GOLD_WAIT_MIN, hi = first ? GOLD_FIRST_MAX : GOLD_WAIT_MAX;
  e->gold_wait = erange(e, (uint32_t)((double)lo * f), (uint32_t)((double)hi * f));
  if (!e->gold_wait) e->gold_wait = 1;
  e->gold_life = 0;
}

/* ------------------------------------------------------------ state */
void econ_new(Econ *e, uint32_t seed) {
  memset(e, 0, sizeof *e);

  e->bank = 100000000000000000000000000.0;
  e->baked_run = 100000000000000000000000000.0;
  e->baked_all = 100000000000000000000000000.0;

  e->rng = seed ? seed : 0x9E3779B9u;
  new_gold_wait(e, true);
  econ_refresh(e);
}

double econ_prestige_bonus(const Econ *e) { return big_sane(1.0 + PRESTIGE_PCT / 100.0 * e->prestige * prestige_power(e)); }

void econ_refresh(Econ *e) {
  double bm[NB];
  for (int b = 0; b < NB; b++) bm[b] = 1.0;
  double click_mult = 1.0, click_cps = 0.0, global = 1.0, hands = 0.0, hands_mult = 1.0, ach_pow = 1.0, disc = 1.0;
  int n_bld = 0;
  for (int b = 0; b < NB; b++) n_bld += e->owned[b];
  int nu = 0;
  for (int u = 0; u < NU; u++) {
    if (!econ_has_upg(e, u)) continue;
    nu++;
    const UpgradeDef *d = &UPG[u];
    switch (d->eff) {
      case UE_BLD_MULT: bm[d->bld] *= d->value; break;
      case UE_CLICK_MULT: click_mult *= d->value; break;
      case UE_CLICK_CPS: click_cps += d->value; break;
      case UE_GLOBAL: global *= d->value; break;
      case UE_HANDS: hands += d->value; break;
      case UE_HANDS_MULT: hands_mult *= d->value; break;
      case UE_SYNERGY: bm[d->bld] *= 1.0 + d->value * (double)e->owned[d->src]; break;
      case UE_DISCOUNT: disc *= d->value; break;
      case UE_ACH_POWER: ach_pow *= d->value; break;
      default: break; /* golden and prestige factors are read where they are used */
    }
  }
  for (int h = 0; h < NH; h++) {
    if (!econ_has_heaven(e, h)) continue;
    switch (HEAVEN[h].eff) {
      case HE_CLICK: click_mult *= HEAVEN[h].value; break;
      case HE_GLOBAL: global *= HEAVEN[h].value; break;
      case HE_DISCOUNT: disc *= HEAVEN[h].value; break;
      default: break;
    }
  }
  int na = 0;
  for (int a = 0; a < NA; a++) na += econ_has_ach(e, a);
  double mult = global * econ_prestige_bonus(e) * (1.0 + 0.01 * (double)na * ach_pow);
  double raw = 0.0;
  for (int b = 0; b < NB; b++) {
    double per = BLD[b].cps;
    if (b == 0) per += hands * hands_mult * (double)(n_bld - e->owned[0]);
    e->bld_cps[b] = big_sane(per * bm[b] * mult);
    raw += (double)e->owned[b] * e->bld_cps[b];
  }
  e->cps_base = big_sane(raw);
  double boost = 1.0;
  if (e->eff[EF_FRENZY]) boost *= FRENZY_MULT;
  if (e->eff[EF_SUGAR]) boost *= SUGAR_MULT;
  e->cps = big_sane(e->cps_base * boost);
  double click = click_mult + e->cps_base * click_cps;
  if (e->eff[EF_STORM]) click *= STORM_MULT;
  if (e->eff[EF_SUGAR]) click *= SUGAR_MULT;
  e->click = big_sane(click);
  e->price_mult = disc * (e->eff[EF_DISCOUNT] ? DISCOUNT_MULT : 1.0);
  e->n_upg = nu;
  e->n_ach = na;
  e->n_bld = n_bld;
}

static void add_baked(Econ *e, double g) {
  g = big_sane(g);
  e->bank = big_sane(e->bank + g);
  e->baked_run = big_sane(e->baked_run + g);
  e->baked_all = big_sane(e->baked_all + g);
}

static void gold_spawn(Econ *e) {
  e->gold_life = GOLD_LIFE_TICKS;
  e->gold_x = (uint8_t)erange(e, 0, 100);
  e->gold_y = (uint8_t)erange(e, 0, 100);
}

void econ_advance(Econ *e, uint32_t ticks) {
  while (ticks) {
    if (!e->gold_life && !e->gold_wait) gold_spawn(e);
    uint32_t step = ticks;
    uint32_t g = e->gold_life ? e->gold_life : e->gold_wait;
    if (g < step) step = g;
    for (int i = 0; i < NEFF; i++)
      if (e->eff[i] && e->eff[i] < step) step = e->eff[i];
    add_baked(e, e->cps * (double)step / (double)ECON_HZ);
    e->ticks_run = sat_add(e->ticks_run, step);
    e->ticks_all = sat_add(e->ticks_all, step);
    bool changed = false;
    for (int i = 0; i < NEFF; i++) {
      if (!e->eff[i]) continue;
      e->eff[i] -= step;
      if (!e->eff[i]) changed = true;
    }
    if (e->gold_life) {
      e->gold_life -= step;
      if (!e->gold_life) new_gold_wait(e, false); /* missed */
    } else {
      e->gold_wait -= step;
      if (!e->gold_wait) gold_spawn(e); /* a golden cookie appears */
    }
    if (changed) econ_refresh(e);
    ticks -= step;
  }
}

double econ_click(Econ *e) {
  double g = e->click;
  add_baked(e, g);
  e->baked_click = big_sane(e->baked_click + g);
  e->clicks_run = sat_add(e->clicks_run, 1);
  e->clicks_all = sat_add(e->clicks_all, 1);
  return g;
}

/* ------------------------------------------------------------ buildings */
double econ_bld_price(const Econ *e, int b, int k) {
  if (k < 1) k = 1;
  double first = BLD[b].cost * big_powi(PRICE_GROWTH, e->owned[b]) * e->price_mult;
  double sum = k == 1 ? first : first * (big_powi(PRICE_GROWTH, k) - 1.0) / (PRICE_GROWTH - 1.0);
  return big_ceil(big_sane(sum));
}

static bool affordable(const Econ *e, double price) { return price < BIG_CAP && price <= e->bank; }

int econ_bld_max_affordable(const Econ *e, int b) {
  int lo = 0, hi = MAX_OWN - e->owned[b]; /* invariant: lo is affordable (0 always is) */
  if (hi <= 0) return 0;
  if (!affordable(e, econ_bld_price(e, b, 1))) return 0;
  while (lo < hi) {
    int mid = lo + (hi - lo + 1) / 2;
    if (affordable(e, econ_bld_price(e, b, mid))) lo = mid;
    else hi = mid - 1;
  }
  return lo;
}

bool econ_bld_visible(const Econ *e, int b) { return b == 0 || e->owned[b] || e->owned[b - 1]; }

int econ_buy_bld(Econ *e, int b, int want) {
  if (b < 0 || b >= NB || !econ_bld_visible(e, b)) return 0;
  int k = want < 0 ? econ_bld_max_affordable(e, b) : want;
  if (k < 1 || e->owned[b] + k > MAX_OWN) return 0;
  double p = econ_bld_price(e, b, k);
  if (!affordable(e, p)) return 0;
  e->bank = big_sane(e->bank - p);
  e->owned[b] = (uint16_t)(e->owned[b] + k);
  econ_refresh(e);
  return k;
}

/* ------------------------------------------------------------ upgrades */
bool econ_upg_unlocked(const Econ *e, int u) {
  const UpgradeDef *d = &UPG[u];
  switch (d->cond) {
    case UC_OWN: return e->owned[d->cbld] >= d->cval;
    case UC_BAKED: return e->baked_run >= d->cval;
    case UC_CLICKS: return e->clicks_run >= d->cval;
    case UC_GOLDEN: return e->golden_all >= d->cval;
    case UC_ASCEND: return e->ascensions >= d->cval;
    case UC_TOTAL_BLD: return e->n_bld >= d->cval;
    case UC_ACH: return e->n_ach >= d->cval;
  }
  return false;
}

double econ_upg_price(const Econ *e, int u) {
  const UpgradeDef *d = &UPG[u];
  double p = d->cost < 0 ? -d->cost * BLD[d->bld].cost : d->cost;
  for (int h = 0; h < NH; h++)
    if (HEAVEN[h].eff == HE_UPG_DISCOUNT && econ_has_heaven(e, h)) p *= HEAVEN[h].value;
  return big_ceil(big_sane(p));
}

bool econ_buy_upg(Econ *e, int u) {
  if (u < 0 || u >= NU || econ_has_upg(e, u) || !econ_upg_unlocked(e, u)) return false;
  double p = econ_upg_price(e, u);
  if (!affordable(e, p)) return false;
  e->bank = big_sane(e->bank - p);
  bit_set(e->upg, u);
  econ_refresh(e);
  return true;
}

int econ_upg_store(const Econ *e, uint8_t *out) {
  int n = 0;
  double price[NU];
  for (int u = 0; u < NU; u++) {
    if (econ_has_upg(e, u) || !econ_upg_unlocked(e, u)) continue;
    double p = econ_upg_price(e, u);
    int i = n++;
    while (i > 0 && price[i - 1] > p) { /* insertion sort, cheapest first; ties keep table order */
      price[i] = price[i - 1];
      out[i] = out[i - 1];
      i--;
    }
    price[i] = p;
    out[i] = (uint8_t)u;
  }
  return n;
}

/* ------------------------------------------------------------ achievements */
static bool ach_met(const Econ *e, const AchDef *d) {
  switch (d->cond) {
    case AC_BAKED_ALL: return e->baked_all >= d->value;
    case AC_CPS: return e->cps_base >= d->value;
    case AC_CLICKS_ALL: return e->clicks_all >= d->value;
    case AC_BLD_TOTAL: return e->n_bld >= d->value;
    case AC_OWN: return e->owned[d->bld] >= d->value;
    case AC_EVERY_TYPE:
      for (int b = 0; b < NB; b++)
        if (!e->owned[b]) return false;
      return true;
    case AC_UPGRADES: return e->n_upg >= d->value;
    case AC_GOLDEN: return e->golden_all >= d->value;
    case AC_ASCEND: return e->ascensions >= d->value;
    case AC_BANK: return e->bank >= d->value;
    case AC_PLAYTIME: return e->ticks_all / ECON_HZ >= d->value;
    case AC_FAST_MILLION: return e->baked_run >= 1e6 && e->ticks_run <= d->value * ECON_HZ;
    case AC_HEAVEN: return e->heaven != 0;
    case AC_CLICK_COOKIES: return e->baked_click >= d->value;
  }
  return false;
}

int econ_check_ach(Econ *e, uint8_t *out, int max) {
  int n = 0;
  for (int a = 0; a < NA; a++) {
    if (econ_has_ach(e, a) || !ach_met(e, &ACH[a])) continue;
    bit_set(e->ach, a);
    if (n < max) out[n] = (uint8_t)a;
    n++;
  }
  if (n) econ_refresh(e);
  return n < max ? n : max;
}

/* ------------------------------------------------------------ golden cookies */
uint32_t econ_eff_total(const Econ *e, int ef) {
  static const uint32_t base[NEFF] = {FRENZY_TICKS, STORM_TICKS, DISCOUNT_TICKS, SUGAR_TICKS};
  return (uint32_t)((double)base[ef] * gold_dur_factor(e));
}

int econ_gold_catch(Econ *e, double *lucky_gain) {
  if (lucky_gain) *lucky_gain = 0;
  if (!e->gold_life) return -1;
  new_gold_wait(e, false);
  e->golden_all = sat_add(e->golden_all, 1);
  uint32_t roll = erand(e) % 100;
  int ef = roll < 38 ? EF_LUCKY : roll < 72 ? EF_FRENZY : roll < 82 ? EF_STORM : roll < 92 ? EF_DISCOUNT : EF_SUGAR;
  if (ef == EF_LUCKY) {
    double g = (big_min(e->bank * 0.15, e->cps_base * 900.0) + 13.0) * lucky_factor(e);
    add_baked(e, g);
    if (lucky_gain) *lucky_gain = big_sane(g);
  } else {
    e->eff[ef] = econ_eff_total(e, ef); /* the same effect again restarts its timer: it never multiplies itself */
  }
  econ_refresh(e);
  return ef;
}

/* ------------------------------------------------------------ prestige */
double econ_prestige_after(const Econ *e) {
  double lvl = big_cbrt_floor(e->baked_all / PRESTIGE_UNIT);
  return lvl > e->prestige ? lvl : e->prestige;
}
double econ_ascend_gain(const Econ *e) { return econ_prestige_after(e) - e->prestige; }
bool econ_can_ascend(const Econ *e) { return econ_ascend_gain(e) >= 1.0; }
double econ_chips(const Econ *e) { return big_sane(e->prestige - e->chips_spent); }

void econ_ascend(Econ *e) {
  if (!econ_can_ascend(e)) return;
  e->prestige = econ_prestige_after(e);
  e->ascensions = sat_add(e->ascensions, 1);
  e->bank = e->baked_run = 0;
  e->clicks_run = e->ticks_run = 0;
  memset(e->owned, 0, sizeof e->owned);
  memset(e->upg, 0, sizeof e->upg);
  memset(e->eff, 0, sizeof e->eff);
  for (int h = 0; h < NH; h++)
    if (HEAVEN[h].eff == HE_STARTER && econ_has_heaven(e, h)) {
      e->owned[0] = 10;
      e->owned[1] = 5;
    }
  new_gold_wait(e, true);
  econ_refresh(e);
}

bool econ_buy_heaven(Econ *e, int h) {
  if (h < 0 || h >= NH || econ_has_heaven(e, h) || econ_chips(e) < HEAVEN[h].cost) return false;
  e->chips_spent += HEAVEN[h].cost;
  e->heaven |= (uint16_t)(1u << h);
  econ_refresh(e);
  return true;
}

/* ------------------------------------------------------------ invariants */
static bool sane(double x) { return x >= 0.0 && x <= BIG_CAP; }
static bool le_tol(double a, double b) { return a <= b * (1.0 + 1e-9) + 1.0; } /* a <= b up to rounding */

bool econ_valid(const Econ *e) {
  if (!sane(e->bank) || !sane(e->baked_run) || !sane(e->baked_all) || !sane(e->baked_click)) return false;
  if (!sane(e->prestige) || !sane(e->chips_spent) || big_floor(e->prestige) != e->prestige) return false;
  if (!le_tol(e->bank, e->baked_run) || !le_tol(e->baked_run, e->baked_all) || !le_tol(e->baked_click, e->baked_all))
    return false;
  double spent = 0.0;
  for (int h = 0; h < NH; h++)
    if (econ_has_heaven(e, h)) spent += HEAVEN[h].cost;
  if (e->heaven >> NH || spent != e->chips_spent || e->chips_spent > e->prestige) return false;
  if (!e->ascensions && e->prestige != 0.0) return false;
  if (e->clicks_run > e->clicks_all || e->ticks_run > e->ticks_all) return false;
  for (int b = 0; b < NB; b++)
    if (e->owned[b] > MAX_OWN) return false;
  for (int u = NU; u < (int)sizeof e->upg * 8; u++)
    if (bit_get(e->upg, u)) return false;
  for (int a = NA; a < (int)sizeof e->ach * 8; a++)
    if (bit_get(e->ach, a)) return false;
  if (!e->rng || e->gold_life > GOLD_LIFE_TICKS || e->gold_wait > GOLD_WAIT_MAX) return false;
  if (!e->gold_life && !e->gold_wait) return false;
  if (e->gold_x > 100 || e->gold_y > 100) return false;
  for (int i = 0; i < NEFF; i++)
    if (e->eff[i] > EFF_MAX_TICKS) return false;
  if (e->buy_mode > 2 || e->flags) return false;
  return true;
}
