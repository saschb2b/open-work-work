"""#2936 measurements: save size, save hitch, load time. Hidden release build of proto/host-migration, its own home.

  python meas.py melee NAME MAP SECONDS [SECONDS...]   a local lobby: one human, computers in every other row
  python meas.py custom NAME MAP SECONDS [SECONDS...]  +map style start, one human

Runs fast forward to each game second, returns to normal speed, waits for a quiet machine, then saves 10 times.
At every mark it loads the save back 3 times. One game at a time and nothing else meanwhile."""
import ctypes, json, os, re, shutil, subprocess, sys, time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import oww  # noqa: E402

PROTO = ROOT
BUILD = os.environ.get("HM_BUILD", "build/release")  # build/asan looks for memory errors; only a release build is timed
REL = PROTO / BUILD / "bin" / ("openwarcraft3.exe" if os.name == "nt" else "openwarcraft3")
RUNS = ROOT / "build/research/runs"


def cpu_busy(seconds=1.0):
    """Share of all processors in use over `seconds`, from GetSystemTimes."""
    def times():
        if os.name != "nt":  # untested: written on Windows
            t = [int(x) for x in open("/proc/stat").readline().split()[1:9]]
            return t[3] + t[4], sum(t)
        idle, kernel, user = (ctypes.c_uint64() for _ in range(3))
        ctypes.windll.kernel32.GetSystemTimes(ctypes.byref(idle), ctypes.byref(kernel), ctypes.byref(user))
        return idle.value, kernel.value + user.value
    a = times(); time.sleep(seconds); b = times()
    return 1 - (b[0] - a[0]) / max(1, b[1] - a[1])


class Game:
    def __init__(self, name, extra=(), home=None, maps=()):
        self.dir = RUNS / name
        self.dir.mkdir(parents=True, exist_ok=True)
        self.home = Path(home) if home else self.dir / "home"
        (self.home / "warcraft-3/Maps/Download").mkdir(parents=True, exist_ok=True)
        for m in maps:
            dst = self.home / "warcraft-3/Maps/Download" / Path(m).name
            if not dst.exists(): shutil.copy(m, dst)
        (self.dir / "cmd").unlink(missing_ok=True)
        env = {**oww.tool_env(), "APPDATA": str(self.home), "XDG_DATA_HOME": str(self.home), "OWW_UI_TEST": "1"}
        env["PATH"] = os.pathsep.join([str(PROTO / "build/release/lib"), env["PATH"]])
        cmd = [str(REL), "-data", str(oww.data_dir()), "-tft", "+set", "vid_hidden", "1", "+set", "vid_fullscreen", "0",
               "+set", "vid_native", "0", "+set", "vid_mode", "4", "+set", "net_ip", "127.0.0.1", "+set", "sv_cheats", "1",
               "+set", "com_exit_with_parent", "1", "+set", "com_maxfps", "60", "+set", "name", name.split("-")[0][:15],
               "+set", "com_cmdfile", str(self.dir / "cmd"), *extra]
        self.logf = open(self.dir / "log.txt", "w")
        self.proc = subprocess.Popen(cmd, cwd=self.dir, env=env, stdout=self.logf, stderr=subprocess.STDOUT)

    def log(self): return (self.dir / "log.txt").read_text(errors="replace")

    def cmd(self, *lines, timeout=120):
        """Hands over the lines and returns once the game took them."""
        path = self.dir / "cmd"
        tmp = self.dir / "cmd.tmp"
        tmp.write_text("\n".join(lines) + "\n", newline="\n")
        os.replace(tmp, path)
        end = time.time() + timeout
        while path.exists():
            if self.proc.poll() is not None: raise RuntimeError(f"game ended {self.proc.returncode}: {self.log()[-800:]}")
            if time.time() > end: raise TimeoutError(lines)
            time.sleep(0.02)

    def wait(self, pattern, start=0, timeout=240):
        """The match of pattern in the log past `start` bytes."""
        end = time.time() + timeout
        while True:
            m = re.search(pattern, self.log()[start:])
            if m: return m
            if self.proc.poll() is not None: raise RuntimeError(f"game ended {self.proc.returncode}: {self.log()[-800:]}")
            if time.time() > end: raise TimeoutError(pattern + "\n" + self.log()[-800:])
            time.sleep(0.05)

    def ask(self, line, pattern, timeout=240):
        start = len(self.log())
        self.cmd(line)
        return self.wait(pattern, start, timeout)

    def time(self): return float(self.ask("cmd status", r"STATUS.*?\bt=([\d.]+)").group(1))

    def stop(self):
        try: self.cmd("quit", timeout=10); self.proc.wait(20)
        except Exception as e: print("  stop:", type(e).__name__, str(e)[:120])
        if self.proc.poll() is None: self.proc.kill(); self.proc.wait(10)
        self.logf.close()
        return self.proc.returncode


