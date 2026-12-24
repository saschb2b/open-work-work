# Persistent Hero And Idle-Worker Shortcuts

## Contract

Warcraft III's Hero buttons and idle-worker button are persistent gameplay HUD controls, not command-card abilities and not neutral-shop `Anei` interaction.

Open Work Work implements them as a server-authored `LAYER_UNIT_SHORTCUTS` layout. The game owns the roster, validates control, performs authoritative selection, and moves the authoritative camera. The client loads configurable key bindings that forward opaque game-command strings and mirrors shortcut-driven authoritative selection into its local selection cache.

The current behavior is:

| Control | Action |
|---|---|
| Hero HUD button | A single click selects the Hero, or [whoever answers for him](#hidden-carried-split-and-dead-heroes). A second click on the same Hero within the 500 ms double-click window centers the camera. While an entity-target command is active, clicking the Hero sends it to that command's target validation callback instead of cancelling targeting or changing selection. |
| Default F1-F5 (`herokey 0` to `4`) | A single press selects the corresponding controlled Hero. A second press on the same Hero within the same 500 ms double-activation window centers the camera. |
| Idle-worker HUD button | Select and center the first eligible idle worker; repeating within 1000 ms cycles to the next idle worker in roster order and wraps around. Holding Shift toggles that worker in the selection while centering on it. |
| Default F8 (`Shift+F8`) | Shares the exact same 1000 ms cycle cursor, camera centering, and Shift toggle behavior as the idle-worker HUD button. |

The default bindings are declared in `games/warcraft-3/share/config.cfg`; user config overrides can bind any supported key to the same server command strings. The classic backtick/tilde idle-worker shortcut is not bound because Open Work Work currently reserves backtick for its developer console.

The same config path now owns the upper system-button defaults too: F9 opens
Quests, F10 routes to Menu, F11 routes to Allies, and F12 opens the single-player
Message Log. Those keys are not special-cased in `cl_input_w3.c`; they are normal
configurable bindings, consistent with F1-F8. Menu/Allies screen implementation
is separate from this shortcut subsystem.

## Hero Roster

`G_UnitShowsHeroShortcut()` in `games/warcraft-3/game/player/g_shortcuts.c` accepts a unit when it:

- is an in-use `SVF_MONSTER`;
- is the viewing player's own, or an ally's who gave him advanced shared control (`G_CanViewTeamResources()`);
- has Hero attributes according to `G_UnitIsHero()`;
- is neither a training-queue entity nor an illusion;
- does not have `UnitUI.hideHeroBar` set.

`G_HeroShortcutRoster()` gives these Heroes their places. The HUD and F1-F7 both read it. Measured 2026-12-19 in
1.29.2 ([#3046](https://github.com/saschb2b/open-work-work/issues/3046),
[#3047](https://github.com/saschb2b/open-work-work/issues/3047)) with `tools/parity/probes/input-hero-buttons.j`,
`input-hero-shared.j` and `input-hero-given.j`:

- **Seven places.** The eighth of ten Heroes had no button. When one ahead of him was removed or given away, the row
  closed up and he took the last place. Every Hero had a button here, down into the minimap.
- **Own Heroes first, allied ones behind three reserved places.** With two own Heroes, the first allied button stood
  in the fourth place and the third stayed empty. Without own ones the first three were empty. The Heroes of several allies were sorted together by creation.
  A fourth own Hero pushed them down, and whoever fell off the seventh place had no button. Basic shared control gave
  none. Advanced control granted on top of basic showed them only at the next change of the row in 1.29.2, at once
  here. That stays so on purpose: the delay looks like a missing refresh and helps nobody (owner's decision of
  2026-12-24, [#3149](https://github.com/saschb2b/open-work-work/issues/3149)).
- **`SetReservedLocalHeroButtons(n)` sets how many places are reserved.** With 0 or 1 the allied Heroes followed the two
  own ones directly, with 5 they began in the sixth place. It was a stub here. A `GetLocalPlayer()` block sets it for
  one player, as any local native. The count is saved with the player (save version 300).
- **F1-F5 select the Hero in that place**, and the key of an empty place does nothing. F6 is the quick save and F7
  selects nobody, here too. F5 of a player without a fifth Hero still [resets the zoom](camera-zoom.md#player-controls)
  here, which was all it did (owner's decision of 2026-12-24,
  [#3146](https://github.com/saschb2b/open-work-work/issues/3146)).

Hero slots follow the order the Heroes came into play, top first. Measured 2026-12-13 in 1.29.2
([#797](https://github.com/saschb2b/open-work-work/issues/797)): a script created Paladin copies H002, H000, H003,
H001, H004, a stock Paladin and H004 again, then set H003 to level 3, and the buttons stacked in exactly that order;
level, type and rawcode do not move a Hero, and the multiselect panel's order (priority, level, rawcode) is not the
buttons'. A revived Hero comes back in his old place.

### A Hero Who Changes Hands

The rule is in the program ([#3147](https://github.com/saschb2b/open-work-work/issues/3147)), and it gives all
seventeen places measured with `input-hero-given.j` and `input-hero-shared.j`:

- **Every player's Heroes are numbered as they are made** (`0xb3f1f9`), and the count goes on after they are gone. A
  Hero keeps his number with a new owner. Only a dead one gets a new number there (`0xb3f760`, not measured).
- **Each machine has one list of all Heroes**, its player's own on top, whoever the others belong to and whether or not
  they have a button (`0x638580`). A Hero is put above the first of his kind with a higher number, else behind them.
- **A Hero who changes hands stays where he is if that still fits** (`0x657640`). The first of the others stands right
  below the own ones, so he becomes the last of those. Any other is taken out and put in by his number.

| Gift in the scene | His number | The new owner's numbers | Place |
|---|---|---|---|
| given s3 | 2 | 1, 2, 3 | 3rd of 4 |
| given s7 | 4 | 4, 5, 6 | 2nd of 4 |
| given s11, s15 | 6, 8 | 7 to 9, 10 to 12 | 1st of 4 |
| shared s10 | 2 | 1 to 4 | 3rd of 5 |
| shared s25 | 4 | 5, 6, 7 and 3 | 1st of 5 |
| the other eleven | | no other player's Hero before him | last |

`G_HeroShortcutJoins` numbers a Hero when he is made, or when he comes out of the altar, because 1.29.2 makes him then.
`G_HeroShortcutChangesHands` places one who is given away. Both are in `player/g_shortcuts.c`; the numbers are in
`unitState_t.hero_row` and `level.heroes_made` and are saved. Every given Hero went to the end here.

**Not done:** the allied Heroes stand in the order they came into play. 1.29.2 puts one whom the player himself gave
away higher up among them, by how many Heroes each owner has had since. A loaded game keeps the row as it was, while
1.29.2 builds its list anew by number.

### Hidden, Carried, Split And Dead Heroes

Measured in the same scenes. Tests: `wc3_hero_button_roster.*`.

| The Hero | His button in 1.29.2 | Click or F-key | Double click |
|---|---|---|---|
| hidden with `ShowUnit(false)` | stays, with number and bars | nothing | nothing |
| in a transport | stays, with number and bars | selects the transport | centers on the transport |
| split by Storm, Earth, and Fire | stays, with number and bars | selects the living elementals | centers on the first living one in the ability's list |
| dead, also hidden and dead | the grey icon alone: no number, bars or border | nothing | nothing |
| trapped in a Soul Gem (`input-hero-soul.j`) | stays, with number and bars | nothing | not measured, nothing here |

The button of a hidden, split or trapped Hero disappeared here, one in a transport did nothing, and a dead Hero's kept number,
bars and a camera jump. `shortcut_hero_units()` decides who answers.

The button art uses `UnitProfile.art`, the same unit icon source used by train/revive presentation. This keeps the shortcut race/unit-specific without introducing a hard-coded asset path.

**An icon named `.tga` draws the `.blp` of the same name**, in 1.29.2 as here (the renderer's `.tga` retry,
`UI_TextureAssetExists`). Measured 2026-12-13 ([#651](https://github.com/saschb2b/open-work-work/issues/651)) with
four Paladin copies whose Art - Icon was the stock `BTNDruidOfTheClaw` and an imported `.blp`, each named once
`.tga` and once `.blp`: retail drew all four icons, none of them the missing-texture one, on the Hero buttons and on
an Altar's train buttons, and so does Open Work Work. Tree Tag 6.94's `EC29` ("Protector of Nature", Art - Icon
`ReplaceableTextures\CommandButtons\BTNDruidOfTheClaw.tga`) spawned here shows the Druid of the Claw icon. The same
probe found the Hero buttons stacked in the opposite order to retail's
([#797](https://github.com/saschb2b/open-work-work/issues/797)).

**Invisible units keep their place.** Measured 2026-12-19 in 1.29.2 with `tools/parity/probes/invisible-shortcuts.j`
([#2990](https://github.com/saschb2b/open-work-work/issues/2990)): a Blademaster under Wind Walk and a Paladin under
Invisibility kept their buttons, and an idle Peasant under Invisibility stayed in the idle-worker count. A Peasant
hidden with `ShowUnit(false)` left the count. A Hero hidden that way kept
[his button](#hidden-carried-split-and-dead-heroes).

## Idle Worker Definition

`G_UnitIsIdleWorker()` deliberately uses gameplay state instead of animation alone. A unit is an idle worker only when it:

- is alive, not hidden with `ShowUnit(false)`, in use, and a monster unit (an invisible worker counts);
- is not a building or training-queue entity;
- is classified Worker (`peon` in UnitBalance's `type`, `UNIT_TYPE_PEON`; `G_UnitIsWorker`), whatever it can build
  or harvest. 1.29.2 lists Hero Line Wars 9.3's Wisp (classification kept, abilities and build list cleared by the
  map) and a Footman a probe map classified Worker, and leaves out Wintermaul DV 4's builder (build list,
  classification cleared), the probe's Peasant with its classification cleared and a stock Ghoul (Harvest only). A
  build list or `Ahar` made a worker before. Probe: BootyBay with a `war3map.w3u` setting hpea `utyp ""` and hfoo
  `utyp "peon"`, and a script that creates the Peasant, the Ghoul and the Footman for Player 1 in turn.
  Test: `wc3_idle_worker_classification.*`;
- is not inside a Gold Mine;
- is not holding position;
- is in a plain `stand` move with no active ability.

This excludes workers that are harvesting, waiting for a mine slot, returning resources, repairing, constructing, moving, attacking, or holding position even if one of those states happens to render a stand-like animation.

`G_UnitShowsIdleWorkerShortcut()` then adds the same per-player `G_UnitCanControl()` authority check used elsewhere in Warcraft selection/order code.

The idle-worker button's art is the viewer's race skin `IdlePeon` (`UI_ThemeImagePath`: `war3skins.txt` Human
`BTNPeasant`, Orc and `[Default]` `BTNPeon`, Night Elf `BTNWisp`, Undead `BTNAcolyte`; a map's `war3mapSkin.txt`
`IdlePeon` wins when its texture exists), not the idle unit's icon. 1.29.2 shows Footman Wars X's Wisp-based builder
to a Human player as the Peasant. Test: `wc3_idle_worker_icon.*`.

## Event-Driven Invalidations

The subsystem does **not** scan all entities each rendered/server frame.

Each connected player owns an invalidation flag and a runtime-only cached Hero roster. Each cached entry records the Hero's entity ID, spawn identity and last transmitted compressed vitals. The cache is cleared on disconnect and discarded on load.

Relevant gameplay transitions mark `dirty`:

- relevant Hero/worker spawn/free;
- owned Hero skill-point changes, so the shortcut badge updates immediately;
- real damage to an owned Hero that has a shortcut, once per damage event, so the refreshed alert deadline reaches the client;
- owner transfer;
- alliance/control changes;
- `Ahar` ability add/remove for harvest-only/custom workers;
- worker movement-state transitions where idle status changes;
- worker death;
- Hold Position;
- training completion;
- worker visibility/cargo transitions that change idle eligibility;
- `ShowUnit` visibility transitions, for the idle-worker count;
- `SetReservedLocalHeroButtons`.

The generic free path calls the invalidation hook, but the hook rejects non-monsters and ordinary non-Hero/non-worker units before touching the player's server-side dirty state. Projectiles, spell effects, destructables, and routine combat-unit destruction therefore do not cause shortcut-roster rescans.

`G_UpdateClientUnitShortcuts()` checks connected clients each server tick. It scans all entities and serializes `LAYER_UNIT_SHORTCUTS` only for a dirty client; otherwise it validates and examines only that client's cached Hero roster and unicasts compressed vitals only when values change. This avoids an additional per-frame **world-entity scan** on handheld targets such as the RG40XX-H.

Shortcut activations may perform bounded entity scans because those happen only in response to user input. Hero HUD clicks and F1-F7 then enter the same-Hero 500 ms activation tracker, so input source does not change single-vs-double activation semantics:

- F1-F7 finds the requested Hero slot using the same ordering as the visible Hero-button roster;
- F8 and the idle-worker HUD button share one per-view 1000 ms cycle window (`WC3_IDLE_WORKER_CYCLE_MS`, measured in 1.29.2, [#2762](https://github.com/saschb2b/open-work-work/issues/2762)). Repeating either input within `< 1000 ms` advances from the previously activated worker in roster order (skipping busy/hidden workers and wrapping around); waiting `>= 1000 ms` resets to the first eligible worker. Selecting another unit mid-cycle does not reset the cursor within the 1000 ms window. Holding Shift (HUD Shift-click or `Shift+F8`) follows the same cycle and camera centering while toggling the chosen worker in the selection. The server verifies eligibility at activation so a stale HUD button hint cannot select an ineligible worker.

A dirty HUD rebuild makes one entity pass for the Hero buttons' seven places and one that counts the idle workers and
finds the first eligible one.

### Idle Worker Cycling Measured in 1.29.2

Measured on Lost Temple with `tools/parity/probes/input-probe.py --side retail` using 2–4 idle Peasants (`W1`–`W4`) at distinct positions plus a Footman (`F`):

- **Cycle window (`< 1000 ms` vs `>= 1000 ms`):** `F8` and HUD idle-worker clicks `(30, 526)` at `1024×768` both cycle `W1 -> W2 -> W3 -> W4 -> W1` when spaced `0.25 s`–`0.98 s` apart (including rapid double-click speed and alternating HUD clicks with `F8`). At `>= 1.00 s` (`1.00 s`, `1.02 s`, `1.13 s`, `1.20 s`, `1.60 s`) both inputs reset to the first eligible worker (`W1`). This explains why [#2006](https://github.com/saschb2b/open-work-work/issues/2006)'s `input-groups.txt` (`wait 1.2`) stayed on `W1` while normal repeated clicking/pressing cycles through every idle worker.
- **Eligibility and order:** Workers cycle in stable roster order independent of world coordinates. When `W1` patrols or `W2` is hidden, they are skipped; stopping them restores them in their original order (`W1, W2, W3`), and newly created workers join the cycle.
- **Selection states:** Starting with `W2` or all workers already selected still starts a fresh cycle at `W1` alone (and re-centers `W1` when already selected after `>= 1.0 s`). Selecting another unit (`F`) mid-cycle does not reset the cursor while `< 1000 ms` remains since the last idle-worker activation.
- **Shift modifier:** `Shift+click` on the HUD button and `Shift+F8` share the same 1000 ms cycle and camera centering, adding each cycled worker to the selection and toggling it off when revisited on wrap-around. Tests: `wc3_idle_worker_cycle.*`, `wc3_idle_worker_first.*`.

## Selection Synchronization

Normal world clicks update both server selection and the client's `cl.selection` cache directly. A server-authored layout button does not have that local side effect, so shortcut selection uses the dedicated `svc_set_selection` protocol event.

Flow:

```text
HUD/F-key command
    -> server validates target/control
    -> server replaces authoritative selection
    -> server refreshes portrait/commands
    -> svc_set_selection(count, entity numbers)
    -> client replaces cl.selection
```

This prevents a shortcut from visually selecting one unit on the server while subsequent Smart orders or control-group assignment still use an older client-side selection.

No `entityState_t` or `playerState_t` network fields are added.

## HUD Placement

`games/warcraft-3/game/hud/hud_shortcuts.c` owns the shortcut frame geometry.

- Hero buttons start at the top-left edge of the rendered world immediately below the upper menu and stack vertically.
- The idle-worker button and the Hero buttons are as large as a command button and start `WC3_HUD_SHORTCUT_X` from the left edge ([measured](command-card-layout.md#size-and-place-of-the-buttons)). The idle worker's stands wholly above the console's top edge. It used to be `0.04` square at y `0.4165` and overlapped the console art. On widescreen the horizontal offset is measured from the physical left edge rather than from the centered 4:3 HUD safe area.
- The idle-worker tooltip is `GlobalStrings.fdf`'s `IDLE_PEON` over `IDLE_PEON_DESC` ("Idle Workers (F8)" / "One or
  more workers aren't earning their keep."), which a map's `war3mapSkin.txt` `[FrameDef]` may rename (Castle Fight:
  "Your Builder (F8)" / "Jump to your Builder"). It was a fixed "Select Idle Worker"
  (`wc3_idle_worker_tooltip.idle_worker_button_reads_idle_peon_strings`).
- The idle-worker count and a Hero's unspent skill points stand in the [count box](#count-box) of the command card's buttons. At zero points the box is hidden.
- Each Hero icon has a health bar coloured by its life fraction (red at 0%, yellow at 50%, green at 100%), followed by a dark blue mana bar when the Hero has a mana pool. A dead Hero has neither. In 1.29.2 both are `0.038` wide and `0.003` high, at `0.0655` and `0.070` for the first Hero, with `0.001` of black on every side.
- During an active unit-target command, a Hero icon can be clicked as a target even when that Hero is not in the current selection. The server validates it through the active game target callback; rejected targets leave targeting active. A target click does not count toward Hero select/double-click camera activation.
- Real damage to an owned Hero refreshes a transient red pulse on that Hero shortcut. The server rebuilds the shortcut once with an absolute expiry timestamp; the client animates the tint locally until expiry, so there is no per-frame shortcut serialization.

The shortcut layer emits an invisible `FT_SIMPLEFRAME` root with `UIFLAG_EXTEND_WIDESCREEN_X`. Hero buttons and their passive bars, the idle-worker button, and its count are parented to that root. The slot stride of `0.050` leaves room for both bars. On a wider display the root expands to the full UI canvas, putting the shortcuts against the physical left edge while ConsoleUI remains centered in its 4:3 safe area.

Both buttons use `FT_COMMANDBUTTON`, so they share the existing server-authored click/tooltip path rather than adding client-specific gameplay widgets.

### Count Box

The count box is the skin's `CommandButtonNumberOverlay` (`human-button-lvls-overlay.blp`, a 32-texel gold frame with
a dark inside) as an `FT_TEXTURE` with `UIFLAG_TEXTURE_OVERLAY`, and its digit an `FT_TEXT` with
`UIFLAG_TEXT_OVERLAY` (`UI_WriteCountBox`, `hud_commands.c`), so the client paints icon, box, digit in that order
(`SCR_LayoutDrawOverlay` paints plain textures first, then buttons and strings, then overlay textures, then overlay
captions). Until #652 the box was a plain texture, painted under the icon, and only the bare digit showed. Set those
flags with `|=` after the initializer: `flagsvalue` shares its low bits with `flags.type`, so `.flagsvalue = ...` in a
designated initializer clears the frame type and the frame draws nothing.

Every button has the same box: a Hero's unspent points, the idle workers, a shop's stock, an item's charges, Hero
Skills' points and a learn button's level. 1.29.2 draws it with gold lines 14 x 13
pixels apart at 1024x768, which makes the 32-texel art `0.016` square, flush with the icon's bottom-right corner, its
digit of size 9 centred and grey at 0 (#2941, [how a ware looks](shop-looks.md#how-a-ware-looks)). Charges and levels used
to be bare digits, and the boxes of the stock and of the idle workers were `0.0135`.

Measured in 1.29.2: a probe map gave player 1 a level 3 Paladin that had learned three skills (0 points) and a level
4 Archmage that had learned one (3 points), read with `GetHeroLevel` and `GetHeroSkillPoints`. The Archmage's button
shows "3" in the box, the Paladin's no box: the count is the unspent skill points, as `hero.skillpoints` is here.

The retail Paladin's animated border in `input-hud.j` follows that same value. With the Paladin selected, spending
his last point removes the border and the box. Giving him a point back while the Town Hall is selected restores
both. Use the viewer skin's `HeroBarPointModel` as a passive sprite behind the icon. Its `Cast` sequence loops,
with positive model coordinates starting at the portrait's bottom-left. The same point changes already invalidate
the shortcut layout, so the sprite needs no selection or animation updates from the game.

### Shared Health Bar Colouring

The Hero shortcut fills, world-hover health bars and multi-unit status-panel health bars all use the same smooth health fraction tint: 0% red, 25% orange, 50% yellow, 75% yellow-green, 100% green. The client derives the tint from the same current fraction used to clip the fill. WC3 authoring marks hover and Hero bars with `UIFLAG_HEALTH_GRADIENT`; multiselect HP fills use the shared helper directly. Mana, cargo and unrelated status bars retain their existing colours. The black backings remain independent of this fill tint. A player can have the bars over units, and only those, [coloured by whose unit it is](health-bar-colors.md) instead.

### Live Hero Health And Mana Bars

The HUD vital opcode requires network protocol 24. Protocol 23 peers must be
rejected during connection setup: their message dispatcher cannot skip the new
opcode and would abandon the remainder of a datagram. Native save version 143
and browser save version 3 are separate contracts; prior saves are rejected,
and the runtime vital cache is discarded and rebuilt after loading.

`wc3_shortcuts.vital_authorization_matrix_preserves_world_fog` checks enemy,
passive-only, control-without-passive, basic shared control, advanced shared
control, and revoked-control recipients. It checks both cached-roster sends and
`globals.CanSeeEntity`: granting HUD vitals must leave hidden world entities
excluded. Authorization follows the buttons: passive from the viewer's side,
advanced control from the owner's grant (`level.alliances[owner][viewer]`).

`hud_shortcuts.c` emits *both* passive `FT_SIMPLESTATUSBAR` frames for each living Hero. Art uses the multiselect status panel's `SimpleHpBarConsole` and `SimpleManaBarConsole`. Health uses the shared continuous red-to-yellow-to-green gradient. A pure-blue mana tint on the skin's fill texture gives the dark body and bright top edge seen in retail. The client hides mana fills for Heroes without a mana pool, including when max mana changes to zero, without resending the layout. The native-frame geometry uses normalized UI coordinates in the game module.

The generic renderer in `client/cl_scrn.c` interprets `UIFLAG_ENTITY_STATUSBAR` as a binding: `uiFrame_t.value` is the integral entity number and `uiFrame_t.stat` is `ENT_HEALTH` or `ENT_MANA`. `svc_ui_entity_stats` supplies only `(entity number, compressed HP, compressed mana, has_mana)` to the recipient's HUD cache, not the unit's world position. The client clips the statusbar image/UV by the live normalized fraction. Invalid bindings or missing cache entries are not drawn. This does not change the ordinary statusbar/playerstate/context bindings.

**Fog and control:** a shared-control Hero can be present in the recipient's shortcut roster despite missing from their world snapshots (shared control does not grant shared vision). The server therefore sends small recipient-filtered HUD vital updates independently of world-entity snapshot admission; it never forces that Hero into `sv_ents.c` or reveals fog. The game caches the roster during each existing dirty-layer rebuild, validates entity incarnation and control rights, and checks only those Hero entries at each subsequent simulation tick. Changed compressed vitals/pool-presence bytes are sent first; because these recipient unicasts ride the unreliable channel message, a bounded roster sweep resends unchanged values every 10 simulation frames so a lost update converges without another health change. The sweep sends at most 32 entries (163 payload bytes) per band and wraps through larger rosters. Each rebuilt roster emits a clear-and-full update, and connection termination and load/reconnect clear the runtime cache and sweep cursor. The save version is incremented because `gameClient_t`'s in-memory layout changed, even though the runtime cache and sweep fields are excluded from serialization.

## Lifecycle And Visibility

`LAYER_UNIT_SHORTCUTS` is a normal gameplay layer. Existing interface/cinematic `uiflags` behavior therefore hides it with the rest of the normal interface; no special cinematic client code is required.

Shared-control changes invalidate all shortcut layers because they decide about the buttons and idle workers of another player's units. Owner changes invalidate both the old and new control relationships.

## Hero Damage Alert

`T_Damage()` calls the shortcut alert hook only after invulnerability and Mana Shield processing have left positive damage. Destructables and ordinary non-Hero units are ignored. The alert belongs to the Hero's owning player rather than every ally with shared control; shared-control Hero shortcuts keep their normal selection behavior without receiving the owner's combat warning.

The server stores only a transient deadline on the Hero edict and marks the owner's shortcut layer dirty. `hud_shortcuts.c` serializes `UIFLAG_ALERT_RED_PULSE` plus that absolute millisecond deadline into the Hero command button. The generic client command-button renderer uses a 500 ms triangle-wave pulse and returns automatically to the normal untinted icon when the deadline passes. The transient deadline is presentation state and is intentionally not persisted by save/load.

## Known Gaps

The first implementation intentionally does not guess at retail behavior that is not already represented by reliable Open Work Work state:

- no additional low-health flashing tied to the Hero bars (the existing real-damage red pulse remains on the portrait);
- no backtick idle-worker binding while that key owns the developer console;

These are presentation/compatibility additions and should not be implemented by reintroducing per-frame roster scans.

## Verification

Unit tests cover the idle-worker predicate, shortcut dirty invalidation, Hero bar ordering/relative positions, the visibility of mana bars with dynamically acquired pools, recipient-authorized value updates, and the client packet-to-render statusbar binding. The implementation also needs runtime visual verification after building:

1. Start a map with one Hero and several Peasants.
2. Confirm the Hero icon is below the upper menu and the worker icon/count is above the minimap.
3. Click the Hero icon once from another selection; only selection should move to that Hero. Double-click the Hero icon; the second click should center the camera. A later isolated click must not center it. Arm a unit-target healing or positive-buff ability and click a top-left Hero icon, including one outside the current selection; confirm the ability targets that Hero and rejected targets leave targeting active.
4. With multiple Heroes, confirm the persistent Hero icons appear in the order the Heroes were made or trained; F1-F7 must address that same order.
5. Press F1 once from another selection; only selection should change. Press F1 again within 500 ms to center. After waiting longer than 500 ms, another isolated F1 press must not move the camera even though the Hero is already selected.
6. Leave three Peasants idle; confirm count `3`.
7. Repeatedly click the worker button or press F8 within 1 second; verify selection and camera cycle through all three idle Peasants and wrap back to the first. Wait at least 1 second and activate again to confirm it resets to the first eligible Peasant. Send the first Peasant on patrol or hide it and verify the next eligible worker is chosen. Hold Shift while clicking or pressing F8 to verify workers toggle in the selection while centering on each.
8. Order one Peasant to harvest and confirm the count drops without periodic polling.
9. Stop that Peasant and confirm the count rises after its transition to plain stand.
10. Kill/free/transfer a worker and confirm the count/roster changes.
11. Give a Hero one or more unspent skill points and confirm the number appears in the lower-right of its shortcut; spend the final point and confirm the number disappears.
12. Damage the owned Hero and confirm its shortcut pulses red for several flashes without affecting the portrait art or selection behavior. Repeated damage should refresh the warning window.
13. Hide a Hero with `ShowUnit(hero, false)` and confirm its shortcut stays with its bars and that a click does nothing.
14. Kill a Hero and confirm a grey icon without number and bars; revive it and confirm the shortcut is back in its place.
15. Damage/heal a Hero and spend/regenerate mana while it is not selected; confirm the green/cyan bars update directly underneath its top-left icon without requiring a selection or shortcut rebuild.
16. Confirm multiple Hero bars do not overlap adjacent icons at both 4:3 and widescreen resolutions; verify a Hero without mana shows only the green bar.

The dedicated headless regressions include `wc3_shortcuts.hero_button_targets_visible_hero_during_entity_targeting`, `wc3_shortcuts.hero_buttons_follow_creation_not_multiselect_order`, `wc3_hero_button_order.*`, `wc3_hero_button_roster.*`, `wc3_shortcuts.hud_buttons_share_full_canvas_left_root`, `wc3_shortcuts.controlled_hero_vitals_are_delta_sent_without_vision_and_follow_mana_pool`, `client_layout.hero_statusbars_decode_out_of_view_vitals_and_mana_pool_changes`, and `client_layout.hero_statusbars_clear_roster_on_reuse_and_ignore_malformed_packets`. Static checks cannot verify framebuffer pixels, real network behaviour or ROC/TFT art availability; verify the bars in both game variants at 4:3 and widescreen after building.

## See Also

- [Unit Selection And Control](selection-and-control.md)
- [Economy And Unit Presentation](economy-and-unit-presentation.md)
- [Hero Revival](hero-revival.md)
- [Custom Keyboard Shortcuts](custom-keys.md): the command card's hotkeys and positions from the player's `CustomKeys.txt`
- [UI System](../../architecture/ui-system.md)
- [Quest And Message Log UI](quest-and-message-log-ui.md)
