/* NumCookie's rules: buildings, upgrades, achievements, golden cookies, prestige.
 *
 * Pure logic: no drawing, no keys, no platform calls. The game (game.c), the save code (save.c), the host unit tests
 * and the balance simulator all drive the same functions. Time is counted in ticks (ECON_HZ per second) and every
 * random number comes from Econ.rng, so a run is reproducible from its starting state. */
#ifndef ECON_H
#define ECON_H
#include <stdbool.h>
#include <stdint.h>
#include "num.h"

#define ECON_HZ 60
#define NB 12          /* building types */
#define NU 79          /* normal upgrades */
#define NA 43          /* achievements */
#define NH 10          /* heavenly (prestige) upgrades */
#define MAX_OWN 1000   /* per building type */
#define PRICE_GROWTH 1.15
#ifndef PRESTIGE_UNIT
#define PRESTIGE_UNIT 1e10 /* prestige level = floor(cbrt(cookies baked all time / PRESTIGE_UNIT)) */
#endif
#ifndef PRESTIGE_PCT
#define PRESTIGE_PCT 25.0 /* production bonus per prestige level, in percent */
#endif

/* ------------------------------------------------------------ definitions (data.c) */
typedef struct {
  const char *name;
  const char *desc;
  double cost;  /* price of the first one */
  double cps;   /* cookies per second of one, before upgrades */
} BuildingDef;

enum { /* upgrade effects */
  UE_BLD_MULT,    /* building `bld` x value */
  UE_CLICK_MULT,  /* manual click x value */
  UE_CLICK_CPS,   /* a click also earns value (fraction) of the cookies per second */
  UE_GLOBAL,      /* all production x value */
  UE_HANDS,       /* each Auto Cursor earns +value per non-cursor building owned */
  UE_HANDS_MULT,  /* the UE_HANDS bonus x value */
  UE_SYNERGY,     /* building `bld` +value (fraction) per building `src` owned */
  UE_GOLD_FREQ,   /* golden cookie waiting time x value */
  UE_GOLD_DUR,    /* golden effects last x value */
  UE_GOLD_LUCKY,  /* LUCKY reward x value */
  UE_DISCOUNT,    /* building prices x value */
  UE_PRESTIGE,    /* prestige bonus per level x value */
  UE_ACH_POWER,   /* bonus per achievement x value */
};
enum { /* unlock conditions */
  UC_OWN,         /* own `cbld` >= cval */
  UC_BAKED,       /* cookies baked this ascension >= cval */
  UC_CLICKS,      /* manual clicks this ascension >= cval */
  UC_GOLDEN,      /* golden cookies caught, all time >= cval */
  UC_ASCEND,      /* ascensions >= cval */
  UC_TOTAL_BLD,   /* buildings owned >= cval */
  UC_ACH,         /* achievements >= cval */
};
typedef struct {
  const char *name;
  const char *desc;
  uint8_t eff;
  int8_t bld, src;
  double value;
  uint8_t cond;
  int8_t cbld;
  double cval;
  double cost;
} UpgradeDef;

enum { /* achievement conditions */
  AC_BAKED_ALL, AC_CPS, AC_CLICKS_ALL, AC_BLD_TOTAL, AC_OWN, AC_EVERY_TYPE, AC_UPGRADES, AC_GOLDEN, AC_ASCEND,
  AC_BANK, AC_PLAYTIME, AC_FAST_MILLION, AC_HEAVEN, AC_CLICK_COOKIES
};
typedef struct {
  const char *name;
  const char *desc;
  uint8_t cond;
  int8_t bld;
  double value;
  bool secret; /* name and description hidden until unlocked */
} AchDef;

enum { /* heavenly upgrade effects */
  HE_CLICK, HE_GLOBAL, HE_STARTER, HE_GOLD_FREQ, HE_GOLD_DUR, HE_DISCOUNT, HE_LUCKY, HE_UPG_DISCOUNT
};
typedef struct {
  const char *name;
  const char *desc;
  uint8_t eff;
  double value;
  double cost; /* heavenly chips */
} HeavenDef;

extern const BuildingDef BLD[NB];
extern const UpgradeDef UPG[NU];
extern const AchDef ACH[NA];
extern const HeavenDef HEAVEN[NH];

/* ------------------------------------------------------------ golden cookies */
enum { EF_FRENZY, EF_STORM, EF_DISCOUNT, EF_SUGAR, NEFF, EF_LUCKY = NEFF };
#define GOLD_LIFE_TICKS (13 * ECON_HZ)          /* how long a golden cookie stays on screen */
#define GOLD_WAIT_MIN (90 * ECON_HZ)            /* waiting time before the next one, before upgrades */
#define GOLD_WAIT_MAX (210 * ECON_HZ)
#define GOLD_FIRST_MIN (45 * ECON_HZ)           /* the first one of an ascension comes sooner */
#define GOLD_FIRST_MAX (75 * ECON_HZ)
#define FRENZY_MULT 7.0
#define FRENZY_TICKS (30 * ECON_HZ)
#define STORM_MULT 20.0
#define STORM_TICKS (15 * ECON_HZ)
#define DISCOUNT_MULT 0.75
#define DISCOUNT_TICKS (30 * ECON_HZ)
#define SUGAR_MULT 3.0
#define SUGAR_TICKS (20 * ECON_HZ)
#define EFF_MAX_TICKS (FRENZY_TICKS * 2) /* longest effect with every duration bonus, for save validation */