def start_melee(g, map_path, players):
    g.cmd("set com_maxfps 60")
    lines = [f'lobby_start_local "{map_path}"', f"lobby_config 2 {players} hm"]
    for i in range(players):
        lines.append(f"lobby_slot {i} 1 {i} {1 if i == 0 else 2} {i % 4 + 1} {i % 2} {i} 2 100 P{i}")
    g.cmd(*lines)
    g.wait(r"Lobby initialized")
    g.cmd(f'map "{map_path}"')


def forward(g, mark):
    """Fast forward to game second `mark`, back to normal speed; polls the game's own clock."""
    wall, t0 = time.time(), g.time()
    g.cmd("set com_fast_forward 1", "set com_maxfps 1000")
    while g.time() < mark: time.sleep(0.2)
    g.cmd("set com_fast_forward 0", "set com_maxfps 60")
    return g.time(), (g.time() - t0) / max(0.01, time.time() - wall)


def saves(g, name, count):
    start = len(g.log())
    g.cmd(f"hm_save {name} {count}")
    g.wait(r"(?s)(HM command:.*?){%d}" % count, start)
    rows = []
    for line in re.findall(r"HM save: .*", g.log()[start:]):
        rows.append({k: float(v) for k, v in re.findall(r"(\w+)=([\d.]+)", line)})
    return rows


def loads(g, name, count):
    out = []
    for _ in range(count):
        start, wall = len(g.log()), time.perf_counter()
        g.cmd(f"mpload {name}")
        m = g.wait(r"HM load: ok=(\d) map=([\d.]+) read=([\d.]+)", start)
        if m.group(1) != "1": out.append({"failed": g.log()[start:][-600:]}); break
        g.wait(r"CL_ParseFrame: first snapshot", start)
        out.append({"map": float(m.group(2)), "read": float(m.group(3)), "playing": (time.perf_counter() - wall) * 1000})
    return out


def main():
    kind, name, map_path, marks = sys.argv[1], sys.argv[2], sys.argv[3], [float(x) for x in sys.argv[4:]]
    local, res = Path(map_path), {"map": Path(map_path).name, "kind": kind, "marks": []}
    g = Game(name, maps=[local] if local.is_absolute() else [],
             extra=["+map", f"Maps/Download/{local.name}" if local.is_absolute() else map_path] if kind == "custom" else [])
    try:
        if kind == "melee": start_melee(g, map_path, int(re.search(r"\((\d+)\)", map_path).group(1)))
        g.wait(r"CL_ParseFrame: first snapshot", timeout=240)
        for mark in marks:
            t, speed = forward(g, mark)
            row = {"t": t, "speed": round(speed, 1), "busy_before": round(cpu_busy(2), 3)}
            row["saves"] = saves(g, f"s{int(mark)}", 10)
            row["loads"] = loads(g, f"s{int(mark)}", 3)
            res["marks"].append(row)
            med = lambda k, r: sorted(x[k] for x in r)[len(r) // 2] if r and k in r[0] else None
            print(name, f"t={t:.0f} ({speed:.0f}x) busy={row['busy_before']:.0%}", "bytes=%d" % row["saves"][0]["bytes"],
                  "edicts=%d" % row["saves"][0]["num_edicts"], {k: med(k, row["saves"]) for k in ("total", "write", "checksum", "fsync", "rename")},
                  "max", max(x["total"] for x in row["saves"]), {k: med(k, row["loads"]) for k in ("map", "read", "playing")}, flush=True)
            if row["loads"] and "failed" in row["loads"][-1]: print(row["loads"][-1]["failed"], flush=True); break
        for gap in (10, 30, 60):  # the same game a little later, for the size of a difference
            forward(g, g.time() + (gap if gap == 10 else gap - {30: 10, 60: 30}[gap]))
            saves(g, f"d{gap}", 1)
    finally:
        res["exit"] = g.stop()
        (RUNS / f"{name}.json").write_text(json.dumps(res, indent=1))
        print(name, "exit", res["exit"], flush=True)


if __name__ == "__main__": main()
