"""tools/oww.py data: read any retail file the way the engine loads it, in one command.

  data cat PATH [--all] [-o FILE]       the file as the engine opens it; the archive that won goes to stderr
  data ls [DIR]                         a folder of the merged view: subfolders, then files with their archive
  data find GLOB                        every file matching GLOB (a GLOB without a slash matches the file name)
  data grep TEXT [DIR]                  text files holding TEXT (case ignored), one line per hit
  data slk TABLE ROW [COLUMN ...]       a row of an SLK table (UnitData, AbilityData, Units\\UnitBalance.slk, ...) and
                                        the same section of the profile .txt files the game reads beside it
  data str KEY                          a string key in the FDF StringLists and the UI .txt tables (TRIGSTR_n: --map)
  data img PATH [-o OUT.png]            a BLP (BLP1 JPEG or paletted, BLP2) or TGA as a PNG to look at

Every command takes --roc (Reign of Chaos: the War3x archives hidden, as the engine hides them) and --map MAP (a map
searched first, as the game mounts it over the archives; a path on disk, below the data folder, or in an archive).

The search order is common/common.c's (docs/fs-loading-architecture.md): every .mpq below the data folder, sorted by
file name and searched last-mounted first (War3xLocal, War3x, War3Patch, War3Local, War3, then the rest), each
filtered by FS_ArchiveFileVisible; a .blp the edition hides still comes from any archive; loose files of
games/warcraft-3/share and the data folder come last. The data folder is only read, never written.
"""
from __future__ import annotations

import argparse
import fnmatch
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

import oww

LIMIT = 200  # lines a command prints; the rest of a longer answer goes to build/logs/data-<command>.log
GREP_WIDTH = 240  # characters of a grep hit shown; an SLK or JASS line can run to thousands
METADATA = oww.ROOT / "games" / "warcraft-3" / "game" / "g_metadata.c"  # the profile files the game reads, in order
CONFIG = oww.ROOT / "games" / "warcraft-3" / "share" / "config.cfg"  # fs_expansion_archive_prefix
SHARE = oww.ROOT / "games" / "warcraft-3" / "share"  # installed as share/warcraft-3, the first loose root
BLP2JPG = oww.ROOT / "build" / "bin" / f"blp2jpg{oww.EXE}"
STRING_PREFIX = "UI"  # the FDF StringLists (UI\FrameDef) and the UI string tables (WorldEditStrings.txt, ...)


class DataError(Exception):
    """A complaint for the reader; the command exits 1."""


def norm(name: str) -> str:
    return name.replace("/", "\\").strip("\\")


def is_font(name: str) -> bool:
    return name.lower().lstrip("\\").startswith("fonts\\")


def mpqtool(*args: str, binary: bool = False) -> subprocess.CompletedProcess:
    return subprocess.run([str(oww.MPQTOOL), *args], capture_output=True, env=oww.tool_env(),
                          **({} if binary else {"text": True, "encoding": "utf-8", "errors": "replace"}))


def ensure_built(*programs: Path) -> None:
    missing = [p for p in programs if not p.exists()]
    if missing:
        ok, text = oww.run_make(*[p.relative_to(oww.ROOT).as_posix() for p in missing])
        if not ok:
            raise DataError(text)


def expansion_prefix() -> str:
    """fs_expansion_archive_prefix as the shipped config.cfg sets it (empty: no archive is hidden)."""
    found = re.search(r'^set\s+fs_expansion_archive_prefix\s+"([^"]*)"', CONFIG.read_text(encoding="utf-8"), re.M)
    return found.group(1) if found else ""


class Archive:
    def __init__(self, path: Path, label: str, is_map: bool = False):
        self.path, self.label, self.is_map = path, label, is_map
        self.base = path.name.lower()
        self._names: list[str] | None = None

    def names(self) -> list[str]:
        if self._names is None:
            proc = mpqtool("-mpq", str(self.path), "list")
            self._names = [line for line in proc.stdout.splitlines() if line] if proc.returncode == 0 else []
        return self._names

    def has(self, name: str) -> bool:
        return mpqtool("-mpq", str(self.path), "size", name).returncode == 0

    def read(self, name: str) -> bytes:
        proc = mpqtool("-mpq", str(self.path), "cat", name, binary=True)
        if proc.returncode:
            raise DataError(f"{self.label}: cannot read {name}: {proc.stderr.decode(errors='replace').strip()}")
        return proc.stdout


