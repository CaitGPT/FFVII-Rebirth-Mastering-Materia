"""List the Materia copies in a FINAL FANTASY VII REBIRTH save file, offline and read-only.

    python -I tools/read_materia.py <save.sav or .sav.gz> [--item 12002] [--diff other.sav]

The save is plain: the resident block starts at file offset 0x10, and its Materia copies are 4,096 records of 32 bytes
at +0xBFA58: +0 copy id (four parts of 1024 records: part * 10,000,000 + 600000 + index in the part; an unused one -1), +4 item UniqueId,
+8 cumulative AP, +0x10 level, +0x11 owner member (0x10 = not equipped). Names come from native/src/materia_data.hpp.
"""
from __future__ import annotations

import argparse
import gzip
import os
import re
import struct

BASE, RECORDS, COUNT, SIZE = 0x10, 0xBFA58, 4096, 32
OWNERS = {0: "Cloud", 1: "Barret", 2: "Tifa", 3: "Aerith", 4: "Red XIII", 5: "Yuffie", 6: "Cait Sith", 0x10: "-"}


def names() -> dict[int, tuple[str, int]]:
    path = os.path.join(os.path.dirname(__file__), "..", "native", "src", "materia_data.hpp")
    rows = re.findall(r'\{(\d+), "(M_\w+)", (\d+), (\d+), (true|false)\}', open(path, encoding="utf-8").read())
    return {int(i): (n, int(lv)) for i, n, lv, _, _ in rows}


def read(path: str) -> list[dict]:
    opener = gzip.open if path.endswith(".gz") else open
    with opener(path, "rb") as f:
        b = f.read(BASE + RECORDS + COUNT * SIZE)
    table = names()
    out = []
    for i in range(COUNT):
        at = BASE + RECORDS + i * SIZE
        cid, item, ap = struct.unpack_from("<iii", b, at)
        if cid != (i // 1024) * 10_000_000 + 600000 + i % 1024:
            continue
        name, lvmax = table.get(item, (f"item{item}", 0))
        out.append({"copy": cid, "item": item, "name": name, "ap": ap, "level": b[at + 0x10], "lv_max": lvmax,
                    "owner": OWNERS.get(b[at + 0x11], b[at + 0x11]),
                    "other_bytes_zero": not any(b[at + 12:at + 16]) and not any(b[at + 0x12:at + 32])})
    return out


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("save")
    ap.add_argument("--item", type=int)
    ap.add_argument("--diff")
    a = ap.parse_args()
    rows = read(a.save)
    if a.diff:
        before = {r["copy"]: r for r in read(a.diff)}
        after = {r["copy"]: r for r in rows}
        for cid in sorted(set(before) | set(after)):
            if before.get(cid) != after.get(cid):
                print("before", before.get(cid))
                print("after ", after.get(cid))
        return
    for r in rows:
        if a.item is None or r["item"] == a.item:
            print(r)
    print(f"{len(rows)} copies")


if __name__ == "__main__":
    main()
