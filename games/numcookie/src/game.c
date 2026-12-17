/* NumCookie: screens, keys, saving schedule and drawing. The rules live in econ.c, the save format in save.c.
 *
 * Screen flow: title (CONTINUE / NEW GAME / CONTROLS / QUIT) -> bakery (the main screen) <-> menu -> achievements,
 * prestige (-> ascend confirmation -> ascended), statistics, controls. Home quits from anywhere, after saving.
 *
 * Drawing never formats numbers: app_prepare() builds every string once per frame into `U`, and the strip functions
 * only draw them (a number is formatted once, not once per strip). */
#include "game.h"
#include "platform.h"
#include "econ.h"
#include "save.h"

enum { GS_TITLE, GS_PLAY, GS_MENU, GS_ACH, GS_PRESTIGE, GS_ASCEND, GS_ASCENDED, GS_STATS, GS_HELP, GS_NEWGAME };

#define AUTOSAVE_TICKS (30 * TICK_HZ) /* a save at least every 30 s of play */
#define SOON_TICKS (2 * TICK_HZ)      /* after a purchase or an unlock: within 2 s, several events coalesce */
#define ROWS 7                        /* shop rows on screen */
#define ROW_H 22
#define LIST_Y 17
#define ACH_COLS 9

static Econ E;
static SaveState SV;
static int gs, ret_gs;                /* ret_gs: where BACK goes from achievements / stats / controls */
static uint32_t prev_keys, held_ticks, t_state, frame_t;
static bool in_game;                  /* a bakery is running (continued or new) */
static bool have_save;                /* the title can CONTINUE */
static int tab, sel[2], top[2];
static int menu_sel, ach_sel, pres_sel, title_sel, confirm_sel, confirm_step;
static uint8_t store[NU];
static int nstore, nstore_seen;
static int press_t, saved_flash, flash_t, flash_row, msg_t;
static bool flash_ok;
static char msg[40];                   /* short footer message (not enough cookies...) */
static uint32_t save_timer;
static double ascend_gain;
static uint32_t ui_rng = 0x2545F491u;

typedef struct { char s[44]; uint8_t col; } Toast;
static Toast toasts[8];
static int ntoast, toast_t;
typedef struct { int x, y, t; char s[12]; } Part;
static Part parts[8];

static uint32_t urand(void) {
  ui_rng ^= ui_rng << 13;
  ui_rng ^= ui_rng >> 17;
  ui_rng ^= ui_rng << 5;
  return ui_rng;
}

/* ------------------------------------------------------------ text */
typedef struct { char *p, *end; } Tx;
static void tx_init(Tx *t, char *buf, int cap) { t->p = buf; t->end = buf + cap - 1; *buf = 0; }
static void tx_s(Tx *t, const char *s) {
  while (*s && t->p < t->end) *t->p++ = *s++;
  *t->p = 0;
}
static void tx_big(Tx *t, double x) { char b[16]; fmt_big(b, x); tx_s(t, b); }
static void tx_rate(Tx *t, double x) { char b[16]; fmt_rate(b, x); tx_s(t, b); }
static void tx_u(Tx *t, uint32_t v) { char b[12]; fmt_u32(b, v); tx_s(t, b); }
static void tx_pct(Tx *t, double factor) { /* 1.05 -> "5%", 0.85 -> "15%" */
  double d = factor >= 1.0 ? factor - 1.0 : 1.0 - factor;
  tx_u(t, (uint32_t)(d * 100.0 + 0.5));
  tx_s(t, "%");
}
static void tx_mult(Tx *t, double v) { /* 2 -> "X2", 1.5 -> "X1.5" */
  uint32_t tenths = (uint32_t)(v * 10.0 + 0.5);
  tx_s(t, "X");
  tx_u(t, tenths / 10);
  if (tenths % 10) { char d[3] = {'.', (char)('0' + tenths % 10), 0}; tx_s(t, d); }
}

/* Splits `s` into lines of at most `w` characters at spaces; returns the number of lines. */
static int wrap(const char *s, char out[][34], int max_lines, int w) {
  int n = 0;
  while (*s && n < max_lines) {
    while (*s == ' ') s++;
    int len = 0, cut = -1;
    while (s[len] && len < w) {
      if (s[len] == ' ') cut = len;
      len++;
    }
    if (s[len] && cut > 0) len = cut;
    for (int i = 0; i < len; i++) out[n][i] = s[i];
    out[n][len] = 0;
    n++;
    s += len;
  }
  return n;
}

static void toast_at(const char *s, uint8_t col, bool front) {
  if (ntoast == 8) { /* full: drop the last one waiting (front) or the next one waiting, never the one on screen */
    if (!front)
      for (int i = 2; i < 8; i++) toasts[i - 1] = toasts[i];
    ntoast--;
  }
  int at = front ? 0 : ntoast;
  for (int i = ntoast; i > at; i--) toasts[i] = toasts[i - 1];
  ntoast++;
  Tx t;
  tx_init(&t, toasts[at].s, sizeof toasts[0].s);
  tx_s(&t, s);
  toasts[at].col = col;
  if (at == 0) toast_t = 0;
}
static void toast(const char *s, uint8_t col) { toast_at(s, col, false); }

static void say(const char *s) {
  Tx t;
  tx_init(&t, msg, sizeof msg);
  tx_s(&t, s);
  msg_t = 75;
}

/* ------------------------------------------------------------ saving */
static void do_save(void) {
  if (SV.result == SAVE_NO_STORAGE || SV.blocked) return;
  if (save_write(&E, &SV)) {
    saved_flash = 45;
  } else {
    saved_flash = 0;
    toast("SAVE FAILED - STORAGE FULL?", C_RED);
  }
  save_timer = AUTOSAVE_TICKS;
}
static void save_soon(void) {
  if (save_timer > SOON_TICKS) save_timer = SOON_TICKS;
}

/* ------------------------------------------------------------ descriptions */
static int upg_icon(int u) {
  switch (UPG[u].eff) {
    case UE_BLD_MULT: return SPR_BLD0 + UPG[u].bld;
    case UE_CLICK_MULT: case UE_CLICK_CPS: return SPR_UP_CLICK;
    case UE_GLOBAL: return SPR_UP_FLAVOR;
    case UE_HANDS: case UE_HANDS_MULT: return SPR_UP_HANDS;
    case UE_SYNERGY: return SPR_UP_SYNERGY;
    case UE_GOLD_FREQ: case UE_GOLD_DUR: case UE_GOLD_LUCKY: return SPR_UP_GOLD;
    case UE_DISCOUNT: return SPR_UP_TAG;
    case UE_PRESTIGE: return SPR_UP_HALO;
    default: return SPR_TROPHY;
  }
}

/* The effect in words, from the numbers themselves. */
static void upg_desc(int u, char *out, int cap) {
  const UpgradeDef *d = &UPG[u];
  Tx t;
  tx_init(&t, out, cap);
  switch (d->eff) {
    case UE_BLD_MULT: tx_s(&t, BLD[d->bld].name); tx_s(&t, " production "); tx_mult(&t, d->value); break;
    case UE_CLICK_MULT: tx_s(&t, "Clicking power "); tx_mult(&t, d->value); break;
    case UE_CLICK_CPS: tx_s(&t, "Each click also earns "); tx_pct(&t, 1.0 + d->value); tx_s(&t, " of your cookies/s"); break;
    case UE_GLOBAL: tx_s(&t, "All production +"); tx_pct(&t, d->value); break;
    case UE_HANDS: tx_s(&t, "Auto Cursors +"); tx_rate(&t, d->value); tx_s(&t, "/s per other building owned"); break;
    case UE_HANDS_MULT: tx_s(&t, "The Many Hands bonus "); tx_mult(&t, d->value); break;
    case UE_SYNERGY:
      tx_s(&t, BLD[d->bld].name); tx_s(&t, " +"); tx_pct(&t, 1.0 + d->value); tx_s(&t, " per ");
      tx_s(&t, BLD[d->src].name); tx_s(&t, " owned");
      break;
    case UE_GOLD_FREQ: tx_s(&t, "Golden cookies come "); tx_pct(&t, d->value); tx_s(&t, " sooner"); break;
    case UE_GOLD_DUR: tx_s(&t, "Golden effects last "); tx_pct(&t, d->value); tx_s(&t, " longer"); break;
    case UE_GOLD_LUCKY: tx_s(&t, "LUCKY rewards "); tx_mult(&t, d->value); break;
    case UE_DISCOUNT: tx_s(&t, "Buildings cost "); tx_pct(&t, d->value); tx_s(&t, " less"); break;
    case UE_PRESTIGE: tx_s(&t, "Prestige bonus "); tx_mult(&t, d->value); break;
    case UE_ACH_POWER: tx_s(&t, "Achievement bonus "); tx_mult(&t, d->value); break;
  }
}

