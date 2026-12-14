# Team Colors

Warcraft III keeps ownership, alliance team, and presentation color as separate state. Open Work Work follows that contract:

- `playerState_t.number` identifies the player slot/owner.
- `playerState_t.team` identifies the alliance/team assignment used by lobby/gameplay rules.
- `playerState_t.color` is the Warcraft player-color index used by MDX `TeamColor`/`TeamGlow` replaceable textures.

Do not derive one of these values from another after map/lobby initialization.

## Rendering data flow

The Warcraft game module resolves a unit's visible team color and publishes it in `entityState_t.effect_flags` using `EFX_TEAM_COLOR_MASK`. The payload stores `playercolor + 1`; zero remains the generic "no published override" value and therefore does not collide with `PLAYER_COLOR_RED` (`0`).

The client/renderer remains game-agnostic: it consumes the published color and the MDX renderer selects `ReplaceableTextures\\TeamColor\\TeamColorXX.blp` and `TeamGlowXX.blp` for replaceable texture IDs 1 and 2. `G_SetEntityTeamColor()` is the game-side helper for non-unit presentation entities that use the same snapshot payload.

A newly spawned Warcraft unit resolves its initial color in this order:

1. `UnitUI.teamColor` (`utco`) when the unit type forces a color.
2. Otherwise the owning player's configured `playerState_t.color`.

For units authored in `war3mapUnits.doo`, the placement's custom team-color field takes precedence when `UnitUI.customTeamColor` (`utcc`) permits custom colors and the placement value is not `-1`. If it is unavailable/disallowed, the normal `utco` then owner-color rules apply.

## Derived presentation color

Visuals that belong to a unit must inherit the unit's **resolved presentation color**, not re-derive color from `entityState_t.player`. This matters after `SetPlayerColor`, `SetUnitColor`, authored `utco`/`utcc`, and ownership changes.

Current inheritance paths are:

- ranged attack missile edicts copy `G_GetUnitTeamColor(attacker)` at launch;
- Storm Bolt / Fire Bolt ability missiles copy the caster's resolved color at launch;
- model effects attached to a unit through `G_SpawnModelEffect(..., target, ...)` copy the target unit's resolved color;
  effects placed at a point take Player 0's configured color (`G_PlayerTeamColor(0)`) when they spawn, whoever cast
  them ([measured](#ground-effects-measured-in-1292));
- the selected-unit portrait serializes `G_GetUnitTeamColor(selected)` in the portrait frame `stat`, so `SCR_LayoutDrawPortrait()` uses the same MDX replaceable texture color as the world model;
- gameplay/cinematic transmission portraits already carry the explicit `SetCinematicScene` playercolor through `UI_PLAYERSTAT_CINEMATIC_PORTRAIT_COLOR`;
- the build-placement cursor publishes the configured owner `playerState_t.color` in its cursor entity, matching Warsmash's build-cursor behavior;
- the rally destination indicator publishes the owning player's configured color;
- automatic ordinary minimap unit/building contacts render the local player's contacts white in every ally-filter state; in state `0`, non-local contacts use `renderEntity_t.team` so they inherit the resolved unit presentation color instead of re-deriving a player-slot color, while states `1` (the start state) and `2` use relationship colours for non-local contacts (ally teal, hostile red, the neutral players dark blue), and Neutral Hostile is dark blue in state `0` too ([measured](minimap-markers.md#ordinary-contact-colours));
- Neutral Passive's colour is 27, black, as 1.29.2's `GetPlayerColor(Player(27))` returns; it was forced to light grey (8) before #824;
- renderer-created authored attachment children and building-damage fire already inherit their parent `renderEntity_t.team`.

These values are sampled when the transient/derived visual is created. Existing projectile/effect instances are not recolored retroactively if the unit's color changes later.

### Ground effects measured in 1.29.2

Retail 1.29.2 under Wine (the harness of [pathing-footprint](pathing-footprint.md#measured-in-1292)), Echo Isles with a
spliced script, the local player in slot 0: `SetPlayerColor(Player(0), PLAYER_COLOR_GREEN)`, then
`AddSpecialEffect("units\human\Footman\Footman.mdl", ...)`, and Player 2's (teal) Blood Mage casting Flame Strike whose
`Effectart` and `Specialart` were set to the same model (`maptool -objects -obj AHfs.aeat=... -obj AHfs.asat=...`).
Both footman effects showed green team colour, beside a green Player 0 and a blue Player 1 Footman: ground art takes
Player 0's color, not its caster's. Not separated by this run: whether that is slot 0's color or the local player's,
since the local player was slot 0 (`maptool -scenario` cannot yet make slot 0 a computer). `t_ground_effect_team_color.c`
holds it.

### Neutral Passive buildings measured in 1.29.2

A Neutral Passive building's team-colour parts are flat black: 1.29.2's `TeamColor24-27.blp` are solid black 8x8
pictures (`mpqtool -data "$WC3DATA" cat "ReplaceableTextures\TeamColor\TeamColor27.blp"`), and the Tavern's (`ntav`)
roof is a team-colour layer under a texture whose tile lines vanish on black, so the whole roof reads as one black
square. Measured 2026-12-14 ([#1453](https://github.com/saschb2b/open-work-work/issues/1453)) with
`tools/parity/probes/tavern-team-color.j` (its header has the commands): a Neutral Passive and a Player 0 Tavern side
by side, retail and `tools/oww.py shot` at 1280x720. Both draw the same black roof beside a red one. The game and the
editor draw it the same way. Before the 24-player widening the neutrals were 12-15, so the editor's
[Unit Properties shot](../../editor/object-properties.md) shows this Tavern with a violet roof (colour 15), which was
wrong.

## Runtime color changes

`SetUnitColor` changes presentation only; it does not change ownership. Explicit unit colors are stored with `WC3_UNIT_COLOR_OVERRIDE_FLAG`, allowing explicit red to remain distinguishable from the default/no-override state across campaign game-cache restore. Legacy nonzero raw `unit_color` values remain accepted when restoring older Open Work Work state.

`SetPlayerColor` updates the player's configured color and recolors existing units that are still displaying that player's previous color. Units already displaying a different explicit/custom color remain unchanged. This matches the Warsmash behavior used as the current compatibility reference.

`SetUnitOwner(unit, player, changeColor)` always transfers gameplay ownership. When `changeColor` is true, the unit is recolored to the new owner's configured player color. When false, its current visible color is preserved independently of the new owner.

## Ally Color Mode in the world

Ally Color Mode's third state (Alt+A, the minimap button, `SetAllyColorFilterState(2)`) draws units and buildings in
MiscData's `[TeamColorFilter]` colours for the player who chose it; the other players see their own choice. Measured
2026-12-13 in 1.29.2 ([#785](https://github.com/saschb2b/open-work-work/issues/785)) on a probe map: Player 1 (red) with paused footmen of players 1, 6, 7, 8, 9,
Neutral Hostile and Neutral Passive and two Barracks, fog off, the state set by script; shots before and after it.

| Owner, as the viewer sees it | 1.29.2 in the world mode |
|---|---|
| The viewer itself, units and buildings | blue, `ColorIndexPlayer` 1 |
| The viewer's unit after `SetUnitColor(u, PLAYER_COLOR_PURPLE)` | blue as well |
| A player the viewer is passive toward, whether or not it is passive back | teal, `ColorIndexAlly` 2 |
| A player passive toward the viewer only, an enemy, its buildings | red, `ColorIndexEnemy` 0 |
| Neutral Hostile (`PLAYER_NEUTRAL_AGGRESSIVE`) | maroon (150, 0, 0 in the shot), `ColorIndexCreep` 12 |
| Neutral Passive | its own colour |
| The minimap-only mode (1) | every unit in its player colour |

`G_CustomizeEntity` (`g_main.c`) rewrites a unit's colour in each viewer's snapshot with `G_ViewedTeamColor`
(`g_teamcolor.c`), the rule chat names also use ([chat](chat.md#ally-color-mode-and-the-names-colour)); the unit
keeps its own colour on the server. Not measured, so kept in the unit's colour: Neutral Victim and Extra, effects
that take a unit's colour (summon and death art, `G_InheritUnitTeamColor`), the portrait, the selection circle and
the health bar. Test: `games/warcraft-3/game/tests/t_ally_color_world.c`. The probe sets the state at 20 s from a
0.02 s periodic timer; ours fires such a timer once per 100 ms frame
([#811](https://github.com/saschb2b/open-work-work/issues/811)), so our shots set it at once.

## Lobby behavior

The game-setup lobby transports team and color independently. Maps with Fixed Player Settings disable both team and color controls; their slot colors cannot be cycled by the host.

## Known limits

The player and texture contracts follow 1.29: `MAX_PLAYERS == 28` (24 players, neutrals at 24-27) and `MAX_TEAMS == 28`
(`renderer/r_local.h`, TeamColor00-27 and TeamGlow00-27). `TEAM_INDEX` draws a colour index past the table as the
first, so a script's `ConvertPlayerColor(30)` cannot read outside it. Entities carry the colour in five bits
(`EFX_TEAM_COLOR_MASK`, colour + 1), enough for 0-29. The lobby cycles the 24 player colours (`GAME_SETUP_COLORS`);
the neutral colours 24-27 belong to the neutral players. Data older than 1.29 lacks TeamColor12-27, which then load
as the placeholder texture. See [Reforged-era maps](reforged-maps.md#player-slots) for the player layout.

Map `config()` now runs before the map's normal script start/UI initialization, so its gameplay-time player colors are available before `main`. It is still not a distinct **pre-lobby** configuration phase, so exact authored-map-before-lobby slot/color precedence remains separate lifecycle work described in [UI Flow](architecture/ui-flow.md).

Point-only JASS/special effects do not have an owning unit/player color to inherit. Open Work Work intentionally leaves them without an explicit team-color payload rather than guessing a player slot.

## Verification

Focused in-engine coverage lives in `games/warcraft-3/game/tests/t_api.c`, `t_combat.c`, `t_ability_lifecycle.c`, `t_game.c`, `t_building.c`, and `t_rally.c`, and covers:

- recoloring existing owner-colored units through `SetPlayerColor`;
- preserving an explicit unit color when the owner player's color changes;
- `SetUnitOwner` with both values of `changeColor`;
- `utco` / `utcc` / `war3mapUnits.doo` custom-color precedence;
- explicit red `SetUnitColor` state and campaign game-cache restore;
- attached model-effect inheritance from an explicitly colored target;
- ranged attack and Storm Bolt/Fire Bolt projectile inheritance;
- selected-unit portrait color propagation;
- build-placement and rally-indicator configured-player color propagation.

## Player color setting

**Options → Interface → Player Colors** picks the RGB of the colours the HUD and the minimap draw as flat tints:
**Classic** (1.29.2, the default) or **Reforged**. It is the archived cvar `r_player_colors` (`0` Classic, `1`
Reforged), registered in `common/cvar.c` and offered in both Options screens (`gameplay_rows` in
`games/warcraft-3/common/video_options.h`, below HUD Layout). It is each player's own display preference: it is never
sent to the server, saves do not store it, and in a LAN game every player sees their own choice. The renderer reads it
on every lookup, so a change shows from the next frame, in game too.

Classic became the default on 2026-12-13 (the owner's choice: 1.29.2's own colours out of the box); it was Reforged.
`writeconfig` saves every archived cvar, so a `config.cfg` written before keeps `seta r_player_colors "1"` and stays
on Reforged until the player picks Classic. Colours the game bakes into chat lines (`G_PlayerColorName`) and the
Alt-click ping use the default palette, whatever the viewer picked.

Both tables are in `games/warcraft-3/common/player_colors.h` (`WC3_PlayerColorRGB(palette, index)`), 28 entries each,
one per `PLAYER_COLOR_*`. Classic is measured from 1.29.2's own `ReplaceableTextures\TeamColor\TeamColor00-27.blp`
(each a solid 8x8 picture): `FF0303` red, `0042FF` blue, `1CE6B9` teal, `540081` purple, `FFFC00` yellow, `FE8A0E`
orange, `20C000` green, `E55BB0` pink, `959697` gray, `7EBFF1` light blue, `106246` dark green, `4E2A04` brown, then
the twelve 1.29 colours from `9B0000` maroon to `A46F33` peanut, and black for the four neutral players (24-27).
Reforged is the same 24 hues as Reforged draws them, and black for the neutrals. An index past the table draws as the
first, as `TEAM_INDEX` does.

The game never bakes RGB for a player colour. It sends the colour index and the client resolves it with the viewer's
palette (`re.TeamColor`, `R_TeamColor` in `games/warcraft-3/renderer/r_game.c`):

- **Text frames** set `UIFLAG_TEAM_COLOR` (`common/shared.h`) and carry the index in `color.r`; `SCR_GetDrawText`
  (`client/cl_layout.c`) swaps in the palette's colour and keeps the frame's alpha. Leaderboard rows
  (`hud_leaderboard.c`) and the Team Resources multiboard's names (`hud_multiboard.c`, the cell's
  `value_team_color`) use it. This needed protocol 42.
- **Minimap Ally Color Mode**: with Reforged the ally teal and enemy red markers are its entries 2 and 0; with
  Classic they are 1.29.2's own minimap colours, `UI\MiscData.txt` `FogColorAlly` and `FogColorEnemy`
  ([ordinary contact colours](minimap-markers.md#ordinary-contact-colours)), which are not player colours.
- **The gamepad's radial menu** and **the editor's Scenario player boxes** (`Ed_SCColor`) ask `re.TeamColor` directly.

The setting does not change what comes from the game data: unit and building `TeamColor`/`TeamGlow` textures,
minimap contacts in plain team mode (they use the same textures), the allies dialog's colour backdrops and the
score screen. It does not add game slots or change JASS player-colour numbering either.

Tests: `tests/test_renderer_player_colors.c` (the cvar switches the RGB, `tools/oww.py test renderer-model
'renderer_player_colors*'`), `games/warcraft-3/tests/test_client_team_color.c` (the client resolves a flagged frame),
`games/warcraft-3/game/tests/t_player_color_palette.c` (Team Resources sends the index; the in-game Gameplay row) and
`t_leaderboard_player_colours.c`.
