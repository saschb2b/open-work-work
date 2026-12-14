#!/usr/bin/env python3
"""tools/oww.py tick MAP --hash: whether two runs of one map played the same game, and where they went apart
(docs/games/warcraft-3/server-tick.md#same-game-every-run).

The game prints, with `wc3_state_hash 2` (core/g_state_hash.c), one `WC3 state hash:` line a frame (the hash of every
edict in use and of both random streams) and one `WC3 state edict:` line for each edict whose hash changed that frame.
Up to the first frame whose hashes differ the runs agree, so the edicts that changed differently in that frame are
the ones that went apart; when none did, only a random stream did (a draw nothing has shown yet).
"""
from __future__ import annotations

import re

FRAME = re.compile(r"WC3 state hash: frame=(\d+) hash=(\w+) rand=(\w+) direct=(\w+) units=(\d+) edicts=(\d+)")
EDICT = re.compile(r"WC3 state edict: frame=(\d+) n=(\d+) (.*)")


def parse(lines: list[str]) -> tuple[dict[int, dict[str, str]], dict[int, dict[int, str]]]:
    """Each frame's hash line by frame, and each frame's changed edicts by number (the rest of their line)."""
    frames: dict[int, dict[str, str]] = {}
    edicts: dict[int, dict[int, str]] = {}
    for line in lines:
        if m := FRAME.search(line):
            frames[int(m[1])] = dict(zip(("hash", "rand", "direct", "units", "edicts"), m.groups()[1:]))
        elif m := EDICT.search(line):
            edicts.setdefault(int(m[1]), {})[int(m[2])] = m[3]
    return frames, edicts


def compare(a: tuple, b: tuple, names: tuple[str, str] = ("run 1", "run 2"), shown: int = 8) -> tuple[bool, list[str]]:
    """(same, report): the first frame both runs hashed differently and what differed in it."""
    (fa, ea), (fb, eb) = a, b
    common = sorted(set(fa) & set(fb))
    if not common:
        return False, [f"no frame in common: {len(fa)} and {len(fb)} hashed frames (wc3_state_hash set? map loaded?)"]
    first = next((f for f in common if fa[f]["hash"] != fb[f]["hash"]), None)
    if first is None:
        return True, [f"{names[0]} and {names[1]} match on all {len(common)} frames ({common[0]}-{common[-1]})"]
    ra, rb = fa[first], fb[first]
    out = [f"{names[1]} first differs from {names[0]} at frame {first} (of {common[0]}-{common[-1]}): "
           f"units {ra['units']}/{rb['units']}, edicts {ra['edicts']}/{rb['edicts']}"]
    da, db = ea.get(first, {}), eb.get(first, {})
    diff = sorted(n for n in set(da) | set(db) if da.get(n) != db.get(n))
    for n in diff[:shown]:
        out += [f"  edict {n}: {names[0]} {da.get(n, '(unchanged)')}", f"  {' ' * len(str(n))}       "
                f"{names[1]} {db.get(n, '(unchanged)')}"]
    if len(diff) > shown:
        out.append(f"  ... {len(diff) - shown} more edicts")
    if not diff:
        out.append(f"  no edict differs: only the random streams (rand {ra['rand']}/{rb['rand']}, "
                   f"direct {ra['direct']}/{rb['direct']})")
    return False, out