static const char *const EFF_NAME[NEFF] = {"FRENZY X7", "CLICK STORM X20", "DISCOUNT -25%", "SUGAR RUSH X3"};
static const uint8_t EFF_COL[NEFF] = {C_ORANGE, C_CYAN, C_GREEN, C_PINK};

/* ------------------------------------------------------------ state changes */
static void set_state(int s) {
  gs = s;
  t_state = 0;
}

static void refresh_store(void) {
  nstore = econ_upg_store(&E, store);
  if (nstore > nstore_seen) toast("NEW UPGRADE AVAILABLE!", C_GOLD);
  nstore_seen = nstore;
  if (sel[1] >= nstore) sel[1] = nstore ? nstore - 1 : 0;
}

static void check_unlocks(void) {
  uint8_t got[8];
  int n = econ_check_ach(&E, got, 8);
  for (int i = 0; i < n; i++) {
    char s[44];
    Tx t;
    tx_init(&t, s, sizeof s);
    tx_s(&t, "ACHIEVEMENT: ");
    tx_s(&t, ACH[got[i]].name);
    toast(s, C_GOLD);
  }
  if (n) save_soon();
  refresh_store();
}

static int visible_buildings(void) {
  int n = 1;
  for (int b = 0; b < NB; b++)
    if (econ_bld_visible(&E, b)) n = b + 1;
  return n;
}
static int list_len(int which) {
  if (which == 1) return nstore;
  int n = visible_buildings();
  return n < NB ? n + 1 : NB; /* plus one undiscovered "???" row */
}

static void reset_view(void) {
  tab = 0;
  sel[0] = sel[1] = top[0] = top[1] = 0;
  ntoast = 0;
  for (int i = 0; i < 8; i++) parts[i].t = 0;
  nstore_seen = econ_upg_store(&E, store);
  nstore = nstore_seen;
}

static void start_new_game(void) {
  econ_new(&E, platform_seed());
  if (SV.blocked || SV.result == SAVE_DAMAGED || SV.result == SAVE_NEWER) save_unblock(&SV);
  in_game = have_save = true;
  reset_view();
  do_save(); /* both records at once: a fresh game starts with its backup */
  do_save();
  set_state(GS_PLAY);
}

static void continue_game(void) {
  in_game = true;
  reset_view();
  if (SV.result == SAVE_RECOVERED) do_save(); /* rewrite the damaged record now */
  save_timer = AUTOSAVE_TICKS;
  set_state(GS_PLAY);
}

void app_init(void) {
  prev_keys = ~0u; /* keys held at launch are not presses */
  gs = GS_TITLE;
  in_game = false;
  ntoast = 0;
  econ_new(&E, platform_seed());
  memset(&SV, 0, sizeof SV);
  int r = save_load(&E, &SV);
  have_save = r == SAVE_LOADED || r == SAVE_RECOVERED;

  /* One-time recovery profile for the player's previous progress. */
  if (r == SAVE_NONE) {
    E.prestige = 4.0;
    E.ascensions = 1;
    econ_buy_heaven(&E, 0); /* Angel Fingers: 1 chip */
    econ_buy_heaven(&E, 1); /* Heavenly Dough: 3 chips */
    if (save_write(&E, &SV)) have_save = true;
  }
  title_sel = 0;
  save_timer = AUTOSAVE_TICKS;
  set_state(GS_TITLE);
}

/* ------------------------------------------------------------ the bakery */
static void click_cookie(void) {
  double g = econ_click(&E);
  press_t = 5;
  for (int i = 0; i < 8; i++) {
    if (parts[i].t) continue;
    Part *p = &parts[i];
    p->t = 45;
    p->x = 30 + (int)(urand() % 50);
    p->y = 88 + (int)(urand() % 20);
    Tx t;
    tx_init(&t, p->s, sizeof p->s);
    tx_s(&t, "+");
    tx_rate(&t, g);
    break;
  }
}

static void catch_golden(void) {
  double lucky = 0;
  int ef = econ_gold_catch(&E, &lucky);
  if (ef < 0) return;
  char s[44];
  Tx t;
  tx_init(&t, s, sizeof s);
  if (ef == EF_LUCKY) {
    tx_s(&t, "LUCKY! +");
    tx_big(&t, lucky);
    tx_s(&t, " COOKIES");
  } else {
    tx_s(&t, EFF_NAME[ef]);
    tx_s(&t, " FOR ");
    tx_u(&t, (econ_eff_total(&E, ef) + ECON_HZ - 1) / ECON_HZ);
    tx_s(&t, "S!");
  }
  toast_at(s, C_GOLD, true);
  check_unlocks();
  save_soon();
}

static void buy_selected(void) {
  if (tab == 0) {
    int b = sel[0];
    if (!econ_bld_visible(&E, b)) { say("NOT DISCOVERED YET"); flash_ok = false; flash_t = 12; flash_row = b; return; }
    int want = E.buy_mode == 0 ? 1 : E.buy_mode == 1 ? 10 : -1;
    int got = econ_buy_bld(&E, b, want);
    flash_row = b;
    flash_t = 12;
    flash_ok = got > 0;
    if (got > 0) {
      check_unlocks();
      save_soon();
    } else {
      say(E.owned[b] + (want < 0 ? 1 : want) > MAX_OWN ? "LIMIT: 1000 OF EACH" : "NOT ENOUGH COOKIES");
    }
  } else {
    if (!nstore) return;
    int u = store[sel[1]];
    flash_row = sel[1];
    flash_t = 12;
    flash_ok = econ_buy_upg(&E, u);
    if (flash_ok) {
      char s[44];
      Tx t;
      tx_init(&t, s, sizeof s);
      tx_s(&t, "UPGRADE: ");
      tx_s(&t, UPG[u].name);
      toast(s, C_GREEN);
      nstore_seen = econ_upg_store(&E, store); /* the one just bought is not a new one */
      check_unlocks();
      save_soon();
    } else {
      say("NOT ENOUGH COOKIES");
    }
  }
}

static void move_list(int d) {
  int n = list_len(tab);
  if (!n) return;
  sel[tab] = (sel[tab] + d + n) % n;
  if (sel[tab] < top[tab]) top[tab] = sel[tab];
  if (sel[tab] >= top[tab] + ROWS) top[tab] = sel[tab] - ROWS + 1;
}

static void tick_play(uint32_t pressed) {
  if (pressed & K_BACK) { menu_sel = 0; set_state(GS_MENU); return; }
  if (pressed & K_VAR) { ret_gs = GS_PLAY; ach_sel = 0; set_state(GS_ACH); return; }
  if (pressed & K_TOOL) { ret_gs = GS_PLAY; set_state(GS_STATS); return; }
  if (pressed & K_OK) click_cookie();
  if (pressed & K_ALPHA) catch_golden();
  if (pressed & (K_LEFT | K_RIGHT)) tab ^= 1;
  if (pressed & K_SHIFT) { E.buy_mode = (uint8_t)((E.buy_mode + 1) % 3); save_soon(); }
  if (pressed & K_UP) move_list(-1);
  if (pressed & K_DOWN) move_list(1);
  if (top[tab] > 0 && top[tab] + ROWS > list_len(tab)) top[tab] = list_len(tab) > ROWS ? list_len(tab) - ROWS : 0;
  if (pressed & K_EXE) buy_selected();
}

