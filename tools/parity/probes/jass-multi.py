"""Run a JASS probe on retail 1.29.2 and on our engine and print the rows that differ (the jass-*.j probes).

`tools/oww.py parity` takes a probe with one PreloadGenEnd file and gives retail 120 s, which a cold retail start
(about 145 to 170 s) exceeds. The jass-*.j probes write one file per group (jass-state-g1.txt, ...) so a crash or hang of
either engine in a late group loses only that group, and the file that Probe_End writes (found by its position inside
`function Probe_End`) is the one the run waits for. This script reads every file, in name order with the Probe_End file
last, from the Wine prefix and from our engine's CustomMapData, and prints a unified diff of the PROBE rows. The retail
files of a run are kept in WORKDIR/retail and reused, so rerunning only runs our engine.

usage: python3 tools/parity/probes/jass-multi.py PROBE WORKDIR [STOCK_MAP|-] [RETAIL_TIMEOUT_SECONDS]
  STOCK_MAP is relative to the data folder, default Maps/(4)LostTemple.w3m; the retail timeout defaults to 400 s.
env: NATIVE_ONLY=1 skips retail, RETAIL_ONLY=1 skips our engine, RERETAIL=1 ignores the kept retail files,
     NATIVE_DROP=A,B removes `call ExecuteFunc("Probe_A")`-style lines from our copy (to step over a crash of ours).
Retail runs through oww_retail.run (its own Xvfb and Wine prefix, stopped on every way out); if `wineserver` is not on
PATH (Debian's wine puts it in /usr/lib/x86_64-linux-gnu/wine), add that directory to PATH first."""
import sys, re, difflib, shutil, os, glob
from pathlib import Path
sys.path.insert(0, "tools"); sys.path.insert(0, "tools/parity")
import oww, oww_parity, oww_retail

probe_path = Path(sys.argv[1]); work = Path(sys.argv[2]).resolve(); work.mkdir(parents=True, exist_ok=True)
stock_rel = sys.argv[3] if len(sys.argv) > 3 and sys.argv[3] != "-" else "Maps/(4)LostTemple.w3m"
tmo = float(sys.argv[4]) if len(sys.argv) > 4 else 400
data = oww.data_dir().resolve(); stock = data / stock_rel
probe = probe_path.read_text()
names = re.findall(r'PreloadGenEnd\("([\w.-]+\.txt)"\)', probe)
m = re.search(r'function Probe_End takes.*?PreloadGenEnd\("([\w.-]+\.txt)"\)', probe, re.S)
sentinel = m.group(1) if m else names[-1]
order = sorted(set(names) - {sentinel}) + [sentinel]
target = oww_parity.prepare(work, data, stock, probe)

def read_rows(paths):
    out = []
    for p in paths:
        if not p.exists(): continue
        text = p.read_bytes().decode("utf-8", errors="replace")
        out += re.findall(r'^[ \t]*call Preload\([ \t]*"PROBE (.*?)"[ \t]*\)[ \t]*\r?$', text, re.M)
    return out

rdir = work / "retail"
retail = []
if not os.environ.get("NATIVE_ONLY"):
    if os.environ.get("RERETAIL") and rdir.exists(): shutil.rmtree(rdir)
    if not rdir.exists():
        pfx = oww.ROOT / "build" / "retail" / "wine"
        for n in order:
            for old in oww_retail.result_files(pfx, n): old.unlink()
        ok, msg = oww_retail.run(str(target), result=sentinel, out=str(work / ("retail-" + sentinel)), timeout=tmo)
        print(msg)
        rdir.mkdir()
        for n in order:
            for f in oww_retail.result_files(pfx, n): shutil.copy(f, rdir / n)
    retail = read_rows([rdir / n for n in order])
    print("retail files:", [n for n in order if (rdir / n).exists()])
    (work / "retail-rows.txt").write_text("\n".join(retail) + "\n")

ours = []
if not os.environ.get("RETAIL_ONLY"):
    nwork = work / "native"; shutil.rmtree(nwork, ignore_errors=True); nwork.mkdir()
    ntarget = target
    drop = [d for d in os.environ.get("NATIVE_DROP", "").split(",") if d]
    if drop:
        dprobe = "".join(l for l in probe.splitlines(True) if not any(('ExecuteFunc("Probe_%s")' % d) in l for d in drop))
        ntarget = oww_parity.prepare(nwork, data, stock, dprobe)
    shutil.copy(ntarget, nwork / target.name) if ntarget != nwork / target.name else None
    try:
        oww_parity.native(nwork, data, nwork / target.name, sentinel)
    except Exception as e:
        print("native failed:", str(e)[:300])
    cmd = nwork / "warcraft-3" / "CustomMapData"
    ours = read_rows([cmd / n for n in order])
    (work / "native-rows.txt").write_text("\n".join(ours) + "\n")
    print("native files:", [n for n in order if (cmd / n).exists()])

if os.environ.get("NATIVE_ONLY"):
    print("\n".join(ours))
elif os.environ.get("RETAIL_ONLY"):
    print("\n".join(retail))
else:
    print(len(retail), "retail rows;", len(ours), "native rows")
    for l in difflib.unified_diff(retail, ours, "retail", "ours", n=0, lineterm=""):
        if not l.startswith(("---", "+++", "@@")): print(l)
