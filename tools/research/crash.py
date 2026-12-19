"""Debug build under gdb, hidden: `load` saves Lost Temple, loads it three times and fast forwards; `farm` quits
Random Farm TD after it started. Prints the threads' stacks at the crash."""
import sys, time, re
import meas
from meas import Game, start_melee, forward, saves, loads, oww, ROOT, PROTO
GDB = r"C:\msys64\mingw64\bin\gdb.exe"
real = meas.subprocess.Popen
def popen(cmd, **kw):
    cmd[0] = str(PROTO / "build/bin/openwarcraft3.exe")
    kw["env"]["PATH"] = str(PROTO / "build/lib") + ";" + kw["env"]["PATH"]
    return real([GDB, "-batch", "-nx", "-ex", "set pagination off", "-ex", "run", "-ex", "echo HM-STOP\\n",
                 "-ex", "info threads", "-ex", "thread apply all bt 14", "-ex", "kill", "--args", *cmd], **kw)
meas.subprocess.Popen = popen
kind = sys.argv[1]
if kind == "load":
    g = Game("crash-load", extra=sys.argv[2:])
else:
    g = Game("crash-farm", extra=["+map", "Maps/Download/RandomFarmTD_0.47a_EN_fix2.w3x", *sys.argv[2:]],
             maps=[ROOT / "build/research/maps/RandomFarmTD_0.47a_EN_fix2.w3x"])
try:
    if kind == "load": start_melee(g, "Maps/(4)LostTemple.w3m", 4)
    g.wait("CL_ParseFrame: first snapshot")
    print("t", forward(g, 20))
    if kind == "load":
        saves(g, "c", 1); print(loads(g, "c", 3)); print("t", forward(g, 400))
    g.cmd("quit")
    g.proc.wait(60)
except Exception as e: print(type(e).__name__, str(e)[:100])
finally:
    if g.proc.poll() is None:
        try: g.proc.wait(60)
        except Exception: g.proc.kill()
    text = g.log()
    i = text.find("HM-STOP")
    print(text[max(0, i - 700):i + 9000])
