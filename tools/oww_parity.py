"""Replay deterministic Preload observations on a private copy of a stock map."""
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from contextlib import nullcontext
from difflib import SequenceMatcher
import hashlib
from itertools import zip_longest
import json
import os
from pathlib import Path
import re
import shutil
import tempfile
import threading

import oww
import oww_retail
import oww_shared
from parity.route_probe import splice


def rows(text):
    observed = re.findall(r'^[ \t]*call Preload\([ \t]*"PROBE (.*?)"[ \t]*\)[ \t]*\r?$', text, re.M)
    if len(observed) < 2 or observed[-1] != "done S end" or "done S end" in observed[:-1]:
        raise ValueError("empty or incomplete trace, need observations followed by PROBE done S end")
    return observed[:-1]


def write(path, value):
    with tempfile.NamedTemporaryFile("w", dir=path.parent, encoding="utf-8", newline="\n", delete=False) as out:
        json.dump(value, out, indent=2)
        out.write("\n")
    Path(out.name).replace(path)


def reference(path, key, sample):
    if sample:
        first, second = sample(), sample()
        if first != second:
            raise ValueError(f"unstable retail observations: {changes(first, second)[:3]}")
        write(path, {"key": key, "rows": first})
        return first
    saved = json.loads(path.read_text(encoding="utf-8")) if path.exists() else {}
    if (not isinstance(saved, dict) or saved.get("key") != key or not isinstance(saved.get("rows"), list)
            or not saved["rows"] or not all(isinstance(s, str) and s for s in saved["rows"])):
        raise ValueError(f"missing or stale reference {path}, use --record")
    return saved["rows"]


def numeric(line):
    # R2S writes three fractional places on retail and six here. Preserve every nonzero digit.
    return re.sub(r"(?<![^\s=])(-?\d+\.\d+?)0+(?=\s|$)", r"\1", line)


def changes(retail, native):
    """Align ordered events before folding repeated mismatches, keeping counts and first offsets."""
    counts, first = Counter(), {}
    matcher = SequenceMatcher(None, list(map(numeric, retail)), list(map(numeric, native)), autojunk=False)
    for kind, a, b, c, d in matcher.get_opcodes():
        if kind != "equal":
            for n, pair in enumerate(zip_longest(retail[a:b], native[c:d])):
                counts[pair] += 1
                first.setdefault(pair, [a + n + 1 if pair[0] else None, c + n + 1 if pair[1] else None])
    return [dict(retail=r, oww=o, count=count, first=first[r, o]) for (r, o), count in counts.items()]


def summary(report, expected, actual, diff):
    """Keep the first changed field visible even in a long trace. JSON retains the complete rows."""
    location = oww.display_path(report)
    if not diff:
        return f"{actual} matched (retail/native)  {location}"
    lines = [f"{expected}/{actual} retail/native, {len(diff)} distinct differences  {location}"]
    for item in diff[:3]:
        r, n = (numeric(s) if s is not None else None for s in (item["retail"], item["oww"]))
        row = "/".join(str(pos or "-") for pos in item["first"])
        start = max(0, len(os.path.commonprefix([r or "", n or ""])) - 32)

        def excerpt(value):
            if value is None:
                return "-"
            text = ascii(value[start:start + 80])
            return ("..." if start else "") + text + ("..." if len(value) > start + 80 else "")

        lines.append(f"{row} {item['count']}x {excerpt(r)} -> {excerpt(n)}")
    if len(diff) > 3:
        lines.append(f"... {len(diff) - 3} more in report")
    return "\n".join(lines)


def invoke(name, command, timeout, env=None):
    run = oww.run_owned([str(arg) for arg in command], timeout=timeout, env=env or oww.tool_env())
    log = oww.keep_log(name, run.stdout + run.stderr)
    if run.returncode:
        raise ValueError(f"{command[0]} exited {run.returncode}, see {log}")
    return run.stdout


def import_specs(specs):
    """The (archive path, file) pairs of --import PATH=FILE, each file one that exists."""
    pairs = []
    for spec in specs or ():
        path, sep, file = spec.partition("=")
        if not sep or not path or not Path(file).is_file():
            raise ValueError(f"--import {spec!r}: need ARCHIVEPATH=FILE naming an existing file")
        pairs.append((path, Path(file).resolve()))
    return pairs


