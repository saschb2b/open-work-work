---
paths:
  - "client/**"
  - "server/**"
  - "common/**"
  - "renderer/**"
  - "sound/**"
  - "games/warcraft-3/renderer/**"
---

# Engine layers and their boundary to the game

For `client/`, `server/`, `common/`, `renderer/`, `sound/` and the game's own renderer. These layers stay
game-neutral; the game module decides, the client draws.

## Architecture

See [ARCHITECTURE.md](../../ARCHITECTURE.md) for the full engine/game boundary, module structure, network state contracts, engine struct/API discipline, and UI rendering overview.

Key principles inline:

- Runtime modules communicate through function tables (`R_GetAPI`, `M_GetAPI`, game imports/exports).
- The server controls what the client draws via state bits in `playerState_t`. The client just reads them.
- Logic lives in the game module; the client is universal. Send results, never parameters the client must evaluate —
  see [Game Logic Stays in the Game Module](#game-logic-stays-in-the-game-module).
- Never hardcode game-specific asset names, animation names, or franchise-specific literals in engine code —
  including enum members, macros, and struct field names in `common/`, `renderer/`, `client/`, `server/`.
  A named boolean for one race/unit/spell (e.g. `RF_BUILDING_FIRE_UNDEAD`) does not belong in a shared enum
  even though the flags field itself is generic infrastructure. "Franchise-specific" also includes generic-sounding
  resources and mechanics unique to one game's design, such as WC3 Gold/Lumber. If a symbol added to a non-`games/` path is only consumed by one `games/<game>/` implementation, stop — move
  the resolution into that game directory and expose a generic field or callback instead, even when the name contains
  no obvious proper noun.
- Never use `#ifdef WC3` (or any per-game macro) to gate *any* code in shared engine
  files (`client/`, `common/`, `renderer/`, `server/`) — not just constants, but branches, command handlers,
  and logic blocks too. If code only matters for one game, it belongs in `games/<game>/`, reached through the
  existing function-table/vtable boundary (`re.*`, `gi.*`/`ge.*`, or a suitable gameplay interface; never `menu.*` for HUD).
  A shared dispatcher should stay entirely game-agnostic even when only one game currently drives it — other
  games simply never send that command, which is already harmless without a compile guard. Per-game constants
  live in `games/*/common/ui_constants.h` and resolve via the per-game `-I` include path.
- **Never widen `entityState_t` or `playerState_t` without asking.** These structs are network contracts — every byte change affects bandwidth, delta compression, and snapshot size. If you need more data in the entity state, discuss with the developer first. Use existing fields, renderer-side caches, or DBC lookups instead.

## Game logic stays in the game module

Quake 2/3 model: `games/<game>/game/` is `game.dll` and owns logic; `client/` is a universal `client.dll`.
Full rationale, ownership table and worked example: [docs/architecture/game-client-boundary.md](../../docs/architecture/game-client-boundary.md).

- **Never evaluate game behaviour in `client/`.** A formula, oscillator, curve, random pick, timer, threshold, or
  state machine whose inputs came from the server is logic. Evaluate it in the game and send the *result*. This holds
  even when nothing in the code is named after a game — a generic-looking `CL_*` helper that turns a rate and a
  magnitude into motion is still game logic in the wrong module.
- **Send results, not parameters.** New `playerState_t`, `entityState_t`, or message fields must be values the client
  can use without interpretation (a position, an offset, a registered asset index, a visibility bit). Fields such as
  magnitude, velocity, mode flags, or rule ids mean the consumer has to know the rule, so the logic travelled with them.
- **The client's whole job is: decode, interpolate two server samples, predict the local player's own generic input,
  draw server-authored payloads.** If a change needs more than that, it belongs in the game or in that game's renderer.
- **Render-rate presentation that needs a game's assets goes in `games/<game>/renderer/`** behind `re.*` (particles,
  MDX event children, weather, terrain deformation), started by a typed one-shot event the client merely forwards.
  There is no `cgame`; do not grow one inside `client/`.
- **Accept the server tick.** A game-evaluated value is sampled at 10 Hz and interpolated. Do not move evaluation into
  the client to gain frequency; raise it with the developer as a contract question instead.
- **Follow the Quake 2 precedent before inventing one.** View shake is `p_view.c` kicks (`playerState_t.viewoffset` /
  `eyeoffset` here), HUD is a server-authored layout, temp entities carry data to draw rather than rules to apply.