class View:
    """The archives in the engine's search order, highest priority first, and the files they show together."""

    def __init__(self, data: Path, roc: bool = False, map_name: str = ""):
        self.data, self.roc, self.prefix = data, roc, expansion_prefix().lower()
        found = [p for p in data.rglob("*") if p.suffix.lower() == ".mpq" and p.is_file()]
        # FS_AddDataDirectory mounts them sorted by file name, then path (FS_ComparePaths); the last mounted wins.
        found.sort(key=lambda p: (p.name.lower(), str(p).lower()))
        self.archives = [Archive(p, p.relative_to(data).as_posix()) for p in reversed(found)]
        self._tmp: tempfile.TemporaryDirectory | None = None
        self._merged: dict[str, tuple[str, Archive]] | None = None
        if map_name:
            self.archives.insert(0, Archive(self._map_path(map_name), norm(map_name).rsplit("\\", 1)[-1], is_map=True))

    def _map_path(self, name: str) -> Path:
        for path in (Path(name), self.data / name):
            if path.is_file():
                return path
        hit = self.lookup(norm(name))
        if not hit:
            raise DataError(f"map {name}: not a file, not below {self.data} and in no archive")
        self._tmp = tempfile.TemporaryDirectory(prefix="oww-data-")
        path = Path(self._tmp.name) / Path(norm(name).replace("\\", "/")).name
        path.write_bytes(hit[0][1].read(norm(name)))
        return path

    def visible(self, archive: Archive, name: str) -> bool:
        """FS_ArchiveFileVisible: with fs_expansion 0 the War3x archives hide all but War3xLocal's fonts, and
        War3Local hides its Scripts\\*.ai (TFT race AI of patched installs)."""
        if archive.is_map or not self.roc:
            return True
        if self.prefix and archive.base.startswith(self.prefix):
            return archive.base == "war3xlocal.mpq" and is_font(name)
        low = name.lower()
        return archive.base != "war3local.mpq" or not low.startswith("scripts\\") or not low.endswith(".ai")

    def _font_patch(self, winner: Archive, name: str, holds) -> Archive:
        """FS_OpenFileLayered keeps War3Patch's font ahead of War3xLocal's Reign of Chaos exception."""
        if self.roc and winner.base == "war3xlocal.mpq" and is_font(name):
            patch = next((a for a in self.archives if a.base == "war3patch.mpq"), None)
            if patch and holds(patch):
                return patch
        return winner

    def lookup(self, name: str) -> list[tuple[str, Archive | Path]]:
        """[(how, where)] with the winner first: an archive, else a loose file. Empty when nothing has it."""
        for archive in self.archives:
            if self.visible(archive, name) and archive.has(name):
                return [("archive", self._font_patch(archive, name, lambda a: a.has(name)))]
        if name.lower().endswith(".blp"):  # the edition filter is for data and scripts, not a map's icons
            for archive in self.archives:
                if archive.has(name):
                    return [("archive, hidden by the edition but a .blp", archive)]
        for root in (SHARE, self.data):
            path = root / name.replace("\\", "/")
            if path.is_file():
                return [("loose", path)]
        return []

    def every(self, name: str) -> list[str]:
        """Each archive and loose root holding the file, in search order, the one the engine reads marked."""
        won = self.lookup(name)
        lines = []
        for archive in self.archives:
            if archive.has(name):
                tag = "reads" if won and won[0][1] is archive else "" if self.visible(archive, name) else "hidden"
                lines.append(f"{archive.label}" + (f"  <- {tag}" if tag else ""))
        for root in (SHARE, self.data):
            path = root / name.replace("\\", "/")
            if path.is_file():
                lines.append(f"{path}" + ("  <- reads" if won and won[0][1] == path else ""))
        return lines

    def read(self, name: str) -> tuple[bytes, str]:
        hit = self.lookup(name)
        if not hit:
            raise DataError(f"{name}: in none of the {len(self.archives)} archives ({self.edition()}) and no loose "
                            f"file in {SHARE} or {self.data}")
        how, where = hit[0]
        if isinstance(where, Path):
            return where.read_bytes(), f"{where} ({how})"
        return where.read(name), where.label + ("" if how == "archive" else f" ({how})")

    def merged(self) -> dict[str, tuple[str, Archive]]:
        """lower-case name -> (name, archive the engine reads it from), over every listed file."""
        if self._merged is None:
            out: dict[str, tuple[str, Archive]] = {}
            hidden: dict[str, tuple[str, Archive]] = {}
            for archive in self.archives:
                for name in archive.names():
                    key = name.lower()
                    if key in out:
                        continue
                    if self.visible(archive, name):
                        out[key] = (name, self._font_patch(archive, name, lambda a, k=key: k in
                                                          {n.lower() for n in a.names()}))
                    elif key.endswith(".blp"):
                        hidden.setdefault(key, (name, archive))
            for key, value in hidden.items():
                out.setdefault(key, value)
            self._merged = out
        return self._merged

    def edition(self) -> str:
        return "Reign of Chaos" if self.roc else "The Frozen Throne"


