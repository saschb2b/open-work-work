"""#2936 prototype: three hidden instances on 127.0.0.1 (Host, Anna, Bert) and one computer player.

  python hand.py exit NAME [MAP [SECONDS]]    the host hands the game over and quits
  python hand.py crash NAME [MAP [SECONDS]]   the host leaves a copy, plays 20 s on and is killed
  python hand.py double NAME [MAP [SECONDS]]  as exit, but the next host is killed while it loads

Every player's workers get orders before the hand-over: gold, a walk across the map and two queued legs, and a Peasant in
training. HM_STATE lines (g_hm_state.c) list units, orders, resources and timers when the save is written and when it has
been read, before the first frame; the run compares them. Afterwards Bert orders a worker, to see that his play counts.
Writes build/research/runs/NAME.json.
"""
import json, os, re, sys, time
from pathlib import Path
from meas import Game, RUNS, oww

ORDERS = os.environ.get("HM_ORDERS", "1") == "1"  # off for maps without workers and gold mines
STATE = os.environ.get("HM_STATE", "1") == "1"  # 0 for timings: listing every unit takes longer than the save
PORT = int(os.environ.get("HM_PORT", "27910"))
COMPUTERS = [int(p) for p in os.environ.get("HM_COMPUTERS", "3").split(",")]  # the computer players' map player numbers


def events(g):
    """Every line that carries the machine's clock, (ms, text)."""
    return [(float(t), text) for t, text in re.findall(r"HM t=([\d.]+) (.*)", g.log())]


def state(g, when):
    """The newest HM_STATE block `when` ("saved" or "loaded") as {(kind, number): {field: text}} and its end line."""
    blocks = re.findall(rf"((?:HM_STATE {when} (?!end).*\n)+)HM_STATE {when} end (.*)", g.log())
    if not blocks: return {}, ""
    rows = {}
    for line in blocks[-1][0].splitlines():
        kind, number, rest = re.match(rf"HM_STATE {when} (\w+) (\d+) (.*)", line).groups()
        rows[kind, int(number)] = {**dict(re.findall(r"(\w+)=(\S+)", rest)), "type": rest.split()[0]}
    return rows, blocks[-1][1]


def compare(a, b):
    """Differences between two state blocks, {(kind, number): {field: (before, after)}}."""
    out = {}
    for key in sorted({*a, *b}):
        if key not in a or key not in b: out[key] = {"only": "before" if key in a else "after"}; continue
        diff = {f: (a[key][f], b[key].get(f)) for f in a[key] if a[key][f] != b[key].get(f)}
        if diff: out[key] = diff
    return out


def units(host):
    """The living units, {number: (type, player, x, y)}, from the `units` cheat in the host's log."""
    start = len(host.log())
    host.cmd("cmd units")
    host.wait(r"UNITS \d+", start)
    return {int(n): (c, int(p), int(x), int(y)) for n, c, p, x, y in
            re.findall(r"UNIT (\d+) (\S{4}) player=(\d+) x=(-?\d+) y=(-?\d+)", host.log()[start:])}


def give_orders(host, games, late):
    """For each of `games` (player 0..): two workers to gold, and when `late`, shortly before the hand-over, a third on
    a walk with two queued legs and a worker in training."""
    listed = units(host)
    mines = [(n, u) for n, u in listed.items() if u[0] == "ngol"]
    for player, g in enumerate(games):
        own = {n: u for n, u in listed.items() if u[1] == player}
        work = [n for n, u in own.items() if u[0] in ("hpea", "opeo", "uaco", "ewsp")]
        hall = [n for n, u in own.items() if u[0] in ("htow", "ogre", "unpl", "etol")]
        if len(work) < 3 or not hall: print("no workers for", player, own); continue
        x, y = own[hall[0]][2:]
        mine = min(mines, key=lambda m: (m[1][2] - x) ** 2 + (m[1][3] - y) ** 2)[0]
        if not late:
            g.cmd(f"cmd select {work[0]}", f"cmd smart {mine}"); time.sleep(0.5)
            g.cmd(f"cmd select {work[1]}", f"cmd smart {mine}"); continue
        g.cmd(f"cmd select {work[2]}", "cmd smartpoint 0 0", f"cmd smartpoint {x} {y} queue", "cmd smartpoint 500 500 queue")
        time.sleep(0.5)
        g.cmd(f"cmd select {hall[0]}", f"cmd button {own[work[0]][0]}")