/* ------------------------------------------------------------ other screens */
static const char *const MENU_ITEM[] = {"RESUME", "ACHIEVEMENTS", "PRESTIGE", "STATISTICS", "CONTROLS", "SAVE NOW",
                                        "QUIT TO TITLE"};
#define MENU_N 7

static void tick_menu(uint32_t pressed) {
  if (pressed & K_BACK) { set_state(GS_PLAY); return; }
  if (pressed & K_UP) menu_sel = (menu_sel + MENU_N - 1) % MENU_N;
  if (pressed & K_DOWN) menu_sel = (menu_sel + 1) % MENU_N;
  if (!(pressed & K_CONFIRM)) return;
  switch (menu_sel) {
    case 0: set_state(GS_PLAY); break;
    case 1: ret_gs = GS_MENU; ach_sel = 0; set_state(GS_ACH); break;
    case 2: pres_sel = 0; set_state(GS_PRESTIGE); break;
    case 3: ret_gs = GS_MENU; set_state(GS_STATS); break;
    case 4: ret_gs = GS_MENU; set_state(GS_HELP); break;
    case 5:
      do_save();
      if (SV.result == SAVE_NO_STORAGE) toast("NO STORAGE: CANNOT SAVE", C_RED);
      else if (SV.last_write_ok == 1) toast("GAME SAVED", C_GREEN);
      break;
    case 6:
      do_save();
      in_game = false;
      title_sel = 0;
      set_state(GS_TITLE);
      break;
  }
}

static void tick_ach(uint32_t pressed) {
  if (pressed & K_BACK) { set_state(ret_gs); return; }
  if (pressed & K_LEFT) ach_sel = (ach_sel + NA - 1) % NA;
  if (pressed & K_RIGHT) ach_sel = (ach_sel + 1) % NA;
  if (pressed & K_UP) ach_sel = ach_sel >= ACH_COLS ? ach_sel - ACH_COLS : ach_sel;
  if (pressed & K_DOWN) ach_sel = ach_sel + ACH_COLS < NA ? ach_sel + ACH_COLS : ach_sel;
}

static void tick_prestige(uint32_t pressed) {
  if (pressed & K_BACK) { set_state(GS_MENU); return; }
  if (pressed & K_UP) pres_sel = (pres_sel + NH) % (NH + 1);
  if (pressed & K_DOWN) pres_sel = (pres_sel + 1) % (NH + 1);
  if (!(pressed & K_CONFIRM)) return;
  if (pres_sel == 0) {
    if (econ_can_ascend(&E)) {
      confirm_sel = 0;
      confirm_step = 0;
      set_state(GS_ASCEND);
    } else {
      say("BAKE MORE TO ASCEND");
    }
    return;
  }
  int h = pres_sel - 1;
  if (econ_has_heaven(&E, h)) { say("ALREADY OWNED"); return; }
  if (econ_buy_heaven(&E, h)) {
    char s[44];
    Tx t;
    tx_init(&t, s, sizeof s);
    tx_s(&t, "HEAVENLY: ");
    tx_s(&t, HEAVEN[h].name);
    toast(s, C_CYAN);
    check_unlocks();
    save_soon();
  } else {
    say("NOT ENOUGH HEAVENLY CHIPS");
  }
}

/* Two explicit steps, CANCEL selected by default, and keys held from the previous screen are ignored. */
static void tick_ascend(uint32_t pressed) {
  if (pressed & K_BACK) { set_state(GS_PRESTIGE); return; }
  if (t_state < TICK_HZ / 3) return;
  if (pressed & (K_LEFT | K_RIGHT)) confirm_sel ^= 1;
  if (!(pressed & K_CONFIRM)) return;
  if (!confirm_sel) { set_state(GS_PRESTIGE); return; }
  if (confirm_step == 0) {
    confirm_step = 1;
    confirm_sel = 0;
    t_state = 0;
    return;
  }
  ascend_gain = econ_ascend_gain(&E);
  econ_ascend(&E);
  check_unlocks();
  reset_view();
  do_save();
  set_state(GS_ASCENDED);
}

static void tick_newgame(uint32_t pressed) {
  if (pressed & K_BACK) { set_state(GS_TITLE); return; }
  if (t_state < TICK_HZ / 3) return;
  if (pressed & (K_LEFT | K_RIGHT)) confirm_sel ^= 1;
  if (!(pressed & K_CONFIRM)) return;
  if (!confirm_sel) { set_state(GS_TITLE); return; }
  if (confirm_step == 0) {
    confirm_step = 1;
    confirm_sel = 0;
    t_state = 0;
    return;
  }
  start_new_game();
}

static int title_items(int *ids) {
  int n = 0;
  if (have_save) ids[n++] = 0; /* CONTINUE */
  ids[n++] = 1;                /* NEW GAME */
  ids[n++] = 2;                /* CONTROLS */
  ids[n++] = 3;                /* QUIT */
  return n;
}
static const char *const TITLE_ITEM[] = {"CONTINUE", "NEW GAME", "CONTROLS", "QUIT"};

/* Returns false to quit the app. */
static bool tick_title(uint32_t pressed) {
  int ids[4], n = title_items(ids);
  if (pressed & K_UP) title_sel = (title_sel + n - 1) % n;
  if (pressed & K_DOWN) title_sel = (title_sel + 1) % n;
  if (title_sel >= n) title_sel = 0;
  if (!(pressed & K_CONFIRM) || t_state < TICK_HZ / 4) return true;
  switch (ids[title_sel]) {
    case 0: continue_game(); break;
    case 1:
      if (have_save || SV.result == SAVE_DAMAGED || SV.result == SAVE_NEWER) {
        confirm_sel = 0;
        confirm_step = 0;
        set_state(GS_NEWGAME);
      } else {
        start_new_game();
      }
      break;
    case 2: ret_gs = GS_TITLE; set_state(GS_HELP); break;
    case 3: return false;
  }
  return true;
}

/* ------------------------------------------------------------ tick */
static uint32_t nav_repeat(uint32_t keys, uint32_t pressed) {
  const uint32_t nav = K_UP | K_DOWN | K_LEFT | K_RIGHT;
  if (!(keys & nav) || (pressed & nav)) {
    held_ticks = 0;
    return 0;
  }
  held_ticks++;
  return held_ticks > 22 && held_ticks % 5 == 0 ? keys & nav : 0; /* arrows repeat; buying never does */
}

static bool running(void) { return in_game && gs != GS_TITLE && gs != GS_NEWGAME && !(gs == GS_HELP && ret_gs == GS_TITLE); }

bool app_tick(uint32_t keys) {
  uint32_t pressed = keys & ~prev_keys;
  prev_keys = keys;
  if (keys & K_HOME) { /* Home and On/Off always quit; the bakery is saved on the way out */
    if (in_game) do_save();
    return false;
  }
  pressed |= nav_repeat(keys, pressed);
  frame_t++;
  t_state++;
  if (running()) {
    econ_advance(&E, 1);
    if (frame_t % 30 == 0) check_unlocks();
    if (save_timer) save_timer--;
    if (!save_timer) do_save();
  }
  switch (gs) {
    case GS_TITLE: if (!tick_title(pressed)) return false; break;
    case GS_PLAY: tick_play(pressed); break;
    case GS_MENU: tick_menu(pressed); break;
    case GS_ACH: tick_ach(pressed); break;
    case GS_PRESTIGE: tick_prestige(pressed); break;
    case GS_ASCEND: tick_ascend(pressed); break;
    case GS_ASCENDED: if (t_state > TICK_HZ && (pressed & (K_CONFIRM | K_BACK))) set_state(GS_PLAY); break;
    case GS_STATS: if (pressed & K_BACK) set_state(ret_gs); break;
    case GS_HELP: if (pressed & (K_BACK | K_CONFIRM)) set_state(ret_gs); break;
    case GS_NEWGAME: tick_newgame(pressed); break;
  }
  if (press_t) press_t--;
  if (saved_flash) saved_flash--;
  if (flash_t) flash_t--;
  if (msg_t) msg_t--;
  for (int i = 0; i < 8; i++)
    if (parts[i].t) parts[i].t--;
  if (ntoast && ++toast_t > (ntoast > 2 ? 45 : 120)) {
    for (int i = 1; i < ntoast; i++) toasts[i - 1] = toasts[i];
    ntoast--;
    toast_t = 0;
  }
  return true;
}