def emit(lines: list[str], command: str) -> None:
    """The first LIMIT lines; a longer answer is kept whole in build/logs/ and its path printed."""
    for line in lines[:LIMIT]:
        print(line.encode(sys.stdout.encoding or "utf-8", "replace").decode(sys.stdout.encoding or "utf-8"))
    if len(lines) > LIMIT:
        log = oww.keep_log(f"data-{command}", "\n".join(lines) + "\n")
        print(f"... {len(lines) - LIMIT} more lines ({len(lines)} in all) in {log}")


# --- cat, ls, find, grep ------------------------------------------------------------------------------------------

def cmd_cat(view: View, args) -> int:
    name = norm(args.path)
    if args.all:
        lines = view.every(name)
        if not lines:
            raise DataError(f"{name}: in no archive and no loose root ({view.edition()})")
        emit([f"{name}:"] + [f"  {line}" for line in lines], "cat")
        return 0
    data, where = view.read(name)
    print(f"{name}: {where}, {len(data)} bytes", file=sys.stderr)
    if args.out:
        Path(args.out).write_bytes(data)
        print(f"wrote {args.out}", file=sys.stderr)
    else:
        sys.stdout.flush()
        sys.stdout.buffer.write(data)
        sys.stdout.buffer.flush()
    return 0


def cmd_ls(view: View, args) -> int:
    folder = norm(args.dir or "")
    start = (folder.lower() + "\\") if folder else ""
    dirs: dict[str, str] = {}
    files: list[str] = []
    for key, (name, archive) in view.merged().items():
        if not key.startswith(start) or key == folder.lower():
            continue
        rest = name[len(start):]
        if "\\" in rest:
            dirs.setdefault(rest.split("\\", 1)[0].lower(), rest.split("\\", 1)[0])
        else:
            files.append(f"{rest}  [{archive.label}]")
    if not dirs and not files:
        raise DataError(f"{folder or '(root)'}: no such folder in the merged archives ({view.edition()})")
    emit([f"{d}/" for d in sorted(dirs.values(), key=str.lower)] + sorted(files, key=str.lower), "ls")
    return 0


def cmd_find(view: View, args) -> int:
    pattern = norm(args.glob).lower()
    whole = "\\" in pattern
    hits = [f"{name}  [{archive.label}]" for key, (name, archive) in view.merged().items()
            if fnmatch.fnmatchcase(key if whole else key.rsplit("\\", 1)[-1], pattern)]
    if not hits:
        raise DataError(f"{args.glob}: no file matches in the merged archives ({view.edition()})")
    emit(sorted(hits, key=str.lower), "find")
    return 0


def grep_hits(view: View, text: str, folder: str) -> list[tuple[str, str, str, Archive]]:
    """[(name, line number, line, archive)] of text files holding `text` in the archive the engine reads them from:
    mpqtool greps each archive (text files up to 8 MB), and a hit in a shadowed or hidden copy is dropped."""
    merged = view.merged()
    hits = []
    for archive in view.archives:
        proc = mpqtool("-mpq", str(archive.path), "grep", text, *([folder] if folder else []))
        for line in proc.stdout.splitlines():
            found = re.match(r"^(.*?):(\d+):(.*)$", line)
            if not found:
                continue
            name = norm(found.group(1))
            if merged.get(name.lower(), (None, None))[1] is archive:
                hits.append((name, found.group(2), found.group(3).rstrip("\r"), archive))
    return hits


