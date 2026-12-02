# Contributing

For release publication and artifact verification, see [GitHub Releases](docs/releasing.md).

## Developer Documentation

Investigation findings are part of the contribution. Follow the
[Documentation Guide For Agents](docs/documentation-guide.md) whenever implementation work requires reconstructing behavior from
code, game data, runtime logs, history, issues, or external references. Add focused documents to the nearest subsystem index so the
next contributor can find the answer without repeating the lookup.

## Test-First Behavior Verification

Prefer added regression tests over launching the game to verify gameplay functionality. Reproduce the situation that
would otherwise require playing a map, issuing console commands, or watching a cinematic. Headless tests can execute
the real game module through the test binary; this does not require opening the game or using installed retail archives.

1. Establish the expected contract from authoritative data and the actual code path. Describe the initial state, inputs,
   event order, timing, and expected observable result.
2. Add the smallest representative fixture and drive production entry points: orders, script/native dispatch, scheduler
   ticks, animation end callbacks, save/load, or message encode/decode, as relevant. Advance simulation time explicitly.
   Avoid wall-clock sleeps, copies of production algorithms, or mocks that replace the behavior being verified.
   A non-stock Data cell is required so the test cannot pass on a hardcoded retail constant; it does not replace a
   stock-shaped case, omitted ROC column, or the brief's actual BuffID/`targs`. Assert the gameplay lock that should
   have ended, not only a buff or helper the execute path already set.
3. Reproduce the failure before fixing it. Include the relevant interruption, pause, inverse, invalid-target, or restoration
   case; success-path helper tests alone do not establish that the gameplay lifecycle works.
4. Fix the owner, rerun the regression, then run the required suite. For WC3 data changes, cover both ROC and TFT schemas
   with fixtures; running the same TFT-only fixture twice does not test ROC column names.
5. If the harness lacks something needed to reproduce the situation, extend the harness, fixture generator, or diagnostic
   tool. Once an automated reproducer covers the behavior, use it for subsequent edits and rebases instead of replaying the game.

The Raven Form refactor provides concrete examples in `games/warcraft-3/game/tests/`: `t_unit.c` issues a morph followed
by Move before animation completion and checks that ascent continues without replacing Move; it also covers pause and
reversal. `t_combat.c` tests an animation end callback installing another sequence, `t_slk.c` covers ROC rawcode columns,
and `t_game.c` checks persistence. The generated `mdxgen morph` model supplies the required sequences without retail assets.
See [ability implementation](docs/games/warcraft-3/ability-implementation.md) for ownership and test design.

Launch the game only for a specific property that remains untestable after considering these options, such as framebuffer
output or OS input integration. State that coverage gap before launching, keep the run bounded with `+com_frame_limit N`,
and capture just the relevant behavior. A newly discovered gameplay failure should become a regression test so another
manual run is unnecessary. Passing behavior tests do not prove visual correctness; report that limit when it matters.
There is no blanket requirement to launch the game after an implementation, rebase, or build.

For code and executable fixture/build changes, build the affected targets and run `make test` before committing.
Documentation-only changes need text, relative-link, and `git diff --check` validation; no game launch or full suite is needed.

## Test Fixtures and MPQ Assets

- Tests must not depend on a developer's local Warcraft III data or `War3.mpq`. Add archive fixtures under `games/warcraft-3/tests/resources-src`; `make test-assets` packs that tree into the generated `build/tests/tests.mpq`, and tests should read from that fixture MPQ instead.
- Tests must not read from ignored local extraction folders such as `data/fdf` or `data/Warcraft III`. If a Warcraft III test needs FDF, map, texture, model, or other archive content, copy the minimal fixture into `games/warcraft-3/tests/resources-src`, add it to `build/tests/tests.mpq`, and read it from that generated archive.
- When a test fixture intentionally replaces an actual game archive file with custom content, use the same archive path and filename as the real game file. Do not invent project-specific replacement names for files that are meant to stand in for game files; keep the Warcraft-style name and make only the contents custom.

## Test Framework

All tests use `shared/test.h`. A test self-registers at load time via `__attribute__((constructor))` — no `main()` or manual `RUN_TEST()` needed:

