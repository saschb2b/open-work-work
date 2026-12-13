---
paths:
  - "tools/**"
  - "tests/*.py"
---

# Tools and scripts

For `tools/` (Python and shell scripts, the C tools' sources) and the Python tests in `tests/`. What each tool does
is in [tools/README.md](../../tools/README.md).

- **One front door.** An agent builds, tests and captures through `tools/oww.py` (or the project's MCP server, which
  serves the same functions). A new workflow becomes a subcommand or a function there before it becomes a recipe in
  a doc or a brief: a recipe is retyped, mistyped and forgotten; a command is not.
- **Answer with the complaints, keep the rest.** A tool prints what needs a reader (errors, failing assertions with
  `file:line`, a summary line, the path of the full log) and writes the whole output under `build/logs/`. It exits
  non-zero when something failed.
- **Every script runs from every shell on every platform.** On Windows that is PowerShell, Git Bash and MSYS2, none
  of which has all of `make`, `gcc`, `git` and `python3`:
  - call `winenv.add_tool_dirs()` before starting `gcc`, `pkg-config` or `git`; start `make` through
    `oww.make_command()` and built programs with `env=oww.tool_env()` (their DLLs are found through `PATH`);
  - name built programs with `oww.EXE` (`.exe` on Windows); never start `python3` by name, use `sys.executable`;
  - no `/tmp`, no `~` in paths handed to programs; use `tempfile` and `Path`;
  - read and write text with `encoding="utf-8"`, and write with `newline="\n"` (the repository is LF everywhere);
  - print only what the console can encode, or the script dies on a Windows console (`→` is not in cp1252).
- **A script that starts the game owns its lifetime.** It ends every game, editor and test program it started on
  every way out: a normal end, an exception, Ctrl-C, SIGTERM, SIGHUP. Prefer `tools/oww.py shot`; otherwise call
  `oww.stop_on_signals()` and start the child with `oww.run_owned(cmd, timeout=...)` (it stops the child's whole
  process group on each of those). Every run is bounded twice: `+com_frame_limit N` and a wall-clock timeout. Never
  leave a game in the background. The engine backs this up: a hidden run and the test program quit when their parent
  is gone (`com_exit_with_parent`); set it to `0` only for a run meant to outlive the script. The pattern is in
  [docs/running-the-game.md](../../docs/running-the-game.md#a-script-owns-the-games-it-starts).
- **Retail 1.29.2 runs only through `tools/oww.py retail`** (`oww_retail.run`): its own Xvfb, its own Wine prefix,
  both stopped on every way out, SIGKILL included. A script never starts `xvfb-run`, `Xvfb` or `wine` for the game
  itself, and never puts Wine on the desktop's display. What the command does not cover yet becomes an option of
  it, not a script beside it ([measuring retail](../../docs/retail-measurement.md)).
- **Standard library only**, so a tool runs where the build runs. Pillow is optional where a picture is shrunk.
- **Retail data never comes from a default path.** Take it from `oww.data_dir()` (`$WC3DATA`, `.wc3data`, the main
  checkout's `.wc3data`) or an argument, and never write into it.
- **A tool has a test** in `tests/test_<tool>.py` (`unittest`, made-up inputs in a temporary folder) and a make
  target that `make test` runs. A test nothing runs rots: `engine_boundary_audit.py --self-test` was failing
  on a term of a removed game, unnoticed, until a make target ran it.
- **A new tool gets its line in `tools/README.md`.** `make lint` checks that every Python file compiles; shell
  scripts pass `shellcheck --severity=warning`.
