# Nuklear

The editor's UI toolkit ([docs/editor.md](../../docs/editor.md)): Nuklear 4.13.4, an ANSI C immediate-mode GUI, from
<https://github.com/Immediate-Mode-UI/Nuklear> at tag `v4.13.4` (commit `6b54b3c615479e165a44d2eb476dfe04e8a76442`).
Licence: MIT or public domain, the reader's choice ([LICENSE](LICENSE)).

| Here | Upstream |
|---|---|
| `src/*.c`, `src/nuklear.h`, `src/nuklear_internal.h`, `src/stb_rect_pack.h`, `src/stb_truetype.h` | `src/`, verbatim |
| `demo/sdl_opengl3/nuklear_sdl_gl3.h` | the SDL2 + OpenGL 3 backend, with two local changes (below) |
| `LICENSE` | `LICENSE` |

**Why the split sources.** Upstream's single `nuklear.h` (1.19 MB) is `src/` joined by `src/paq.sh`; it is over the
repository's 1 MiB file limit (`make lint`, large-files). `games/warcraft-3/editor/ed_nuklear.c` includes the same files
in `paq.sh`'s order, which is the single header's implementation, and `ed_nuklear.h` holds the one configuration every
editor file shares.

**Local change.** `nuklear_sdl_gl3.h` defines `NK_SHADER_VERSION` only when the includer has not: upstream hardcodes
`#version 300 es` (or 150 on macOS), and the editor draws in the renderer's desktop GL 3.1 core context, where it asks
for GLSL 140 like the renderer does. Keep the `#ifndef` when updating the backend.

**Second local change.** `nk_sdl_render` asks `NK_SDL_WINDOW_SIZE(win, &w, &h)` for the window's size, which is
`SDL_GetWindowSize` unless the includer defines it. The editor gives its size in its own pixels (the window's divided by
the desktop's UI scale, `games/warcraft-3/editor/ed_gl.c`), so the projection maps them onto the whole drawable and the
scissor rectangles scale with them. Keep the `#ifndef` and the call when updating the backend.

**Warnings.** `ed_nuklear.c` turns off `-Wunused-function` around the includes only: stb_truetype and stb_rect_pack
are static there (`STBTT_STATIC`, `STBRP_STATIC`, so they never meet the renderer's own stb_truetype), and Nuklear's
font baker leaves some of their functions uncalled. The rest of Nuklear builds under the project's warnings.

**Updating.** Replace the files above from the new tag, keep both local changes, update the version here and in
[docs/vendored-dependencies.md](../../docs/vendored-dependencies.md), then build with `make WERROR=1 build` (and
`BUILD=release`) and run `make test-commands`, whose `editor.*` tests drive the editor through Nuklear.