- **Reference failure:** PR 547 added WC3 camera-noise parameters to `playerState_t` and ran the waveform in
  `client/cl_view.c`. It passed the engine-boundary audit because no symbol was game-named. The audit is necessary,
  not sufficient — read every `client/` diff for evaluation, not just for names.

## Boundary check before finishing a diff

- **Engine/game-boundary diff check:** Before finishing any diff that touches `client/`, `common/`, `renderer/`, or
  `server/`, check the diff for two things: (1) any new enum member, macro, or struct field whose name contains a
  race/faction/unit/spell/franchise-specific proper noun, and (2) any new `#ifdef <GAME>` guard or hardcoded
  per-game command string added to a function that previously had none. Either one means the change belongs in
  `games/<game>/` instead — route it through the shared dispatcher's existing function-table hook (or add one)
  rather than branching inline. "Franchise-specific" includes generic-sounding resource and mechanic names that are
  unique to one game's design, such as WC3 Gold/Lumber; it is not limited
  to character, race, or spell names. If a new `common/`, `client/`, `renderer/`, or `server/` symbol is only consumed
  by logic in one `games/<game>/` directory, that is itself the signal to move it, regardless of how generic the name
  sounds. A `client/` change that *evaluates* server-supplied parameters (rate, magnitude, curve, mode) is a third
  violation with no tell-tale name; see [Game Logic Stays in the Game Module](#game-logic-stays-in-the-game-module).
  Run the engine-boundary check mechanically with `python3 tools/engine_boundary_audit.py`: it diffs those
  directories against `main` and flags new symbols matching the maintained per-game term list and new `#ifdef <GAME>`
  guards. Run it before finishing any diff touching those directories. See PR #412 (`EF_RESOURCE_GOLD_SOURCE` /
  `RESOURCE_GOLD_SOURCE_MIN_DISTANCE` in `common/shared.h` and `CL_BuildCursorTooCloseToGoldSource` in
  `client/cl_view.c`) for the kind of violation a visual scan missed, and see
  [docs/architecture/server-selected-effects.md](../../docs/architecture/server-selected-effects.md) for the reference
  pattern and worked examples of these mistakes and the fixes.
- **Before finishing any diff that touches `common/`, `renderer/`, `client/`, or `server/`**, re-read every
  new enum member, macro, and struct field you added. If any symbol name contains a race, faction, unit, or
  spell name from a specific game's fiction, stop and move it into `games/<game>/` — see
  [docs/architecture/server-selected-effects.md](../../docs/architecture/server-selected-effects.md).

## Server-authoring pattern (Quake 2 STAT_LAYOUTS)

- `uiflags` bitmask hides layout layers: each bit corresponds to a `UILAYOUTLAYER` value. Server sets bits to hide layers, client checks `(1 << layer) & uiflags`.
- `client_ui_state` enum (`CLIENT_UI_GAME`, `CLIENT_UI_LOADING`, `CLIENT_UI_CINEMATIC`) controls broad client modes.
- Never hardcode game-mode-specific skip logic in the client. The server sets the appropriate flags; the client respects them.

## Mouse input

- Mouse state is owned by the client: the `mouse` global (`mouseEvent_t` in `client/cl_input.c`) is the single source of truth.
- The UI library receives push-based input callbacks during `SDL_PollEvent` in
  `CL_Input()`: `menu.MouseEvent(event, x, y, param, mods)` and
  `menu.KeyEvent(key, mods, down, time)`. `mods` carries the current
  Shift/Ctrl/Alt modifier bits.
- Game-mode-specific mouse behavior lives in per-game `cl_input_<game>.c` files via the `CL_InputMode*` functions.
- Never create a separate mouse state struct in game UI code. Never poll mouse event state during draw.

## Game datagrams and client mirrors

