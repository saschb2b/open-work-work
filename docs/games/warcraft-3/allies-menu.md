# Warcraft III Allies Menu

## Ownership

The in-game Allies dialog is a server-authored `svc_window` built from the stock
`AllianceDialog.fdf` and `AllianceSlot` templates. F11 and the upper Allies
button both route through `cmd allies`. The window is modal for input capture but
uses `UI_WINDOW_NO_PAUSE`, so opening it does not freeze the single-player
simulation.

## Alliance editing

Each visible player row uses the existing directional alliance matrix. The Ally,
Share Vision, and Share Units checkboxes edit a per-player draft. A box that takes
no click is grey. Measured on 2026-12-24 in a LAN game of two 1.29.2 machines with
Lock Teams off (`tools/oww.py retail --lan`, a map that logs `GetPlayerAlliance` 0 to
9 both ways, #2924):

| Clicks, then Accept | Settings toward the other player |
|---|---|
| none | 0 of 10 |
| Ally | `ALLIANCE_PASSIVE`, both help flags, `ALLIANCE_SHARED_XP`, `ALLIANCE_SHARED_SPELLS` |
| Share Vision and Share Units after it | those, `ALLIANCE_SHARED_VISION` and `ALLIANCE_SHARED_CONTROL`, not the advanced control |
| Ally cleared, with all three set | `ALLIANCE_SHARED_VISION` alone |
| Share Vision without Ally | `ALLIANCE_SHARED_VISION` alone |

Share Units is grey until both Ally and Share Vision are ticked, and loses its tick
as soon as one of them is cleared. Here it could be ticked at any time and ticked the
other two along with itself. Only a change of `ALLIANCE_PASSIVE` raised
`EVENT_PLAYER_ALLIANCE_CHANGED`. The other player's settings stay as they are. The
Ally box switched `ALLIANCE_PASSIVE` alone before #2931: a player who is only passive is
[neutral to spells](spell-target-refusals.md#what-the-side-words-mean). Accept
commits the changed flags plus the Allied Victory player state; Cancel discards
the draft. Each row
is the dialog user's own grant to that player: ticking Share Units for a player
calls `G_SetPlayerAlliance(user, player, ALLIANCE_SHARED_CONTROL, true)`, which
lets that player command the user's units, not the other way round
([Unit Selection And Control](selection-and-control.md)). Map flags
that lock or hide alliance changes are applied before controls are serialized.

Shared vision and shared control are not reimplemented by the dialog: accepted
changes feed the existing fog and command-authority paths. Gold/lumber transfer
fields remain presentation-only until there is an authoritative resource-transfer
operation with map-flag and balance validation.

## Race icons

Beside each name, before the Ally checkbox, a row shows the player's race, as Reforged 2.0 does (#567; 1.29.2 shows
none). `AllianceSlot.fdf` has no frame for it, so `hud_allies.c` spawns one texture per row, anchored to the row's
`AllyCheckBox`. The texture carries `UIFLAG_TEXTURE_OVERLAY`: the client paints a plain texture in its background
pass, before every backdrop, so without it the icon sat under `AllianceBackdrop`'s translucent fill at a third of its
brightness and read as a disabled control (#1347).

- **What it shows.** A player allied toward the viewer (`ALLIANCE_PASSIVE` from that player to the viewer) shows the
  race it plays. A player who picked Random (`RACE_PREF_RANDOM`, which `jass.race_pref` keeps after the start draws a
  race) shows the Random icon to everyone else, for the whole game, also under the lobby's Random Races. A player who
  picked a race shows it to everyone, as the lobby already did.
- **Why the whole game.** Reforged's rule for a Random enemy is unmeasured. Revealing the race once a unit has been
  seen would need per-viewer state and a save field. It would add nothing scouting had not already told the player.
  The icon says what is true, that the player picked Random, and the drawn race never reaches an enemy's client:
  its path is not even registered for that window. Chosen through the `game-design` skill: honest information,
  scouting kept as a skill.
- **Art.** The Battle.net chat icons `UI\Widgets\BattleNet\chaticons\tier2-<race>.blp`. The score screen's
  `scorescreen-player-<race>.blp` are the same portraits framed, and there is no Random one; `tier2-random.blp` is
  the only Random race icon in the 1.29.2 archives. A chat icon's portrait is the opaque 36x36 texels at (0,14) of
  its 64x64 texture, so the frame's texture coordinates crop to it; drawn whole, the icon shrinks to a dim smudge.
- **Tests.** `t_allies_race.c` writes the dialog of a 2v2 (a Random ally, a Random enemy, a Night Elf enemy) and
  reads the race icon of each row from the window it sends, from both sides. The fixtures
  `TestUI/FrameDef/UI/AllianceDialog.fdf` and `AllianceSlot.fdf` are synthetic copies of the stock frame names and
  anchors.

## Layout and scrolling

`AllianceBackdrop` is pinned to both corners of `AllianceDialog` because the
server-authored flattening path otherwise receives a zero-sized stock backdrop.
Stock Esc-menu button and checkbox state art is resolved for the receiving
player's race at serialization time.

The retail FDF also contains `AllianceDialogScrollBar`. Open Work Work currently has
at most eleven other regular players and all eleven `AllianceSlot` rows fit in
the authored dialog above Allied Victory, so that optional scrollbar is hidden.
Its child arrow/thumb buttons must not be serialized as independent controls.
Generic TextArea scrollbars (including the Message Log) are implemented by the
shared server-authored scrollbar path instead.

## Remaining gaps

- Resource trading is not yet authoritative.
- Allied Victory is stored through `PLAYERSTATE_ALLIED_VICTORY`; victory-condition
  consumers still need to honor it where retail semantics require it.
- Retail filtering/visibility details for unusual custom-map player-slot setups
  may need further compatibility work.
