---
paths:
  - "tests/**/*.c"
  - "tests/**/*.h"
  - "games/warcraft-3/tests/**"
  - "games/warcraft-3/game/tests/**"
---

# Tests

For the test suites: `tests/`, `games/warcraft-3/tests/` and the in-engine tests in `games/warcraft-3/game/tests/`.
The harness, fixtures and worked examples are in `CONTRIBUTING.md` and
[docs/unit-testing-cookbook.md](../../docs/unit-testing-cookbook.md).

## Adding and running one test

- **A new test goes in a new file.** `games/warcraft-3/game/tests/t_<topic>.c` (in-engine) and
  `games/warcraft-3/tests/test_editor_<topic>.c` (the editor) are found by name: no makefile line, no list to
  extend. Adding to a file that other open pull requests also add to is what makes them conflict.
- **Prefix a test file's `static` names** (`mbi_capture`, `cmnn_find_unit`): the in-engine test library is a unity
  build, and `check-game-wc3-test` reads every `t_*.c` as one file scope. Two pull requests that each add a
  `static void capture` pass alone and break `dev` together.
- **A test file compiles on its own** (the library is built in
  [parallel shards](../../docs/build-and-renderer-platforms.md#parallel-unity-shards)): include `t_utils.h` for the
  shared fixtures (`alloc_test_unit`, `setup_test_world`, `run_test_jass`, ...) and put a helper another file needs
  into a header, not into the earlier file of the unity order. `make -j check-standalone` checks it.
- **Run only what you are writing.** `tools/oww.py test wc3-engine 'wc3_save.rejects*'` builds the test program and
  runs the matching tests (The Frozen Throne's data; `--roc` for Reign of Chaos);
  `tools/oww.py test commands 'editor.*'` does the same for a unit suite. The answer is the failing assertions with
  `file:line` and the summary line; the whole output is in `build/logs/`.
- **A sanitizer finding is a bug like a failing assertion.** Reproduce it with `--asan` on the same command, fix the
  code and delete its line from `tests/lint/sanitizers.txt`, which only shrinks ([sanitizers](../../docs/sanitizers.md)).
- **A test sets every piece of state its assertions depend on** (weapon and attack type, constants, SLK rows, the
  canvas, `currentplayer`) and restores what it changes outside the per-test reset. Check a new test alone and in
  `TEST_ORDER=reverse` / `TEST_ORDER=shuffle` runs; a leak the reset should clear is fixed in `reset_test_state`
  ([order-independent tests](../../docs/unit-testing-cookbook.md#order-independent-tests)).
- **Check that it compiles first.** `tools/oww.py build check-game-wc3-test` (or `check-<module>`, or `check` for
  all) runs the compiler's front end only: every error and most warnings in seconds instead of the minutes a build
  takes.

## Reproduce first

- **Never guess at a bug fix; reproduce it in a test first.** Confirm the root cause from a failing regression test, authoritative data, and the actual code path before changing production behavior. Recreate the gameplay situation in the test, including the relevant data, entry points, timing, and event order. Assertions are evidence; runtime logs and a game launch are not mandatory. To see values in the code under test, use `tools/oww.py trace` (values at a source line under gdb, no edit or rebuild) instead of a temporary `fprintf`; use targeted logs inside the test or CLI diagnostics when needed, then remove investigative traces. If existing fixtures or tools (`mpqtool`, `dbctool`, `mdxtool`) cannot answer the question, extend them rather than guessing or defaulting to another game launch. See [test-first verification](../../CONTRIBUTING.md#test-first-behavior-verification).
- **Note the baseline before fixing.** Run `make test` first and record pre-existing failures. Write each new test before its fix and confirm it fails.

## Tests instead of game launches

- **Verify behavior with automated tests instead of launching the game wherever possible.** Do our best to reproduce in tests the situation we would otherwise inspect in a gameplay session. Use the real production entry points and scheduler/callback path, deterministic simulation time, and representative fixtures; test the action sequence and observable result rather than copying the implementation into the test. Extend the harness or fixture when coverage is missing. A headless test runner may use the game binary without opening the game or playing through a map.
- **Game launches are an exception for a named coverage gap.** Before launching, identify the specific property that cannot be verified through tests or diagnostic tools, such as framebuffer output or platform input behavior. First try to make it testable. If a launch is still needed, exercise only that gap in a bounded run and turn any discovered gameplay failure into a regression test. Once the scenario is covered, use the test; do not repeat game launches just because code was rebased, moved, or rebuilt. See [verification workflow](../../CONTRIBUTING.md#test-first-behavior-verification).
- **Exercise the changed behavior, not just startup.** For order, networking, and UI logic, drive the real command,
  serialization, dispatch, and lifecycle paths from the test harness and assert the resulting state or output. A successful
  main-menu startup proves none of those contracts. If a visual/platform gap still needs a game run, reach the relevant
  connected state and capture the changed behavior, following the exception rule above.

## What a change must cover

- **Every structural change must include or update tests.** When you add a function, change a behavior path, fix a bug, or modify a struct/API contract, check whether existing tests cover the change.
- **New code paths need new tests.** If you add an `if` branch, a new function, a new field, or a new cache/state machine, write a test for the new path and its inverse.
- **A revert must remove the whole feature's wiring, not just the part that failed.** Before finishing a revert, list every symbol the original commits touched and confirm each is either fully removed or still has a complete, live call graph. `git diff <revert>^ <revert>` must read as self-consistent on its own; it must not depend on a later commit to become sound again. Do not leave a production entry point, such as a JASS native or command handler, driving a state machine whose periodic scheduler hookup was reverted out from under it.
- **Periodic functions need scheduler-path tests.** Any function meant to run every frame or tick, such as a `G_Run*` function, queue drain, or periodic sweep, needs a test proving the real scheduler calls it. Run the actual per-frame entry point (`G_RunFrame()` or equivalent) enough times to observe the queued state resolve; calling the drain function directly only proves it works in isolation.
- **A function with zero callers outside `tests/` is a red flag, not a coverage win.** Grep for callers before finishing a diff. If the only call sites are under `games/warcraft-3/game/tests/`, either wire it into the real path or explain in the commit message why it is intentionally test-only.
- **Cache/state-machine changes double-test.** Test both cache hit and cache miss paths, and verify performance counters where tracked.
- Verify every Warcraft III data/UI change in both ROC (default archives) and TFT (`-tft`). TFT archives override ROC
  paths and may replace whole FDF/string/data files rather than extending them, so cover both variants with fixtures and tests.

## Ability and data fixtures

- **Fixtures must not hide the authored contract.** Use a non-stock Data cell so the test cannot pass on a hardcoded
  retail constant, *and* a stock-shaped case from the brief (`ability_audit -raw`): omitted ROC columns, sentinel zeros,
  and the actual BuffID/`targs` tokens. Injecting the fourcc or scale the consumer already hardcodes is not coverage.
  See [ability tests](../../docs/games/warcraft-3/ability-implementation.md#4-tests-first-from-the-brief).
- **Assert the gameplay lock, not a proxy.** Expiry, cancel, and inverse tests check the observable a player would
  notice (channel code, movement flags, current order), not only the buff or helper execute already set. If another
  ability can strip that status, that path is in scope.

## Running the suites

- **`make test` is the umbrella target** for Linux CI on code PRs and integrated `dev` builds. It runs the unit, renderer, JASS and in-engine WC3 suites. Locally, run the suites for what you touched (see [Checks by change](../../docs/checks.md#checks-by-change)). Documentation-only edits need text, link, and diff checks, not builds, game launches, or the full test suite.
- **In-engine WC3 tests** live in `games/warcraft-3/game/tests/` and run headlessly against the generated fixture MPQ via `make test-wc3-engine` (or `build/bin/openwarcraft3-tests -data build/tests +dedicated 1 +test '*'`). They exercise production game code without an interactive gameplay session or a developer's installed archives.
- **Compile affected code and run tests before finishing implementation work.** Start with the regression reproducer,
  verify it fails before the fix and passes afterward, then run the suites for what you touched; CI runs `make test`.
  Test the affected contracts. A game launch is not a completion requirement; report any specific coverage gap.
- **Build the matrix.** When a change sits behind a `DEBUG`-style define, build with and without it; CI covers the rest.

## Failing tests

- **Do not disable a failing test.** Fix the code or fix the test — do not comment it out, add `SKIP`, or reduce its coverage.
- **"Pre-existing" failures and warnings are not an excuse.** If `make test` shows failures, fix them. Remove dead dispatchers still calling old harness macros (e.g., `RUN_TEST` in migrated suites), unwrap mock callbacks accidentally wrapped in `TEST()`, and ensure test fixtures are complete (e.g., load GlobalStrings.fdf when tests resolve string-table keys). If the build emits warnings in code you encounter during a task — even in files you did not change — fix them before finishing. A warning that was there before your change is still your responsibility to remove when you touch the surrounding code or discover it during a build.
- **Keep test assertions in sync with content.** When you update action bar names, inventory names, UI strings, or any other literal values the game writes to clients, update the matching `T_STREQ`/`T_EQ` assertions in the test suite immediately. A test that checks a stale string is a silent gap, not a passing test. Do not declare a task finished if `make test` shows any failures — find the root cause and fix it.
