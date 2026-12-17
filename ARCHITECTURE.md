# OpenWarcraft Architecture

See [shared client input](docs/architecture/shared-input.md) for the implemented controller and orbit-camera contract.

OpenWarcraft is an id-Tech (Quake 2 / Quake 3) inspired engine that runs Warcraft III assets and game modes. The architecture strictly separates authoritative server simulation, client presentation, network protocols, client-side UI, and low-level rendering.

---

## 1. High-Level Engine Layers & Data Flow

The engine is structured as vertical layers communicating through explicit function tables (vtable exports/imports) and network message buffers (loopback ring buffers for single-player/local listen-server, UDP sockets for multiplayer).

```mermaid
flowchart TB
    subgraph RendererLayer["Top: Renderer Layer (renderer/ + games/warcraft-3/renderer/)"]
        R_Main["R_RenderFrame / V_RenderView / R_DrawPic / R_DrawString"]
        R_Backends["OpenGL / Metal"]
    end

    subgraph ClientPresentation["Client Layer (client/ + games/warcraft-3/menu/)"]
        SCR["Screen Dispatcher (client/cl_scrn.c)"]
        CL_Layout["Generic UI Frame Drawer (client/cl_layout.c)"]
        UI_Lib["Menu / Glue UI Library (games/warcraft-3/menu/)"]
        CL_Parse["Packet Dispatcher (client/cl_parse.c)"]
        CL_Input["Input & Command Builder (client/cl_input.c)"]
    end

    subgraph NetworkLayer["Transport & Network Protocol (common/net.c)"]
        Loopback["NA_LOOPBACK (Zero-copy ring buffer) / NA_IP (UDP)"]
    end

    subgraph ServerLayer["Server Simulation Layer (server/ + games/warcraft-3/game/)"]
        SV_Main["Server Frame Loop (server/sv_main.c)"]
        SV_Ents["Snapshot & Delta Compressor (server/sv_ents.c)"]
        G_Game["Authoritative Game Logic (games/warcraft-3/game/)"]
        G_UI["Server-Authored UI Builder (game/hud/)"]
    end

    %% Communication channels
    G_Game -->|"World simulation & state changes"| SV_Ents
    G_UI -->|"Writes uiFrame_t layout layers"| SV_Main
    SV_Ents -->|"svc_packetentities (entity delta snapshots)\nsvc_frame (playerState_t stats/uiflags)\nsvc_unit_ui (abilities, queue, inventory)\nsvc_configstring (models, textures, fonts)"| Loopback
    SV_Main -->|"svc_layout (binary uiFrame_t trees & compact payloads)"| Loopback

    Loopback -->|"Dispatches svc_* opcodes"| CL_Parse
    CL_Parse -->|"Stores entity snapshots & playerState_t"| SCR
    CL_Parse -->|"Unpacks uiFrame_t layers"| CL_Layout
    CL_Input -->|"clc_input (focus / view / move)\nclc_stringcmd ('select', 'smart', 'button', etc.)"| Loopback

    SCR -->|"In-game HUD: Draw parsed layout layers"| CL_Layout
    SCR -->|"Menu/Glue UI: Draw active screen"| UI_Lib
    SCR -->|"3D World & Entity draw calls"| R_Main
    CL_Layout -->|"2D quads, textures, fonts"| R_Main
    UI_Lib -->|"2D/3D menu view calls"| R_Main
    R_Main --> R_Backends
```

---

## 2. Layer Responsibilities & Interfaces