/* ============================================================ drawing */
/* Everything the strips draw, rebuilt once per frame by app_prepare(). */
typedef struct {
  int kind;          /* 0 building, 1 undiscovered building, 2 upgrade */
  int id, icon;
  char name[24], price[16], count[8];
  bool afford;
} Row;
static struct {
  char bank[16], cps[24], clk[24], tab2[16], mode[4];
  Row row[ROWS];
  int nrows;
  char detail[4][34];
  int ndetail;
  char eff[NEFF][24];
  int eff_fill[NEFF], eff_id[NEFF], neff;
  char footer[54];
  uint8_t footer_bg, footer_fg;
  char lines[16][54];  /* stats, prestige, confirmations */
  int nlines;
  char row_txt[NH + 1][2][24];
  char title_info[2][54];
} U;

static void line(const char *s) {
  if (U.nlines >= 16) return;
  Tx t;
  tx_init(&t, U.lines[U.nlines++], 54);
  tx_s(&t, s);
}
static Tx line_tx(void) {
  Tx t;
  tx_init(&t, U.lines[U.nlines < 16 ? U.nlines++ : 15], 54);
  return t;
}

static void prepare_detail_text(const char *s) {
  U.ndetail += wrap(s, &U.detail[U.ndetail], 4 - U.ndetail, 31);
}

static void prepare_play(void) {
  Tx t;
  tx_init(&t, U.bank, sizeof U.bank);
  tx_big(&t, E.bank);
  tx_init(&t, U.cps, sizeof U.cps);
  tx_s(&t, "PER SEC: ");
  tx_rate(&t, E.cps);
  tx_init(&t, U.clk, sizeof U.clk);
  tx_s(&t, "PER CLICK: ");
  tx_rate(&t, E.click);
  tx_init(&t, U.tab2, sizeof U.tab2);
  tx_s(&t, "UPGRADES ");
  tx_u(&t, (uint32_t)nstore);
  static const char *const MODE[3] = {"X1", "X10", "MAX"};
  tx_init(&t, U.mode, sizeof U.mode);
  tx_s(&t, MODE[E.buy_mode % 3]);
  int want = E.buy_mode == 0 ? 1 : E.buy_mode == 1 ? 10 : -1;

  /* rows */
  int n = list_len(tab);
  U.nrows = 0;
  for (int i = top[tab]; i < n && U.nrows < ROWS; i++) {
    Row *r = &U.row[U.nrows++];
    r->count[0] = 0;
    if (tab == 0) {
      r->id = i;
      if (!econ_bld_visible(&E, i)) {
        r->kind = 1;
        r->icon = SPR_UNKNOWN;
        tx_init(&t, r->name, sizeof r->name);
        tx_s(&t, "???");
        tx_init(&t, r->price, sizeof r->price);
        tx_big(&t, econ_bld_price(&E, i, 1));
        r->afford = false;
        continue;
      }
      r->kind = 0;
      r->icon = SPR_BLD0 + i;
      tx_init(&t, r->name, sizeof r->name);
      tx_s(&t, BLD[i].name);
      int k = want < 0 ? econ_bld_max_affordable(&E, i) : want;
      if (k < 1) k = 1;
      double p = econ_bld_price(&E, i, k);
      r->afford = E.owned[i] + k <= MAX_OWN && p <= E.bank;
      tx_init(&t, r->price, sizeof r->price);
      tx_big(&t, p);
      if (want != 1) { tx_s(&t, " X"); tx_u(&t, (uint32_t)k); }
      tx_init(&t, r->count, sizeof r->count);
      tx_u(&t, E.owned[i]);
    } else {
      int u = store[i];
      r->kind = 2;
      r->id = u;
      r->icon = upg_icon(u);
      tx_init(&t, r->name, sizeof r->name);
      tx_s(&t, UPG[u].name);
      double p = econ_upg_price(&E, u);
      r->afford = p <= E.bank;
      tx_init(&t, r->price, sizeof r->price);
      tx_big(&t, p);
    }
  }

  /* detail box */
  U.ndetail = 0;
  char buf[96];
  if (tab == 0 && sel[0] < n) {
    int b = sel[0];
    if (!econ_bld_visible(&E, b)) {
      tx_init(&t, buf, sizeof buf);
      tx_s(&t, "UNDISCOVERED. BUY A ");
      tx_s(&t, BLD[b - 1].name);
      tx_s(&t, " TO REVEAL IT.");
      prepare_detail_text(buf);
    } else {
      tx_init(&t, buf, sizeof buf);
      tx_s(&t, "EACH MAKES ");
      tx_rate(&t, E.bld_cps[b]);
      tx_s(&t, "/S");
      prepare_detail_text(buf);
      tx_init(&t, buf, sizeof buf);
      tx_u(&t, E.owned[b]);
      tx_s(&t, " MAKE ");
      double tot = E.bld_cps[b] * (double)E.owned[b];
      tx_rate(&t, tot);
      tx_s(&t, "/S");
      if (E.cps_base > 0) {
        tx_s(&t, " (");
        tx_u(&t, (uint32_t)(tot / E.cps_base * 100.0 + 0.5));
        tx_s(&t, "%)");
      }
      prepare_detail_text(buf);
      prepare_detail_text(BLD[b].desc);
    }
  } else if (tab == 1) {
    if (!nstore) {
      prepare_detail_text("NO UPGRADE YET. BAKE MORE AND BUY BUILDINGS TO UNLOCK SOME.");
    } else {
      upg_desc(store[sel[1]], buf, sizeof buf);
      prepare_detail_text(buf);
    }
  }

  /* golden effects */
  U.neff = 0;
  for (int i = 0; i < NEFF; i++) {
    if (!E.eff[i]) continue;
    int k = U.neff++;
    U.eff_id[k] = i;
    tx_init(&t, U.eff[k], sizeof U.eff[k]);
    tx_s(&t, EFF_NAME[i]);
    tx_s(&t, " ");
    tx_u(&t, (E.eff[i] + ECON_HZ - 1) / ECON_HZ);
    tx_s(&t, "S");
    uint32_t tot = econ_eff_total(&E, i);
    U.eff_fill[k] = tot ? (int)((uint64_t)E.eff[i] * 120 / tot) : 0;
  }
}

static void prepare_footer(void) {
  Tx t;
  tx_init(&t, U.footer, sizeof U.footer);
  U.footer_bg = C_NEARBLACK;
  U.footer_fg = C_GREY;
  if (ntoast && gs != GS_TITLE) {
    tx_s(&t, toasts[0].s);
    U.footer_bg = toasts[0].col;
    U.footer_fg = C_NEARBLACK;
    return;
  }
  if (msg_t) {
    tx_s(&t, msg);
    U.footer_fg = C_RED;
    return;
  }
  switch (gs) {
    case GS_PLAY:
      if (E.gold_life) {
        tx_s(&t, "GOLDEN COOKIE! PRESS ALPHA TO CATCH IT");
        U.footer_fg = (frame_t / 15) & 1 ? C_GOLD : C_CREAM;
      } else {
        tx_s(&t, "OK:BAKE EXE:BUY SHIFT:X1/10/MAX BACK:MENU");
      }
      break;
    case GS_MENU: tx_s(&t, "UP/DOWN:CHOOSE  OK:SELECT  BACK:RESUME"); break;
    case GS_ACH: tx_s(&t, "ARROWS:BROWSE  BACK:RETURN"); break;
    case GS_PRESTIGE: tx_s(&t, "UP/DOWN:CHOOSE  EXE:BUY/ASCEND  BACK:MENU"); break;
    case GS_ASCEND: case GS_NEWGAME: tx_s(&t, "LEFT/RIGHT:CHOOSE  EXE:CONFIRM  BACK:CANCEL"); break;
    case GS_STATS: tx_s(&t, "BACK:RETURN"); break;
    case GS_HELP: tx_s(&t, "BACK:RETURN"); break;
    case GS_ASCENDED: tx_s(&t, "OK:CONTINUE"); break;
    default: tx_s(&t, "UP/DOWN:CHOOSE  OK:SELECT  HOME:QUIT"); break;
  }
}

