#!/usr/bin/env python3
"""The compiler tools/oww.py gives make as CC when ccache is installed: `ccache_cc.py CCACHE COMPILER ARGS...`.

ccache caches one source compiled to one object, and passes every other call straight to the compiler. The
Makefile's unity builds pipe their sources to the compiler's standard input and compile and link in one call
(ccache: no_input_file), and its test programs compile several sources and link in one call (called_for_link), so
without this wrapper ccache caches nothing of either. Here each such call becomes what ccache caches:

- standard input is written to build/ccache/stdin-<content hash>.c and compiled from there (`-iquote .` keeps the
  includes resolving from the working directory first, as they did from standard input);
- a call that links compiles each source through ccache to an object of its own, then links those objects with the
  call's own link arguments, in the call's order;
- a syntax check (`-fsyntax-only`) of several sources checks each through ccache;
- `-M`/`-MM`/`-E`, a call with no source and a compile of several sources with `-c` go to the compiler as they are.

Every compile through ccache adds `-fdebug-prefix-map=<cwd>=.`: with CCACHE_BASEDIR at the checkout (oww.py sets
it) a debug object then hashes, and reads in gdb, the same in every git worktree of the repository.
docs/build-and-renderer-platforms.md#compiler-cache. Standard library only; tests/test_oww_ccache.py.
"""

from __future__ import annotations

import hashlib
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

# Options whose value is the next argument.
SEPARATE = {"-o", "-x", "-MT", "-MF", "-MQ", "-arch", "-framework", "-include", "-isystem", "-iquote", "-idirafter",
            "-I", "-L", "-D", "-U", "-Xlinker", "-imacros"}
# Options only the link step reads; a compile with -c would warn about -l and -L.
LINK_ONLY = ("-l", "-L", "-Wl,", "-Xlinker", "-framework")
LINK_FLAGS = {"-shared", "-dynamiclib", "-rdynamic", "-mwindows", "-static", "-static-libgcc", "-s"}
PASS_THROUGH = {"-E", "-M", "-MM"}
WORK = Path("build") / "ccache"


def parse(args: list[str]) -> list[tuple[str, list[str], str]]:
    """The call's arguments in order as (kind, tokens, language): kind is opt, link, out, x, src or input."""
    items, lang, i = [], "", 0
    while i < len(args):
        arg = args[i]
        takes = arg in SEPARATE and i + 1 < len(args)
        tokens = args[i:i + 2] if takes else [arg]
        if arg == "-x" or (arg.startswith("-x") and len(arg) > 2):
            lang = tokens[-1] if arg == "-x" else arg[2:]
            kind = "x"
        elif arg == "-o":
            kind = "out"
        elif arg == "-" or not arg.startswith("-"):
            kind = "src" if arg == "-" or (lang == "c" if lang and lang != "none" else arg.endswith(".c")) else "input"
        elif arg.startswith(LINK_ONLY) or arg in LINK_FLAGS:
            kind = "link"
        else:
            kind = "opt"
        items.append((kind, tokens, lang))
        i += len(tokens)
    return items


def stdin_file(data: bytes) -> str:
    """Standard input as a file named by its content, so the same unity build hashes the same in every worktree."""
    WORK.mkdir(parents=True, exist_ok=True)
    path = WORK / f"stdin-{hashlib.sha1(data).hexdigest()[:16]}.c"
    if not path.exists():  # another make job may write the same file: write a copy, then rename it into place
        fd, tmp = tempfile.mkstemp(dir=WORK, suffix=".tmp")
        with os.fdopen(fd, "wb") as f:
            f.write(data)
        os.replace(tmp, path)
    return path.as_posix()


def plan(ccache: str, compiler: str, args: list[str], read_stdin=lambda: sys.stdin.buffer.read(),
         objects_dir: str = "") -> list[list[str]]:
    """The commands that do what `compiler args` does, the compiles through ccache. One command without ccache when
    ccache would not cache the call anyway."""
    items = parse(args)
    sources = [item for item in items if item[0] == "src"]
    flags = set(args)
    syntax = "-fsyntax-only" in flags
    # Several sources to one -o is the compiler's to refuse.
    if not sources or flags & PASS_THROUGH or (flags & {"-c", "-S"} and len(sources) > 1):
        return [[compiler, *args]]
    stdin = stdin_file(read_stdin()) if any(item[1] == ["-"] for item in sources) else ""
    extra = [f"-fdebug-prefix-map={os.getcwd()}=.", *(["-iquote", "."] if stdin else [])]

    def named(src: str) -> str:
        return stdin if src == "-" else src

    if flags & {"-c", "-S"} or (syntax and len(sources) == 1):
        return [[ccache, compiler, *extra, *(named(a) for a in args)]]
    # A syntax check of several sources checks each; a link compiles each to an object, then links the objects.
    opts = [tok for kind, tokens, _ in items if kind == "opt" for tok in tokens]
    commands, link = [], [compiler]
    for kind, tokens, lang in items:
        if kind == "src":
            obj = os.path.join(objects_dir, f"{len(commands)}.o")
            commands.append([ccache, compiler, *opts, *extra, *([] if syntax else ["-c"]),
                             *(["-x", lang] if lang else []), named(tokens[0]), *([] if syntax else ["-o", obj])])
            link.append(obj)
        elif kind != "x":
            link.extend(tokens)
    return commands if syntax else [*commands, link]


def main(argv: list[str]) -> int:
    if len(argv) < 3:
        print("usage: ccache_cc.py CCACHE COMPILER ARGS...", file=sys.stderr)
        return 2
    ccache, compiler, args = argv[1], argv[2], argv[3:]
    WORK.mkdir(parents=True, exist_ok=True)
    objects = tempfile.mkdtemp(prefix="objects-", dir=WORK)
    try:
        code = 0
        for cmd in plan(ccache, compiler, args, objects_dir=objects):
            if cmd[0] == compiler and code:  # a compile failed: no link, its errors are the answer
                break
            code = subprocess.run(cmd).returncode or code
        return code
    finally:
        shutil.rmtree(objects, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(main(sys.argv))
