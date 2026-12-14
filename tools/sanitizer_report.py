#!/usr/bin/env python3
"""Sanitizer findings of a SANITIZE=1 test run, ratcheted against tests/lint/sanitizers.txt (docs/sanitizers.md).

  python3 tools/sanitizer_report.py build/logs/asan.log            # fail on a finding the baseline does not hold
  python3 tools/sanitizer_report.py build/logs/asan.log --update   # rewrite the baseline to the run's findings

A finding is one line: the AddressSanitizer error kind with the function and file of the first frame in this
repository, or the UndefinedBehaviorSanitizer check with the file it fired in; no line numbers, so an unrelated edit
does not move it. Read per-process reports (ASAN_OPTIONS/UBSAN_OPTIONS log_path=) where suites run in parallel:
their output interleaves in one log. The baseline is CI's (its compiler attributes frames its own way). A test that
fails only under the sanitizers is a finding too (`test-failure suite.name`). The baseline only shrinks: a new finding
fails; one that no longer occurs is printed so the next `--update` drops it.
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BASELINE = ROOT / "tests" / "lint" / "sanitizers.txt"

ASAN_ERROR = re.compile(r"ERROR: AddressSanitizer: ([\w-]+)")
UBSAN_ERROR = re.compile(r"(?:^|\s)(\S+?):\d+:\d+: runtime error: (.*)")
FRAME = re.compile(r"^\s+#\d+ 0x[0-9a-f]+ in (\S+) (?:\./)?(\S+?)(?::\d+)*$")
TEST_FAIL = re.compile(r"^\s+(\w[\w.]*\.\w+) FAIL$")
TEST_SUMMARY = re.compile(r"^=== \d+/\d+ assertions passed in (\d+) test\(s\)")
ODR_SYMBOL = re.compile(r"\[1\] size=\d+ '([^']+)' (?:\./)?(\S+?):\d+")
# Library and system frames are not where the fix goes: the finding names the first frame in the repository's code.
OWN_DIRS = r"(client|server|common|renderer|shared|sound|games|tools|tests|editor|vendor|port)/"
OWN = re.compile("^" + OWN_DIRS)
# A program's stdout can land mid-line in front of a UBSan report on stderr ("Diese Karte wird ngames/..."): the
# repository path is the token's tail from its first top-level directory.
OWN_TAIL = re.compile(OWN_DIRS + r"\S*$")
REPORT_START = re.compile(r"ERROR: AddressSanitizer|runtime error:")


def ubsan_check(message: str) -> str:
    """The check without the values: addresses, numbers and the quoted value of a shift or overflow."""
    message = re.sub(r"0x[0-9a-f]+", "", message)
    message = re.sub(r"-?\b\d+(\.\d+)?(e[+-]?\d+)?\b", "N", message)
    message = re.sub(r"\s+", " ", message).strip()
    return message.split(", which")[0]


def ubsan_file(path: str) -> str:
    """The file a UBSan report names, without the text of another stream glued in front of it."""
    path = path.removeprefix("./")
    if path.startswith("/") or OWN.match(path):
        return path
    own = OWN_TAIL.search(path)
    return own.group(0) if own else path


def own_frame(lines: list[str], start: int) -> str:
    """'function file' of the first repository frame of the stack trace that starts at lines[start]."""
    in_trace = False
    for line in lines[start:start + 80]:
        if REPORT_START.search(line):
            break
        frame = FRAME.match(line)
        if frame:
            in_trace = True
            if OWN.match(frame.group(2)):
                return f"{frame.group(1)} {frame.group(2)}"
        elif in_trace:  # the first stack trace ended without a frame of ours
            break
    return "unknown"


def findings(text: str) -> set[str]:
    lines = text.splitlines()
    found: set[str] = set()
    for i, line in enumerate(lines):
        asan = ASAN_ERROR.search(line)
        if asan and asan.group(1) == "odr-violation":
            odr = next((m for m in map(ODR_SYMBOL.search, lines[i + 1:i + 3]) if m), None)
            found.add(f"odr-violation {odr.group(1)} {odr.group(2)}" if odr else "odr-violation unknown")
            continue
        if asan:
            found.add(f"{asan.group(1)} {own_frame(lines, i + 1)}")
            continue
        ubsan = UBSAN_ERROR.search(line)
        if ubsan:  # the file the check fired in; callers differ between compilers and the tests that reach it
            found.add(f"ubsan {ubsan_check(ubsan.group(2))} in {ubsan_file(ubsan.group(1))}")
            continue
        failed = TEST_FAIL.match(line)
        if failed:
            found.add(f"test-failure {failed.group(1)}")
    return found


def tests_run(text: str) -> int:
    """How many tests the C test programs report having run: a broken build runs none and finds nothing."""
    return sum(int(m.group(1)) for m in map(TEST_SUMMARY.match, text.splitlines()) if m)


def read_baseline(path: Path) -> set[str]:
    if not path.exists():
        return set()
    return {l for l in path.read_text(encoding="utf-8").splitlines() if l and not l.startswith("#")}


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("logs", nargs="+", type=Path,
                    help="output of a SANITIZE=1 test run, or a folder of per-process reports (log_path=)")
    ap.add_argument("--baseline", type=Path, default=BASELINE)
    ap.add_argument("--update", action="store_true", help="rewrite the baseline to this run's findings")
    ap.add_argument("--min-tests", type=int, default=0, help="fail when the logs report fewer tests run")
    args = ap.parse_args(argv)

    found: set[str] = set()
    ran = 0
    paths = [p for log in args.logs for p in (sorted(log.iterdir()) if log.is_dir() else [log])]
    for log in paths:
        text = log.read_text(encoding="utf-8", errors="replace")
        found |= findings(text)
        ran += tests_run(text)
    if ran < args.min_tests:
        print(f"sanitizers: the logs report {ran} tests run, fewer than {args.min_tests}: the build or a suite broke")
        return 1
    if args.update:
        header = "# sanitizers: known findings of `SANITIZE=1 make test` (docs/sanitizers.md); this list only shrinks.\n"
        args.baseline.write_text(header + "".join(f"{f}\n" for f in sorted(found)), encoding="utf-8", newline="\n")
        print(f"sanitizers: baseline holds {len(found)}")
        return 0
    baseline = read_baseline(args.baseline)
    new = sorted(found - baseline)
    fixed = sorted(baseline - found)
    for line in new:
        print(f"new: {line}")
    if new:
        print(f"sanitizers: {len(new)} new finding(s); fix them (docs/sanitizers.md), never add them to the baseline")
    if fixed:
        print(f"sanitizers: {len(fixed)} baseline entr{'y' if len(fixed) == 1 else 'ies'} no longer seen; drop "
              f"them with --update after a full run:")
        for line in fixed:
            print(f"  {line}")
    if not new:
        print(f"sanitizers: ok, {ran} tests ({len(found)} known findings, {len(baseline)} baselined)")
    return 1 if new else 0


if __name__ == "__main__":
    sys.exit(main())