static void prepare_stats(void) {
  Tx t;
  t = line_tx(); tx_s(&t, "COOKIES IN BANK\t"); tx_big(&t, E.bank);
  t = line_tx(); tx_s(&t, "BAKED THIS ASCENSION\t"); tx_big(&t, E.baked_run);
  t = line_tx(); tx_s(&t, "BAKED IN TOTAL\t"); tx_big(&t, E.baked_all);
  t = line_tx(); tx_s(&t, "COOKIES PER SECOND\t"); tx_rate(&t, E.cps);
  t = line_tx(); tx_s(&t, "COOKIES PER CLICK\t"); tx_rate(&t, E.click);
  t = line_tx(); tx_s(&t, "CLICKS (TOTAL)\t"); tx_u(&t, E.clicks_all);
  t = line_tx(); tx_s(&t, "BAKED BY CLICKING\t"); tx_big(&t, E.baked_click);
  t = line_tx(); tx_s(&t, "BUILDINGS OWNED\t"); tx_u(&t, (uint32_t)E.n_bld);
  t = line_tx(); tx_s(&t, "UPGRADES BOUGHT\t"); tx_u(&t, (uint32_t)E.n_upg); tx_s(&t, "/"); tx_u(&t, NU);
  t = line_tx(); tx_s(&t, "ACHIEVEMENTS\t"); tx_u(&t, (uint32_t)E.n_ach); tx_s(&t, "/"); tx_u(&t, NA);
  t = line_tx(); tx_s(&t, "GOLDEN COOKIES\t"); tx_u(&t, E.golden_all);
  t = line_tx(); tx_s(&t, "ASCENSIONS\t"); tx_u(&t, E.ascensions);
  t = line_tx(); tx_s(&t, "PRESTIGE LEVEL\t"); tx_big(&t, E.prestige);
  t = line_tx(); tx_s(&t, "PLAY TIME (TOTAL)\t"); { char b[16]; fmt_time(b, E.ticks_all / ECON_HZ); tx_s(&t, b); }
  t = line_tx();
  tx_s(&t, "SAVE: ");
  if (SV.result == SAVE_NO_STORAGE) tx_s(&t, "NO STORAGE FOUND");
  else if (SV.last_slot < 0) tx_s(&t, "NOT SAVED YET");
  else {
    tx_s(&t, "RECORD ");
    tx_u(&t, (uint32_t)SV.last_slot + 1);
    tx_s(&t, ", WRITE #");
    tx_u(&t, SV.gen);
    if (SV.failures) { tx_s(&t, ", "); tx_u(&t, SV.failures); tx_s(&t, " FAILED"); }
  }
}

static void prepare_prestige(void) {
  Tx t;
  t = line_tx();
  tx_s(&t, "PRESTIGE LEVEL ");
  tx_big(&t, E.prestige);
  tx_s(&t, "  (+");
  tx_big(&t, (econ_prestige_bonus(&E) - 1.0) * 100.0);
  tx_s(&t, "% PRODUCTION)");
  t = line_tx();
  tx_s(&t, "HEAVENLY CHIPS TO SPEND: ");
  tx_big(&t, econ_chips(&E));
  t = line_tx();
  double gain = econ_ascend_gain(&E);
  if (gain >= 1.0) {
    tx_s(&t, "ASCEND NOW FOR +");
    tx_big(&t, gain);
    tx_s(&t, " LEVELS AND CHIPS");
  } else {
    /* the next level needs (prestige + 1)^3 * unit cookies baked in total */
    double nxt = E.prestige + 1.0;
    tx_s(&t, "NEXT LEVEL AT ");
    tx_big(&t, nxt * nxt * nxt * PRESTIGE_UNIT);
    tx_s(&t, " BAKED IN TOTAL");
  }
  t = line_tx();
  if (pres_sel == 0) tx_s(&t, "RESETS THE BAKERY, KEEPS ALL PRESTIGE.");
  else tx_s(&t, HEAVEN[pres_sel - 1].desc);
  for (int i = 0; i <= NH; i++) {
    Tx a, b;
    tx_init(&a, U.row_txt[i][0], 24);
    tx_init(&b, U.row_txt[i][1], 24);
    if (i == 0) {
      tx_s(&a, "ASCEND");
      if (gain >= 1.0) { tx_s(&b, "+"); tx_big(&b, gain); tx_s(&b, " LEVELS"); }
      else tx_s(&b, "NOT YET");
      continue;
    }
    tx_s(&a, HEAVEN[i - 1].name);
    if (econ_has_heaven(&E, i - 1)) tx_s(&b, "OWNED");
    else { tx_big(&b, HEAVEN[i - 1].cost); tx_s(&b, HEAVEN[i - 1].cost == 1 ? " CHIP" : " CHIPS"); }
  }
}

static void prepare_ascend(void) {
  Tx t;
  double gain = econ_ascend_gain(&E), after = econ_prestige_after(&E);
  t = line_tx(); tx_s(&t, "GAIN: +"); tx_big(&t, gain); tx_s(&t, " PRESTIGE LEVELS AND CHIPS");
  t = line_tx();
  tx_s(&t, "BONUS: +");
  tx_big(&t, (econ_prestige_bonus(&E) - 1.0) * 100.0);
  tx_s(&t, "% -> +");
  {
    Econ tmp = E;
    tmp.prestige = after;
    tx_big(&t, (econ_prestige_bonus(&tmp) - 1.0) * 100.0);
  }
  tx_s(&t, "% PRODUCTION");
  line("");
  line("RESET: COOKIES, BUILDINGS, UPGRADES,");
  line("       GOLDEN EFFECTS");
  line("KEPT:  PRESTIGE, CHIPS, HEAVENLY UPGRADES,");
  line("       ACHIEVEMENTS, STATISTICS");
}

static void prepare_title(void) {
  Tx a;
  tx_init(&a, U.title_info[0], 54);
  Tx b;
  tx_init(&b, U.title_info[1], 54);
  switch (SV.result) {
    case SAVE_LOADED:
    case SAVE_RECOVERED:
      tx_s(&a, "SAVED BAKERY: ");
      tx_big(&a, E.bank);
      tx_s(&a, " COOKIES, ");
      tx_u(&a, (uint32_t)E.n_bld);
      tx_s(&a, E.n_bld == 1 ? " BUILDING" : " BUILDINGS");
      if (SV.result == SAVE_RECOVERED) tx_s(&b, "NEWEST SAVE DAMAGED: BACKUP RESTORED");
      break;
    case SAVE_DAMAGED: tx_s(&a, "SAVE DAMAGED: IT CANNOT BE LOADED."); tx_s(&b, "NEW GAME WILL REPLACE IT."); break;
    case SAVE_NEWER: tx_s(&a, "SAVE FROM A NEWER NUMCOOKIE."); tx_s(&b, "UPDATE THE GAME TO KEEP IT."); break;
    case SAVE_NO_STORAGE: tx_s(&a, "STORAGE NOT FOUND:"); tx_s(&b, "PROGRESS WILL NOT BE SAVED."); break;
    default: tx_s(&a, "BUILD YOUR COOKIE EMPIRE!"); break;
  }
}

