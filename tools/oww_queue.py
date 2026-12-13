"""Choose work from live GitHub issues. Local leases coordinate this clone's worktrees."""
from collections import Counter
from contextlib import closing
import json
import re
import sqlite3
import time

import oww


LANES = ("tools", "network", "jass", "ai", "ui", "gameplay")
WEIGHTS = {"ui": 30, "jass": 20, "gameplay": 20, "measure": 15, "network": 10, "tools": 5}
LEASE = 2 * 60 * 60
LINK = re.compile(r"\b(?:fix(?:es|ed)?|close[sd]?|resolve[sd]?|part of)\s+#(\d+)\b", re.I)
PROBE = re.compile(r"tools/parity/probes/([\w-]+\.j)\b")
SOURCE = re.compile(r"\b[\w-]+\.[ch]\b")


def fetch():
    # The issues endpoint includes pull requests, including drafts, in the same pagination.
    result = oww.run_owned(["gh", "api", "--paginate", "--slurp",
                            "repos/{owner}/{repo}/issues?state=open&per_page=100"], cwd=oww.ROOT, timeout=60)
    if result.returncode:
        raise ValueError(f"GitHub issues: {result.stderr.strip()}")
    return [item for page in json.loads(result.stdout) for item in page]


def plan(items):
    links, busy, groups = {}, {}, {}
    for item in items:
        if "pull_request" in item:
            for number in LINK.findall(item["title"] + "\n" + (item["body"] or "")):
                links[int(number)] = f"PR #{item['number']}"
    for item in sorted(items, key=lambda x: x["number"]):
        labels = {label["name"] for label in item["labels"]}
        if "pull_request" in item or not labels.intersection({"parity", "bug"}):
            continue
        number = item["number"]
        if number in links:
            busy[number] = links[number]
        elif item["assignees"]:
            busy[number] = ", ".join(user["login"] for user in item["assignees"])
        if number in busy:
            continue
        area = next((name for name in LANES if name in labels), "other")
        lane = "measure" if "needs-measurement" in labels else area
        priority = 0 if "priority:high" in labels else 2 if "priority:low" in labels else 1
        text = item["title"] + "\n" + (item["body"] or "")
        probe, source = PROBE.search(text), SOURCE.search(text)
        topic = probe[1] if probe else source.group() if source else f"#{number}"
        group = groups.setdefault((lane, area, topic), dict(lane=lane, area=area, topic=topic,
                                  priority=priority, ids=[], titles=[]))
        group["priority"] = min(priority, group["priority"])
        group["ids"].append(number)
        group["titles"].append(item["title"])
    return sorted(groups.values(), key=lambda g: (g["priority"], g["ids"][0])), busy


def pool(lane):
    return "gameplay" if lane == "ai" else lane


def dispatch(db, groups, owner, lane, now):
    """Reserve one bundle atomically. Repeating a claim renews it until release or expiry."""
    with closing(sqlite3.connect(db)) as conn, conn:
        conn.execute("BEGIN IMMEDIATE")
        conn.execute("CREATE TABLE IF NOT EXISTS leases (owner TEXT PRIMARY KEY, expires INTEGER, batch TEXT)")
        conn.execute("DELETE FROM leases WHERE expires <= ?", (now,))
        if lane == "release":
            conn.execute("DELETE FROM leases WHERE owner = ?", (owner,))
            return None
        held = set()
        active = Counter()
        for who, raw in conn.execute("SELECT owner, batch FROM leases"):
            batch = json.loads(raw)
            overlap = [g for g in groups if set(g["ids"]).intersection(batch["ids"])]
            for group in overlap:
                group["owner"] = who
            if lane and owner == who:
                if len(overlap) != 1 or overlap[0]["lane"] != batch["lane"]:
                    raise ValueError("claimed work changed or has a PR, use --release before claiming again")
                old = overlap[0]
                remaining = [(n, title) for n, title in zip(old["ids"], old["titles"]) if n in batch["ids"]]
                renewed = dict(old, ids=[n for n, _ in remaining], titles=[t for _, t in remaining])
                conn.execute("UPDATE leases SET expires = ?, batch = ? WHERE owner = ?",
                             (now + LEASE, json.dumps(renewed), owner))
                return renewed
            held.update(batch["ids"])
            active[pool(batch["lane"])] += 1
        if not lane:
            return None
        available = [g for g in groups if lane in ("auto", g["lane"]) and held.isdisjoint(g["ids"])]
        if not available:
            return None

        def rank(group):
            name = pool(group["lane"])
            load = (active[name] + 1) / WEIGHTS.get(name, 5)
            return group["priority"], load, group["ids"][0]

        chosen = min(available, key=rank)
        conn.execute("INSERT INTO leases VALUES (?, ?, ?)", (owner, now + LEASE, json.dumps(chosen)))
        return chosen


def describe(group):
    numbers = " ".join(f"#{n}" for n in group["ids"])
    owner = f" [claimed by {group['owner']}]" if "owner" in group else ""
    level = ("high", "normal", "low")[group["priority"]]
    topic = "" if group["topic"].startswith("#") else "/" + group["topic"]
    return f"{level} {group['lane']}{topic} {numbers}{owner}  {group['titles'][0]}"


def run(args):
    root = (oww.main_checkout() or oww.ROOT) / "build"
    root.mkdir(exist_ok=True)
    db = root / "parity-queue.sqlite"
    if args.release:
        dispatch(db, [], str(oww.ROOT), "release", time.time())
        print("No queue claim held by this worktree.")
        return 0
    groups, busy = plan(fetch())
    picked = dispatch(db, groups, str(oww.ROOT), args.claim, time.time())
    log = oww.keep_log("parity-queue", json.dumps(dict(groups=groups, busy=busy), indent=2))
    if args.claim:
        lines = [describe(picked), *picked["titles"][1:]] if picked else [f"No available work for {args.claim}"]
    else:
        lines = [describe(group) for group in groups]
    print("\n".join(lines).encode("ascii", "backslashreplace").decode())
    print(f"{len(groups)} groups, {len(busy)} assigned or linked to open PRs. Details: {log}")
    return 0
