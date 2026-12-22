# Build And Renderer Platforms

## Build Profiles

The Makefile has five independent build choices:

| Variable | Values | Default | Contract |
|---|---|---|---|
| `BUILD` | `debug`, `release` | `debug` | `release` adds `-O2`; debug adds `-O0 -g` |
| `COMPAT_WORKAROUNDS` | `0`, `1` | `1` | Enables explicitly gated compatibility workarounds, including RoC Entangle data recovery and the `AHad`→`BHad` aura visual mapping described in [Race Mechanics](games/warcraft-3/race-mechanics.md#race-specific-gold-mining) and [Aura Targets And Overlays](games/warcraft-3/aura-targets-and-overlays.md) |
| `GL_BACKEND` | `gl`, `gles3` | `gl` | Desktop OpenGL 3.1, or Linux OpenGL ES 3.0; a `gles3` build has no map editor (`libeditor` draws with desktop GL calls, [editor](editor/shell.md)) |
| `MSAA` | `0`, `2`, `4`, `8` | `0` | Compile-time default framebuffer sample count |
| `GLSL` | `120`, `140`, `150` | `140` | GLSL version for descriptor-based shaders (ignored when `GL_BACKEND=gles3`) |

All configurations currently share `build/`, so clean before changing any build variable:

```bash
make clean
make BUILD=release GL_BACKEND=gles3 MSAA=0 openwarcraft3
```

Set `COMPAT_WORKAROUNDS=0` to build without the gated compatibility paths. This
does not disable ordinary old-format support. The variable accepts only `0` or
`1`; leave it at its default to retain existing behavior.

That is the recommended RG40XX build. Its Mali-G31 hardware supports OpenGL ES 3.2, while Mesa Panfrost exposes OpenGL ES 3.1 on G31. The runtime only requests ES 3.0. Confirm the firmware driver rather than assuming it from the GPU:

```text
GL_RENDERER: Mali-G31 (Panfrost)
GL_VERSION: OpenGL ES 3.x ...
```

`llvmpipe` identifies software rendering. The GLES3 build is Linux-only; macOS, Windows, and OpenBSD retain desktop OpenGL.
Release keeps assertions enabled: the JASS VM uses them for invariant diagnostics, while optimization is controlled independently.

`common/shared.h` maps `strlcpy` and `strlcat` to project-local implementations on Linux and Windows. This is automatic and
covers Linux systems whose libc predates those BSD APIs, including Ubuntu 22.04; no compatibility build flag is required.

The first release profile used `-DNDEBUG` and exposed VM expressions inside `assert(...)`: indexed JASS assignments skipped both
their index and value evaluation, then `jass_copy` read an unrelated stack entry during `G_ClientBegin`. Keep VM operations outside
assertions. Diagnose this class with a bounded campaign launch; a crash report ending in
`jass_copy -> jass_set_array_value -> jass_resumecoroutine` identifies the old failure.

For an optimized desktop build with 4x coverage:

```bash
make clean
make BUILD=release MSAA=4 openwarcraft3
```

## Parallel unity shards

The game, its test library, the JASS VM, the renderer, the menu and the two executables are unity builds: their
sources are `#include`d into few translation units, so headers are parsed once per unit instead of once per file.
They used to be one unit each, piped to one compiler, so a one-line edit to the game recompiled all of
`libgame-wc3-test` (about 30 s) and then the whole test executable. Now `tools/unity_shards.awk` splits each module
into `UNITY_SHARDS` units (16 by default) under `build/obj/<module>/NN.c`, `make -j` compiles them side by side, and
the module links their objects. The editor and `libsheet`, whose sources are separate units already, compile one
object per source.

- **An edit recompiles one shard.** A source goes to the shard its path hashes to, so adding or removing a file
  rewrites one shard file and leaves the others' time stamps alone. The compiler records transitive includes
  per object (`-MMD -MP`). Missing `.d` files force a rebuild of their own objects. Generated font and Wayland
  inputs remain explicit for parallel first builds. In `build/obj/<module>/`, a change to `flags` recompiles
  the module, while a change to `inputs` relinks it even if a source or a whole shard disappeared.
- **Check an incremental build** with `python3 tools/oww.py build`, then
  `python3 tools/oww.py build -W games/warcraft-3/editor/ed_orig.h build`. Blanket prerequisites rebuilt all
  192 editor objects. Only `ed_doc.o` and `ed_orig.o` consume that header. `make test-test-build` checks
  direct and transitive edits, a lost dependency file and a removed source in a private module, and a renamed source
  of a test binary, whose [dependency file](test-performance.md#execution-contract) still names the old one. It also checks
  the web, iPad and (with CMake installed) Android production source lists. Keep `game/tests/` out of each
  runtime even when most files guard their code with `BZ_TESTS`. Android's smoke library selects its own test.
- **Every source compiles on its own.** A shard holds an arbitrary subset of its module, so no file may lean on a
  prototype, type, macro or `static` that an earlier file of the unity build declared. What two files share goes into
  the owning header (`g_local.h`, `s_skills.h`, `hud_local.h`, `g_save.h`; the in-engine tests' fixtures into
  `game/tests/t_utils.h`). `make -j check-standalone` compiles each source alone with its module's flags and
  `-Werror` (about 40 s); CI runs it. It compiles rather than stopping at `-fsyntax-only` because "defined but not
  used", which a header's non-inline `static` function raises in a shard whose files do not call it, is only reported
  with code generation. Helpers in a header shared by several files are `static inline`.
- **Tests run in link order.** `TEST()` registers from each unit's constructors, so the suites' default order follows
  the shards, and `TEST_SHARD=i/n` picks different tests than it did with one unit. A test that only passed after
  another one had left state behind fails in the new order: fix the test
  ([order-independent tests](unit-testing-cookbook.md#order-independent-tests)).
- **Static names stay unique per module.** `check-<module>` still reads the whole module as one unit, so two files
  that define the same `static` name fail it even when the shards happen to separate them.
- **A header library's implementation is compiled once.** `stb_fdf.h` is a header library whose implementation each
  module compiles exactly once (`STB_FDF_IMPLEMENTATION`, `STB_FDF_GLOBALS`). With shards, game.mk's
  `UNITY_ONCE_DEFINES` and `UNITY_ONCE_HEADER` give those defines only to `once.c`, a unit that includes the header
  alone; the other shards see its extern declarations, so whatever they call must be extern (hidden), not
  `static inline`.
- **`common/world.c` and the world code continuing it share a unit.** `games/warcraft-3/common/world_w3.c` uses
  `world.c`'s statics, so the executables compile both in `group.c`; the game reaches them through `g_world.c`.
- **`UNITY_SHARDS=1` builds each module as one unit** with all its flags, as before. The release keeps the shards:
  measured on 2026-12-14 (`BUILD=release`, ten alternating runs, minimum user CPU), the movement, zero-collision and
  pathfinding suites took 2.13, 1.43 and 0.35 s with 16 shards against 2.07, 1.41 and 0.38 s with one unit, inside
  the run-to-run noise, so losing inlining across shards costs the simulation nothing measurable.

The browser build (`port/web/build-engine.py`) generates its own unity units and does not use the shards.

## Compiler Cache

Every compile that goes through `tools/oww.py` (`build`, `check`, `test`, `release`, the baseline build of
`shot --base`, and `linux` in its container)
uses one `ccache` shared by all git worktrees of the repository, so a fresh worktree or a switch back to an older
commit reads its objects from the cache instead of compiling them. `tools/oww.py doctor` names the cache's folder
(ccache's own `cache_dir`, `~/.cache/ccache` by default); each `build` summary line counts the call's hits and
misses. Without `ccache`, with `OWW_CCACHE=0`, on Windows, or with plain `make`, the build is what it always was.

ccache caches one source compiled to one object and passes every other call to the compiler. Most of this build is
neither: the unity builds pipe their sources to `gcc -x c -` and compile and link in one call (ccache:
`no_input_file`), and each test program compiles several sources and links in one call (`called_for_link`). So
`oww.py` hands make `CC=tools/ccache_cc.py ccache gcc` (and `CCACHE=`, so `commands.mk` does not put a second ccache
in front of it). The wrapper writes standard input to `build/ccache/stdin-<content hash>.c`, compiles each source
through ccache to an object of its own, and links the objects with the call's own link arguments in the call's
order. `-M`, `-MM`, `-E` and anything else ccache would not cache go to `gcc` unchanged. `build/ccache/` holds only
those small generated files and may be deleted.

Paths hash the same in every worktree because `CCACHE_BASEDIR` is the checkout, the Makefile's include paths are
relative, `__FILE__` is the relative include path, and the wrapper adds `-fdebug-prefix-map=<checkout>=.`, so a debug
object's `DW_AT_comp_dir` is `.`: gdb finds the sources when started from the checkout's root. `tools/oww.py linux`
keeps its cache in the Docker volume `oww-ccache`, shared by every checkout's volume; an image built before
`tools/ci/apt-packages.txt` named `ccache` says so and compiles without it.

Measured on a 16-thread Linux machine shared with other builds (load 25 to 65), debug `make -j16 build`, the
quietest of three rounds:

| Build | Without ccache | With ccache | Delta |
|---|---:|---:|---:|
| Fresh worktree, warm cache | 88.2 s | 2.5 s | -97% |
| Fresh worktree, empty cache | 88.2 s | 120.1 s | +36% |
| One game source edited | 14.0 s | 13.1 s | -6% (noise) |
| That edit reverted | 14.0 s (the same rebuild) | 0.8 s | -94% |

An empty cache costs more than no cache: on a miss ccache runs the preprocessor over the unity file to hash it before
it compiles. That is paid once per change of a translation unit's preprocessed text, across every worktree.

## Flatpak Desktop Profile

The Steam Deck/desktop Flatpak is documented separately in [Flatpak And Steam Deck Packaging](flatpak-steam-deck.md). It builds the existing Linux desktop-GL profile with:

```bash
make clean
make BUILD=release GL_BACKEND=gl MSAA=0 openwarcraft3
```

The manifest installs the resulting `build/bin/openwarcraft3`, the six WC3 shared libraries from `build/lib/`, and the complete generated `build/share/` tree without changing their relative deployment contract. Retail Warcraft data remains outside the package and is selected through the XDG FileChooser portal.

## Linux HDR build

Native desktop GL builds enable [Wayland HDR output](renderer-backend.md#hdr-output) when pkg-config finds
`wayland-client` and `wayland-scanner` and SDL2 has its Wayland driver. On Debian install `libwayland-dev` and
`libwayland-bin`. `renderer/hdr.mk` generates client headers and private protocol code in `$(OBJ_DIR)/hdr`
from [vendored XML](vendored-dependencies.md#wayland-color-management). The renderer compiles `r_hdr_wayland.c`
separately so SDL's native window headers stay out of unity builds. Other platforms and GLES use the SDR stubs.

## GLSL Version Selection

The `GLSL` variable sets which GLSL version string the descriptor-based shader system emits.  It has no effect when `GL_BACKEND=gles3` — that path always generates `#version 300 es`.

| `GLSL=` | Preprocessor define | `#version` emitted | Keyword style |
|---------|--------------------|--------------------|---------------|
| `120` | `-DBZ_GLSL_120` | `#version 120` | `attribute` / `varying` / `texture2D` / `gl_FragColor` |
| `140` *(default)* | *(none)* | `#version 140` | `in` / `out` / `texture` / `o_color` |
| `150` | `-DBZ_GLSL_150` | `#version 150` | same as 140 |
| *(when `gles3`)* | `-DBZ_GL_ES3` | `#version 300 es` | same as 140 + `precision highp float/int` prologue |

GLSL 140 and 150 use identical declaration keywords; the `GLSL=150` choice only changes the `#version` line.  Use it when targeting a core profile context that requires at least 150 (e.g. macOS Core Profile which dropped the compatibility profile and requires ≥ 150).

**Switching versions requires a clean build** because the version define bakes into compiled `.o` files:

```bash
make clean
make GLSL=120 openwarcraft3        # legacy hardware / older drivers
make clean
make GLSL=150 openwarcraft3        # macOS Core Profile
make clean
make GL_BACKEND=gles3 openwarcraft3  # GLES3 (ignores GLSL=)
```

### Descriptor shader bodies and state

Shader descriptors provide `vec4 vert()` and `vec4 frag()` bodies and call `texture()`.
`R_BuildShaderDeclarations` generates uniform/attribute/varying declarations. `R_BuildShaderMain`
wraps the bodies with the dialect's output variables; GLSL 120 gets the `texture2D` alias.
Bodies do not need `GLSL_ATTR`, `GLSL_FRAGCOLOR`, or other dialect-token macros.
GLSL 120 shader bodies must spell floating-point constructor and assignment literals with a decimal suffix;
use `vec3(0.0, 0.0, 1.0)` and `pos.z = 0.0`, not integer literals that newer dialects implicitly convert.
The fog-of-war raycast correction follows [upstream commit 52f2de0b](https://github.com/corepunch/open-realm/commit/52f2de0b20035c23fa36e6f32e88a0477d710b64).
macOS core-profile contexts reject `#version 120` itself, so runtime validation of that dialect requires a
compatibility-profile/Linux driver; macOS can still run the source-contract tests.

`UNIFORM` entries address fields in a typed CPU value state; GL locations stay inside `SHADERPROG`.
Populate the state, then call `R_ApplyShader` at the draw boundary. See
[descriptor programs and typed state](architecture/model-shader.md#descriptor-programs-and-typed-state).
`make test-renderer-model` verifies declaration generation and upload dispatch.

## Game Compile-Time Selectors

The Warcraft III build defines its `WC3` game selector on every module and application translation unit through `WC3_CFLAGS`. Keep game-specific fields and network descriptors behind that selector only when all producers and consumers are compiled with that same game flag. In particular, a field added to `PLAYER` under `#ifdef WC3` must see `-DWC3` in `libgame`, `libjass`, renderer/UI modules, the client/server application unity build, and WC3 standalone tests; otherwise the game module and client disagree on the `PLAYER` layout and guarded client logic is silently omitted.

## JASS Header Dependencies

The VM header passes opaque game pointers. Only `jdo.c` and `jitem.c` need `game/g_local.h` to read game structs.
Layout changes must rebuild those translation units even
when no JASS source changes. The compiler records the actual game, common and server headers in the JASS shards'
dependency files. `make test-jass-build` verifies the dependency using pretend-new timestamps. A stale VM after the entity-state
trim caused ESC to move cutscene units but skip local-player camera/UI cleanup; see
[WC3 cinematics](games/warcraft-3/cinematics.md#debugging) for the reproduction and regression tests.

## Texture Channel Order

`COLOR32` is four **RGBA bytes** in engine code; BLP decoders retain their source BGRA order. The uploader receives a
`TEXMIP` with an explicit `PIXEL_RGBA` or `PIXEL_BGRA` format. That describes memory, not the OS or GPU's storage.
`R_InitTextureFormats()` runs once per GL context before loading textures; `r_bgra_internal` records the supported
BGRA internal format (zero means BGRA must be converted). Every upload still uses `GL_UNSIGNED_BYTE`.

| Context | BGRA internal / external format | RGBA source |
|---|---|---|
| Desktop GL, including a desktop API exposed by gl4es | RGBA / BGRA, original buffer | RGBA / RGBA, original buffer |
| GLES with `GL_EXT_texture_format_BGRA8888` | BGRA_EXT / BGRA_EXT, original buffer | RGBA / RGBA, original buffer |
| GLES with `GL_APPLE_texture_format_BGRA8888` | RGBA / BGRA_EXT, original buffer | RGBA / RGBA, original buffer |
| GLES without either extension | Copy BGRA to RGBA, upload RGBA / RGBA, free copy | RGBA / RGBA, original buffer |

EXT takes precedence when both extensions exist. The capability is derived from `GL_VERSION` and advertised extensions,
not `__linux__`, GPU vendor, or CPU endian. The startup log prints `texture uploads RGBA=direct BGRA=direct` or
`BGRA=CPU conversion to RGBA`, plus the selected internal format. Unsupported BGRA conversion preserves the caller's
buffer. Null-data storage allocation needs no conversion. See the distinct format-pair requirements in the
[EXT specification](https://registry.khronos.org/OpenGL/extensions/EXT/EXT_texture_format_BGRA8888.txt) and
[APPLE specification](https://registry.khronos.org/OpenGL/extensions/APPLE/APPLE_texture_format_BGRA8888.txt).

| Source | Format passed to uploader |
|---|---|
| BLP1 JPEG/palette; BLP2 palette/raw/DXT | BGRA; retain decoder output and upload directly when supported |
| STB PNG/TGA/JPEG | RGBA; no intermediate BGRA copy |
| PCX | RGBA; read palette RGB components into matching fields |
| Generated pixels | RGBA; never compensate for platform in generators |
| 32-bit uncompressed DDS | RGBA or BGRA from DDS channel masks; same common upload policy |
| Compressed / 24-bit DDS | Existing separate compressed / RGB/BGR upload paths |

Custom maps ship pictures whose header does not fit the file, so the readers take every size from the file
([#3039](https://github.com/saschb2b/open-work-work/issues/3039)). A cut off paletted or BLP2 mip keeps the pixels it has
and reads zeros after them. A JPEG mip that ends early is decoded as far as it goes. One that starts behind the file, or is
smaller than the header says, is left out. A picture without a whole header or palette, with a side over 16384
pixels, or a cut off DDS becomes the placeholder. Each is named in the log. What 1.29.2 shows for them is not measured.
Tests: `renderer_texture.*cut_off*` and `renderer_texture.blp1_jpeg_length*`, best run with `--asan`.

The old uploader (Linux branch introduced in `572cfcc73`) interpreted all loaded BGRA image bytes as RGBA on Linux,
but as BGRA elsewhere. M1 campaign logging captured BGRA upload bytes such as `(3,3,255,255)`. The OS conditional
caused different colors from identical buffers. Merely changing its GL enum breaks RGBA-generated pixels; the source
format must be explicit, and SC2's compensating desktop mask swizzle must be removed together.

Independent corroboration: [open-realm b56a8618](https://github.com/sookyboo/open-realm/commit/b56a86180174943cc0b4132fb6b8d3d132b2fc46)
fixes the same gl4es/PortMaster mismatch using separate RGBA/BGRA wrappers and a compile-time GLES conversion path.
This tree uses one source-format-aware uploader and runtime capability detection, including GLES BGRA extensions.
An earlier local revision normalized every BLP to RGBA; it has been superseded to avoid conversions where BGRA works.

Reference checkout: `data/ioquake3`, upstream `ioquake/ioq3`, inspected commit
`588393618dbc82e7207c21c6ddecca229944a03a`. `code/renderercommon/tr_image_tga.c:R_LoadTGA` converts source BGR into RGBA;
`code/renderergl1/tr_image.c:Upload32` uploads RGBA without OS-dependent channel selection. Both designs keep the source
bytes consistent with the API format; they differ in when conversion is needed.

Verification: `make test-renderer-model` intercepts GL uploads. It emulates desktop GL, GLES EXT, GLES APPLE and plain
GLES contexts, checks the exact internal/external pair, asymmetric R/B/alpha values, zero allocation for direct uploads,
one allocation/free for converted BGRA, unchanged input memory, and no extension queries during uploads. BLP1 palette,
BLP2 raw/palette/DXT, PCX and 32-bit DDS tests cover loader format declarations. `make test` includes this suite.
Run bounded ROC/TFT scenes after changes (see [scene workflow](rendering-scene-workflow.md)).

For platform reports, collect OS, build flags (`GL_BACKEND`), startup `GL_VENDOR`/`GL_RENDERER`/`GL_VERSION`, the texture
upload capability log, and an engine `+screenshot 10 +com_frame_limit 20` of the same scene. Ask whether textures,
solid UI/vertex colors, or only screenshots are inverted. Do not introduce a global driver/OS swizzle toggle.
Mac runtime checks and emulated capability tests do not substitute for Windows/Linux hardware validation.

2026-08-26 verification: `make test` passed 5,250 assertions in 772 tests. All three games built, and bounded Human02
ROC/TFT (including ESC), WoW character creation, and SC2 TRaynor01 runs completed on Apple M1. The capability log showed
both source formats uploading directly; engine screenshots retained correct colors and WC3 gameplay camera/HUD cleanup.
SC2 still reported missing DDS assets and an unloadable-texture warning, so its launch is a smoke check, not full asset QA.

For Android SDK/emulator setup and remaining mobile bring-up work, see [Android bring-up](android.md).

## API Floor

The supported renderer floors are desktop OpenGL 3.1 and OpenGL ES 3.0. GLES3 shaders are generated from the same GLSL 1.40 bodies with a `#version 300 es` header and precision declarations.

OpenGL 2.0 and OpenGL ES 2.0 are intentionally unsupported. The renderer relies on vertex-array objects, instanced drawing, vertex attribute divisors, and GLSL `in`/`out` syntax. More importantly, the shared MDX skinning shader needs a sizeable matrix palette; ES2 guarantees too little vertex-uniform storage for the current renderer contract. Supporting ES2 would require a separate renderer design rather than version-string substitutions.

The shared model shader keeps a fixed 128-matrix palette, emitted as literal `uBones[128]` from one C constant shared with
CPU storage and uploads. There is no hardware-derived sizing or index clamp. Startup logs:

```text
Bone palette: 128 matrices fixed; shader compile/link validates support
```

Both shader compilation and program linking are checked. Failure prints the driver log and terminates with a nonzero exit;
there is no unskinned shader fallback. See [shared model shader contracts](architecture/model-shader.md#bone-palette) for the
regression, units, gl4es query caveat and tests. Fixed size does not make an insufficient backend support the shader;
that requires a different palette transport or draw batching, not clamping bone indices.

## MSAA And Alpha-Key Materials

The build selects the alpha-key fragment shader at C compile time:

- An MSAA build defines `BZ_USE_MSAA`, converts the alpha edge with `fwidth`/`smoothstep`, enables `GL_SAMPLE_ALPHA_TO_COVERAGE`, and retains depth writes.
- An `MSAA=0` build compiles a hard alpha test (`discard` below `uAlphaCutoff`) and retains depth writes. It has no multisample bandwidth cost.

MSAA is fixed at build time because the sample count is part of SDL context creation. There is no `r_msaa` cvar. Startup logs requested and active samples; `GL_SAMPLE_BUFFERS` is authoritative.

## Video Modes

Android always fills the screen and has no Display setting. Its lever is Render Scale (`r_render_scale`), as on
desktop: it keeps the drawable, UI and input native while reducing large 3D views. Desktop also has the
fixed/native mode list. See [Android](android.md) for framebuffer and MSAA limits.

`vid_mode` is a resolution-table index, not a window-style enum. The authoritative table is `common/video_modes.h` and is shared by client startup and the Warcraft III options menu. Mode 0 is 640x480 and is the safe default for the RG40XX display. Invalid indices resolve to mode 0 and the options menu applies changes through `vid_apply`. The Steam Deck's 1280x800 mode is appended to the table rather than inserted among the 1280-wide modes so archived numeric `vid_mode` values keep their existing meaning.

Shared video policy is controlled separately from the fallback resolution index:

- `vid_native 1` resolves the current SDL desktop resolution and uses it instead of `vid_mode`;
- `vid_fullscreen 1` enables fullscreen; native + fullscreen uses `SDL_WINDOW_FULLSCREEN_DESKTOP`, avoiding a display-mode switch;
- `vid_native 0` uses `vid_mode`; with fullscreen enabled the renderer requests an exact SDL fullscreen mode and falls back to a window if the requested display mode is unavailable;
- `vid_hidden 1` suppresses native/fullscreen transitions so bounded hidden renderer tests retain their explicit logical size.
- The renderer reads none of these but `vid_hidden`: `re.Init` and `re.SetWindowSize` take the window's display as flags (`videoFlag_t`, `client/tr_public.h`: `VID_NATIVE`, `VID_FULLSCREEN`, or `VID_WINDOWED` for a plain window). The client derives the game's from `vid_native` and `vid_fullscreen` (`CL_VideoFlags`, `client/cl_main.c`) at its start and on `vid_apply`; the launcher and the editor pass `VID_WINDOWED`.

The shared cvar defaults remain windowed/non-native. Warcraft III ships `vid_native 1`, `vid_fullscreen 1`, and `vid_mode 4`: a clean WC3 launch therefore fills the current desktop at native resolution (1280x800 on an undocked Steam Deck), while 1280x720 remains the widescreen fallback if native mode is disabled or desktop-mode discovery fails. User config, autoexec, and command-line cvars can override these values.

The game's Options, Video panel shows the FDF's Resolution popup relabelled **Display:** (`options_menu.c`): a window of each fixed size (`1280x720 window`, ...: `vid_native 0`, `vid_fullscreen 0`, `vid_mode N`), then **Borderless** (`vid_native 1`, `vid_fullscreen 1`: SDL's frameless fullscreen at the desktop's size), appended so the persisted `vid_mode` indices stay. Exclusive fullscreen at a fixed size (`vid_fullscreen 1` with `vid_native 0`) is left to the console and config; the popup's title then reads `1280x720 fullscreen`. The launcher has no display settings, and the launcher and the editor always open a plain window (`VID_WINDOWED`, [the launcher](first-run-setup.md)).

In every display mode the game confines the pointer to its window while the game world owns input
([cursor confinement](architecture/cursor-confinement.md)).

An SDL/X11 startup log has shown the requested native desktop mode and the immediately reported fullscreen window/drawable disagreeing (the drawable matched the desktop work area rather than the full mode). The exact window-manager timing is backend-dependent, so treat that as an observed startup mismatch rather than assuming every affected run follows the same transition sequence. The client forwards SDL window events that can change the drawable (`MOVED`, `RESIZED`, `SIZE_CHANGED`, and `DISPLAY_CHANGED` where supported) to the renderer by marking drawable state dirty. `R_BeginFrame()` performs one `SDL_GL_GetDrawableSize()` only when that flag is set, after the client has finished pumping events; multiple resize/move events therefore coalesce into one query. If the drawable changed, the renderer updates the cached drawable, full GL viewport, and full scissor before rendering. Startup and explicit `vid_apply` still refresh directly. Client/UI code already reads the SDL window size dynamically, so this prevents a later drawable correction from leaving renderer UI/scissor math on stale dimensions without adding a per-frame SDL query. The correction is logged as `Video: drawable size changed (window-event) ...`; if an affected run never emits that line, this specific drawable-cache mechanism was not the cause and the layout race needs separate investigation.

The SDL display-mode list is opt-in with `-vid_modes` (or `+set vid_modes 1`). `Cvar_ApplyCommandLine` maps the flag
to a non-archived cvar, which `R_Init` reads through `ri.CvarString` before enumerating modes. Normal startup skips
both enumeration and its log; SDL/GL driver and drawable-size diagnostics remain. The old unconditional call
enumerated 132 modes on the verification Mac. `vid_modes` controls logging; singular `vid_mode` selects resolution.

Check Warcraft III's shipped default without a saved config, then repeat with `-vid_modes` to see the list:

```bash
make openwarcraft3
build/bin/openwarcraft3 -data 'data/Warcraft III' -config '' +menu_main +com_frame_limit 10
build/bin/openwarcraft3 -data 'data/Warcraft III' -config '' -vid_modes +menu_main +com_frame_limit 10
```

`make test-commands` covers exact flag matching, disabled/enabled diagnostics, loading the actual Warcraft III defaults,
and an explicit resolution override. Runtime checks must cover logs with and without the flag in ROC and TFT.
Verified on macOS: all eight 10-frame launches exited successfully; the list appeared only with `-vid_modes`.
Those historical verification results predate native-fullscreen WC3 defaults: WC3 now defaults to the current desktop resolution/fullscreen.

Use this bounded diagnostic after changing video or renderer setup:

```bash
build/bin/openwarcraft3 -data 'data/Warcraft III' +set vid_native 0 +set vid_fullscreen 0 +set vid_mode 0 +set r_stats 1 +com_frame_limit 100
```

Check `Drawable size`, `GL_RENDERER`, `GL_VERSION`, `MSAA`, `Bone palette`, and `[R_STATS]` in the log. SDL reports physical drawable pixels, so a 640x480 logical window is 1280x960 on a 2x Retina display; the RG40XX panel has no such high-DPI multiplier.

## Authoritative References

- [Arm Mali-G31 product support](https://support.arm.com/compute-ip/mali-g31)
- [Mesa Panfrost hardware/API table](https://docs.mesa3d.org/drivers/panfrost.html)
- [Anbernic RG40XX H specifications](https://anbernic.com/en-ca/products/rg40xx-h)

## Native SDL2 on macOS

Homebrew's `sdl2` alias can resolve to `sdl2-compat`, an SDL2 API implemented on SDL3. Inspect the actual symlink
and dylib, not just the `-lSDL2` linker flag: `readlink /opt/homebrew/lib/libSDL2.dylib` and `sdl2-config --version`.
For a native SDL2 environment, build the [official SDL2 release source](https://github.com/libsdl-org/SDL/releases/tag/release-2.32.10)
with `SDL_SHARED=ON`, `SDL_STATIC=OFF`, and `SDL_TEST=OFF`, and pass its installation prefix to
`make HOMEBREW_PREFIX=/path/to/sdl2-prefix`. Ordinary `brew install sdl2` can select the compatibility
package again. Rebuild every engine/renderer/menu binary after replacing the dylib; old Mach-O install names can
still point into the removed compatibility keg. No SDL2_image/net/ttf/mixer add-on is required by this engine build.

### Headless MDX loader tests

`make test-renderer-model` runs the production MDX parser, geometry packing,
and model cleanup with intercepted GL buffer/VAO calls in `tests/test_renderer_model.c`.
The SPN fixture loads a real model through `R_LoadModelMDLX`; compiling the loader/buffer sources
separately bypasses those intercepts and crashes in macOS `glGenBuffers` without a current context.
Keep their test compilation inside the intercepted translation unit; production builds remain unchanged.
Real-time shadows are a runtime mode (`r_unit_shadows 2`), not a build flag, so one build covers both. Keep `tests/test_mdx_geoset.c`
in its separate `test-mdx-geoset` target: it supplies independent renderer globals and stubs that conflict
with the model fixture when linked together.
Fatal shader tests intercept `Sys_Exit`, the renderer's termination boundary, so rejected compile/link
cases can assert failure without terminating the test runner.