| Layer | Directory | Responsibilities | Key APIs / Entry Points |
|---|---|---|---|
| **Renderer (Top)** | [renderer/](renderer/) + [games/warcraft-3/renderer/](games/warcraft-3/renderer/) | Low-level drawing: world terrain, models (MDX), water, particles, 2D sprites, font glyphs. Agnostic of game rules. | [renderer/r_main.c](renderer/r_main.c), `refexport_t` (`re`), `R_BeginFrame`, `R_RenderFrame`, `R_EndFrame`, `R_DrawPic` |
| **Client & UI Dispatch** | [client/](client/) | Owns window, input sampling, entity interpolation, screen dispatching, in-game layout rendering via `SCR_DrawLayout()`. | [client/cl_main.c](client/cl_main.c), [client/cl_scrn.c](client/cl_scrn.c), [client/cl_layout.c](client/cl_layout.c), [client/cl_input.c](client/cl_input.c) |
| **Menu / Glue UI Library** | [games/warcraft-3/menu/](games/warcraft-3/menu/) | Main menu, campaign selection and LAN screens. The game authors [loading screens](docs/architecture/ui-system.md#loading-screen), the server sends them and the client draws them. | `menuExport_t` (`menu`), `uiScreen_t`, `M_GetAPI`, `M_Refresh()` |
| **Transport / Common** | [common/](common/) | Network packet dispatch, loopback ring buffers, VFS / MPQ archives, cvars, command buffer, memory allocators. | [common/net.c](common/net.c), [common/mpq.c](common/mpq.c), [common/cmd.c](common/cmd.c), [common/cvar.c](common/cvar.c) |
| **Server Core** | [server/](server/) | Authoritative server loop, client connection slots, snapshot delta-compression, spatial indexing, packet transmission. | [server/sv_main.c](server/sv_main.c), [server/sv_ents.c](server/sv_ents.c), [server/sv_game.c](server/sv_game.c) |
| **Game Logic (Bottom)** | [games/warcraft-3/game/](games/warcraft-3/game/) | Authoritative simulation: units, combat, AI, spells, items, quests, JASS triggers, server-authored HUD definitions. | `game_export_t` (`ge`), `game_import_t` (`gi`), `G_RunFrame` |

---

## 3. How UI is Rendered (The Split Model)

A crucial architectural principle in OpenWarcraft is the distinction between **Menu / Glue UI** and the **In-Game HUD**:

```
+---------------------------------------------------------------------------------------+
|                                    UI ARCHITECTURE                                    |
+-------------------------------------------+-------------------------------------------+
|               MENU / GLUE UI              |                IN-GAME HUD                |
|       (Client-Side UI Module)             |     (Server-Authored svc_layout)          |
+-------------------------------------------+-------------------------------------------+
| - Runs entirely on client                 | - Authored on server (game/hud/)          |
| - Defined by FDF                          | - Serialized as binary uiFrame_t arrays   |
| - Driven by uiScreen_t controllers        | - Sent via svc_layout wire packets        |
| - Handles menus, campaign, single player, | - Generic client drawer (cl_layout.c)     |
|   options, LAN lobby, loading screen      | - Dynamically updated by server triggers  |
| - Key function: menu.Refresh(msec)          | - Key function: SCR_DrawLayout()          |
+-------------------------------------------+-------------------------------------------+
```

### A. Server-Authored In-Game HUD (`svc_layout`)
1. **Server authors UI frames**: The server game module constructs frames (command buttons, health/mana bars, info panels, inventory, quest dialogs, leaderboards) using `UI_WriteProxyFrame` and `gi.Write(PF_UIFRAME)`.
2. **Binary wire packet**: The server emits a `svc_layout` packet containing a layer ID (e.g. `LAYER_COMMANDBAR`, `LAYER_INFOPANEL`, `LAYER_INVENTORY`, `LAYER_QUESTDIALOG`), followed by delta-compressed `uiFrame_t` structures and compact wire payloads (such as 10-byte `uiScrollBarImage_t`).
3. **Generic client rendering**: The client receives `svc_layout` in [client/cl_parse.c](client/cl_parse.c) and stores the frame tree in [client/cl_layout.c](client/cl_layout.c). In [client/cl_scrn.c](client/cl_scrn.c), `SCR_DrawLayout()` draws all active layout layers. The client has zero game-specific knowledge of the HUD content—it simply executes draw instructions for the frames.
4. **Layer visibility control**: The server controls which HUD layers are visible using the `uiflags` bitmask in `playerState_t` (`1 << layer`).
5. **Entity-context layers**: The server can declare generic bindings such as context name, health, mana, and an optional recipient-filtered numeric hover detail. For `LAYER_WORLD_HOVER`, the client chooses `cl.hover_entity`, projects its model-authored overhead point every render frame, and resolves those values from the existing `entityState_t` snapshot and `CS_GENERAL` pool. Mouse movement and projection do not make a server round trip; the server still owns the frame tree, labels, bindings, and visibility.

### B. Dynamic HUD State Binding
- **Player Stats & Status**: Carried per-frame in `playerState_t` inside `svc_frame` (resource and presentation stats, `uiflags`, `client_ui_state`).
- **Entity Context**: Carried in recipient-filtered `entityState_t` snapshots and configstring pools. Layout context bindings consume these fields locally without a hover/selection RPC.
- **Unit Abilities & RTS HUD**: Authored into `svc_layout` command, inventory, and queue frames. `svc_unit_ui` is retained only as a legacy compatibility parser and must not be extended.
- **Interactive UI Commands**: Buttons created in server-authored layouts specify string commands (e.g. `OnClick = "button <command>"`, `"select <entity>"`, `"quests"`). Clicking a button executes the command on the client command buffer, transmitting a `clc_stringcmd` to the server for authoritative execution.

---

## 4. Network Protocols & Wire Packets

All communication uses discrete message opcodes defined in [common/common.h](common/common.h).

### Server to Client Packets (`svc_*`)
| Opcode | Payload / Structure | Purpose |
|---|---|---|
| `svc_frame` | Server frame number, delta frame, `playerState_t` | Per-tick simulation timing, player stats (HP, mana, gold, target, `uiflags`, `client_ui_state`). |
| `svc_packetentities` | Delta-compressed `entityState_t[]` | Visible entity snapshot (positions, rotations, models, animations, effects). |
| `svc_layout` | `uint8_t layer`, `uiFrame_t[]`, optional compact payloads | Server-authored UI frame tree for a specific HUD layer. |
| `svc_unit_ui` | `num_units`, entity IDs, buttons, inventory, queues | Legacy unit abilities, inventory items, and construction queue state. |
| `svc_configstring` | 16-bit index, string or fixed binary statusbar slot | Media registry and map metadata. |
| `svc_loading_screen` | 32-bit total, offset, and size, then compressed bytes | Chunked loading frame tree, sent after its media; complete receipt presents the screen. |
| `svc_serverdata` | Protocol version, map name, player slot | Initial connection handshake and map setup. |
| `svc_spawnbaseline` | `entityState_t` | Baseline delta state for newly spawned entity numbers. |
| `svc_stufftext` | `STRING command` | Server-instructed client command execution. |

### Client to Server Packets (`clc_*`)
| Opcode | Payload / Structure | Purpose |
|---|---|---|
| `clc_input` | Tagged `INPUTCMD`: focus XY, orbit Euler/distance, or movement bits/msec | Shared controls; game-owned controller/actor movement and camera limits. |
| `clc_stringcmd` | `STRING command` (e.g., `"select <entity>"`, `"smart <entity> <x> <y>"`, `"button <command>"`) | Game actions, UI button interactions, inventory usage, chat, and console commands. |
| `clc_connect` | Userinfo key-value string | Requesting client slot on server connection. |

---

## 5. Architecture Documentation Index

For in-depth details on specific engine subsystems, consult the following dedicated documents:

### Core Engine & Architecture
| Topic | Document |
|---|---|
| Shared input, orbit camera, config compatibility, and target groups | [docs/architecture/shared-input.md](docs/architecture/shared-input.md) |
| Cursor confinement to the game window, and when menus and focus loss release it | [docs/architecture/cursor-confinement.md](docs/architecture/cursor-confinement.md) |
| Server-Authored UI Payloads & Limits | [docs/architecture/ui-payloads.md](docs/architecture/ui-payloads.md) |
| UI System Architecture & Screen Flow | [docs/architecture/ui-system.md](docs/architecture/ui-system.md) |
| Server Architecture & Snapshot Delta Compression | [docs/architecture/server.md](docs/architecture/server.md) |
| Client Architecture, Input & Interpolation | [docs/architecture/client.md](docs/architecture/client.md) |
| Network Transport & Protocol Details | [docs/architecture/network.md](docs/architecture/network.md) |
| EOS Internet Multiplayer | [docs/architecture/epic-online-services.md](docs/architecture/epic-online-services.md) |
| VFS, MPQ Loading, and Config Path Resolution | [docs/fs-loading-architecture.md](docs/fs-loading-architecture.md) |
| Native Game Coordinates & Axis Conventions | [AXIS.md](AXIS.md) |
| Runtime Config, Cvars, and Share Directories | [docs/architecture/runtime.md](docs/architecture/runtime.md) |
| Sound System & Entity Audio Architecture | [docs/architecture/sound.md](docs/architecture/sound.md) |
| Warcraft III Game Save/Load | [docs/games/warcraft-3/save-load.md](docs/games/warcraft-3/save-load.md) |
| Fog of War Generation & Algorithms | [docs/architecture/fog-of-war-algorithms.md](docs/architecture/fog-of-war-algorithms.md) |
| Shared Model Shader & Lighting Uniforms | [docs/architecture/model-shader.md](docs/architecture/model-shader.md) |
| Server-Selected Presentation Effects | [docs/architecture/server-selected-effects.md](docs/architecture/server-selected-effects.md) |
| Game / Client Boundary (Universal Client) | [docs/architecture/game-client-boundary.md](docs/architecture/game-client-boundary.md) |
| Code Patterns & Struct Disciplines That Work | [docs/code-patterns-that-work.md](docs/code-patterns-that-work.md) |

### Warcraft III Implementation
| Topic | Document |
|---|---|
| WC3 SLK Data Model, Units & Combat Formulas | [docs/wc3-data-model.md](docs/wc3-data-model.md) |
| WC3 Sparse Entity State: Component List, Pools & Persistence | [docs/games/warcraft-3/pooled-entity-state.md](docs/games/warcraft-3/pooled-entity-state.md) |
| WC3 Game Save/Load Format | [docs/games/warcraft-3/save-load.md](docs/games/warcraft-3/save-load.md) |
| UI Authoring, FDF Conventions & ConsoleUI | [docs/ui-authoring.md](docs/ui-authoring.md) |

---

## 6. Engine & Coding Discipline Rules

- **Strict Engine/Game Boundary**: Modules under `renderer/`, `client/`, `common/`, and `server/` must remain
  completely game-agnostic. No game-specific hardcoded names, paths, or literals in engine files. This also
  covers *symbol names*, not just string literals: an enum member, macro, or struct field named after a
  specific race, faction, unit, or spell (e.g. `EF_BUILDING_FIRE_UNDEAD`) is game-specific even when its
  underlying type is a generic bitmask. If behavior depends on which race/unit/spell is involved, resolve it
  inside `games/<game>/` and expose only a generic index/model reference plus explicit discriminant flags to
  the shared struct — see `entityState_t.effect` / `effect_flags` (`common/shared.h`) as the reference
  pattern, and `games/warcraft-3/game/skills/s_onfire.c` for where the race-specific resolution belongs.
  Game policies reside exclusively under `games/<game>/`.
  - An `#ifdef <GAME>` guard or hardcoded `strcmp(command, "<game>_...")` branch in a shared dispatcher
    (`CL_ParseGameCommand`, `SV_*`, `R_*`) is also a violation. Use the existing function-table extension
    point instead; gameplay presentation uses server-authored layout/window contracts, never a `menu.*` hook.
    If no hook exists, add a function-table entry rather than using `#ifdef` as a substitute.
- **Game Logic in the Game Module, Universal Client**: `games/<game>/game/` is the project's `game.dll` and owns every
  rule, formula, waveform, timer and state machine. `client/` is a universal `client.dll`: it decodes messages,
  interpolates between two server samples, predicts the local player's own generic input and draws server-authored
  payloads. New wire fields carry *results* the client can use as-is, never *parameters* it has to evaluate; render-rate
  presentation that needs a game's assets belongs in `games/<game>/renderer/`. A change can be fully game-agnostic in
  its naming and still break this rule. See [game/client boundary](docs/architecture/game-client-boundary.md).
- **Network Contract Stability**: `entityState_t` and `playerState_t` are tight network contracts. Never add fields without careful justification; prefer existing fields, configstrings, or server-authored UI payloads.
- **Data-Oriented & id-Tech Idioms**: Follow Quake 2 patterns (`g_*.c`, `cl_*.c`, `sv_*.c`, `r_*.c`). Favor flat, memory-mapped structs, single-pass schema tables, and thin interfaces over heavy OOP abstractions.
- **Ability-Owned Gameplay Behavior**: Split gameplay behaviors into their owning abilities. Orders, eligibility, timers,
  animation moves, interruption/inverse paths, and cleanup live together in the ability module. Movement is also an ability:
  other behaviors reuse its locomotion operations while retaining their own goals and arrival conditions. General-purpose
  machinery such as `g_monster.c`, `m_unit.c`, and `g_ai.c` provides lifecycle, dispatch, and shared mechanisms; it must not
  accumulate individual spell rules or direct spell update calls. Use flat callback/function-table contracts, not a new
  class hierarchy. See [WC3 ability ownership](docs/games/warcraft-3/ability-implementation.md#ability-owned-orders-and-persistent-behavior).
- **Sparse Entity State Is Game-Owned**: `edict_t` stays a fixed, flat array entry. State that only some entities
  carry (a construction site, a gold mine, an item, a channelled spell) lives in fixed-capacity typed pools inside the
  game module, never in `entityState_t`, `entityShared_t` or anything the server reads. WC3 attaches ability-,
  producer-, item- and destructable-owned records to `edict_t.components`, an intrusive list keyed by exact layout IDs
  (`COMPONENT_*`). One `G_COMPONENTS` table row per component generates its ID, typed pool, accessors and save
  section. Each record starts with its `component_t` header (statically asserted), and typed getters
  (`G_GetConstruction`) are NULL-safe and never allocate. Only owning transitions attach (`G_AddConstruction`) or
  release (`G_FreeConstruction`) a record. Per-frame movement and combat records stay direct pointers until a measurement justifies list
  lookup on those paths. Cache a record once per operation, and re-read it after any call that may release it: test
  builds poison released slots so a stale pointer faults. Saves persist each payload with its type ID and rebuild the
  links on load. See [pooled entity state](docs/games/warcraft-3/pooled-entity-state.md).
- **Test-First Verification**: Recreate gameplay situations through production entry points in automated tests, including
  timing and callback order. Extend fixtures and harnesses before resorting to a game launch. See
  [verification workflow](CONTRIBUTING.md#test-first-behavior-verification) for the limited visual/platform exceptions.
- **No Silent Fallbacks or Demotions**: If an asset or resource fails to load, log a clear diagnostic. Do not hide bugs behind silent fallback flags. Confirm root causes with regression tests and authoritative data; use diagnostic logs when needed.