void app_prepare(void) {
  U.nlines = 0;
  switch (gs) {
    case GS_PLAY: case GS_MENU: prepare_play(); break;
    case GS_STATS: prepare_stats(); break;
    case GS_PRESTIGE: prepare_prestige(); break;
    case GS_ASCEND: prepare_ascend(); break;
    case GS_TITLE: case GS_NEWGAME: prepare_title(); break;
    case GS_ASCENDED: {
      Tx t = line_tx();
      tx_s(&t, "+");
      tx_big(&t, ascend_gain);
      tx_s(&t, " PRESTIGE LEVELS");
      t = line_tx();
      tx_s(&t, "PRODUCTION BONUS NOW +");
      tx_big(&t, (econ_prestige_bonus(&E) - 1.0) * 100.0);
      tx_s(&t, "%");
      break;
    }
    default: break;
  }
  prepare_footer();
}

/* ------------------------------------------------------------ strip drawing */
static bool strip_hits(int y, int h) { return y < g_sy + STRIP_H && y + h > g_sy; }

static void draw_footer(void) {
  if (!strip_hits(226, 14)) return;
  gfx_fill(0, 226, SCREEN_W, 14, COL(U.footer_bg));
  gfx_text_c(160, 229, U.footer, COL(U.footer_fg), 1);
}

static void draw_bakery(void) {
  /* left: the cookie */
  gfx_vgrad(0, 0, 132, 226, COL(C_BG2), COL(C_BG));
  if (strip_hits(0, 52)) {
    gfx_text_c(66, 4, U.bank, COL(C_CREAM), 2);
    gfx_text_c(66, 22, "COOKIES", COL(C_GREY), 1);
    gfx_text_c(66, 32, U.cps, COL(C_GOLD), 1);
    gfx_text_c(66, 42, U.clk, COL(C_DIM), 1);
  }
  if (strip_hits(60, 96)) {
    if (press_t) gfx_sprite(SPR_COOKIE_PRESS, 27, 69);
    else gfx_sprite(SPR_COOKIE, 24, 66);
  }
  for (int i = 0; i < 8; i++) {
    const Part *p = &parts[i];
    if (!p->t) continue;
    int y = p->y - (45 - p->t) * 2 / 3; /* rises 30 px, stays below the numbers */
    gfx_text_sh(p->x, y, p->s, COL(p->t > 12 ? C_CREAM : C_GREY), 1);
  }
  if (E.gold_life) {
    int gx = 4 + E.gold_x, gy = 46 + E.gold_y;
    if (strip_hits(gy - 3, 40)) {
      if ((frame_t / 6) & 1) gfx_frame(gx - 3, gy - 3, 30, 30, 1, COL(C_GOLD));
      gfx_sprite(SPR_GOLDEN, gx, gy);
      if (E.gold_life > 3 * ECON_HZ || (frame_t / 4) & 1) gfx_text_c(gx + 12, gy + 26, "ALPHA", COL(C_GOLD), 1);
    }
  }
  for (int k = 0; k < U.neff; k++) {
    int y = 156 + k * 14;
    if (!strip_hits(y, 12)) continue;
    gfx_text_sh(4, y, U.eff[k], COL(EFF_COL[U.eff_id[k]]), 1);
    gfx_fill(4, y + 9, 120, 2, COL(C_DKGREY));
    gfx_fill(4, y + 9, U.eff_fill[k], 2, COL(EFF_COL[U.eff_id[k]]));
  }
  if (saved_flash && strip_hits(214, 8)) gfx_text_sh(4, 214, "SAVED", COL(C_GREEN), 1);

  /* right: the shop */
  gfx_fill(132, 0, 2, 226, COL(C_NEARBLACK));
  gfx_fill(134, 0, 186, 226, COL(C_PANEL));
  if (strip_hits(0, 16)) {
    gfx_fill(134, 0, 186, 15, COL(C_NEARBLACK));
    gfx_fill(136, 1, 50, 14, COL(tab == 0 ? C_SEL : C_PANEL2));
    gfx_text_c(161, 4, "BUILD", COL(tab == 0 ? C_CREAM : C_DIM), 1);
    bool fresh = nstore && (frame_t / 20) & 1 && tab == 0;
    gfx_fill(188, 1, 92, 14, COL(tab == 1 ? C_SEL : C_PANEL2));
    gfx_text_c(234, 4, U.tab2, COL(tab == 1 ? C_CREAM : fresh ? C_GOLD : C_DIM), 1);
    if (tab == 0) {
      gfx_fill(283, 1, 35, 14, COL(C_GOLDDK));
      gfx_text_c(300, 4, U.mode, COL(C_CREAM), 1);
    }
  }
  for (int i = 0; i < U.nrows; i++) {
    int y = LIST_Y + i * ROW_H;
    if (!strip_hits(y, ROW_H)) continue;
    const Row *r = &U.row[i];
    int idx = top[tab] + i;
    bool is_sel = idx == sel[tab];
    uint16_t bg = COL(is_sel ? C_SEL : (i & 1) ? C_PANEL : C_PANEL2);
    gfx_fill(134, y, 186, ROW_H - 1, bg);
    if (flash_t && flash_row == idx && is_sel) gfx_shade(134, y, 186, ROW_H - 1, COL(flash_ok ? C_GREEN : C_RED), 14);
    if (is_sel) gfx_frame(134, y, 186, ROW_H - 1, 1, COL(C_GOLD));
    gfx_sprite(r->icon, 136, y);
    if (r->kind == 2 && UPG[r->id].eff == UE_BLD_MULT) gfx_text_sh(146, y + 14, "X2", COL(C_GOLD), 1);
    gfx_text_sh(161, y + 2, r->name, COL(r->kind == 1 ? C_GREY : C_CREAM), 1);
    gfx_sprite(SPR_COOKIE_TINY, 160, y + 11);
    gfx_text_sh(172, y + 12, r->price, COL(r->afford ? C_GOLD : r->kind == 1 ? C_GREY : C_RED), 1);
    if (r->count[0]) gfx_text_r(314, y + 7, r->count, COL(C_WHITE), 1);
  }
  int n = list_len(tab);
  if (n > ROWS && strip_hits(LIST_Y, ROWS * ROW_H)) { /* scroll bar on the right edge */
    int track = ROWS * ROW_H - 1, h = track * ROWS / n, y = LIST_Y + track * top[tab] / n;
    gfx_fill(318, LIST_Y, 2, track, COL(C_NEARBLACK));
    gfx_fill(318, y, 2, h < 6 ? 6 : h, COL(C_GOLD));
  }
  if (strip_hits(172, 54)) {
    gfx_fill(134, 172, 186, 54, COL(C_NEARBLACK));
    for (int i = 0; i < U.ndetail; i++) gfx_text(138, 176 + i * 12, U.detail[i], COL(i ? C_CREAM : C_GOLD), 1);
  }
}

static void draw_panel(int x, int y, int w, int h) {
  gfx_shade(x + 4, y + 4, w, h, COL(C_BLACK), 16);
  gfx_fill(x, y, w, h, COL(C_PANEL));
  gfx_frame(x, y, w, h, 2, COL(C_GOLD));
}

static void draw_menu(void) {
  draw_bakery();
  gfx_shade(0, 0, SCREEN_W, 226, COL(C_BLACK), 14);
  draw_panel(70, 30, 180, 170);
  gfx_text_c(160, 40, "MENU", COL(C_GOLD), 2);
  for (int i = 0; i < MENU_N; i++) {
    int y = 64 + i * 19;
    if (i == menu_sel) gfx_fill(80, y - 4, 160, 16, COL(C_SEL));
    gfx_text_c(160, y, MENU_ITEM[i], COL(i == menu_sel ? C_CREAM : C_DIM), 1);
  }
}

static void draw_header(const char *title) {
  gfx_vgrad(0, 0, SCREEN_W, 226, COL(C_PANEL2), COL(C_PANEL));
  if (strip_hits(0, 20)) {
    gfx_fill(0, 0, SCREEN_W, 18, COL(C_NEARBLACK));
    gfx_text_c(160, 2, title, COL(C_GOLD), 2);
  }
}

