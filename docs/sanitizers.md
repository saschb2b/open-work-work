# Sanitizers

AddressSanitizer (ASan) and UndefinedBehaviorSanitizer (UBSan) run the test suites in CI and on demand. They find
the bugs C lets through quietly: reads past a buffer, use after free, stack memory used after its function
returned, misaligned loads, signed overflow, shifts out of range, null passed where a pointer must not be. The known
findings are listed in `tests/lint/sanitizers.txt`, which only shrinks: a pull request may fix findings, never add
one.

The CI job `sanitizers (ASan + UBSan, Linux)` runs on every code pull request and `dev` push. Owner decision
2026-12-14: it becomes a required check of `dev`'s ruleset once it has run for a few days without a finding that
comes and goes between runs of the same code.

## Running it

| Command | What it does |
|---|---|
| `tools/oww.py test SUITE PATTERN --asan` | The suite's program built with both sanitizers in `build/asan/`, its tests matching PATTERN run, each finding printed as `sanitizer: <finding>` and counted as a failure |
| `make SANITIZE=1 build` | The whole build instrumented; use a tree of its own (`BIN_DIR=build/asan/bin LIB_DIR=build/asan/lib`) or a checkout with no debug build, since every library must carry the instrumentation |
| `make -k SANITIZE=1 test > build/sanitizers.log 2>&1` | What CI runs, in the default tree, with `log_path=build/sanitizers/asan` and `.../ubsan` added to the options below |
| `python3 tools/sanitizer_report.py build/sanitizers.log build/sanitizers` | The run's findings against the baseline: fails on a new one, lists those no longer seen |
| `python3 tools/sanitizer_report.py sanitizers.log sanitizers --update` | Rewrites the baseline, from CI's `sanitizers-log` artifact (`gh run download RUN -n sanitizers-log`) and only after fixing findings |

**The baseline is CI's.** GCC 13 on CI attributes some frames differently than a newer local compiler, so a local
full run may list findings CI does not, and the reverse. Reproduce locally; rewrite the baseline from CI's artifact.
The suites run in parallel, so CI has each process write its reports to a file of its own (`log_path`): in one log
they interleave and lose their stack traces. GCC links ASan and UBSan as two runtimes (`libasan.so`, `libubsan.so`),
each with its own report file, and UBSan's call that sets its path binds to ASan's copy: on its own, every UBSan
`runtime error` stays on stderr and ASan switches to `ubsan.<pid>` at UBSan's first report. `shared/sanitizer_logs.c`,
a constructor in libshared, sets libubsan's own copy through `dlsym`, so a GCC run leaves per process:

| File | Holds |
|---|---|
| `asan.<pid>` | ASan's reports before UBSan's first |
| `ubsan.<pid>` | ASan's reports after it |
| `ubsan.runtime-error.<pid>` | UBSan's reports (not `ubsan.<pid>`: two runtimes opening one file overwrite each other) |

Clang's single runtime writes both to the file and needs none of it (`tests/test_sanitizer_logs.py`, #2116). The
report reads the shared log too, where another program's output can stick to the front of a UBSan line from a
program without libshared; it names the file from its first repository directory on
(`repo_path`), so `...common/mpq.c` and `.common/mpq.c` are the baseline's `common/mpq.c` and not a new finding.

Sanitizers need GCC or Clang on Linux or macOS; MinGW has no ASan. The run is about twice as slow as the debug
build. `SANITIZE=1` compiles with `-fsanitize=address,undefined -fsanitize-recover=address,undefined
-fno-omit-frame-pointer`; the run sets `ASAN_OPTIONS=halt_on_error=0:detect_leaks=0:detect_odr_violation=0` and
`UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=0`, so each report is printed and the program goes on.

## Reading a finding

A finding is one line: the ASan error kind with the function and file of the first stack frame in this repository
(library frames are skipped), or `ubsan`, the check and the file it fired in. Line numbers are left out so an
unrelated edit does not move a finding.

| Finding | Usually means |
|---|---|
| `heap-buffer-overflow F file` | `F` reads or writes past an allocation: a missing terminator, a length taken from the wrong field |
| `heap-use-after-free F file` | `F` holds a pointer into memory freed earlier, often a list rebuilt under an iterator |
| `stack-use-after-return F file` | a pointer to a local escaped its function (a returned buffer, a pointer stored in a static or a test fixture) |
| `ubsan member access within misaligned address for type 'const struct uiLabel_t'` | a struct read in place from a byte stream (`svc_layout` payloads); copy it out with `memcpy` |
| `ubsan load of misaligned address for type 'uint32_t'` | an integer read through a cast pointer into a byte buffer; same fix |
| `ubsan left shift of negative value`, `signed integer overflow` | arithmetic that wants an unsigned type or a wider one |
| `ubsan null pointer passed as argument N` | `memcpy(dst, NULL, 0)` and friends: skip the call when the length is 0 |
| `test-failure suite.name` | the test passes in the debug build and fails instrumented: uninitialized memory (ASan does not zero `malloc`), or a bug above changing the result |

## Fixing one

1. Pick a finding from `tests/lint/sanitizers.txt` or from a red `sanitizers` job (its log is the `sanitizers-log`
   artifact).
2. Reproduce it with `tools/oww.py test SUITE PATTERN --asan`; the full report with every frame is in the log
   the command names.
3. Fix the code, never the test or the baseline: a cast read becomes a `memcpy`, a buffer gets its length checked.
   Silencing a check (`__attribute__((no_sanitize))`, a suppression file) needs a `/* HACK: */` with its reason
   ([c-style](https://github.com/saschb2b/open-work-work/blob/dev/.claude/rules/c-style.md)).
4. Delete the finding's line from `tests/lint/sanitizers.txt` in the same pull request.

The engine test world can contain edicts whose SLK overrides have already been freed, or whose fixture rows
were local to a test helper that returned. Reset the pools and aura caches directly during teardown. The
normal ability ownership change hook reads those rows to refresh active aura providers.

## What the run leaves out

- **Leaks** (`detect_leaks=0`): the test programs exit without freeing what they loaded; leak reports would bury
  everything else.
- **ODR violations** (`detect_odr_violation=0`): the `w3_*` tables and `hotkeys.c` are compiled into both
  `libgame` and the programs and libraries that link it, so ASan sees each global twice. That is the build's
  layout, not memory misuse; fixing it means linking those sources once.
- **Threads**: ThreadSanitizer cannot run beside ASan; its recipe is in [threads](architecture/threads.md).
