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

## Architecture

Use [module function tables](../../ARCHITECTURE.md) such as `R_GetAPI`, `M_GetAPI`, game imports and
exports. Keep shared engine dispatch generic. No per-game guards, hardcoded commands, assets, animations,
resources or mechanics in engine files, even under generic names. Game constants live in game headers
such as `games/*/common/ui_constants.h` via the game include path. Never route HUD work through menu.

## Game logic stays in the game module

- [game.dll](../../docs/architecture/game-client-boundary.md) evaluates all game rules. Universal client.dll
  decodes, interpolates server samples, predicts local generic input and draws server results. Send positions,
  offsets, visibility bits or registered asset indices. Never move a timer, curve, oscillator, threshold,
  random choice or state machine into the client by sending rates, magnitudes, modes or rule IDs.
- Accept 10 Hz samples and interpolate. Discuss higher frequency with the developer. Follow Q2 view kicks
  (viewoffset/eyeoffset), server layouts and temp entities. Render-rate effects needing game assets
  (MDX children, particles, weather, terrain deformation) go behind `re.*` in the game's renderer.
  Forward typed one-shot events unchanged. No cgame in client.
- Ask before widening `entityState_t` or `playerState_t`. Consider existing fields, renderer caches and
  data lookups first. Even small changes affect bandwidth, delta compression and snapshot size.

## Boundary check before finishing a diff

For any client, common, renderer or server diff run `python3 tools/engine_boundary_audit.py`. Also inspect
every new enum member, macro, field, guard, command and client calculation. Move game-specific symbols,
including single-game consumers and generic-sounding mechanics, into the game via typed interfaces.
The audit missed camera noise evaluated from server parameters. See
[server-selected effects](../../docs/architecture/server-selected-effects.md).

## Server-authoring pattern (Quake 2 STAT_LAYOUTS)

Server sets `uiflags` to hide UILAYOUTLAYER bits. Client checks `(1 << layer) & uiflags` and follows
`client_ui_state` (game, loading, cinematic). No client game-mode exceptions.

## Mouse input

Client `mouse` in cl_input.c is authoritative. CL_Input pushes `menu.MouseEvent(event, x, y, param, mods)`
and `menu.KeyEvent(key, mods, down, time)` during SDL_PollEvent. Include Shift/Ctrl/Alt. Game-specific
CL_InputMode functions live in `cl_input_<game>.c`. No UI mouse mirror or draw-time polling.

## Game datagrams and client mirrors

- Before adding resync or acknowledgements read Netchan_Transmit, NET_SendPacket and sv_user.c.
  If frames are reliable or acknowledged stop and report.
- Unreliable datagrams must converge after loss. Never clear dirty state solely on write. Prefer full
  snapshots. For deltas send dirty rows first, then sweep bands per client with a wrapping player cursor.
  Define interval and byte budget with units. Reset on full mark. Use the existing datagram path and budget.
  Advance generation only for changed cells. Test loss, dirty priority and convergence via G_RunFrame.
- Accumulate all chunks before render. Test two chunks in one frame, both ranges and generation. Prefer
  full recompute on generation changes via pure GL-free corner/active and tile mask functions. Remove
  superseded dirty fields and seam logic across client_state, viewDef, cl_parse and cl_view. Cover corner,
  map edge and former chunk seam.
- Share one mask struct in common (dimensions, origin, cell size, cells, generation) across client_state
  and viewDef. One shared inline point-to-cell lookup, outside absent. Test server/client agreement at
  cell boundaries, max edge and outside. Compute once per public mutator. One common flag registry with
  COUNT mask and static asserts. No ad hoc masks or cross-feature includes for flags.
- Explicit zeroed `USHORT reserved` replaces implicit wire padding at identical sizes/offsets.
  Failed CL_Parse helpers leave readcount untouched. Frame parser discards remaining message.
  Check query success before follow-up hooks.
- Count emitted tiles first. Allocate exact vertices or reuse a growing buffer. No world-sized worst-case
  rebuilds. Report errors. Share quad construction across existing renderer paths. Preserve signatures,
  avoid feature identity checks, delete dead declarations/definitions, fix error strings and localize helpers.

## Wire format

Bit compatibility (flags and layouts) requires explicit approval to change. Bump affected versions and
report network and save impact separately.

## Renderer

One representation per shader concept. Avoid zero-count modes, fallback uniforms or game branches.
Document any unavoidable exception at its branch.

### Missing asset placeholders

Return and cache valid placeholders (R_LoadTexture uses tr.texture[TEX_PLACEHOLDER], R_LoadModel an
empty zeroed model_t). Log once per unique asset with static last_missing suppression. Never return NULL,
warn per draw/frame or add texture null guards.

## Browser platform

Isolate adapters from client and simulation. The foundation smoke test covers only the foundation.
See [browser run](../../docs/platform/browser-run.md) and [platform](../../docs/platform/browser.md).
