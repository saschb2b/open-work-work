"""#2997: how often a LAN game strands a guest at its start. A host and two guests on 127.0.0.1, started as soon as the
second guest sits; HM_NET logs every sequenced packet.

  python start.py NAME RUNS [DELAY]   DELAY seconds between the last guest's seat and the start
"""
import os, re, sys, time
from meas import Game, oww
from hand import PORT


def start(name, delay):
    """True when both guests asked for the game within 15 s of the start."""
    games = []
    try:
        host = Game(f"{name}/Host", extra=["+set", "name", "Host", "+set", "game_port", str(PORT)])
        games.append(host)
        host.cmd('lobby_start "Maps/(4)LostTemple.w3m"', "lobby_config 2 4 hm", "lobby_slot 0 1 0 1 1 0 0 2 100 Host",
                 "lobby_slot 1 1 1 0 2 1 1 2 100 Open", "lobby_slot 2 1 2 0 3 2 2 2 100 Open", "lobby_slot 3 1 3 2 4 3 3 2 100 Computer")
        host.wait("Lobby initialized")
        for i, who in enumerate(("Anna", "Bert")):
            g = Game(f"{name}/{who}", extra=["+set", "name", who, "+set", "game_port", str(PORT + 11 + i),
                                             "-connect", f"127.0.0.1:{PORT}", "+set", "cl_start_menu", "menu_ingame"])
            games.append(g)
            g.wait(r"CL_ParseLobbySetup: .*local_slot=[12] ", timeout=120)
        host.wait("SV_MapTransfer: Bert has the map", timeout=60)  # before that, `map` only says who it waits for
        time.sleep(delay)
        host.cmd('map "Maps/(4)LostTemple.w3m"')
        host.wait("Server initialized", timeout=60)
        end = time.time() + 15
        while time.time() < end and not all("signon asks for configstrings" in g.log() for g in games[1:]): time.sleep(0.1)
        return [g.dir.name for g in games[1:] if "signon asks for configstrings" not in g.log()]
    finally:
        for g in reversed(games):
            if g.proc.poll() is None: g.proc.kill(); g.proc.wait(10)


def main():
    name, runs, delay = sys.argv[1], int(sys.argv[2]), float(sys.argv[3]) if len(sys.argv) > 3 else 0
    oww.stop_on_signals()
    os.environ["HM_NET"] = "1"
    stuck = {}
    for i in range(runs):
        lost = start(f"{name}-{i:02}", delay)
        if lost: stuck[i] = lost
        print(i, "stuck: " + ", ".join(lost) if lost else "ok", flush=True)
    print(f"{len(stuck)} of {runs} starts left a guest behind, {delay} s after the last seat")


if __name__ == "__main__": main()
