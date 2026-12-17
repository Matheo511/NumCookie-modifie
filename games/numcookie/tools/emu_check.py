#!/usr/bin/env python3
"""Runs the real calculator build (build/numcookie.nwa) in the repository's ARM emulator (brand/tools/emu.py, from
NumPlay; needs `pip install unicorn pyelftools`) over four launches that share one emulated storage, the way a
calculator keeps its storage while it is switched off:

  1. first launch: intro card, NEW GAME, 30 clicks, one Auto Cursor bought (a second press finds it too dear),
     quit with HOME;
  2. relaunch: the title offers CONTINUE, the bakery is back, quit with HOME;
  3. relaunch: 25 clicks, a second Auto Cursor, then the emulation simply stops (no HOME, nothing saved on the
     way out);
  4. relaunch: the purchase of launch 3 is there (saved by the 2-second save after a purchase).

After each launch the save records are read from the storage with tools/savetool.py, a decoder written apart from
the C code, and compared with what the game did. The emulator also watches for what would break a real calculator:
unaligned multi-word loads from the storage, writes to flash, changes to the firmware's RAM, an unknown system call,
a CPU fault, and RAM left dirty at exit.

The emulator is not a calculator: its clock is a rough instruction count at 216 MHz, and it models the N0120's
memory layout only. Frame rates printed here are estimates. Passing this is not a hardware test.

Usage: python tools/emu_check.py [--nwlink PATH] [--out build/emu]
"""
import argparse
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(ROOT, "..", "..", "brand", "tools"))
sys.path.insert(0, HERE)
import emu  # noqa: E402
import savetool  # noqa: E402

KNOWN_SVC = (1, 2, 3, 4, 10, 13, 15, 16, 18, 19, 20, 21, 23, 30, 32, 33, 34, 45, 48, 49, 50, 52)


def taps(key, start, count, period=140, hold=60):
    return [(start + i * period, start + i * period + hold, key) for i in range(count)]


def read_u32(calc, name):
    if name not in calc.symbols:
        return None
    return struct.unpack("<I", bytes(calc.uc.mem_read(calc.symbols[name] & ~1, 4)))[0]