def cmd_grep(view: View, args) -> int:
    hits = grep_hits(view, args.text, norm(args.dir or ""))
    if not hits:
        raise DataError(f"{args.text!r}: in no text file of the merged archives{' below ' + args.dir if args.dir else ''}"
                        f" ({view.edition()})")
    emit([f"{name}:{num}: {line[:GREP_WIDTH]}  [{archive.label}]" for name, num, line, archive in hits], "grep")
    return 0


# --- slk ----------------------------------------------------------------------------------------------------------

def slk_fields(record: str):
    """ScanSLKField (games/warcraft-3/sheet/sheet.c): `;`-separated fields; a K value in quotes loses them, "" is "."""
    i, n = 0, len(record)
    while i < n:
        is_k, out = record[i] == "K", [record[i]]
        i += 1
        if is_k and i < n and record[i] == '"':
            i += 1
            while i < n:
                if record[i] == '"':
                    if i + 1 < n and record[i + 1] == '"':
                        out.append('"')
                        i += 2
                        continue
                    i += 1
                    break
                out.append(record[i])
                i += 1
        else:
            while i < n and record[i] != ";":
                out.append(record[i])
                i += 1
        if i < n and record[i] == ";":
            i += 1
        yield "".join(out)


def atoi(text: str) -> int:
    found = re.match(r"\s*([+-]?\d+)", text)
    return int(found.group(1)) if found else 0


def parse_slk(text: str) -> tuple[dict[int, str], list[tuple[int, str, dict[int, str]]]]:
    """(columns by X, [(Y, row name, values by X)] in row order), as FS_ParseSLK_Buffer and FS_MakeRowsFromSheet build
    them: row 1 names the columns, column 1 names the row, X and Y carry over from record to record."""
    x = y = 1
    cells: dict[int, dict[int, str]] = {}
    for line in re.split(r"[\r\n]+", text):
        if not line or line[0] not in "CF":
            continue
        record = line[1:][1:] if line[1:2] == ";" else line[1:]
        for field in slk_fields(record):
            if field[0] == "X":
                x = atoi(field[1:])
            elif field[0] == "Y":
                y = atoi(field[1:])
            elif field[0] == "K" and line[0] == "C" and x >= 1 and y >= 1:
                cells.setdefault(y, {})[x] = field[1:]
    columns = {cx: value for cx, value in cells.get(1, {}).items() if cx < 256}
    rows = [(cy, row[1], row) for cy, row in sorted(cells.items()) if cy > 1 and row.get(1)]
    return columns, rows


def slk_row(text: str, row: str) -> list[tuple[str, str]]:
    """[(column, value)] of `row` in column order. FS_FindSheetCell takes, for each column, the first row of that name
    that has it, so a repeated row only fills the columns the first one lacks."""
    columns, rows = parse_slk(text)
    values: dict[int, str] = {}
    for _, name, cells in rows:
        if name == row:
            for cx, value in cells.items():
                values.setdefault(cx, value)
    if not values:
        return []
    out = [(columns.get(1, "(row)"), values.pop(1))]
    return out + [(columns[cx], values[cx]) for cx in sorted(values) if cx in columns]


def table_path(view: View, table: str) -> str:
    """UnitData -> Units\\UnitData.slk: the listed .slk of that name nearest the root (Custom_V1\\Units\\UnitBalance.slk
    loses to Units\\UnitBalance.slk, which the game reads)."""
    name = norm(table)
    if "\\" in name or name.lower().endswith(".slk"):
        return name if name.lower().endswith(".slk") else name + ".slk"
    want = name.lower() + ".slk"
    found = sorted({n for key, (n, _) in view.merged().items() if key.rsplit("\\", 1)[-1] == want},
                   key=lambda n: (n.count("\\"), n.lower()))
    if not found:
        raise DataError(f"{table}: no {table}.slk in the merged archives ({view.edition()})")
    if len(found) > 1 and found[0].count("\\") == found[1].count("\\"):
        raise DataError(f"{table}: several tables of that name, give the path: " + ", ".join(found))
    return found[0]


