# Project decisions

These are the owner's standing decisions. Read the relevant subsystem page for implementation details.

## Scope

- **2026-12-01** — Open Work Work forked from [OpenRealm](https://github.com/corepunch/open-realm).
  Port wanted changes by hand. Develop independently, without upstream merges. Support Warcraft III
  Reign of Chaos and The Frozen Throne only. World of Warcraft, StarCraft II, Galaxy, Lua, CascLib and
  per-game conditional compilation were removed. The SC2API agent protocol still drives Warcraft III.
- The executable remains `openwarcraft3`. All [pull requests](pull-requests.md#merging), including
  Dependabot, target dev. [Releases](releasing.md) fast-forward main from dev and tag it with an annotated
  vX.Y.Z. Versions use 0.MINOR.PATCH with minor for features and patch for fixes.

## Beyond retail

- **2026-12-24** — A network game outlives its host: "automatic host transfer like in Warframe". Another player's machine
  takes it over by itself, without a question to anybody, when the host leaves and when its machine is lost. 1.29.2
  does the first alone. It is on from the start with one switch, and *Host Keeps Saves* turns it off for a game. LAN and
  VPN games have it ([host transfer](architecture/host-migration.md)), Internet games are to follow
  ([#3032](https://github.com/saschb2b/open-work-work/issues/3032)).
- **2026-12-22** — Quality-of-life features that 1.29.2 does not have are opt-out, because they enrich the game so
  much: on from the start, and each player can turn them off in Options. They are
  [Ally Plans](games/warcraft-3/ally-plans.md), the count of
  [workers over a gold mine](games/warcraft-3/economy-and-unit-presentation.md#gold-mine-workers), the
  [game timer](games/warcraft-3/time-of-day.md#game-timer) and the
  [Deny Indicator](games/warcraft-3/deny-indicator.md). Who played before gets them too
  ([changed defaults](architecture/runtime.md#changed-defaults)). The decision does not name Quick Cast, the Modern HUD
  and Reforged's player colours. They change what a key does or how the whole game looks, and are still off at first.
  The rule for the next one: [Additions are opt-out](design/guidelines/additions-are-opt-out.md).
- **2026-12-19** — Each player chooses whether one selection holds 24 units or the classic 12, in a multiplayer game
  up to what the host allows ([Selection Limit](games/warcraft-3/selection-limit.md)).

## Interface

- **2026-12-22** — One [design system](design/index.md) says how every screen looks and behaves. It is in one place,
  in the [Open Design System Format](https://github.com/saschb2b/Open-Design-System-Format), for people on the
  [website](https://saschb2b.github.io/open-work-work/design/) and for agents as the reference before they change a
  screen. A setting with two states is a checkbox, never a list of On and Off
  ([choosing a control](design/guidelines/choosing-a-control.md)).

## Launcher and editor

- **2026-12-02** — A single [launcher](first-run-setup.md) opens at every start and owns updates.
  The map editor ships as a Nuklear module, libeditor.
- **2026-12-03** — Use World Editor 1.29.2 data, never recompile World Editor.exe. WorldEditStrings.txt
  supplies localization, WorldEditData.txt palettes and brushes, *MetaData.slk object fields and
  ReplaceableTextures\WorldEditUI icons. Nuklear draws.
- **2026-12-06** — [Editor preview](editor.md) is a pill beside Change Folder. The launcher stays
  open when Play or Editor starts a separate process and window. Follow Blizzard's launcher design
  with custom window controls, the game's art column, blue Play with attached settings, pills and
  plain cards. Omit Blizzard's name and logo. See [appearance](first-run-setup.md#how-it-looks).
- **2026-12-11** — The [pure-C editor platform](editor/platform.md) in `editor/` hosts WC3 domain
  modules in `games/warcraft-3/editor/`. Modern layout supersedes WorldEditLayout.txt fixed dialogs.
  Keep data-driven strings, schemas, brushes and icons. The platform owns Obsidian Dark and Studio Light,
  dockable presets, Ctrl+K Command Palette, Live Selection Inspector, Scene Outliner, Console drawer,
  multi-tab maps, polymorphic undo history and the anti-aliased 32-bit-index GL backend.
- **2026-12-22** — A launcher [copies the game files](launcher-lan-share.md) from another open launcher on the
  local network. Sharing is off by default and each request asks the sender, with "Always allow this computer".
  TCP with a worker thread on the launcher's own port 27912 (UDP discovery, TCP transfer) copies the archives,
  `.build.info`, `Maps` and `Movies`. The game's protocol does not change.

## Scripts

**2026-12-06** — The [JASS VM](games/warcraft-3/custom-map-script-contracts.md#jass) deliberately
supports the pre-1.24 return bug via an H2I/I2H handle table. This lets older maps such as DotA
Allstars 6.61c and JDay play even though retail 1.29.2 refuses those scripts.
