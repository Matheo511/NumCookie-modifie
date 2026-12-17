# NumCookie

**Build your cookie empire on your NumWorks calculator!** Click, automate production, unlock powerful upgrades,
earn achievements and ascend to grow even faster. Your progress is saved so you can keep building your empire across
multiple sessions.

NumCookie is an idle / incremental game inspired by Cookie Clicker, made from scratch for the NumWorks keyboard and
its 320×240 screen. Its art, names, texts and code are original.

Version **1.0.0**. Made for the **NumWorks N0120**. Status: release candidate, **not published yet** (it waits for a
test on a real calculator, see [Supported models](#supported-models)).

<img src="docs/screenshots/bakery.png" width="640" alt="The bakery: the cookie on the left, the shop on the right">

## How to install it

You need the calculator, its USB cable and a computer with Chrome or Edge.

1. **Download** `numcookie.nwa` from [mynumgames.com](https://mynumgames.com) (once it is published there), or build
   it yourself (see [Building](#building)).
2. **Plug** the calculator into the computer with the USB cable.
3. **Open** [my.numworks.com/apps](https://my.numworks.com/apps) and follow the steps to send the file to the
   calculator.
4. **Play:** press the Home key and open **NumCookie**.

## What's inside

- **The big cookie.** Press **OK** to bake. Every click pops a little "+N" so you see what it earned.
- **12 buildings** that bake for you: Auto Cursor, Bakery Assistant, Cookie Farm, Sugar Mine, Cookie Factory,
  Cookie Bank, Ancient Oven, Research Lab, Dimensional Portal, Time Machine, Quantum Reactor and Cosmic Generator.
  Each one costs 15% more than the last; the next one stays a **???** until you own the one before.
- **Buy ×1, ×10 or MAX** (Shift). MAX buys as many as you can afford, worked out in one go.
- **79 upgrades** that unlock as you play: ×2 for each building (at 1, 5, 25 and 50 owned), stronger clicks, clicks
  that earn a share of your production, flavours that raise all production, the Many Hands cursors, building
  synergies, cheaper buildings, better golden cookies, stronger prestige. The game writes each description from the
  real numbers, so what you read is what you get.
- **Golden cookies.** Every 1½ to 3½ minutes one appears for 13 seconds. Press **Alpha** to catch it:
  - **LUCKY**: an instant reward (15% of your bank, at most 15 minutes of production);
  - **FRENZY**: production ×7 for 30 s;
  - **CLICK STORM**: clicks ×20 for 15 s;
  - **DISCOUNT**: buildings 25% cheaper for 30 s;
  - **SUGAR RUSH**: production and clicks ×3 for 20 s.

  Active effects are listed under the cookie with their seconds left and a bar. Catching the same effect again
  restarts its timer; it never multiplies itself. Everything together is at most ×21 production.
- **43 achievements**, two of them secret. Each one adds 1% production, forever.
- **Prestige.** Once you have baked 10 billion cookies in total you can **ascend**: your bakery starts over, and you
  keep everything else. Each prestige level adds **25% production**. Levels also give heavenly chips to spend on 10
  permanent heavenly upgrades (Angel Fingers, Starter Kit, Golden Aura, Infinite Oven...). Ascending asks twice, with
  CANCEL selected by default, and lists what is reset and what is kept.
- **Statistics** of everything you did, and a **controls** page.

<img src="docs/screenshots/golden_cookie.png" width="320" alt="A golden cookie to catch with Alpha"> <img src="docs/screenshots/upgrades.png" width="320" alt="The upgrade shop">

<img src="docs/screenshots/achievements.png" width="320" alt="Achievements"> <img src="docs/screenshots/prestige.png" width="320" alt="Prestige and heavenly upgrades">

## Controls

| Key | What it does |
| --- | --- |
| **OK** | Click the cookie |
| **Up / Down** | Choose in the shop and in menus (hold to scroll) |
| **Left / Right** | Switch between buildings and upgrades |
| **EXE** | Buy the chosen building or upgrade |
| **Shift** | Buy ×1, ×10 or MAX |
| **Alpha** | Catch a golden cookie |
| **Back** | Menu: achievements, prestige, statistics, controls, save, quit to title |
| **Var** | Achievements |
| **Toolbox** | Statistics |
| **Home** | Save and quit |

A held key never buys twice and never clicks twice: only fresh presses count. Arrows repeat when held.

## Saving

Your bakery is saved on the calculator, in two files named `numcookie1.sav` and `numcookie2.sav`:

- **when you quit** with Home (or On/Off), or with QUIT TO TITLE;
- **every 30 seconds** while you play;
- **2 seconds after** a purchase, an achievement, a golden cookie or a heavenly upgrade (several in a row make one
  save);
- **at once** when you ascend, start a new game, or pick SAVE NOW in the menu.

The two files are written in turn, each with a check value, so if the newest one is ever damaged the game loads the
other one and tells you on the title screen. If both are damaged, or a file comes from a newer NumCookie, nothing is
overwritten until you choose NEW GAME and confirm twice. [`docs/SAVE_FORMAT.md`](docs/SAVE_FORMAT.md) has the details.

**What a save survives, and what it does not.** The calculator keeps its files in memory while it is switched off,
so your bakery is still there after you turn it off and on (this is the case the N0120 test checks). Like every
calculator file (Python scripts included), it is **lost** if the calculator is **reset** (the button on the back),
runs completely out of battery, has its software updated in a way that clears the files, or enters **exam mode**.
Cookies are **not** baked while the game is closed: the calculator has no clock an app can rely on, so the game does
not invent offline production. Golden cookie timers and effects are saved too: they pause while the game is closed
and go on when you come back.

## Known limitations

- **Not yet tested on a real calculator.** Everything below was tested on a computer: the game logic and save code,
  the real calculator build in an emulator. See [Supported models](#supported-models).
- No sound (NumWorks calculators have no speaker).
- No production while the game is closed (see above).
- Each building stops at 1,000 owned. Amounts stop at 10^300 cookies; numbers past 10^36 are written like `1.23e45`.
- Upper case text only (the game's pixel font).

## Supported models

| Model | Build | Emulator | Real calculator |
| --- | --- | --- | --- |
| N0120 | `numcookie.nwa` | played, saved, relaunched, restored (`make emu`) | **not tested yet** |
| N0115 | same file | not emulated | not tested |
| N0110 | same file | not emulated | not tested |

The same file is meant for every model (it finds the calculator's files the way NumPlay's games do), but only the
N0120 layout has been run, in an emulator. [`docs/N0120_TEST_PLAN.md`](docs/N0120_TEST_PLAN.md) is the test a person
runs on a real N0120 before release.

## Building

The game builds with the same tools as the other Num Games games (`games/template/AGENT.md`): `arm-none-eabi-gcc`,
GNU make, a host `gcc`, Node (for `nwlink`) and Python 3 with numpy and Pillow (art and screenshots).

```bash
make assets            # regenerate the art (tools/gen_assets.py); the result is committed
make test              # unit tests, balance simulation, every tests/*.txt script, screenshots in build/shots
make build check size  # build/numcookie.nwa, the installer's check, RAM report
make emu               # the real .nwa in the ARM emulator, 4 launches sharing one storage (needs unicorn, pyelftools)
```

`make test` runs:

- `tests/unit/test_main.c`: the rules and the save code, with a fake storage that can be missing, full, damaged or
  cut short (36 tests);
- `tests/unit/balance.c`: bot players over 5 minutes to 24 hours of game time (17 targets, [`docs/BALANCE.md`](docs/BALANCE.md));
- `tests/*.txt`: the whole game in the simulator, driven by keys (every screen, saving and loading, damaged saves,
  storage problems, ascension, held keys, random keys).

[`docs/TESTING.md`](docs/TESTING.md) lists what each test covers and the latest results.

## Files

| Path | What it is |
| --- | --- |
| `src/econ.c`, `src/econ.h` | the rules: production, prices, upgrades, achievements, golden cookies, prestige |
| `src/data.c` | every building, upgrade, achievement and heavenly upgrade, as data (append only: it is part of the save) |
| `src/num.c` | large numbers: saturating maths and `1.23M`-style text |
| `src/save.c` | the save records |
| `src/game.c` | screens, keys, the saving schedule, drawing |
| `src/main.c`, `gfx.*`, `platform_*` | from the Num Games template |
| `tools/gen_assets.py` | all the art, drawn in code |
| `tools/savetool.py` | reads save records, separately from the C code |
| `tools/emu_check.py` | runs the real `.nwa` in `brand/tools/emu.py` |
| `catalog.json` | the game's metadata for the site |

## Credits and licence

Made for [Num Games](https://mynumgames.com) by the NumGames team. Inspired by *Cookie Clicker* (by Orteil and Opti):
the idea of clicking a cookie and buying buildings, nothing else. Every picture, name, text and line of code here is
original. The platform layer, build and simulator come from the Num Games game template;
`games/common/epsilon_app.h` and `epsilon_files.h` (Home key guard and saving on the calculator) come from NumPlay by
Mason Chen and are GPL-3.0, so NumCookie is GPL-3.0 too ([`LICENSES/GPL-3.0.txt`](LICENSES/GPL-3.0.txt)): keep this
source available wherever the `.nwa` is published. The Num Games intro card uses the Handjet font (SIL Open Font
License, `brand/fonts/`).