def prepare(work, data, stock, probe, imports=(), melee=False):
    script = invoke("parity-extract", [oww.MPQTOOL, "-mpq", stock, "cat", "war3map.j"], 60)
    source = work / "probe.j"
    source.write_text(splice(script, probe, melee=melee), encoding="utf-8", newline="\n")
    return install(work, data, stock, source, imports)


def install(work, data, stock, source, imports):
    target = work / ("probe" + stock.suffix)
    invoke("parity-map", [oww.MAPTOOL, "-script", stock, "-data", data / "War3.mpq",
                          "-data", data / "War3x.mpq", "-j", source, "-save", target], 120)
    # Each import is written into the map under its archive path, e.g. a war3mapMisc.txt with other gameplay
    # constants, which both engines read over MiscData. The map's hash, the reference's key, covers them.
    for n, (path, file) in enumerate(imports):
        out = work / f"import{n}{stock.suffix}"
        invoke("parity-import", [oww.MAPTOOL, "-imports", target, "-set", f"file={file}", "-set", f"path={path}",
                                 "-save", out], 60)
        out.replace(target)
    return target


def native(work, data, target, result, seconds=0):
    """Replay TARGET in our engine and return its rows. SECONDS, retail's --timeout, bounds the game time and the wall
    time, never under six minutes."""
    limit = max(360, int(seconds))
    home = work / "warcraft-3"
    (home / "Maps").mkdir(parents=True)
    shutil.copy(target, home / "Maps")
    env = dict(oww.tool_env(), XDG_DATA_HOME=str(work), APPDATA=str(work), RECOMPLAUNCHER_DATA="")
    trace = home / "CustomMapData" / result
    commands = work / "commands.cfg"
    stopped = threading.Event()

    def finish():
        # PreloadGenEnd writes synchronously. The game reads commands on its next frame.
        while not stopped.wait(0.1):
            if trace.exists():
                pending = work / "quit.tmp"
                pending.write_text("quit\n", encoding="utf-8", newline="\n")
                pending.replace(commands)
                return

    with ThreadPoolExecutor(max_workers=1) as pool:
        watcher = pool.submit(finish)
        try:
            invoke("parity-game", [oww.BINARY, "-data", data, "-tft", "-com_fast_forward", "+set", "vid_hidden", "1",
                                   "+set", "vid_native", "0", "+set", "vid_mode", "0", "+set", "com_cmdfile", commands,
                                   "+map", f"Maps/{target.name}", "+com_frame_limit", str(limit * 10)], limit, env)
        finally:
            stopped.set()
        watcher.result()
    if not trace.exists():
        raise ValueError(f"missing {result}, see {oww.LOGS / 'parity-game.log'}")
    return rows(trace.read_text(encoding="utf-8"))


def identity(target, data):
    digest = hashlib.sha256(target.read_bytes())
    # Avoid hashing several GB per iteration. A changed installation requires fresh measurements.
    for name in (*oww.MAP_ARCHIVES, "War3Patch.mpq", oww_retail.GAME_EXE):
        path = data / name
        if path.exists():
            info = path.stat()
            digest.update(f"{name}:{info.st_size}:{info.st_mtime_ns}".encode())
    return digest.hexdigest()