/* ------------------------------------------------------------ state */
/* Everything below "saved" is in the save file (save.c); the rest is recomputed by econ_refresh(). */
typedef struct {
  /* saved */
  double bank;            /* cookies in the bank */
  double baked_run;       /* cookies baked this ascension */
  double baked_all;       /* cookies baked, all ascensions */
  double baked_click;     /* cookies from clicks, all time */
  double prestige;        /* prestige level (heavenly chips earned in total); an integer */
  double chips_spent;     /* heavenly chips spent on heavenly upgrades */
  uint32_t clicks_run, clicks_all;
  uint32_t golden_all;
  uint32_t ascensions;
  uint32_t ticks_run, ticks_all; /* play time in ticks (saturating) */
  uint16_t owned[NB];
  uint8_t upg[(NU + 7) / 8];     /* bought normal upgrades (bitset) */
  uint8_t ach[(NA + 7) / 8];     /* unlocked achievements (bitset) */
  uint16_t heaven;               /* bought heavenly upgrades (bitset) */
  uint32_t rng;                  /* golden cookie random numbers (xorshift32, never 0) */
  uint32_t gold_wait;            /* ticks until the next golden cookie appears */
  uint32_t gold_life;            /* ticks the visible golden cookie stays (0 = none on screen) */
  uint8_t gold_x, gold_y;        /* where it is, in the cookie panel (game.c scales these) */
  uint32_t eff[NEFF];            /* ticks left per golden effect */
  uint8_t buy_mode;              /* shop setting kept with the save: 0 = x1, 1 = x10, 2 = max */
  uint8_t flags;                 /* reserved settings bits (0 in version 1) */

  /* derived (econ_refresh) */
  double cps_base;   /* cookies per second without golden effects */
  double cps;        /* with golden effects */
  double click;      /* cookies per manual click */
  double bld_cps[NB];/* cookies per second of ONE building of each type, with every bonus except golden effects */
  double price_mult; /* building price factor */
  int n_upg, n_ach, n_bld;
} Econ;

/* ------------------------------------------------------------ rules */
void econ_new(Econ *e, uint32_t seed);   /* a fresh game: everything zero */
void econ_refresh(Econ *e);              /* recompute the derived fields; call after any change of state */
void econ_advance(Econ *e, uint32_t ticks); /* production, play time, golden timers and effects */
double econ_click(Econ *e);              /* one manual click: returns the cookies earned */

static inline bool bit_get(const uint8_t *b, int i) { return (b[i >> 3] >> (i & 7)) & 1; }
static inline void bit_set(uint8_t *b, int i) { b[i >> 3] |= (uint8_t)(1u << (i & 7)); }
static inline bool econ_has_upg(const Econ *e, int u) { return bit_get(e->upg, u); }
static inline bool econ_has_ach(const Econ *e, int a) { return bit_get(e->ach, a); }
static inline bool econ_has_heaven(const Econ *e, int h) { return (e->heaven >> h) & 1; }

/* Buildings. Prices use the same formula for display, the affordability check and the payment. */
double econ_bld_price(const Econ *e, int b, int k);  /* price of the next k of building b (k >= 1) */
int econ_bld_max_affordable(const Econ *e, int b);   /* 0 .. MAX_OWN - owned */
bool econ_bld_visible(const Econ *e, int b);         /* shown in the shop (owned, or the previous type is owned) */
int econ_buy_bld(Econ *e, int b, int want);          /* want = 1, 10 or -1 (max); returns how many were bought */

/* Upgrades. */
bool econ_upg_unlocked(const Econ *e, int u);        /* condition met (bought or not) */
double econ_upg_price(const Econ *e, int u);
bool econ_buy_upg(Econ *e, int u);
int econ_upg_store(const Econ *e, uint8_t *out);     /* unlocked and not bought, cheapest first; returns the count */

/* Achievements: newly unlocked ones are set and written to `out` (up to `max`); returns how many. */
int econ_check_ach(Econ *e, uint8_t *out, int max);

/* Golden cookies: econ_gold_catch() applies a random effect to the visible cookie and returns it (EF_*), or -1. */
int econ_gold_catch(Econ *e, double *lucky_gain);
uint32_t econ_eff_total(const Econ *e, int ef); /* full duration of an effect with the bonuses, for the bars */

/* Prestige. */
double econ_prestige_after(const Econ *e);  /* level reached if ascending now */
double econ_ascend_gain(const Econ *e);     /* heavenly chips earned by ascending now */
bool econ_can_ascend(const Econ *e);
void econ_ascend(Econ *e);
double econ_chips(const Econ *e);           /* heavenly chips available to spend */
bool econ_buy_heaven(Econ *e, int h);
double econ_prestige_bonus(const Econ *e);  /* production factor from prestige, e.g. 1.25 */

/* Checks the invariants the game relies on (tests and save validation). */
bool econ_valid(const Econ *e);
#endif
