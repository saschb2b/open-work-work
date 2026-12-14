---
paths:
  - "games/warcraft-3/menu/**"
  - "games/warcraft-3/ui/**"
  - "games/warcraft-3/game/hud/**"
  - "games/warcraft-3/game/generated/**"
---

# UI: the menu library, the HUD and FDF

For the glue screens (`games/warcraft-3/menu/`, `ui/`) and the game-authored HUD (`games/warcraft-3/game/hud/`).
How the pieces fit is in [docs/architecture/ui-system.md](../../docs/architecture/ui-system.md); the client's side
(server-authoring pattern, mouse input) is in [engine.md](engine.md).

## Module boundary

- **The menu library is exclusively main-menu/glue UI. No gameplay exceptions.** Never add player/entity snapshots,
  selected-unit data, HUD update callbacks, gameplay image resolution, or in-game window APIs to `menuImport_t`,
  `menuExport_t`, or a menu screen controller. `UpdateUnitUI`, `UpdatePlayerState`, and `ResolveImagePath` were
  architectural violations, not precedents. Do not replace them with renamed or opaque gameplay callbacks.
- **All in-game UI is game-authored.** HUD, pause/options dialogs, inventory, tooltips, and transient windows are authored
  in `games/<game>/game/` through `svc_layout` / `svc_window`. The generic client owns drawing, hit testing, focus,
  local frame bindings, and window interaction. Resolve recipient-specific skin aliases in the game before registering
  concrete resource paths. If the protocol cannot express a feature, extend its generic contract with tests.
- **Presentation ownership is exclusive.** `CL_MenuActive()` gates menu drawing, keyboard/text/mouse input, lobby updates,
  and registered menu commands. Loading and `ca_active` forbid menu execution even when `key_dest == key_menu`.
  A retained library or cached menu screen does not grant permission to draw or interact. Test active/loading and
  disconnect/return-to-menu paths through real screen/input/command dispatchers.
- Do not add menu imports for loading-state polling, layout decoding, mouse polling, or map gameplay state.
  Loading presentation is game-authored and drawn by the client; only `CL_PrepRefresh()` may activate a prepared world.
- Run `python3 tools/menu_boundary_audit.py` alongside the engine-boundary audit. Removal of an ABI field must remove
  its producers, consumers, screen hooks, tests of the obsolete contract, and misleading authoring documentation.
- The menu library remains loaded, but its resources are shut down on loading and initialized again on return.
  Commands retain function pointers.
  Actual unloading requires explicit command unregistration, resource teardown, and safe reload tests; it is not
  necessary for exclusive presentation. See [menu/HUD boundary](../../docs/architecture/ui-system.md).

See [docs/ui-authoring.md](../../docs/ui-authoring.md) for FDF conventions, screen controller patterns, ConsoleUI, and stb_fdf.h.

## Layout comes from FDF

- **Do not patch loaded UI layout in code.** FDF files define the correct layout. When a panel's anchors seem wrong (e.g. off-screen positioning from a cross-panel reference), fix the anchor resolution in the layout system so it handles the case correctly — don't override anchors per-panel in game code. The layout data is authoritative; code must apply it faithfully.
- **Never duplicate a game's UI layout in C.** All geometry — positions, sizes, anchors — belongs in the game's own layout files: FDF. For WC3: load the relevant FDF from the MPQ via `UI_EnsureFDF`, generate a binding header with `fdfbindgen`, and fill runtime data (textures, text, click handlers, visibility) into the parsed frame tree. Do **not** write project-owned FDF files in `share/UI/FrameDef/` — if a frame exists in War3.mpq, bind to the War3 original; if the frame type is native (portrait, command button, minimap, tooltip) and has no FDF definition in the MPQ, construct it in C with a static `frameDef_t`, `UI_InitFrame`, `UI_SetSize`, and `UI_SetPoint` using inline float literals. Do not declare named `#define` position constants for these inline values.
  **`UI_SetPoint` Y sign convention:** `UI_CopyFrameBase` encodes Y offsets without negation; the client negates them on decode. This matches WC3 FDF convention where positive Y = upward. To position a frame *below* a TOPLEFT anchor, pass a **negative** Y: `UI_SetPoint(f, FRAMEPOINT_TOPLEFT, NULL, FRAMEPOINT_TOPLEFT, x, -y_from_top)`. Passing positive Y for a downward displacement places the frame above the screen.

## fdfbindgen

The `fdfbindgen` tool (built at `build/bin/fdfbindgen`) reads one or more FDF files and emits a C header that maps every named frame to a typed struct field. The generated headers live in two locations:

- `games/warcraft-3/menu/generated/` — screen-level frames used by the menu/glue layer (`ui/screens/*.c`).
- `games/warcraft-3/game/generated/` — in-game HUD frames used by `game/hud/*.c`.

**When to regenerate:** any time you add, rename, or remove a named frame in an FDF file that already has a corresponding generated header, run fdfbindgen to keep the header in sync. Do not edit generated headers by hand.

**How to run — glue/menu header from MPQ:**
```
tools/oww.py data cat --roc UI/FrameDef/Glue/MainMenu.fdf \
  | build/bin/fdfbindgen -prefix MainMenu -root MainMenuFrame \
      -load UI\\FrameDef\\Glue\\MainMenu.fdf - \
  > games/warcraft-3/menu/generated/main_menu.h
```

**How to run — in-game HUD header from MPQ:**
```
tools/oww.py data cat --roc UI/FrameDef/UI/InfoPanelBuildingDetail.fdf \
  | build/bin/fdfbindgen -prefix InfoPanelBuildingDetail -root InfoPanelBuildingDetail \
      -load UI\\FrameDef\\UI\\InfoPanelTemplates.fdf \
      -load UI\\FrameDef\\UI\\InfoPanelBuildingDetail.fdf - \
  > games/warcraft-3/game/generated/info_panel_building_detail.h
```

All generated headers bind directly to frames parsed from War3.mpq FDF files (`--roc` reads the copy Reign of Chaos loads). Do not generate headers from project-owned FDF files — there are none; use C code instead for frames that have no MPQ equivalent.

Key flags: `-prefix <Name>` sets the struct and function prefix; `-root <FrameName>` selects which top-level frame becomes the binding root; `-optional-root <FrameName>` adds an additional root that is allowed to be absent; `-optional-children` suppresses missing-child errors for frames that may not appear in all archive variants (e.g. TFT-only frames).