```c
#ifdef BZ_TESTS
#include "shared/test.h"
TEST(suite_name, test_name) {
    T_EQ(actual, expected);
    T_STREQ(actual_str, expected_str);
    T_FEQ(a, b, 0.001f);
}
#endif
```

The registry lives in `libshared` so game-module constructors register into the same list as engine tests. Run with `+dedicated 1 +test '<pattern>'` where pattern supports `*` wildcards and `suite.*` prefix matching.

Tests run in source order (link order across files, dependency modules first) on Linux and Windows alike. MinGW calls a
module's constructors in reverse, so `Test_Register` in `shared/test.c` inserts each Windows registration at the start
of its module's run; `test_registry.registers_in_source_order` in `tests/test_compat.c` guards it. Before that, Windows
ran every suite backwards, and tests that read a value a later test changes (`r_cursor`, the Setup.mpq map list in
`test-commands`) failed only there. A test that passes alone but fails in its suite is reading state an earlier test
left behind.

Available assertions: `T_ASSERT(cond)`, `T_EQ(a,b)`, `T_NE(a,b)`, `T_FEQ(a,b,eps)`, `T_STREQ(a,b)`, `T_NULL(p)`, `T_NOT_NULL(p)`.

Warcraft III tests share `alloc_test_unit()` from `games/warcraft-3/game/tests/t_utils.c`. For IDs backed by a real `UnitBalance` row, the helper initializes current/max health to the authored `maxHealth`, matching the live-unit contract of `SP_SpawnUnit`. Tests that need a dead unit must set `health.value = 0` explicitly; otherwise selection and order validation will correctly reject the fixture through `M_IsDead()`.
`setup_test_world()` installs a mutable synthetic `mapInfo_t`, but production exposes it through `level.mapinfo` as `mapInfo_t const *`. Tests that need to configure synthetic player-slot metadata must cast that fixture view back to `mapInfo_t *` (for example `((mapInfo_t *)level.mapinfo)->players[1].playerType = ...`) rather than assigning through the const production pointer.

Assertion failures always include `__FILE__` and `__LINE__`. Under GitHub Actions, the runner also emits a workflow error annotation so failures are clickable at the originating source line.

`make test` also writes one JUnit XML report per `shared/test.h` suite invocation under `build/tests/junit/`. The test runner enables the same output for direct runs when `TEST_JUNIT=/path/to/report.xml` is set; `TEST_JUNIT_SUITE=name` optionally overrides the `<testsuite>` name. Reports are separate per executable/in-engine mode so parallel `TEST_JOBS` runs never share a writable XML file. Shell-only checks such as `test-jass-build` continue to report through their process exit status and console output. The `test` job in [ci.yml](.github/workflows/ci.yml) uploads the raw reports as the `junit` artifact.

Tests that write files (saves, progress files, scratch homes) must use `Test_TempPath("name")` from
`shared/test.h` instead of fixed `/tmp/...` or working-directory paths. It returns
`$TMPDIR/openwarcraft3-tests-<pid>/name` and removes that directory tree at exit, so concurrent suites (several
worktrees, or ROC/TFT engine runs) never share a file. Results come from a 32-entry ring; copy a path into a
buffer if a test keeps more alive. Fixed paths caused intermittent `wc3_save.rejects_prior_save_versions` failures,
and a native Windows build reads `/tmp` as `\tmp` on the current drive: `test-mpq-compression`'s `/tmp/oww-mpq-*`
templates failed in the Windows CI job (checkout on `D:`) while passing on machines that happen to have `C:\tmp`.

### Warcraft III Save/Load

Save compatibility is not a goal. Bump the save format when the serialized contract changes and reject mismatched versions or layouts; do not add migrations, frozen layouts, or compatibility extensions. Cover rejection as well as current-state round-trips.

The WC3 serializer follows the Quake 2 `g_save.c` pattern but writes a versioned envelope and converts `F_EDICT` references to entity indexes. Keep `games/warcraft-3/game/g_save.c`'s `field_t fields[]` synchronized with every persistent pointer in `struct edict_s`. Edict C callbacks use `F_CFUNCTION` and must be listed in `save_cfunctions[]`; JASS `F_FUNCTION` stays name-string identity for timers/triggers. Update the round-trip test whenever the edict contract changes, and save while each new think pointer is live — `G_RunEntities` does not prove `WriteGame`. See [WC3 Save/Load](docs/games/warcraft-3/save-load.md).