def loop(parser, args, argv):
    """Save only a test selection, never a shell command, a recording request or a successful result."""
    saved = oww.ROOT / "build" / "loop.json"
    repeat = not argv
    if repeat:
        if not saved.exists():
            raise ValueError("no selection yet, use loop PATTERN [PROBE]")
        selection = json.loads(saved.read_text(encoding="utf-8"))
        if not isinstance(selection, dict) or selection.get("cwd") != str(Path.cwd()):
            raise ValueError("select again from this directory with loop PATTERN [PROBE]")
        argv = selection.get("args")
        if not isinstance(argv, list) or not all(isinstance(s, str) for s in argv):
            raise ValueError(f"invalid selection in {saved}")
        args = parser.parse_args(argv)
    if not args.pattern:
        raise ValueError("supply a test pattern or omit all arguments to repeat")
    if args.roc and (args.probe or args.suite != "wc3-engine"):
        raise ValueError("--roc requires wc3-engine tests without a probe")
    if not args.probe and (args.imports or args.stock != parser.get_default("stock")):
        raise ValueError("--stock and --import require a probe")
    if not repeat:
        saved.parent.mkdir(parents=True, exist_ok=True)
        write(saved, dict(cwd=str(Path.cwd()), args=argv))
    if args.probe:
        report_path(args.probe).unlink(missing_ok=True)
    ok, text = oww.run_test(args.suite, args.pattern, args.roc, check=True)
    print(text)
    if not ok:
        return 2
    if not args.probe:
        return 0
    args.record = False
    return run(args)


def report_path(probe):
    if probe.stem in ("", ".."):
        raise ValueError("expected a probe name or file")
    return oww.ROOT / "build" / "parity" / probe.stem / "comparison.json"


def measure(work, data, target, result, args, ensure, validate=None):
    """Share the two-sample retail cache between scripted probes and generated fixtures."""
    key = identity(target, data)
    store = (oww.main_checkout() or oww.ROOT) / "build" / "parity" / "references"
    store.mkdir(exist_ok=True, parents=True)
    fixture = store / f"{key}.json"

    def sample():
        path = work / result
        ok, message = oww_retail.run(str(target), result=result, out=str(path), timeout=args.timeout)
        if not ok:
            raise ValueError(message)
        observed = rows(path.read_text(encoding="utf-8"))
        if validate:
            validate(observed)
        return observed

    # A second worktree can finish recording while we wait. Recheck under the per-map lock.
    writer = args.record or (ensure and not fixture.exists())
    lock = oww_shared.locked(fixture.with_suffix(".lock"), "retail reference") if writer else nullcontext()
    with lock:
        record = writer and (args.record or not fixture.exists())
        expected = reference(fixture, key, sample if record else None)
    return key, fixture, record, expected, native(work, data, target, result, args.timeout)


def run(args, ensure=False):
    # A failed run leaves no report. A stale report once hid a crashed game.
    report = report_path(args.probe)
    report.unlink(missing_ok=True)
    root = report.parent
    data = oww.data_dir().resolve()
    stock = (data / args.stock).resolve()
    # An empty map made with maptool -newmap lies under build/. The reference's key covers its bytes.
    if (not any(stock.is_relative_to(home) for home in (data, (oww.ROOT / "build").resolve()))
            or stock.suffix.lower() not in (".w3m", ".w3x")):
        raise ValueError("expected a map inside the data folder or this checkout's build/")
    path = args.probe
    if re.fullmatch(r"[\w-]+", str(path)) and not path.exists():
        path = oww.ROOT / "tools/parity/probes" / f"{path}.j"
    probe = path.read_text(encoding="utf-8")
    names = re.findall(r'^\s*call PreloadGenEnd\("([\w-]+\.txt)"\)', probe, re.M)
    if len(names) != 1 or "function Probe_Start takes nothing" not in probe:
        raise ValueError("need Probe_Start and one literal PreloadGenEnd filename")
    result = names[0]
    imports = import_specs(args.imports)
    root.mkdir(exist_ok=True, parents=True)
    # The probe runs the checkout's current game: after a dev merge a stale openwarcraft3 crashed against the new
    # libgame. make is incremental, so an up-to-date tree costs a second.
    ok, text = oww.run_make("build")
    if not ok:
        raise ValueError(text)
    if "\n" in text:
        print(text)
    with tempfile.TemporaryDirectory(dir=root) as tmp:
        work = Path(tmp)
        target = prepare(work, data, stock, probe, imports)
        key, fixture, record, expected, actual = measure(work, data, target, result, args, ensure)
    diff = changes(expected, actual)
    write(report, dict(key=key, stock=args.stock, reference=str(fixture), rows=actual, differences=diff))
    print("recorded" if record else "replay", summary(report, len(expected), len(actual), diff))
    return int(bool(diff))
