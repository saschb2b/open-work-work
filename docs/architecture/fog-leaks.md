# Fog leaks: what reaches a player beyond its snapshot

Retail Warcraft III is lockstep: every machine holds the whole game, so a maphack reads it. Open Work Work's server
holds the game and sends each client a snapshot culled by that player's fog (`G_SnapshotCanSeeEntity`,
[fog and cinematics](../games/warcraft-3/fog-and-cinematics.md)). That denies a maphack only if no other channel
carries what the fog hides. This page is the audit of every server-to-client channel for a **player** client (not an
observer, a referee or the replay recorder), from issue #2138, done 2026-12-14 by reading the code.

A channel is a leak when a client receives bytes about a unit, a player or an event its player cannot see, whether or
not the client draws them: a modified client reads the wire.

## Leaks

Severity: **high** gives live positions of hidden units; **medium** gives hidden state or tech; **low** gives
little, rarely or once.

| Channel | What leaks | Severity | Fix or decision |
|---|---|---|---|
| Snapshot: special effects | An effect's edict kept G_Spawn's player 0, and the ownership shortcut of `G_FowPlayerCanSeeEntity` sent Player 0, and every player Player 0 shares vision with, every effect on the map (spell art in fog, buff art on enemies in fog). Art attached to an invisible unit in a seen cell marked the unit | high | Fixed: `UNIT_FLAG_SPECIAL_EFFECT` and `G_EffectInSnapshot` (`world/g_effect_sight.c`): attached art is seen with its unit, ground art where its cell is seen; `wc3_fog_effect_leak.*` |
| Snapshot: known buildings | A building once seen was sent as it was, wherever it was: finished, upgraded, given away, damaged or dead in fog | medium | Fixed (#3249): the player is sent [what it last saw](../games/warcraft-3/last-seen-buildings.md) (`game_export.RecallEntity`), without the art, beams and tint of now; `wc3_last_seen.*` |
| Command `signal` + `select <entnum>` | Pings the exact position of any entity to the sender and allies; only `inuse` was checked (`world/g_minimap.c`) | high | Fixed (#2199): `select` pings only what the sender may hover; `wc3_signal_ping_fog.*` |
| Rally on an entity | No visibility check when set; the owner-only flag is `RF_NO_FOGOFWAR` and linked to the target, so it follows the target through fog and invisibility (`skills/s_rally.c`) | high | Fixed (#2200): an entity rally's flag is sent while its owner sees the target (`G_SnapshotCanSeeEntity`), and the Rally button takes only what the player may hover; `wc3_rally_fog.*` |
| Portrait camera / `camera selected` | The follow outlives the selection: `ps.vieworigin` tracks a deselected enemy through fog (`G_UpdateCameraTarget`) | high | Fixed (#2201): `CAMERA_TARGET_SELECTION` ends with the selection of a unit the player does not control; scripts keep theirs; `wc3_camera_follow_fog.*` |
| `svc_sound` | Every sound without `CHAN_OWNER` goes to every client with its entity number or position: deaths, combat impacts (weapon x armor), lumber, every ability's effect one-shot, unscoped JASS `StartSound` (`SV_StartSoundPolicy`) | high | Fixed (#2203): a world sound goes to a client while its entity is in the client's snapshot or its point is seen (`SV_ClientHearsSound`, `game_export.CanSeePoint`); 2D sounds go to all; `server_sound_fog.*` |
| `TE_TEXT_TAG` | Multicast with a visible-players mask only the client applies: Gold Mine Workers counts per mine, per-player script tags (`G_SendTextTag`) | medium | Fixed (#2202): a tag not every connected player draws is unicast, the tag to those it shows for and its removal to the rest; `wc3_texttag_audience.*` |
| Game datagram: lightning | Every beam with both ends to every client, re-aimed each frame (`G_WriteClientDatagram`) | medium | Fixed (#2204): a beam goes to a client that sees one of its ends (`G_LightningInDatagram`); whether 1.29.2 draws a beam with one end in fog is not measured, so that case is unchanged; `wc3_lightning_fog.*` |
| Game datagram: blight | The global blight grid to every client (`g_blight.c`) | medium | Kept (#2205): 1.29.2 draws new Blight at once on ground in fog and on ground never seen, and takes it off there at once too, so every player sees this in the game ([blight](../games/warcraft-3/blight.md#client-presentation)) |
| `svc_configstring` | First-use registration is broadcast: a queued enemy unit type's model, icons, sound rows, hero proper names; and the order of a start's names said which race a random opponent had got | medium | Fixed (#2207): all that a map can bring is named while it loads, in an order that does not depend on the players ([named media](named-media.md)); `wc3_map_media.*`, `wc3_hover_label.a_first_sight_names_nothing`. A name that a script puts together still comes with its first use. `CS_MINIMAP` is set once at map load (`G_PublishMinimapIndicator`); `wc3_minimap_indicator_once.*` |
| Commands with a forged entity number | A point-target spell aims at a hidden entity's position; `smart`/`move`/`patrol` follow a hidden unit and flash its ring | medium | Fixed (#2208): `select` and `smart` take an entity only while it is in the player's snapshot (`G_ClickTarget`, `player/g_click_target.c`); a right-click on one that is not is a right-click on the ground at the click's point; `wc3_forged_target_fog.*` |
| `svc_save_offer` | A multiplayer save is the whole world: the host's goes to every machine, a guest's to that guest | medium | Kept by default: 1.29.2 writes the host's save on every machine (measured). Opt-in (#2209): the host's Advanced Options checkbox Host Keeps Saves lets only the host save and sends no copy ([host keeps saves](../games/warcraft-3/multiplayer-save-load.md#host-keeps-saves)); `wc3_host_saves.*` |
| `GAME_STORAGE_HOST_COPY` | Two guests hold a copy of the whole running game, so that one can go on with it when the host is lost ([host transfer](host-migration.md)) | medium | Accepted with the feature (owner, 2026-12-24): the copy stays packed in the program's memory, the option's note says that it shows the whole map, and Host Keeps Saves or the option itself turns it off. The host of a LAN game always had the whole map; `server_handover.*` |
| `TE_TERRAIN_DEFORM` | Multicast with its origin: each Earthquake gave away its cast point | low | Fixed (#2206): an Earthquake's pulse goes to who sees its middle (`MULTICAST_PVS`). A script's deformation goes to all, as 1.29.2 shows one in fog and on ground never seen ([who sees one](../games/warcraft-3/terrain-deformation.md#who-sees-one-and-what-ends-it)); `server_sound_fog.*`, `server_replay_computer.*`, `wc3_spell.earthquake_emits_*` |
| Observer delay | Configstrings and save offers bypass the delay line; a late observer that is a referee may save | low | Fixed (#2210): configstrings set during the game come out of the delay line with their frame (`SV_DelayConfigStrings`), and a delayed observer, a referee too, is offered no multiplayer save; `server_observer_delay_leaks.*` |
| `svc_spawnbaseline` | Every preplaced unit's map-start origin, model and owner at signon and on rejoin | low | Fixed (#2211): only static scenery, which each client draws from the map's files, keeps a baseline (`SV_CreateBaseline`); units and items come in their first snapshot against a null state; `server_signon_baselines.*`. The [start data](start-data.md) another machine fetches holds the same baselines and strings as the pages of the host's own client |
| Info panel of a visible enemy | Buffs, upgrade and caster ranks, a Hero's level, attributes and items | low | Kept (#2212): 1.29.2 shows each of them, and no experience ([what everyone may read](../games/warcraft-3/ally-panel.md#what-everyone-may-read)). Passengers and occupancy are hidden from who may not command the holder, as in 1.29.2 ([the panel of a hold](../games/warcraft-3/hold-panel.md#who-sees-it)) |
| `sv_cheats 1` | Any client may run `fog off` | — | Kept: the host's explicit choice (default 0) |
| Bounty coin and text | Shown to the killer for a kill in fog | low | Kept: recipient-only, as the bounty text; not measured |
| Selection pruning | One snapshot may carry the HP and mana of a unit that just left sight | low | Kept: one tick, the snapshot's own latency |

## Filtered

| Channel | Why it is safe |
|---|---|
| Entity snapshot | `CanSeeEntity` per player: fog, invisibility, explored buildings, dark-mask scenery; `RecallEntity` gives a building in fog as it was last seen; `CustomizeEntity` clears hover names, health and cargo for units not hoverable |
| Selection, box, double-click, control groups | `G_UnitCanBeSelected` asks `G_FowPlayerCanHoverEntity`; units leaving sight are deselected every frame |
| Info panel, command card, inventory, queue | Only for selected units, and command card, inventory and queue only for controlled ones |
| Player state stats, resource bar | Only the client's own player; Team Resources needs the owner's advanced-control grant |
| `svc_fogofwar` | Unicast, the recipient's own grid only |
| Game datagram: tints, weather | Tints per recipient through `G_SnapshotCanSeeEntity`; weather is map-authored and global |
| Game datagram: peers ([Ally Plans](../games/warcraft-3/ally-plans.md)) | Only of players who are allied with the recipient both ways, share their sight with it and have not opted out. A selected entity goes through `G_SnapshotCanSeeEntity` of the viewer; pointers and structures to be placed are the ally's own and name no entity. A structure in hand stands on the one it is built on (a gold mine) only if its builder and the viewer both see that one; `wc3_ally_plans.*` |
| Floating text | Miss, critical and deny to players who see the unit (`G_UnitTextViewers`); income and bounty per recipient |
| `svc_ground_image` ([script images](../games/warcraft-3/script-images.md#in-open-work-work)) | Unicast to those the script shows the picture to; the fog does not hide one in 1.29.2 either; `wc3_script_images.a_local_player_has_an_own_one` |
| `svc_minimap_ping` | Unicast; completion pings to the owner, attack alerts to the owner and allies it asks for help |
| Chat | Per recipient: allies, observers, private |
| Replay | Written on the host; offered only at the score screen ([replays](replays.md)) |
| Rejoin | The ordinary signon and a snapshot in the player's fog |
| Observer vision | `PLAYERSTATE_OBSERVER` only from an observer slot, Observers on Defeat or a late-observer seat; `full_vision` only on the recorder's own views |

## Checking a new channel

Before adding a message, a datagram part or a configstring the client receives during a game, ask whose fog hides
its source. Send it through the snapshot (an edict `CanSeeEntity` answers), multicast it with its origin and
`MULTICAST_PVS`, which reaches the players who see that point (`SV_ClientSeesPoint`), unicast it to the players who see
the source (as `G_MiscFloatingText` does), or give the reason it may reach everyone in a row above. Every other
`multicast_t` reaches every client, whatever its origin. A new model, picture, sound or name that code brings goes into
[the names of the map's start](named-media.md#what-is-named) if no table and no script holds it.
