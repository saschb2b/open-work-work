---
paths:
  - "tests/**/*.c"
  - "tests/**/*.h"
  - "games/warcraft-3/tests/**"
  - "games/warcraft-3/game/tests/**"
---

# Tests

## Reproduce first

- Record the `oww build test` baseline before fixes. Confirm the new regression fails for the right reason.
  Check authoritative data and production paths before editing behavior. Exercise the player's action,
  actual order, timing, dispatch, serialization, callbacks and observable result. Use deterministic time.
- Prefer headless tests and fixtures. Extend missing harness or diagnostic coverage. For values use
  `oww trace SUITE PATTERN --at FILE:LINE [FORMAT] EXPR ...` under gdb, then targeted diagnostics if needed.
  Remove investigative traces. See [test-first verification](../../CONTRIBUTING.md#test-first-behavior-verification).
- Launch only for a named gap such as framebuffer output or platform input after checking testability.
  Bound the run, reach the affected state, inspect the result and turn gameplay failures into tests.
  Startup alone proves little. Once covered, use the test even after rebuilds or branch updates.

## Adding and running one test

- New files are discovered automatically. Use `games/warcraft-3/game/tests/t_<topic>.c` for in-engine
  and `games/warcraft-3/tests/test_editor_<topic>.c` for editor tests. Prefix static names and macros by
  topic for unity builds. Include `t_utils.h` for engine fixtures and share helpers through headers.
  Each file must also compile independently in parallel shards. Check `oww build check-game-wc3-test`
  and `oww build check-standalone`.
- Set every dependency explicitly, including constants, data rows, types, canvas and current player.
  Restore changes outside the per-test reset. Verify alone and with TEST_ORDER=reverse and shuffle.
  Fix reset leaks in `reset_test_state`. See [order independence](../../docs/unit-testing-cookbook.md#order-independent-tests).
- Compile first. Use `oww test wc3-engine 'suite.name*'` (generated TFT fixture MPQ, `--roc` for ROC)
  or `oww test commands 'editor_*'`. For repeated checks use `oww loop 'suite.name*' [PROBE]`, then
  `oww loop`. Reproduce sanitizer findings with `oww test SUITE PATTERN --asan`, fix and remove the
  finding from `tests/lint/sanitizers.txt`.

## What a change must cover

- Test every structural and behavioral change, including new functions, branches, fields and API contracts.
  Cover inverse paths, cache hits/misses, state transitions and tracked counters. For periodic work drive
  `G_RunFrame` or the real scheduler through resolution. Directly invoking the drain misses wiring bugs.
- Check production callers. Wire test-only functions or justify them in the commit. For reverts inventory
  every original symbol and verify complete removal or a live call graph in the revert alone, including
  handlers and schedulers.
- Cover WC3 data/UI changes in both ROC and TFT. TFT can replace entire files. For abilities use non-stock
  data plus stock-shaped `ability_audit -raw` cases (absent ROC columns, sentinel zeros, real BuffID/targs).
  Check player-visible locks, orders and movement across expiry, cancellation and removal by other abilities.
  See [ability tests](../../docs/games/warcraft-3/ability-implementation.md#4-tests-first-from-the-brief).

## Running the suites

Recheck the reproducer, then [affected suites](../../docs/checks.md#checks-by-change). Build both ways for
debug defines. Linux CI runs `make test`. Docs-only edits need text, link and diff checks. Report gaps.

## Failing tests

Fix every failure and warning encountered, including pre-existing ones. Check fixtures, stale literals,
mock registration and old harness calls. Update assertions alongside authored content. Never skip, disable
or weaken a test. Confirm the fix passes before finishing.
