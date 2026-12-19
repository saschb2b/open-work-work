"""#2936 prototype: three hidden instances on 127.0.0.1 (Host, Anna, Bert) and one computer player.

  python hand.py exit NAME [MAP [SECONDS]]    the host hands the game over and quits
  python hand.py crash NAME [MAP [SECONDS]]   the host leaves a copy, plays 20 s on and is killed
  python hand.py double NAME [MAP [SECONDS]]  as exit, but the next host is killed while it loads
"""
import re, sys, time
from pathlib import Path
from meas import Game, oww

mode, name = sys.argv[1], sys.argv[2]
map_path = sys.argv[3] if len(sys.argv) > 3 else "Maps/(4)LostTemple.w3m"
mark = float(sys.argv[4]) if len(sys.argv) > 4 else 60
local = Path(map_path)
maps = [local] if local.is_absolute() else []
if maps: map_path = f"Maps/Download/{local.name}"
oww.stop_on_signals()


def inst(who, port, extra=()):
    return Game(f"{name}/{who}", maps=maps, extra=["+set", "name", who, "+set", "game_port", str(port),
                                                  "+set", "sv_rejoin_pause", "1", *extra])


def events(g):
    """Every line that carries the machine's clock."""
    return [(float(t), text) for t, text in re.findall(r"HM t=([\d.]+) (.*)", g.log())]


games = []
try:
    host = inst("Host", 27910); games.append(host)
    host.cmd(f'lobby_start "{map_path}"', "lobby_config 2 4 hm", "lobby_slot 0 1 0 1 1 0 0 2 100 Host",
             "lobby_slot 1 1 1 0 2 1 1 2 100 Open", "lobby_slot 2 1 2 0 3 2 2 2 100 Open",
             "lobby_slot 3 1 3 2 4 3 3 2 100 Computer")
    host.wait("Lobby initialized")
    if not re.search(r"bound UDP 127\.0\.0\.1:", host.log()): raise RuntimeError("the host did not bind the loopback address")
    guests = []
    for i, who in enumerate(("Anna", "Bert")):
        g = inst(who, 27921 + i, ["-connect", "127.0.0.1:27910", "+set", "cl_start_menu", "menu_ingame"])
        games.append(g); guests.append(g)
        g.wait(r"mapready|CL_ClearState|CL_Connect: connecting", timeout=60)
        time.sleep(3)  # the seats are taken in this order
    host.cmd(f'map "{map_path}"')
    for g in games: g.wait("CL_ParseFrame: first snapshot", timeout=240)
    print("all three play at", host.time(), flush=True)
    while host.time() < mark: time.sleep(0.5)
    anna, bert = guests
    at = {g: len(g.log()) for g in games}
    if mode == "crash":
        host.cmd("hm_standby"); anna.wait("next host: has the copy", at[anna], 600)
        copied = host.time(); time.sleep(20); killed = host.time()
        print(f"copy at {copied:.1f}, host killed at {killed:.1f}", flush=True)
        begun = time.perf_counter(); host.proc.kill()
    else:
        begun = time.perf_counter(); host.cmd("hm_exit")
    if mode == "double":
        anna.wait("next host: taking over", at[anna], 600); anna.proc.kill()
        try: bert.wait("timed out|disconnected", at[bert], 200)
        except TimeoutError: print("Bert still waits after 200 s")
        print(bert.log()[at[bert]:][-900:])
    else:
        anna.wait("first snapshot", at[anna], 600); print(f"Anna plays after {time.perf_counter() - begun:.1f} s", flush=True)
        bert.wait("first snapshot", at[bert], 600); print(f"Bert plays after {time.perf_counter() - begun:.1f} s", flush=True)
        a = anna.time(); time.sleep(5); b = anna.time()
        print(f"game time on Anna's machine {a:.1f}, 5 s later {b:.1f}; on Bert's {bert.time():.1f}")
        for g, who in ((anna, "Anna"), (bert, "Bert")): print(who, re.findall(r"STATUS.*", g.log())[-1][:200])
    marks = sorted((t, g.dir.name, text) for g in games for t, text in events(g))
    if marks:
        for t, who, text in marks: print(f"{(t - marks[0][0]) / 1000:8.3f} s  {who:5} {text[:150]}")
    for line in re.findall(r"HM (?:save|load): .*|SV_Rejoin: .*|SV_SendStorage: off.*", "\n".join(g.log() for g in games)): print("  ", line[:230])
finally:
    for g in reversed(games):
        if g.proc.poll() is None: g.stop()
    print("exits", [(g.dir.name, g.proc.poll()) for g in games])