def profile_files() -> list[str]:
    """The profile .txt files FindConfigValue walks (config_files, then profile_files of g_metadata.c), in order:
    the first file whose section has the key wins. Read from the source so the list never drifts from the game's."""
    source = METADATA.read_text(encoding="utf-8")
    names: list[str] = []
    for table in ("config_files", "profile_files"):
        block = re.search(rf"cstring_t {table}\[\] = \{{(.*?)\bNULL\b", source, re.S)
        if not block:
            raise DataError(f"{METADATA}: no {table}[] table; tools/oww_data.py reads it from there")
        body = re.sub(r"//[^\n]*|/\*.*?\*/", "", block.group(1), flags=re.S)
        names += [n.replace("\\\\", "\\") for n in re.findall(r'"([^"]+)"', body)]
    return list(dict.fromkeys(names))


def parse_ini(text: str) -> list[tuple[str, dict[str, tuple[str, str]]]]:
    """[(section, {lower key: (key, value)})] as FS_ParseINI_Buffer reads a profile file: `//` comments, keys and
    values trimmed of spaces, the last assignment in a section winning."""
    sections: list[tuple[str, dict[str, tuple[str, str]]]] = []
    for raw in re.split(r"\r\n|\r|\n", text.lstrip("﻿")):
        line = raw.lstrip()
        if not line or line.startswith("//"):
            continue
        if line.startswith("["):
            sections.append((line[1:].split("]", 1)[0], {}))
        elif "=" in line and sections:
            key, value = line.split("=", 1)
            sections[-1][1][key.rstrip(" ").lower()] = (key.rstrip(" "), value.lstrip(" "))
    return sections


def profile_section(view: View, row: str) -> list[tuple[str, str, str]]:
    """[(key, value, file [archive])] of section `row` over the profile files, each key from the first file that has
    it, as FindConfigValue resolves it (a map's object data, which comes first in the game, is not read here)."""
    out: dict[str, tuple[str, str, str]] = {}
    for name in profile_files():
        hit = view.lookup(name)
        if not hit:
            continue
        data, where = view.read(name)
        for section, keys in parse_ini(data.decode("utf-8", "replace")):
            if section != row:
                continue
            for low, (key, value) in keys.items():
                out.setdefault(low, (key, value, f"{name} [{where}]"))
    return list(out.values())


def cmd_slk(view: View, args) -> int:
    path = table_path(view, args.table)
    data, where = view.read(path)
    fields = slk_row(data.decode("utf-8", "replace"), args.row)
    profile = profile_section(view, args.row)
    if not fields and not profile:
        raise DataError(f"{args.row}: no such row in {path} [{where}] and no [{args.row}] in the profile files")
    want = {c.lower() for c in args.columns}
    pick = (lambda key: not want or key.lower() in want)
    lines = [f"{path} [{where}] row {args.row}" + ("" if fields else ": no such row")]
    lines += [f"  {key}={value}" for key, value in fields if pick(key)]
    by_file: dict[str, list[str]] = {}
    for key, value, source in profile:
        if pick(key):
            by_file.setdefault(source, []).append(f"  {key}={value}")
    for source, keys in by_file.items():
        lines += [f"{source} [{args.row}]", *keys]
    missing = sorted(want - {k.lower() for k, _ in fields} - {k.lower() for k, _, _ in profile})
    if missing:
        lines.append("not in the row nor its profile section: " + ", ".join(missing))
    emit(lines, "slk")
    return 1 if missing else 0


# --- str ----------------------------------------------------------------------------------------------------------

def wts_strings(text: str) -> dict[str, str]:
    """war3map.wts: STRING n { text }, read as TRIGSTR_n."""
    return {f"TRIGSTR_{int(n):03d}": body for n, body in
            re.findall(r"(?ms)^\s*STRING\s+(\d+)\s*(?://[^\n]*\n\s*)*\{\r?\n?(.*?)\r?\n?^\}", text.lstrip("\ufeff"))}