- **Verify the transport before assuming loss.** Before adding resync or ack logic, read `Netchan_Transmit`, `NET_SendPacket` and `sv_user.c`. If frames are actually reliable or acked, stop and report instead of building the fix.
- **Unreliable datagrams must self-heal.** Never clear a row's dirty bit just because it was written into an unreliable datagram; one dropped packet then desyncs the client permanently. Prefer full snapshots (weather, tints) that converge on the next send. When deltas are needed, send dirty rows first, then run a per-client background sweep: a cursor per player, every `INTERVAL` frames send the next band with at most `BYTES` of payload, wrapping at the last row. Define both as `#defines` with units, reset the cursor on full-mark, route sweep chunks through the existing datagram path and size budget, and bump client generation only when a cell actually changed. Test: dropping one datagram still converges after the sweep; dirty rows take priority; prove the sweep through the real scheduler entry point (`G_RunFrame`), not by calling the drain directly.
- **Client mirrors accept multiple chunks per frame.** Never let a later chunk overwrite an earlier chunk's dirty range before render. Add a test that parses two chunks before any render and asserts both ranges are present and generation advanced.
- **Prefer full recompute over incremental caches.** On generation change, recompute all derived corners/active flags from the full mask in a GL-free pure function, plus a second pure function for the tile mask. Remove dirty-band and seam-neighbour logic and delete the removed dirty fields from every owner (`client_state`, `viewDef`, `cl_parse.c`, `cl_view.c`). Unit-test a single corner, a map edge, and a seam at a former chunk boundary.
- **One shared struct, one lookup, one flag registry.** Define the shared mask once (e.g. `terrainMask_t {width, height, origin, cell_size, cells, generation}` in `common/`) and use it in both `client_state` and `viewDef` so the handoff is one assignment. Provide one point-to-cell `static inline` in the same common header (origin, cell_size, width, height) used by both server and client; outside the grid means not present. Test server/client agreement at cell boundaries, the max edge, and outside the grid. Keep all datagram flags in one common registry header with a `COUNT` mask and static asserts; never build ad-hoc `~(A|B)` masks in `cl_parse.c`, and never include one feature header from another just for flags.
- **Wire structs are explicit.** Replace implicit padding with an explicit `USHORT reserved` field written as 0; size and offsets stay identical.
- **Failed parses must not move the cursor.** `CL_Parse*` helpers must not touch `readcount` on failure; the frame parser discards the rest of the message.
- **Check query results before acting.** Call follow-up hooks (e.g. `CL_GameModifyBuildPathing`) only when the query (e.g. `CM_GetPathingFlagsAt`) succeeded.
- **Exact-size renderer buffers.** Count emitted tiles first and allocate exactly N vertices each, or reuse a growing persistent buffer. No world-sized worst-case allocation per rebuild. Keep loud error reporting.
- **Factor, don't fork, existing renderer paths.** Keep existing signatures (e.g. `R_MakeSplatTile`, `R_GenerateSplatTiles`) with no per-feature identity checks; factor shared quad construction into one static helper used by the old path and the new tile maker. Delete dead declarations/definitions and fix error strings that name them; make single-use helpers static.
- **Hoist per-cell work to the mutator.** Compute masks/lookups once per public mutator (point, radius, rect, set-state) and pass the result down, not once per changed cell.

## Wire format

- **Network wire format stays bit-compatible unless explicitly approved.** Network flags and message layouts remain unchanged. Save formats follow the strict rejection policy above; bump their version when their contract changes. State network and save-format impact separately in the PR description.

## Renderer

- **Keep one representation for one shader concept.** Do not add zero-count modes, parallel fallback uniforms, or per-game exception branches when the normal array/struct path can represent the value. Add an exception only when the common representation is demonstrably impossible, and document that constraint at the branch.

### Missing asset placeholders

Follow Quake 2's pattern. Never fail silently, never crash, never log per-frame.

- **Registration always returns a valid handle.** `R_LoadTexture` returns `tr.texture[TEX_PLACEHOLDER]` on file-not-found. `R_LoadModel` returns an empty zeroed `model_t`. Callers never get NULL.
- **Log once per unique asset.** Use a static `last_missing` pointer to suppress repeated warnings for the same filename.
- **Cache the result.** Higher-level caches store the placeholder handle just like a successful load.
- **Do not add per-frame or per-draw warnings.**
- **Do not add local null-check guards for textures returned by `R_LoadTexture`.** The function guarantees a valid pointer.

## Browser platform

Browser engine build/run steps and current limitations are recorded in
[Browser run guide](../../docs/platform/browser-run.md) and
[Browser platform](../../docs/platform/browser.md). The foundation smoke test is not
the Warcraft III runtime. Keep browser adapters outside the universal client
and game simulation modules.
