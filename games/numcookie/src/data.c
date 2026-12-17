/* NumCookie's content: every building, upgrade, achievement and heavenly upgrade, as data.
 * The order of each table is part of the save format (bit i of a bitset = entry i): only ever APPEND entries,
 * and bump the counts in econ.h. Descriptions of effects are written by the game from the numbers (game.c,
 * upg_desc), so a description can never disagree with the effect. */
#include "econ.h"

const BuildingDef BLD[NB] = {
  {"Auto Cursor", "Clicks the cookie for you.", 15, 0.1},
  {"Bakery Assistant", "A helper who bakes all day.", 100, 1},
  {"Cookie Farm", "Grows cookie plants.", 1100, 8},
  {"Sugar Mine", "Digs up sugar crystals.", 12000, 47},
  {"Cookie Factory", "Mass-produces cookies.", 130000, 260},
  {"Cookie Bank", "Cookies earn interest.", 1.4e6, 1400},
  {"Ancient Oven", "Bakes with forgotten fire.", 2e7, 7800},
  {"Research Lab", "Invents new recipes.", 3.3e8, 44000},
  {"Dimensional Portal", "Brings cookies from elsewhere.", 5.1e9, 260000},
  {"Time Machine", "Fetches cookies from the past.", 7.5e10, 1.6e6},
  {"Quantum Reactor", "Bakes every cookie at once.", 1e12, 1e7},
  {"Cosmic Generator", "Turns stars into dough.", 1.4e13, 7.5e7},
};

/* Building upgrades: x2 at 1, 5, 25 and 50 owned, for 10x, 50x, 500x and 50000x the base price.
 * A negative cost means "this many times the building's base price" (econ_upg_price). */
#define TIER(n, b, i)                                                                \
  {n, "", UE_BLD_MULT, b, 0, 2.0, UC_OWN, b, (i) == 0 ? 1 : (i) == 1 ? 5 : (i) == 2 ? 25 : 50, \
   (i) == 0 ? -10 : (i) == 1 ? -50 : (i) == 2 ? -500 : -50000}
#define TIERS(b, n0, n1, n2, n3) TIER(n0, b, 0), TIER(n1, b, 1), TIER(n2, b, 2), TIER(n3, b, 3)