def cmd_str(view: View, args) -> int:
    key = args.key
    lines: list[str] = []
    trig = re.fullmatch(r"(?:TRIGSTR_)?(\d+)", key)
    if trig:
        if not view.archives[0].is_map:
            raise DataError(f"{key}: a map's string; name the map with --map")
        data = view.archives[0].read("war3map.wts").decode("utf-8", "replace")
        value = wts_strings(data).get(f"TRIGSTR_{int(trig.group(1)):03d}")
        if value is None:
            raise DataError(f"{key}: not in {view.archives[0].label}'s war3map.wts")
        emit([f"war3map.wts [{view.archives[0].label}]: {value}"], "str")
        return 0
    # The FDF StringLists (UI_GetString: the last one loaded wins) and the KEY=value tables of World Editor and the
    # trigger editor; every definition is shown, since the screen asking decides which file it loaded.
    for name, num, line, archive in grep_hits(view, key, STRING_PREFIX):
        stripped = line.strip()
        fdf = re.match(rf'^{re.escape(key)}\s+"(.*)"\s*,?\s*(?://.*)?$', stripped) if name.lower().endswith(".fdf") \
            else None
        ini = re.match(rf"^{re.escape(key)}\s*=(.*)$", stripped) if name.lower().endswith(".txt") else None
        if fdf or ini:
            value = fdf.group(1) if fdf else ini.group(1).strip()
            lines.append(f"{name}:{num} [{archive.label}]: {value}")
    if not lines:
        raise DataError(f"{key}: in no StringList and no KEY= line below {STRING_PREFIX}\\ ({view.edition()})")
    emit(lines, "str")
    return 0


# --- img ----------------------------------------------------------------------------------------------------------

def cmd_img(view: View, args) -> int:
    name = norm(args.path)
    local = Path(args.path)
    out = Path(args.out) if args.out else oww.SHOTS / "data" / (Path(name.replace("\\", "/")).stem + ".png")
    out.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="oww-data-") as tmp:
        if local.is_file():
            source, where = local, str(local)
        else:
            data, where = view.read(name)
            source = Path(tmp) / Path(name.replace("\\", "/")).name
            source.write_bytes(data)
        proc = subprocess.run([str(BLP2JPG), "-o", str(out), str(source)], capture_output=True, text=True,
                              encoding="utf-8", errors="replace", env=oww.tool_env())
    if proc.returncode:
        raise DataError(f"{name} [{where}]: {proc.stderr.strip() or f'blp2jpg exit {proc.returncode}'}")
    size = re.search(r"\((\d+x\d+)", proc.stdout)
    print(f"{name} [{where}] {size.group(1) if size else ''} -> {out}")
    return 0


COMMANDS = {"cat": cmd_cat, "ls": cmd_ls, "find": cmd_find, "grep": cmd_grep, "slk": cmd_slk, "str": cmd_str,
            "img": cmd_img}


def parser() -> argparse.ArgumentParser:
    ap = argparse.ArgumentParser(prog="oww.py data", description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    common = argparse.ArgumentParser(add_help=False)
    common.add_argument("--roc", action="store_true", help="Reign of Chaos: hide the War3x archives as the engine does")
    common.add_argument("--map", default="", help="a map searched before the archives")
    common.add_argument("--data", default="", help="the data folder (default: $WC3DATA or .wc3data)")
    sub = ap.add_subparsers(dest="cmd", required=True)
    c = sub.add_parser("cat", parents=[common], help="the file as the engine loads it")
    c.add_argument("path")
    c.add_argument("--all", action="store_true", help="every archive holding it, the one read marked")
    c.add_argument("-o", dest="out", default="", help="write the file here instead of to stdout")
    sub.add_parser("ls", parents=[common], help="a folder of the merged archives").add_argument("dir", nargs="?")
    sub.add_parser("find", parents=[common], help="files matching a glob").add_argument("glob")
    g = sub.add_parser("grep", parents=[common], help="text files holding TEXT")
    g.add_argument("text")
    g.add_argument("dir", nargs="?")
    s = sub.add_parser("slk", parents=[common], help="a row of an SLK table and its profile section")
    s.add_argument("table")
    s.add_argument("row")
    s.add_argument("columns", nargs="*")
    sub.add_parser("str", parents=[common], help="a string key").add_argument("key")
    i = sub.add_parser("img", parents=[common], help="a BLP or TGA as PNG")
    i.add_argument("path")
    i.add_argument("-o", dest="out", default="", help="the PNG (default build/shots/data/NAME.png)")
    return ap


def main(argv: list[str]) -> int:
    args = parser().parse_args(argv)
    try:
        ensure_built(oww.MPQTOOL, *([BLP2JPG] if args.cmd == "img" else []))
        data = Path(args.data) if args.data else oww.data_dir()
        view = View(data, args.roc, args.map)
        return COMMANDS[args.cmd](view, args)
    except DataError as error:
        print(f"data {args.cmd}: {error}", file=sys.stderr)
        return 1
    except BrokenPipeError:  # `| head` took what it wanted
        sys.stdout = open(os.devnull, "w", encoding="utf-8")
        return 0
