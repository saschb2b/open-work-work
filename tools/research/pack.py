"""#2936 measurements: how small a save gets with the codec the engine links (zlib), and how much two saves differ.

  python pack.py NAME SAVE [LATER SAVE...]   writes build/research/runs/NAME.json

Every level packs and unpacks SAVE 10 times, in memory, on one thread. Each LATER save of the same game is compared with
SAVE byte by byte: the share of changed bytes and 4 KB blocks, and the deflated size of the XOR of the two, which is what a
running copy would send. A block that moved counts as changed; no reordering is looked for.
"""
import json, os, statistics, sys, time, zlib
from pathlib import Path
from meas import RUNS, cpu_busy

TIMES, BLOCK = 10, 4096


def timed(call):
    start = time.perf_counter()
    out = call()
    return out, (time.perf_counter() - start) * 1000


def spread(ms): return {"median": round(statistics.median(ms), 1), "min": round(min(ms), 1), "max": round(max(ms), 1)}


def levels(raw):
    rows = []
    for level in (1, 3, 6, 9):
        packs = [timed(lambda: zlib.compress(raw, level)) for _ in range(TIMES)]
        packed = packs[0][0]
        unpacks = [timed(lambda: zlib.decompress(packed)) for _ in range(TIMES)]
        if unpacks[0][0] != raw: raise RuntimeError(f"level {level} does not unpack to the same save")
        rows.append({"level": level, "bytes": len(packed), "ratio": round(len(raw) / len(packed), 1),
                     "pack_ms": spread([ms for _, ms in packs]), "unpack_ms": spread([ms for _, ms in unpacks])})
    return rows


def difference(a, b):
    size = max(len(a), len(b))
    x = (int.from_bytes(a.ljust(size, b"\0"), "little") ^ int.from_bytes(b.ljust(size, b"\0"), "little")).to_bytes(size, "little")
    blocks = [x[i:i + BLOCK] for i in range(0, size, BLOCK)]
    changed = [b[i * BLOCK:(i + 1) * BLOCK] for i, block in enumerate(blocks) if block.count(0) != len(block)]
    packed, ms = timed(lambda: zlib.compress(x, 1))
    return {"bytes": len(b), "longer_by": len(b) - len(a), "changed_bytes": size - x.count(0), "changed_blocks": len(changed),
            "blocks": len(blocks), "changed_blocks_raw": sum(map(len, changed)),
            "changed_blocks_deflate1": len(zlib.compress(b"".join(changed), 1)), "xor_deflate1": len(packed),
            "xor_deflate6": len(zlib.compress(x, 6)), "xor_pack_ms": round(ms, 1), "whole_deflate1": len(zlib.compress(b, 1))}


def main():
    name, paths = sys.argv[1], [Path(p) for p in sys.argv[2:]]
    raw = paths[0].read_bytes()
    res = {"save": paths[0].name, "bytes": len(raw), "zlib": zlib.ZLIB_RUNTIME_VERSION, "runs": TIMES,
           "busy": round(cpu_busy(2), 3), "load": os.getloadavg() if hasattr(os, "getloadavg") else None,
           "levels": levels(raw), "later": {p.name: difference(raw, p.read_bytes()) for p in paths[1:]}}
    RUNS.mkdir(parents=True, exist_ok=True)
    (RUNS / f"{name}.json").write_text(json.dumps(res, indent=1), newline="\n")
    print(json.dumps(res, indent=1))


if __name__ == "__main__": main()