const UpgradeDef UPG[NU] = {
  TIERS(0, "Reinforced Clicks", "Carbon Pointers", "Turbo Cursors", "Quantum Pointers"),
  TIERS(1, "Rolling Pins", "Better Aprons", "Pastry School", "Master Bakers"),
  TIERS(2, "Rich Soil", "Cocoa Greenhouses", "Irrigation Drones", "Gene-Crafted Wheat"),
  TIERS(3, "Sharper Picks", "Sugar Drills", "Deep Shafts", "Crystal Refinery"),
  TIERS(4, "Conveyor Belts", "Robot Arms", "Night Shifts", "Lights-Out Plant"),
  TIERS(5, "Cookie Interest", "Vault Ovens", "Dough Bonds", "Crumb Exchange"),
  TIERS(6, "Old Embers", "Runic Bricks", "Eternal Flame", "Ancestral Recipes"),
  TIERS(7, "Lab Coats", "Flavor Synthesis", "Batter Physics", "Dough Theorem"),
  TIERS(8, "Stable Rifts", "Rift Bakeries", "Parallel Pantries", "Multiversal Mix"),
  TIERS(9, "Chrono Gears", "Yesterday's Batch", "Paradox Proofing", "Time Loop Kitchen"),
  TIERS(10, "Superposed Chips", "Entangled Dough", "Qubit Ovens", "Probability Bake"),
  TIERS(11, "Star Sugar", "Nebula Batter", "Galaxy Mixers", "Big Bake Theory"),
  /* 48: clicking */
  {"Sturdy Finger", "", UE_CLICK_MULT, 0, 0, 2.0, UC_CLICKS, 0, 20, 100},
  {"Steel Finger", "", UE_CLICK_MULT, 0, 0, 2.0, UC_CLICKS, 0, 150, 600},
  {"Golden Finger", "", UE_CLICK_MULT, 0, 0, 2.0, UC_BAKED, 0, 1e5, 5e4},
  {"Titanium Finger", "", UE_CLICK_MULT, 0, 0, 2.0, UC_BAKED, 0, 5e7, 5e6},
  /* 52 */
  {"Cookie Sense", "", UE_CLICK_CPS, 0, 0, 0.01, UC_BAKED, 0, 2.5e5, 5e4},
  {"Cookie Instinct", "", UE_CLICK_CPS, 0, 0, 0.01, UC_BAKED, 0, 2.5e7, 5e6},
  {"Cookie Mastery", "", UE_CLICK_CPS, 0, 0, 0.01, UC_BAKED, 0, 2.5e9, 5e8},
  {"Cookie Zen", "", UE_CLICK_CPS, 0, 0, 0.01, UC_BAKED, 0, 2.5e11, 5e10},
  /* 56: Auto Cursors gain from every other building */
  {"Many Hands", "", UE_HANDS, 0, 0, 0.1, UC_OWN, 0, 25, 1e5},
  {"Helping Hands", "", UE_HANDS_MULT, 0, 0, 5.0, UC_OWN, 0, 50, 1e7},
  {"Countless Hands", "", UE_HANDS_MULT, 0, 0, 10.0, UC_OWN, 0, 100, 1e9},
  /* 59: flavours */
  {"Vanilla Essence", "", UE_GLOBAL, 0, 0, 1.05, UC_BAKED, 0, 2e4, 1e4},
  {"Butter Glaze", "", UE_GLOBAL, 0, 0, 1.10, UC_BAKED, 0, 2e6, 1e6},
  {"Dark Chocolate", "", UE_GLOBAL, 0, 0, 1.15, UC_BAKED, 0, 2e8, 1e8},
  {"Caramel Swirl", "", UE_GLOBAL, 0, 0, 1.20, UC_BAKED, 0, 2e10, 1e10},
  {"Royal Icing", "", UE_GLOBAL, 0, 0, 1.25, UC_BAKED, 0, 2e12, 1e12},
  {"Stardust Sprinkles", "", UE_GLOBAL, 0, 0, 1.30, UC_BAKED, 0, 2e14, 1e14},
  {"Infinite Batter", "", UE_GLOBAL, 0, 0, 1.50, UC_BAKED, 0, 2e16, 1e16},
  /* 66: golden cookies */
  {"Lucky Charm", "", UE_GOLD_FREQ, 0, 0, 0.85, UC_GOLDEN, 0, 1, 777},
  {"Golden Glaze", "", UE_GOLD_DUR, 0, 0, 1.25, UC_GOLDEN, 0, 3, 777777},
  {"Four-Leaf Clover", "", UE_GOLD_FREQ, 0, 0, 0.85, UC_GOLDEN, 0, 7, 7777777},
  {"Jackpot Jar", "", UE_GOLD_LUCKY, 0, 0, 2.0, UC_GOLDEN, 0, 15, 7.77e9},
  /* 70: prices */
  {"Bulk Contracts", "", UE_DISCOUNT, 0, 0, 0.95, UC_TOTAL_BLD, 0, 50, 5e4},
  {"Wholesale Flour", "", UE_DISCOUNT, 0, 0, 0.95, UC_TOTAL_BLD, 0, 200, 5e8},
  /* 72: synergies */
  {"Farmhand Training", "", UE_SYNERGY, 1, 2, 0.02, UC_OWN, 2, 15, 5e5},
  {"Sugar Logistics", "", UE_SYNERGY, 4, 3, 0.01, UC_OWN, 3, 25, 5e7},
  {"Ancient Vaults", "", UE_SYNERGY, 5, 6, 0.01, UC_OWN, 6, 25, 5e9},
  {"Rift Research", "", UE_SYNERGY, 7, 8, 0.01, UC_OWN, 8, 25, 5e11},
  /* 76: prestige */
  {"Heavenly Recipe", "", UE_PRESTIGE, 0, 0, 1.5, UC_ASCEND, 0, 1, 1e6},
  {"Divine Ovens", "", UE_PRESTIGE, 0, 0, 1.5, UC_ASCEND, 0, 3, 1e8},
  {"Trophy Case", "", UE_ACH_POWER, 0, 0, 1.5, UC_ACH, 0, 20, 1e7},
};

