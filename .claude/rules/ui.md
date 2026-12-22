---
paths:
  - "games/warcraft-3/menu/**"
  - "games/warcraft-3/game/hud/**"
  - "games/warcraft-3/game/generated/**"
---

# UI

## Module boundary

- [Menu](../../docs/architecture/ui-system.md) owns main-menu/glue only. Never pass gameplay, snapshots,
  selection, HUD updates, gameplay image resolution, windows, loading polls, layout decoding or mouse
  polls through menu imports, exports or controllers, including opaque callbacks.
- Game authors HUD, dialogs, loading, tooltips, inventory and windows via svc_layout/svc_window. Resolve
  recipient skins before registering concrete paths. [Client](engine.md) draws, hit-tests and handles
  focus, local bindings and window interaction. Extend generic protocols with tests if needed.
  Only CL_PrepRefresh activates a prepared world.
- CL_MenuActive gates menu drawing, keyboard/text/mouse input, lobby updates and menu commands.
  Loading and ca_active forbid these even with key_menu or cached screens. Shut down resources on
  loading and reinitialize on return. Keep the library loaded for command pointers. Unloading requires
  unregistering commands, resource teardown and reload tests.
- Exercise active, loading, disconnect and return via real screen, input and command dispatchers.
  Run `python3 tools/menu_boundary_audit.py` and the engine audit. Removing ABI fields removes all
  producers, consumers, hooks, obsolete tests and stale documentation.

## Layout comes from FDF

- [Bind original MPQ layouts](../../docs/ui-authoring.md) via UI_EnsureFDF. Fill textures, text,
  handlers and visibility at runtime. Fix anchor resolution generically. Never patch panel geometry,
  duplicate layouts in C or ship replacement FDFs.
- What 1.29.2 has no frame for is a copy of the nearest retail one, placed at retail's own distances
  ([Options pages](../../docs/options-pages.md), [menu screens](../../docs/design/patterns/menu-screens.md)).
- Only for native frames without MPQ definitions use static frameDef_t, UI_InitFrame, UI_SetSize
  and UI_SetPoint with inline floats (no named position constants). FDF Y increases upward.
  UI_CopyFrameBase preserves Y and client decode negates it. Below TOPLEFT takes negative Y.

## fdfbindgen

Regenerate typed bindings on every named frame addition, rename or removal. Never hand-edit menu/generated
or game/generated. Pipe `python3 tools/oww.py data cat --roc PATH` into `build/bin/fdfbindgen` using
`-prefix`, `-root` and ordered `-load` paths including templates. Use `-optional-root` and
`-optional-children` only for genuinely optional frames. See [commands](../../tools/README.md#fdfbindgen).
