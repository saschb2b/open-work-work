"""#2936 measurements: how long the existing save transfer takes over the loopback address, raw and deflated.

  python send.py NAME [MAP [SECONDS [RUNS]]]   a host and one guest; writes build/research/runs/NAME.json

The host saves once at game second SECONDS, then offers that file and its deflated copy RUNS times each. The time runs from
the offer to the moment the guest has the file checked and in place, both on the machine's monotonic clock. Loopback has no
round-trip time of its own: what is left is the two games' own pace, one request a frame.
"""
import json, os, re, statistics, sys, time
from pathlib import Path
from meas import Game, RUNS, cpu_busy, oww
from hand import PORT


def main():
    name = sys.argv[1]
    map_path = sys.argv[2] if len(sys.argv) > 2 else "Maps/(4)LostTemple.w3m"
    mark, runs = float(sys.argv[3]) if len(sys.argv) > 3 else 60, int(sys.argv[4]) if len(sys.argv) > 4 else 10
    oww.stop_on_signals()
    games, res = [], {"map": Path(map_path).name, "seconds": mark, "sends": {}}
    try:
        host = Game(f"{name}/Host", extra=["+set", "name", "Host", "+set", "game_port", str(PORT)])
        games.append(host)
        host.cmd(f'lobby_start "{map_path}"', "lobby_config 2 4 hm", "lobby_slot 0 1 0 1 1 0 0 2 100 Host",
                 "lobby_slot 1 1 1 0 2 1 1 2 100 Open", "lobby_slot 2 1 2 2 3 2 2 2 100 Computer",
                 "lobby_slot 3 1 3 2 4 3 3 2 100 Computer")
        host.wait("Lobby initialized")
        if not re.search(r"bound UDP 127\.0\.0\.1:", host.log()): raise RuntimeError("the host did not bind the loopback address")
        guest = Game(f"{name}/Anna", extra=["+set", "name", "Anna", "+set", "game_port", str(PORT + 11),
                                            "-connect", f"127.0.0.1:{PORT}", "+set", "cl_start_menu", "menu_ingame"])
        games.append(guest)
        guest.wait(r"CL_ParseLobbySetup: .*local_slot=1 ", timeout=120)
        host.cmd(f'map "{map_path}"')
        for g in games: g.wait("CL_ParseFrame: first snapshot", timeout=240)
        while host.time() < mark: time.sleep(0.2)
        host.cmd("hm_save raw 1"); host.wait("HM command: raw")
        host.cmd("hm_pack raw packed"); host.wait("host: packed raw", 0, 60)
        res["busy"], res["load"] = round(cpu_busy(2), 3), os.getloadavg() if hasattr(os, "getloadavg") else None
        for what in ("raw", "packed"):
            times, size = [], 0
            for _ in range(runs):
                at_host, at_guest = len(host.log()), len(guest.log())
                host.cmd(f"hm_send {what}")
                begun = float(host.wait(rf"HM t=([\d.]+) host: offering {what}", at_host).group(1))
                done = guest.wait(r"HM t=([\d.]+) guest: stored (\d+) bytes", at_guest, 600)
                times.append(round(float(done.group(1)) - begun, 1)); size = int(done.group(2))
                time.sleep(0.5)
            res["sends"][what] = {"bytes": size, "ms": times, "median": statistics.median(times), "min": min(times), "max": max(times),
                                  "MB_per_s": round(size / 1e3 / statistics.median(times), 1)}
        print(json.dumps(res, indent=1))
    finally:
        for g in reversed(games):
            if g.proc.poll() is None: g.stop()
        (RUNS / f"{name}.json").write_text(json.dumps(res, indent=1), newline="\n")


if __name__ == "__main__": main()