const AchDef ACH[NA] = {
  {"First Click", "Bake your first cookie.", AC_BAKED_ALL, 0, 1, false},
  {"Cookie Collector", "Bake 1,000 cookies.", AC_BAKED_ALL, 0, 1e3, false},
  {"Home Baker", "Bake 100,000 cookies.", AC_BAKED_ALL, 0, 1e5, false},
  {"Millionaire", "Bake 1 million cookies.", AC_BAKED_ALL, 0, 1e6, false},
  {"Dough Tycoon", "Bake 100 million cookies.", AC_BAKED_ALL, 0, 1e8, false},
  {"Billionaire", "Bake 1 billion cookies.", AC_BAKED_ALL, 0, 1e9, false},
  {"Trillion Treats", "Bake 1 trillion cookies.", AC_BAKED_ALL, 0, 1e12, false},
  {"Quadrillion Crumbs", "Bake 1 quadrillion cookies.", AC_BAKED_ALL, 0, 1e15, false},
  {"Cosmic Crunch", "Bake 1 quintillion cookies.", AC_BAKED_ALL, 0, 1e18, false},
  {"Beyond Baking", "Bake 1 sextillion cookies.", AC_BAKED_ALL, 0, 1e21, false},
  /* 10 */
  {"Steady Oven", "Reach 10 cookies per second.", AC_CPS, 0, 10, false},
  {"Busy Kitchen", "Reach 1,000 cookies per second.", AC_CPS, 0, 1e3, false},
  {"Mass Production", "Reach 100,000 cookies per second.", AC_CPS, 0, 1e5, false},
  {"Cookie Storm", "Reach 10 million cookies per second.", AC_CPS, 0, 1e7, false},
  {"Endless Bakery", "Reach 1 billion cookies per second.", AC_CPS, 0, 1e9, false},
  {"Stellar Output", "Reach 1 trillion cookies per second.", AC_CPS, 0, 1e12, false},
  /* 16 */
  {"Tap Tap", "Click the cookie 100 times.", AC_CLICKS_ALL, 0, 100, false},
  {"Sore Thumb", "Click the cookie 1,000 times.", AC_CLICKS_ALL, 0, 1e3, false},
  {"Click Legend", "Click the cookie 10,000 times.", AC_CLICKS_ALL, 0, 1e4, false},
  /* 19 */
  {"Automation", "Buy your first building.", AC_BLD_TOTAL, 0, 1, false},
  {"Small Business", "Own 50 buildings.", AC_BLD_TOTAL, 0, 50, false},
  {"Industrial Empire", "Own 100 buildings.", AC_BLD_TOTAL, 0, 100, false},
  {"Megacorp", "Own 250 buildings.", AC_BLD_TOTAL, 0, 250, false},
  {"Cookie Conglomerate", "Own 500 buildings.", AC_BLD_TOTAL, 0, 500, false},
  /* 24 */
  {"Factory Owner", "Own 10 Cookie Factories.", AC_OWN, 4, 10, false},
  {"Cursor Army", "Own 100 Auto Cursors.", AC_OWN, 0, 100, false},
  {"Full Staff", "Own 50 Bakery Assistants.", AC_OWN, 1, 50, false},
  {"Portal Master", "Own 10 Dimensional Portals.", AC_OWN, 8, 10, false},
  {"First Light", "Own a Cosmic Generator.", AC_OWN, 11, 1, false},
  {"Collector", "Own one of every building.", AC_EVERY_TYPE, 0, 1, false},
  /* 30 */
  {"Improver", "Buy 10 upgrades.", AC_UPGRADES, 0, 10, false},
  {"Technologist", "Buy 30 upgrades.", AC_UPGRADES, 0, 30, false},
  {"Perfectionist", "Buy 60 upgrades.", AC_UPGRADES, 0, 60, false},
  /* 33 */
  {"Lucky Break", "Catch a golden cookie.", AC_GOLDEN, 0, 1, false},
  {"Fortune Seeker", "Catch 7 golden cookies.", AC_GOLDEN, 0, 7, false},
  {"Golden Touch", "Catch 25 golden cookies.", AC_GOLDEN, 0, 25, false},
  /* 36 */
  {"Ascended", "Ascend for the first time.", AC_ASCEND, 0, 1, false},
  {"Reborn Baker", "Ascend 5 times.", AC_ASCEND, 0, 5, false},
  /* 38: secret */
  {"Speed Baker", "Bake 1 million cookies in 10 minutes of one ascension.", AC_FAST_MILLION, 0, 600, true},
  {"Hoarder", "Keep 1 billion cookies in the bank.", AC_BANK, 0, 1e9, true},
  /* 40 */
  {"Dedicated", "Play for one hour in total.", AC_PLAYTIME, 0, 3600, false},
  {"Heavenly Taste", "Buy a heavenly upgrade.", AC_HEAVEN, 0, 1, false},
  {"Handmade", "Bake 1 million cookies by clicking.", AC_CLICK_COOKIES, 0, 1e6, false},
};

const HeavenDef HEAVEN[NH] = {
  {"Angel Fingers", "Clicks x2, forever.", HE_CLICK, 2.0, 1},
  {"Heavenly Dough", "Production +10%, forever.", HE_GLOBAL, 1.10, 3},
  {"Starter Kit", "Start each ascension with 10 Auto Cursors and 5 Assistants.", HE_STARTER, 0, 5},
  {"Golden Aura", "Golden cookies come 20% sooner.", HE_GOLD_FREQ, 0.8, 10},
  {"Eternal Glaze", "Golden effects last 20% longer.", HE_GOLD_DUR, 1.2, 25},
  {"Cosmic Discount", "Buildings cost 5% less.", HE_DISCOUNT, 0.95, 50},
  {"Celestial Ovens", "Production +25%, forever.", HE_GLOBAL, 1.25, 100},
  {"Fortune's Favor", "LUCKY rewards x2.", HE_LUCKY, 2.0, 250},
  {"Thrifty Angels", "Upgrades cost 10% less.", HE_UPG_DISCOUNT, 0.9, 500},
  {"Infinite Oven", "Production +50%, forever.", HE_GLOBAL, 1.50, 1000},
};