def main():
    mode, name = sys.argv[1], sys.argv[2]
    map_path = sys.argv[3] if len(sys.argv) > 3 else "Maps/(4)LostTemple.w3m"
    mark = float(sys.argv[4]) if len(sys.argv) > 4 else 60
    local = Path(map_path)
    maps = [local] if local.is_absolute() else []
    if maps: map_path = f"Maps/Download/{local.name}"
    if STATE: os.environ["HM_STATE"] = "1"
    else: os.environ.pop("HM_STATE", None)  # the game only asks whether it is set
    oww.stop_on_signals()
    games, res = [], {"mode": mode, "map": Path(map_path).name}

    def inst(who, port, extra=()):
        g = Game(f"{name}/{who}", maps=maps, extra=["+set", "name", who, "+set", "game_port", str(port),
                                                    "+set", "sv_rejoin_pause", "1", *extra])
        games.append(g)
        return g

    try:
        host = inst("Host", PORT)
        host.cmd(f'lobby_start "{map_path}"', f"lobby_config 2 {3 + len(COMPUTERS)} hm", "lobby_slot 0 1 0 1 1 0 0 2 100 Host",
                 "lobby_slot 1 1 1 0 2 1 1 2 100 Open", "lobby_slot 2 1 2 0 3 2 2 2 100 Open",
                 *(f"lobby_slot {3 + i} 1 {p} 2 4 3 {p} 2 100 Computer" for i, p in enumerate(COMPUTERS)))
        host.wait("Lobby initialized")
        if not re.search(r"bound UDP 127\.0\.0\.1:", host.log()): raise RuntimeError("the host did not bind the loopback address")
        for i, who in enumerate(("Anna", "Bert")):
            g = inst(who, PORT + 11 + i, ["-connect", f"127.0.0.1:{PORT}", "+set", "cl_start_menu", "menu_ingame"])
            g.wait(r"CL_ParseLobbySetup: .*local_slot=[12] ", timeout=120)  # seated; the next one takes the next seat
        host.cmd(f'map "{map_path}"')
        for g in games: g.wait("CL_ParseFrame: first snapshot", timeout=240)
        anna, bert = games[1:]
        while host.time() < 5: time.sleep(0.2)
        if ORDERS: give_orders(host, games, False)
        while host.time() < mark - 8: time.sleep(0.2)
        if ORDERS: give_orders(host, games, True)
        while host.time() < mark: time.sleep(0.2)
        at = {g: len(g.log()) for g in games}
        if mode == "crash":
            host.cmd("hm_standby"); anna.wait("next host: has the copy", at[anna], 600)
            time.sleep(20); res["killed_at"] = host.time()
            begun = time.monotonic() * 1000; host.proc.kill()
        else:
            begun = time.monotonic() * 1000; host.cmd("hm_exit")
        if mode == "double":
            anna.wait("next host: taking over", at[anna], 600); anna.proc.kill()
            next_host, guests = bert, []
            try: bert.wait(r"next host: running|timed out|connection lost|host: goes on", at[bert], 120)
            except TimeoutError: res["bert"] = "still waits after 120 s"
        else:
            next_host, guests = anna, [bert]
            for g in (anna, bert): g.wait("client: first snapshot", at[g], 600)
        if "next host: running" in next_host.log():
            next_host.wait("next host: game frame", 0, 60)
            saved, end_a = state(host, "saved")
            loaded, end_b = state(next_host, "loaded")
            diff = compare(saved, loaded)  # before "kind" is added below
            for key, row in saved.items():  # trees have unit state too; "tree" keeps them out of the unit count
                row["kind"] = "tree" if row.get("p") == "27" and row["type"][1:] == "Tlt" or row["type"][2:] in ("lt", "tw") else key[0]
            kinds = lambda rows: {k: sum(1 for key in rows if saved.get(key, {"kind": key[0]})["kind"] == k)
                                  for k in ("unit", "tree", "player", "timer")}
            count = lambda field, none: sum(1 for key, row in saved.items() if row["kind"] == "unit" and row[field] != none)
            res["state"] = {"saved": end_a, "loaded": end_b, "compared": kinds(saved), "with_order": count("order", "0"),
                            "with_queue": count("queue", "0"), "building": count("build", "-1.000"), "damaged_or_mana": count("mp", "0.000"),
                            "different": kinds(diff), "differences": {f"{k[0]} {k[1]}": v for k, v in list(diff.items())[:20]}}
            if not STATE: del res["state"]
            a, wall = next_host.time(), time.monotonic(); time.sleep(5); b = next_host.time()
            res["runs"] = {"from": a, "to": b, "wall": round(time.monotonic() - wall, 1)}
            if ORDERS and guests:  # the guest's own order, seen by the next host
                mine = {n: u for n, u in units(next_host).items() if u[1] == 2 and u[0] in ("hpea", "opeo", "uaco", "ewsp")}
                worker = sorted(mine)[-1]
                guests[0].cmd(f"cmd select {worker}", "cmd smartpoint 0 0"); time.sleep(4)
                res["guest_order"] = {"before": mine[worker][2:], "after": units(next_host).get(worker, (0, 0, 0, 0))[2:]}
        marks = sorted((t, g.dir.name, text) for g in games for t, text in events(g) if t >= begun - 60000)
        marks = [m for m in marks if mode == "crash" or m[0] >= begun]
        res["events"] = [(round(t - begun, 1), who, text[:120]) for t, who, text in marks]
        res["load"] = os.getloadavg() if hasattr(os, "getloadavg") else None
        for t, who, text in res["events"]: print(f"{t / 1000:8.3f} s  {who:5} {text}")
        res["save"] = [dict(re.findall(r"(\w+)=([\d.]+)", line)) for line in re.findall(r"HM save: .*", host.log())]
        for g in games: res[g.dir.name] = re.findall(r"SV_Rejoin: .*|HM load: .*|.*timed out.*|SV_SendStorage: off.*", g.log())[-6:]
        print(json.dumps({k: v for k, v in res.items() if k != "events"}, indent=1))
    finally:
        for g in reversed(games):
            if g.proc.poll() is None: g.stop()
        res["exits"] = [(g.dir.name, g.proc.poll()) for g in games]
        (RUNS / f"{name}.json").write_text(json.dumps(res, indent=1))
        print("exits", res["exits"])


if __name__ == "__main__": main()