Do not include `test_framework.h` — it has been removed. Do not write a `main()` for test files; link against `tests/test_runner.c` instead.

### Message Delta Tests

Every field or flag added to `entityState_t` travels over the network via `MSG_WriteDeltaEntity`/`MSG_ReadDeltaEntity`.
Write a round-trip test whenever you add a new field, flag, or packed value to confirm the serialization contract:

```c
TEST(net, entity_delta_preserves_my_flag) {
    uint8_t buf[256];
    sizeBuf_t sb = make_msg_buf(buf, sizeof(buf));
    entityState_t from = { 0 }, to = { .number = 9, .model = 3, .flags = EF_MY_FLAG }, out = { 0 };
    uint32_t bits = 0;
    int number;

    MSG_WriteDeltaEntity(&sb, &from, &to, true);
    sb.readcount = 0;
    number = MSG_ReadEntityBits(&sb, &bits);
    MSG_ReadDeltaEntity(&sb, &out, number, bits);

    T_EQ(number, 9);
    T_ASSERT(out.flags & EF_MY_FLAG);
}
```

Key points:
- Set `from` to all-zero and `to` to only the fields under test so the delta is minimal.
- Always set a non-zero `model` alongside new fields — a zero-model entity may be skipped by the delta encoder.
- Reset `sb.readcount = 0` between write and read; `make_msg_buf` is defined in the same test file.
- Engine field tests live in `tests/test_net.c`; WC3 snapshot flag tests live in `games/warcraft-3/tests/test_server_net.c`.
- After verifying network survival, test the game-logic side separately (see below).

### Unit Behaviour Tests via `CustomizeEntity`

Server-side per-client state filtering happens in WC3's `G_CustomizeEntity` (exported as `globals.CustomizeEntity`).
Test that function by driving game state, calling it with a copied `entityState_t`, and asserting the resulting flags:

```c
TEST(wc3_api, my_feature_sets_correct_flags) {
    entityState_t state = { .number = 7, .model = 11 };
    edict_t ent = { 0 };

    /* Drive the entity into the desired server state here */

    globals.CustomizeEntity(3, &ent, &state);   /* player 3 */
    T_ASSERT(state.flags & EF_MY_FLAG);
    T_ASSERT(!(state.flags & EF_OTHER_FLAG));
}
```

Key points:
- `CustomizeEntity` receives a *copy* of the entity state and mutates it; the edict's own `s` is unchanged.
- Call it once per logical state transition to test each branch.
- Change the recipient player argument to test visibility gating.
- These tests live in `games/warcraft-3/game/tests/t_api.c` (`wc3_api.customize_entity_*`).

## Build and Linking

[ci.yml](.github/workflows/ci.yml) runs on every push to `main` or `dev` and on every pull request. Its jobs are `scripts`
(shellcheck and actionlint), `lint` (`make lint`), `test` (a `WERROR=1` build and `make test` on ubuntu-24.04) and `windows`
(an MSYS2 release build, then `make test-windows`, the suites listed in [Windows build](docs/windows-build.md#tests-on-windows)). The Linux CI jobs and the Linux job in [release.yml](.github/workflows/release.yml) install exactly the
Ubuntu 24.04 packages listed in `tools/ci/apt-packages.txt` with `--no-install-recommends`. Keep Linux build dependencies in that
file rather than installing them in individual jobs or relying on software preinstalled on the GitHub-hosted runner.
`tools/ci/Dockerfile` bakes the same list into a local image (`docker build -f tools/ci/Dockerfile -t open-work-work-ci .`), so a
container build matches CI. No CI image is published.

- Never add `DYLIB_LOOKUP := -Wl,-undefined,dynamic_lookup` or otherwise rely on `-Wl,-undefined,dynamic_lookup` in this repository.
- If a target has unresolved symbols, fix the dependency graph or shared implementation instead of weakening the linker contract.

## Browser platform foundation

The opt-in `make web-warcraft3-foundation` target builds only the Emscripten/SDL2/WebGL 2 smoke test. See [Browser platform](docs/platform/browser.md). Do not treat this as a Warcraft III runtime or substitute it for the native test suite.
