---
paths:
  - "tools/**"
  - "tests/*.py"
---

# Tools and scripts

- Put new workflows behind `tools/oww.py` before documenting them. Report failures with file and line,
  summary and log path. Keep full output under build/logs. Exit nonzero on failure.
- Standard library only, optional Pillow for pictures. Support Linux, macOS and Windows (PowerShell,
  Git Bash, MSYS2). Call `winenv.add_tool_dirs()` before gcc, pkg-config or git. Use `oww.make_command()`,
  `oww.EXE`, `env=oww.tool_env()`, `sys.executable`, pathlib and tempfile. Avoid /tmp and ~ in arguments.
  Read/write UTF-8, write LF (`newline="\n"`), print only console-encodable text.
- [Own child lifetimes](../../docs/running-the-game.md#a-script-owns-the-games-it-starts). Prefer
  `oww shot`. Otherwise use `oww.stop_on_signals()` and `oww.run_owned(cmd, timeout=...)`. Bound games
  with +com_frame_limit and a wall timeout. End all game/editor/test groups on completion, exceptions,
  Ctrl-C, SIGTERM and SIGHUP. Keep com_exit_with_parent unless intentionally outliving the script.
- [Retail](../../docs/retail-measurement.md) only through `oww_retail.run` (private Xvfb and Wine
  prefix, cleanup even on SIGKILL). Extend its options as needed. Never start Wine or a display
  separately. Use `oww.data_dir()` or explicit data arguments. Never write into the installation.
- Add `tests/test_<tool>.py` (unittest, synthetic inputs in temporary folders), wire into a target
  covered by make test and index in [tools/README.md](../../tools/README.md). Run affected suites,
  lint and `shellcheck --severity=warning` on shell changes.
