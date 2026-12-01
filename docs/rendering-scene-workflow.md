# Rendering scene workflow

For campaign loading and asset diagnostics, see [WC3 loading and assets](games/warcraft-3/loading-and-assets.md).

These launch commands are for visual or platform properties that automated tests and diagnostic tools cannot yet verify.
For gameplay functionality, first reproduce the situation in tests using production entry points, fixtures, and deterministic
simulation time. Extend the test harness before starting another game session, and do not repeat a scene once its behavior
is covered by a regression test. See [test-first verification](https://github.com/saschb2b/open-work-work/blob/main/CONTRIBUTING.md#test-first-behavior-verification).

Use these commands to launch the game's UI or model scene without entering a full gameplay session. Build the target first, then pass the scene command as a late `+` command.

## Warcraft III

The main menu is the model-backed UI smoke scene:

```bash
make openwarcraft3
build/bin/openwarcraft3 -data 'data/Warcraft III' +ui_start_command menu_main
```

The 3D portrait is created by the `MainMenu3d` UI scene in `games/warcraft-3/menu/screens/main_menu.c`.

### Unit spawning for testing

To spawn WC3 units at runtime, enable cheats and use `give unit` with a FOURCC rawcode:

```bash
# Spawn a Footman (hfoo) and a Grunt (ogru) on a melee map
build/bin/openwarcraft3 -data 'data/Warcraft III' +set sv_cheats 1 \
  +map 'Maps/(2)Rivercross.w3m' +give unit hfoo +give unit ogru

# Spawn and screenshot for verification
build/bin/openwarcraft3 -data 'data/Warcraft III' +set sv_cheats 1 \
  +map 'Maps/(2)Rivercross.w3m' +give unit hfoo +vid_hidden 1 +screenshot 10 +com_frame_limit 20
```

Common rawcodes: `hfoo` (Footman), `hkni` (Knight), `ogru` (Grunt), `orai` (Raider), `uaco` (Acolyte),
`ugho` (Ghoul), `ewsp` (Wisp), `earc` (Archer), `Hpal` (Paladin hero), `Obla` (Blademaster hero).
`debugspawn <rawcode>` is an alternative using the lower-level `SP_SpawnAtLocation` path.

### White MDX geometry diagnosis

If menu scenes or in-game MDX models retain geometry but render large white regions, log a failed
`MDLX_GetTexture` result in `games/warcraft-3/renderer/mdx/r_mdx_geoset.c` and inspect the
`g_textures` chain in `renderer/r_texture.c`. A valid `mdxTexture_t.texid` with no
`R_FindTextureByID` result means the texid index was truncated; it is not an MPQ lookup or BLP decode failure.

`ADD_TO_LIST(VAR, LIST)` expands to two unbraced statements. Never use it as the sole body of an
unbraced `if`: only `VAR->next = LIST` becomes conditional while `LIST = VAR` always executes. This is
especially destructive when a runtime cache returns an object already present in an intrusive list,
because assigning that old object as the head discards every newer entry. Reproduce the WC3 menu path with:

```bash
build/bin/openwarcraft3 -data 'data/Warcraft III' +menu_game +com_frame_limit 1
```

## Screenshots

Use the engine `screenshot [frame-delay]` command rather than desktop capture. It writes `screenshots/shotNNNN.png`; with a delay,
the Nth fully rendered frame after command execution is captured. This makes bounded command-line QA deterministic:

```bash
build/bin/openwarcraft3 -data 'data/Warcraft III' +menu_main +screenshot 10 +com_frame_limit 20
```

Place `+screenshot N` after the map/menu selector and keep `com_frame_limit` larger than `N`. `+screenshot 1` captures the first
rendered frame; bare `+screenshot` captures the next rendered frame. On macOS Retina displays, capture uses the GL
viewport/drawable size rather than SDL's logical window size, so the PNG includes the complete framebuffer.

### Headless / no-focus-steal mode

Pass `+vid_hidden 1` to create the GL window without ever showing it. The window never appears on screen and the
application does not steal keyboard focus from the IDE. All rendering and screenshot capture work normally because
`glReadPixels` reads from the GL framebuffer regardless of window visibility.

```bash
# Screenshot without window appearing — VS Code keeps focus
build/bin/openwarcraft3 -data 'data/Warcraft III' +vid_hidden 1 +menu_main +screenshot 5 +com_frame_limit 20
```

`+vid_hidden 1` sets the `vid_hidden` cvar before the renderer initialises. It is implemented in
`renderer/r_main.c` by substituting `SDL_WINDOW_HIDDEN` for `SDL_WINDOW_SHOWN` at window creation.

For bounded startup or stdout diagnostics, add `+com_frame_limit N`; do not use it when manually inspecting a scene unless `N` is large enough to reach the scene.
