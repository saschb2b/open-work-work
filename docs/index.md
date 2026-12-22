# Open Work Work Documentation

[Project home](https://saschb2b.github.io/open-work-work/) ·
[Download Open Work Work](https://saschb2b.github.io/open-work-work/download/) ·
[First-run setup](first-run-setup.md)

Open Work Work is a Quake-style engine and game implementation for Warcraft III data,
forked from [OpenRealm](https://github.com/corepunch/open-realm). The repository
[README](https://github.com/saschb2b/open-work-work/blob/main/README.md) contains build,
installation, and project-overview information.

## Start Here

- [One More Game](trailer.md) is the Open Work Work trailer, with English captions and a guide to the matches.
- [Architecture](architecture/runtime.md): runtime modules, client/server boundaries,
  networking, rendering, sound, UI, and fog of war.
- [Coordinate-System Contract](https://github.com/saschb2b/open-work-work/blob/main/AXIS.md): native game axes, camera angles,
  and the migration plan for axis-aware rendering.
- [Warcraft III](games/warcraft-3/readme.md): target status, formats, renderer, UI,
  cinematics, sounds, and gameplay coverage.
- [Design System](design/index.md): the rules every screen follows, from colors and controls to what a page of
  Options may hold. The website [shows it with pictures](https://saschb2b.github.io/open-work-work/design/).
- [Diagnostic Tools](diagnostic-tools.md): bounded renderer and asset-inspection workflows.
- [Docker Sandbox Dependencies](docker-sandbox-dependencies.md): APT packages installed for building, debugging, and radare2 inspection.
- [Build And Renderer Platforms](build-and-renderer-platforms.md): release builds, MSAA, GLES3, video modes, and low-end diagnostics.
- [Flatpak And Steam Deck Packaging](flatpak-steam-deck.md): x86_64 bundle layout, portal data selection, XDG state, and optional Steam shortcut integration.
- [Documentation Guide](documentation-guide.md): documentation placement and completion rules.

All durable documentation lives in this `docs/` tree. Shared workflows are stored at
the root, engine architecture under `docs/architecture/`, and Warcraft III material
under `docs/games/warcraft-3/`.
