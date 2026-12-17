#!/usr/bin/env python3
"""Reads NumCookie save records, independently of the C code (docs/SAVE_FORMAT.md).

  python tools/savetool.py STORAGE_FILE     lists the records in an Epsilon storage dump (tools/emu_check.py writes
                                            them) and decodes numcookie1.sav / numcookie2.sav
  python tools/savetool.py RECORD.sav       decodes one record

The emulator check imports decode() and records() to compare what the real ARM build wrote with what it shows.
"""
import struct
import sys
import zlib

MAGIC, VERSION, HDR, PAYLOAD_V1 = 0x314B434E, 1, 16, 160
NAMES = ("numcookie1.sav", "numcookie2.sav")
NB, NEFF = 12, 4


def records(storage):
    """(name, content) for every record of an Epsilon storage buffer (2-byte size, name, zero, content)."""
    out, p = [], 0
    while p + 2 <= len(storage):
        size, = struct.unpack_from("<H", storage, p)
        if size == 0:
            break
        end = storage.index(b"\0", p + 2)
        out.append((storage[p + 2:end].decode("latin1"), bytes(storage[end + 1:p + size])))
        p += size
    return out


def decode(rec):
    """A dict of the fields, or {'error': ...}."""
    if len(rec) < HDR:
        return {"error": "too short"}
    magic, version, plen, gen, crc = struct.unpack_from("<IHHII", rec, 0)
    if magic != MAGIC:
        return {"error": "bad magic"}
    if len(rec) != HDR + plen:
        return {"error": "bad length"}
    if zlib.crc32(rec[HDR:], zlib.crc32(rec[:12])) != crc:
        return {"error": "bad crc"}
    if version != VERSION or plen != PAYLOAD_V1:
        return {"error": f"version {version}"}
    p = HDR
    d = {"gen": gen}
    for k in ("bank", "baked_run", "baked_all", "baked_click", "prestige", "chips_spent"):
        d[k], = struct.unpack_from("<d", rec, p)
        p += 8
    for k in ("clicks_run", "clicks_all", "golden_all", "ascensions", "ticks_run", "ticks_all"):
        d[k], = struct.unpack_from("<I", rec, p)
        p += 4
    d["owned"] = list(struct.unpack_from("<12H", rec, p))
    p += 24
    d["upgrades"] = [i for i in range(80) if rec[p + i // 8] >> (i % 8) & 1]
    p += 10
    d["achievements"] = [i for i in range(48) if rec[p + i // 8] >> (i % 8) & 1]
    p += 6
    d["heaven"], = struct.unpack_from("<H", rec, p)
    p += 2
    d["rng"], d["gold_wait"], d["gold_life"] = struct.unpack_from("<III", rec, p)
    p += 12
    d["gold_x"], d["gold_y"] = rec[p], rec[p + 1]
    p += 2
    d["effects"] = list(struct.unpack_from("<4I", rec, p))
    p += 16
    d["buy_mode"], d["flags"] = rec[p], rec[p + 1]
    p += 2
    d["reserved_zero"] = not any(rec[p:p + 14])
    return d


def newest(storage):
    """(name, fields) of the valid NumCookie record with the highest generation, or (None, None)."""
    best = (None, None)
    for name, content in records(storage):
        if name in NAMES:
            d = decode(content)
            if "error" not in d and (best[1] is None or d["gen"] > best[1]["gen"]):
                best = (name, d)
    return best


def main():
    data = open(sys.argv[1], "rb").read()
    if data[:4] == struct.pack("<I", MAGIC):
        print(decode(data))
        return
    for name, content in records(data):
        print(f"{name}: {len(content)} bytes")
        if name in NAMES:
            for k, v in decode(content).items():
                print(f"    {k}: {v}")


if __name__ == "__main__":
    main()