class Run:
    def __init__(self, a):
        self.a = a
        self.ok = True
        self.storage = os.path.join(a.out, "storage.bin")
        if os.path.exists(self.storage):
            os.remove(self.storage)

    def fail(self, msg):
        print(f"  FAIL: {msg}")
        self.ok = False

    def launch(self, name, keys, shots, until_ms, expect_exit):
        print(f"== launch {name}")
        calc = emu.Calculator(self.a.nwa, storage_file=self.storage, nwlink=os.path.abspath(self.a.nwlink))
        calc.enable_checks()
        calc.keys = [(s, e, emu.KEYS[k]) for s, e, k in keys]
        calc.pending_shots = sorted((t, os.path.join(self.a.out, f"{name}_{n}.png")) for t, n in shots.items())
        try:
            calc.run(until_ms)
        except RuntimeError as err:
            self.fail(str(err))
            return None, None
        frames = read_u32(calc, "perf_frames")
        busy = calc.now_ms - calc.slept_ms
        if frames:
            print(f"  {calc.now_ms:.0f} ms emulated, {frames} frames: about {frames * 1000 / calc.now_ms:.0f} fps "
                  f"(emulated 216 MHz)")
        if expect_exit and not calc.exited:
            self.fail("the app did not quit on HOME")
        if not expect_exit and calc.exited:
            self.fail(f"the app stopped at {calc.now_ms:.0f} ms")
        if calc.exited and not calc.app_ram_clean():
            self.fail("the app's RAM was not cleared at exit (games/common/epsilon_app.h)")
        unknown = [n for n in calc.svc_counts if n not in KNOWN_SVC]
        if unknown:
            self.fail(f"unknown system calls {unknown}")
        if calc.violations:
            self.fail(f"{len(calc.violations)} violations, first: {calc.violations[0]}")
        changed = calc.firmware_ram_changes()
        if changed:
            self.fail(f"firmware RAM changed at {len(changed)} places, first {changed[0]:#x}")
        print(f"  stack used: {calc.stack_used()} bytes; system calls: {sorted(calc.svc_counts)}")
        storage = open(self.storage, "rb").read()
        names = [n for n, _ in savetool.records(storage)]
        print(f"  storage records: {names}")
        rec_name, rec = savetool.newest(storage)
        if rec:
            print(f"  newest save: {rec_name} gen {rec['gen']}: bank {rec['bank']:.1f}, clicks {rec['clicks_all']}, "
                  f"owned {rec['owned'][:3]}, play {rec['ticks_all'] / 60:.1f} s")
            for n, content in savetool.records(storage):
                if n in savetool.NAMES and "error" in savetool.decode(content):
                    self.fail(f"{n} does not decode: {savetool.decode(content)['error']}")
        return calc, rec


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--nwa", default=os.path.join(ROOT, "build", "numcookie.nwa"))
    ap.add_argument("--nwlink", default=os.path.join(ROOT, "node_modules", ".bin",
                                                     "nwlink.cmd" if os.name == "nt" else "nwlink"))
    ap.add_argument("--out", default=os.path.join(ROOT, "build", "emu"))
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    r = Run(a)

    # 1. first launch: NEW GAME, 30 clicks, one Auto Cursor (15); the second press finds 18 too dear; HOME
    keys = [(2000, 2080, "ok")] + taps("ok", 2600, 30) + [(7000, 7080, "exe"), (7400, 7480, "exe"), (9000, 9100, "home")]
    calc, rec1 = r.launch("1_first", keys, {600: "intro", 1700: "title", 4000: "clicking", 8200: "bought"}, 11000, True)
    if rec1:
        if rec1["clicks_all"] != 30:
            r.fail(f"30 clicks pressed, {rec1['clicks_all']} saved")
        if rec1["owned"][0] != 1:
            r.fail(f"one Auto Cursor bought, {rec1['owned'][0]} saved")
        if not 15 <= rec1["bank"] < 18:
            r.fail(f"bank {rec1['bank']} (30 cookies - 15 + a little production, less than the 18 of a second one)")
    else:
        r.fail("no save record after launch 1")

    # 2. relaunch: CONTINUE, look, HOME
    keys = [(2000, 2080, "ok"), (4000, 4100, "home")]
    calc, rec2 = r.launch("2_continue", keys, {1700: "title_continue", 3000: "resumed"}, 6000, True)
    if rec1 and rec2:
        if rec2["clicks_all"] != rec1["clicks_all"] or rec2["owned"] != rec1["owned"]:
            r.fail("the bakery changed between launches")
        if rec2["gen"] <= rec1["gen"] or rec2["ticks_all"] <= rec1["ticks_all"] or rec2["bank"] < rec1["bank"]:
            r.fail("launch 2 did not save its play time on HOME")
        if rec2["achievements"] != rec1["achievements"] and not set(rec1["achievements"]) <= set(rec2["achievements"]):
            r.fail("achievements were lost")

    # 3. relaunch: CONTINUE, 25 clicks, buy a second cursor (18), then the emulation just stops (no HOME)
    keys = [(2000, 2080, "ok")] + taps("ok", 2500, 25) + [(6600, 6680, "exe")]
    calc, rec3 = r.launch("3_abrupt", keys, {7000: "before_stop"}, 9500, False)
    if rec2 and rec3:
        if rec3["owned"][0] != rec2["owned"][0] + 1:
            r.fail(f"the purchase made 3 s before the stop was not saved (owned {rec3['owned'][0]})")
        if rec3["clicks_all"] != rec2["clicks_all"] + 25:
            r.fail(f"clicks {rec3['clicks_all']}, expected {rec2['clicks_all'] + 25}")

    # 4. relaunch: the purchase is there; the title shows it
    keys = [(2000, 2080, "ok"), (3500, 3600, "home")]
    calc, rec4 = r.launch("4_after_stop", keys, {1700: "title", 2800: "resumed"}, 5500, True)
    if rec3 and rec4 and (rec4["owned"] != rec3["owned"] or rec4["clicks_all"] != rec3["clicks_all"]):
        r.fail("launch 4 did not find the bakery of launch 3")

    print("PASS" if r.ok else "FAIL")
    sys.exit(0 if r.ok else 1)


if __name__ == "__main__":
    main()