static void draw_ach(void) {
  draw_header("ACHIEVEMENTS");
  char buf[48];
  Tx t;
  if (strip_hits(20, 12)) {
    tx_init(&t, buf, sizeof buf);
    tx_u(&t, (uint32_t)E.n_ach);
    tx_s(&t, "/");
    tx_u(&t, NA);
    tx_s(&t, " UNLOCKED - +1% PRODUCTION EACH");
    gfx_text_c(160, 22, buf, COL(C_CREAM), 1);
  }
  for (int a = 0; a < NA; a++) {
    int x = 7 + (a % ACH_COLS) * 34, y = 34 + (a / ACH_COLS) * 31;
    if (!strip_hits(y, 30)) continue;
    bool got = econ_has_ach(&E, a);
    gfx_fill(x, y, 32, 29, COL(a == ach_sel ? C_SEL : C_NEARBLACK));
    if (a == ach_sel) gfx_frame(x, y, 32, 29, 1, COL(C_GOLD));
    gfx_sprite(got ? SPR_TROPHY : SPR_TROPHY_OFF, x + 7, y + 5);
    if (!got && ACH[a].secret) gfx_text_c(x + 16, y + 10, "?", COL(C_GREY), 1);
  }
  if (strip_hits(192, 34)) {
    const AchDef *d = &ACH[ach_sel];
    bool got = econ_has_ach(&E, ach_sel);
    bool hide = d->secret && !got;
    gfx_fill(0, 192, SCREEN_W, 34, COL(C_NEARBLACK));
    gfx_text_sh(6, 196, hide ? "???" : d->name, COL(got ? C_GOLD : C_GREY), 1);
    gfx_text_r(314, 196, got ? "UNLOCKED" : "LOCKED", COL(got ? C_GREEN : C_DIM), 1);
    char lines[2][34];
    int n = wrap(hide ? "SECRET ACHIEVEMENT. KEEP PLAYING!" : d->desc, lines, 2, 51);
    for (int i = 0; i < n; i++) gfx_text(6, 206 + i * 10, lines[i], COL(C_CREAM), 1);
  }
}

static void draw_lines(int y0, int dy, uint8_t col) {
  for (int i = 0; i < U.nlines; i++)
    if (strip_hits(y0 + i * dy, 8)) {
      char left[54];
      const char *tab_at = strchr(U.lines[i], '\t');
      if (!tab_at) { gfx_text_sh(8, y0 + i * dy, U.lines[i], COL(col), 1); continue; }
      int n = (int)(tab_at - U.lines[i]);
      memcpy(left, U.lines[i], (size_t)n);
      left[n] = 0;
      gfx_text_sh(8, y0 + i * dy, left, COL(col), 1);
      gfx_text_r(312, y0 + i * dy, tab_at + 1, COL(C_GOLD), 1);
    }
}

static void draw_prestige(void) {
  draw_header("PRESTIGE");
  for (int i = 0; i < U.nlines; i++)
    if (strip_hits(22 + i * 10, 8)) gfx_text_sh(6, 22 + i * 10, U.lines[i], COL(i == 3 ? C_CYAN : C_CREAM), 1);
  for (int i = 0; i <= NH; i++) {
    int y = 64 + i * 14;
    if (!strip_hits(y, 14)) continue;
    bool owned = i > 0 && econ_has_heaven(&E, i - 1);
    gfx_fill(4, y, 312, 13, COL(i == pres_sel ? C_SEL : (i & 1) ? C_PANEL : C_PANEL2));
    if (i == pres_sel) gfx_frame(4, y, 312, 13, 1, COL(C_GOLD));
    if (i == 0) gfx_sprite(SPR_UP_HALO, 6, y - 4);
    else gfx_sprite(SPR_CHIP, 10, y + 2);
    gfx_text_sh(30, y + 3, U.row_txt[i][0], COL(i == 0 ? C_GOLD : owned ? C_GREEN : C_CREAM), 1);
    gfx_text_r(312, y + 3, U.row_txt[i][1], COL(owned ? C_GREEN : C_CYAN), 1);
  }
}

static void draw_confirm(const char *title, const char *yes, const char *again) {
  gfx_vgrad(0, 0, SCREEN_W, 226, COL(C_PANEL2), COL(C_NEARBLACK));
  if (strip_hits(10, 20)) gfx_text_c(160, 12, title, COL(C_GOLD), 2);
  draw_lines(44, 13, C_CREAM);
  if (strip_hits(150, 50)) {
    if (confirm_step) gfx_text_c(160, 152, again, COL(C_RED), 1);
    const char *opt[2] = {"CANCEL", confirm_step ? "YES, REALLY" : yes};
    for (int i = 0; i < 2; i++) {
      int x = 40 + i * 130;
      gfx_fill(x, 170, 110, 22, COL(confirm_sel == i ? (i ? C_RED : C_SEL) : C_PANEL));
      gfx_frame(x, 170, 110, 22, 1, COL(confirm_sel == i ? C_GOLD : C_DIM));
      gfx_text_c(x + 55, 177, opt[i], COL(C_CREAM), 1);
    }
  }
}

static void draw_title(void) {
  gfx_vgrad(0, 0, SCREEN_W, 226, COL(C_BG2), COL(C_BG));
  if (strip_hits(10, 30)) {
    gfx_text_c(160, 14, "NUMCOOKIE", COL(C_GOLD), 4);
  }
  if (strip_hits(46, 10)) gfx_text_c(160, 47, "AN IDLE COOKIE EMPIRE", COL(C_CREAM), 1);
  if (strip_hits(62, 90)) gfx_sprite(SPR_COOKIE, 22, 64);
  if (strip_hits(60, 90)) gfx_sprite(SPR_GOLDEN, 98, 60);
  int ids[4], n = title_items(ids);
  for (int i = 0; i < n; i++) {
    int y = 72 + i * 22;
    if (!strip_hits(y - 4, 20)) continue;
    gfx_fill(140, y - 4, 160, 18, COL(i == title_sel ? C_SEL : C_PANEL));
    if (i == title_sel) gfx_frame(140, y - 4, 160, 18, 1, COL(C_GOLD));
    gfx_text_c(220, y, TITLE_ITEM[ids[i]], COL(i == title_sel ? C_CREAM : C_DIM), 1);
  }
  if (strip_hits(176, 30)) {
    gfx_text_c(160, 182, U.title_info[0], COL(SV.result >= SAVE_DAMAGED ? C_RED : C_CREAM), 1);
    gfx_text_c(160, 194, U.title_info[1], COL(SV.result == SAVE_RECOVERED ? C_ORANGE : C_RED), 1);
  }
  if (strip_hits(212, 10)) gfx_text_c(160, 213, "V" GAME_VERSION " - BY THE NUMGAMES TEAM", COL(C_DIM), 1);
}

static const char *const HELP[] = {
  "OK          CLICK THE COOKIE",
  "UP/DOWN     CHOOSE IN THE SHOP",
  "LEFT/RIGHT  BUILDINGS / UPGRADES",
  "EXE         BUY THE CHOSEN ITEM",
  "SHIFT       BUY X1, X10 OR MAX",
  "ALPHA       CATCH A GOLDEN COOKIE",
  "BACK        MENU (ACHIEVEMENTS, PRESTIGE)",
  "VAR         ACHIEVEMENTS",
  "TOOLBOX     STATISTICS",
  "HOME        SAVE AND QUIT",
  "",
  "THE GAME SAVES EVERY 30 SECONDS, AFTER",
  "PURCHASES AND WHEN YOU QUIT.",
};

static void draw_help(void) {
  draw_header("CONTROLS");
  for (int i = 0; i < (int)(sizeof HELP / sizeof HELP[0]); i++)
    if (strip_hits(26 + i * 14, 8)) gfx_text_sh(14, 26 + i * 14, HELP[i], COL(i < 10 ? C_CREAM : C_GOLD), 1);
}

static void draw_ascended(void) {
  gfx_vgrad(0, 0, SCREEN_W, 226, COL(C_SEL), COL(C_NEARBLACK));
  int r = (int)(t_state % 60);
  if (strip_hits(40, 100)) {
    gfx_sprite(SPR_UP_HALO, 149, 40 + (r < 30 ? r / 6 : (60 - r) / 6));
    gfx_text_c(160, 80, "ASCENDED!", COL(C_GOLD), 3);
  }
  for (int i = 0; i < U.nlines; i++)
    if (strip_hits(130 + i * 16, 8)) gfx_text_c(160, 130 + i * 16, U.lines[i], COL(C_CREAM), 1);
}

void app_draw_strip(void) {
  switch (gs) {
    case GS_TITLE: draw_title(); break;
    case GS_PLAY: draw_bakery(); break;
    case GS_MENU: draw_menu(); break;
    case GS_ACH: draw_ach(); break;
    case GS_PRESTIGE: draw_prestige(); break;
    case GS_ASCEND: draw_confirm("ASCEND?", "ASCEND", "THIS RESETS YOUR BAKERY. SURE?"); break;
    case GS_ASCENDED: draw_ascended(); break;
    case GS_STATS: draw_header("STATISTICS"); draw_lines(26, 13, C_CREAM); break;
    case GS_HELP: draw_help(); break;
    case GS_NEWGAME:
      draw_confirm("START OVER?", "ERASE SAVE", "YOUR SAVED BAKERY WILL BE LOST. SURE?");
      if (strip_hits(60, 40)) {
        gfx_text_c(160, 62, "A NEW GAME REPLACES YOUR SAVE:", COL(C_CREAM), 1);
        gfx_text_c(160, 76, U.title_info[0], COL(C_GOLD), 1);
        gfx_text_c(160, 90, "THIS CANNOT BE UNDONE.", COL(C_RED), 1);
      }
      break;
  }
  draw_footer();
}

/* ============================================================ simulator hooks */
#if !PLATFORM_DEVICE
#include <stdio.h>
#include <stdlib.h>

static const char *const GS_NAME[] = {"title", "play", "menu", "ach", "prestige", "ascend", "ascended", "stats",
                                      "help", "newgame"};
static Econ snap;

void debug_status(void) {
  printf("state=%s bank=%.0f cps=%.1f baked_all=%.0f clicks=%u bld=%d upg=%d ach=%d prestige=%.0f asc=%u save=%d "
         "gen=%u slot=%d fails=%u\n",
         GS_NAME[gs], E.bank, E.cps, E.baked_all, E.clicks_all, E.n_bld, E.n_upg, E.n_ach, E.prestige, E.ascensions,
         SV.result, SV.gen, SV.last_slot, SV.failures);
}

static bool fail(const char *what) {
  printf("FAIL: %s\n", what);
  debug_status();
  exit(1);
}

static bool same_saved(const Econ *a, const Econ *b) {
  return a->bank == b->bank && a->baked_run == b->baked_run && a->baked_all == b->baked_all &&
         a->baked_click == b->baked_click && a->prestige == b->prestige && a->chips_spent == b->chips_spent &&
         a->clicks_run == b->clicks_run && a->clicks_all == b->clicks_all && a->golden_all == b->golden_all &&
         a->ascensions == b->ascensions && a->ticks_run == b->ticks_run && a->ticks_all == b->ticks_all &&
         !memcmp(a->owned, b->owned, sizeof a->owned) && !memcmp(a->upg, b->upg, sizeof a->upg) &&
         !memcmp(a->ach, b->ach, sizeof a->ach) && a->heaven == b->heaven && a->rng == b->rng &&
         a->gold_wait == b->gold_wait && a->gold_life == b->gold_life && !memcmp(a->eff, b->eff, sizeof a->eff) &&
         a->buy_mode == b->buy_mode;
}

/* Script commands (the tests/ scripts):
 *   expect_screen NAME   title play menu ach prestige ascend ascended stats help newgame
 *   give N               add N cookies (a test cheat)
 *   advance SECONDS      run the economy that long at once (production, golden timers, effects)
 *   golden_now           make a golden cookie appear on the next tick
 *   snapshot             remember the saved fields; expect_snapshot checks they are back after a restart
 *   expect_bank_min N, expect_owned B N, expect_upgrades N, expect_ach_min N, expect_ascensions N,
 *   expect_prestige_min N, expect_clicks N, expect_save RESULT (none loaded recovered damaged newer nostorage),
 *   expect_write_ok 0/1, expect_valid, save_now */
bool debug_command(const char *cmd, const char *arg) {
  double v = arg ? atof(arg) : 0;
  if (!strcmp(cmd, "expect_screen")) {
    if (!arg || strcmp(arg, GS_NAME[gs])) fail("screen");
  } else if (!strcmp(cmd, "give")) {
    E.bank = big_sane(E.bank + v);
    E.baked_run = big_sane(E.baked_run + v);
    E.baked_all = big_sane(E.baked_all + v);
    econ_refresh(&E);
  } else if (!strcmp(cmd, "advance")) {
    econ_advance(&E, (uint32_t)(v * ECON_HZ));
  } else if (!strcmp(cmd, "golden_now")) {
    if (!E.gold_life) E.gold_wait = 1;
  } else if (!strcmp(cmd, "snapshot")) {
    snap = E;
  } else if (!strcmp(cmd, "expect_snapshot")) {
    if (!same_saved(&snap, &E)) fail("restored state differs from the snapshot");
  } else if (!strcmp(cmd, "expect_bank_min")) {
    if (!(E.bank >= v)) fail("bank");
  } else if (!strcmp(cmd, "expect_owned")) {
    int b = arg ? atoi(arg) : 0;
    const char *n = strtok(0, " \t\r\n");
    if (b < 0 || b >= NB || !n || E.owned[b] != atoi(n)) fail("owned");
  } else if (!strcmp(cmd, "expect_upgrades")) {
    if (E.n_upg != (int)v) fail("upgrades");
  } else if (!strcmp(cmd, "expect_ach_min")) {
    if (E.n_ach < (int)v) fail("achievements");
  } else if (!strcmp(cmd, "expect_ascensions")) {
    if (E.ascensions != (uint32_t)v) fail("ascensions");
  } else if (!strcmp(cmd, "expect_prestige_min")) {
    if (!(E.prestige >= v)) fail("prestige");
  } else if (!strcmp(cmd, "expect_clicks")) {
    if (E.clicks_all != (uint32_t)v) fail("clicks");
  } else if (!strcmp(cmd, "expect_save")) {
    static const char *const R[] = {"none", "loaded", "recovered", "damaged", "newer", "nostorage"};
    if (!arg || SV.result < 0 || SV.result > 5 || strcmp(arg, R[SV.result])) fail("save result");
  } else if (!strcmp(cmd, "expect_write_ok")) {
    if (SV.last_write_ok != (int)v) fail("last write");
  } else if (!strcmp(cmd, "expect_valid")) {
    if (!econ_valid(&E)) fail("invariants");
  } else if (!strcmp(cmd, "save_now")) {
    do_save();
  } else if (!strcmp(cmd, "expect_gen_min")) {
    if (SV.gen < (uint32_t)v) fail("save generation");
  } else if (!strcmp(cmd, "write_newer")) { /* a valid record from a future version 2 in record 1 */
    uint8_t buf[SAVE_MAX];
    int len = save_encode(&E, SV.gen + 10, buf);
    buf[4] = 2;
    uint32_t c = save_crc32(buf, 12, 0);
    c = save_crc32(buf + SAVE_HDR, (uint32_t)(len - SAVE_HDR), c);
    for (int i = 0; i < 4; i++) buf[12 + i] = (uint8_t)(c >> (8 * i));
    platform_file_save(SAVE_NAME[0], buf, (uint32_t)len);
  } else {
    return false;
  }
  return true;
}
#endif
