# Ability Effect Sounds

An ability's, buff's or effect object's `Effectsound` and `Effectsoundlooped` ("Effect Sound" and "Effect Sound
(Looping)", object fields `aefs`/`aefl`) name a row of `UI\SoundInfo\AbilitySounds.slk`. This page says where Open
Work Work plays them. Art is in [Ability And Item Effects](ability-and-item-effects.md); sounds that a model carries
as `SND` events are in [MDX event objects](mdx-event-objects.md).

## Lookup

The ability sound lookup in `games/warcraft-3/game/audio/g_sound.c` resolves a rawcode's field in this order:

1. the rawcode's section (`FindConfigValue`: map object text, then `Units\*AbilityFunc.txt`);
2. the section of its `AbilityData` `code`, when that differs;
3. the `AbilityBuffData` row of that rawcode (buffs and effect objects such as `XHbz`), then that row's `code`.

For playback, an empty value, `-` or `_` names nothing. `G_AbilityEffectSoundIndex` registers the `AbilitySounds.slk` row (its
`FileNames`, `DirectoryBase` and `Volume`, out of 127); `G_PlayAbilityEffectSound` plays the one-shot at a point.

`GetAbilitySoundById` returns the field's label for `SOUND_TYPE_EFFECT` or `SOUND_TYPE_EFFECT_LOOPED`. In retail
1.29.2, Stampede returned `StampedeCast` and `StampedeLoop`, and the Banish buff returned `BanishLoop` for its loop.
A map-authored label still came back when no sound table row had that name. Overriding one field left the other
field inherited. An explicit empty string came back empty, while an absent field or unknown rawcode returned null.
The native shares the field lookup without registering a sound.

The string forms find no ability in 1.29.2 and neither do ours (#2017). `GetAbilitySound` and `GetAbilityEffect` answer
null, `AddSpellEffect`, `AddSpellEffectLoc` and `AddSpellEffectTarget` make no effect (a null handle), and `AbilityId`
answers 0. This held for the rawcodes `"ANst"`, `"AHhb"` and `"AHtb"`, the order `"holybolt"`, unknown text and `""`,
while the rawcode forms read the same abilities in the same run. An earlier run gave `GetAbilitySound` 2,186 strings
(AbilityData and AbilityBuffData aliases, codes and comments, ability orders) with the same result. `AbilityId2String`
answers null for all 799 stock AbilityData aliases.

`GetAbilityEffectById` reads the last entry for an index outside the art list, negative ones included, and null where
the ability has no such art: Flame Strike's special art gives `FlameStrike.mdl`, its third and last, for −2, −1, 2, 3
and 999. The lightning list follows the same rule.

Probe: `python3 tools/oww.py parity ability-art-natives`. Tests: `wc3_ability_art_natives.*`.

To list the 1.29.2 sections that name a sound:

```sh
for f in Campaign Common Human Item Neutral NightElf Orc Undead; do build/bin/mpqtool -data "$WC3DATA" cat "Units/${f}AbilityFunc.txt"; done | tr -d '\r' | awk '/^\[/{s=$0} tolower($0)~/^effectsound(looped)?=[^-_]/{print s, $0}'
```

## Where they play

| Field | Of | Plays | Code |
|---|---|---|---|
| `Effectsound` | the cast ability | once, when the cast takes effect: after its `EVENT_PLAYER_UNIT_SPELL_EFFECT` triggers, unless they cut the cast | `spell_effect_due` (`skills/s_spell.c`) calls `G_CastEffectSound` (`g_ability_sound.c`) |
| `Effectsound` | an item ability used without a cast (`A_ITEM_USE`) | once, at the unit, when a powerup is picked up or an instant item is used from the inventory and its use succeeds | `G_PickupItem`, `G_UseItemWithController` (`g_items.c`) call `G_CastEffectSound` |
| `Effectsoundlooped` | a buff | from the buff's art entity (`s.sound`) while the buff lasts, or from an effect on its holder that shows nothing when the buff has no `TargetArt`; it stops with the buff | `G_BuffHasLastingEffect`, `G_SpawnStatusEffectTarget` (`g_effects.c`) |
| `Effectsoundlooped` | natural creep sleep (`ACsp`, `Asla`) | from the sleep's overhead overlay while the creep sleeps, on the ambient bus when the row is from `AmbienceSounds.slk` (`EF_SOUND_AMBIENT`, `G_AbilityLoopSoundFlags`) | `add_creep_sleep_overlay` (`skills/s_creep_sleep.c`) |
| both | effect objects, areas, channels | where each ability's code plays them (Blizzard's waves, Rain of Fire, Earthquake, Death and Decay, Siphon Mana, Life Drain, Locust Swarm, Stampede, Wisp harvest) | the `skills/s_*.c` handlers |
| `Effectsoundlooped` | a repair ability (Renew `Aren`, Restore `Arst`) | from the worker (`s.sound`) while it works on the building; walking back into range, finishing, Stop and any other order end it | `repair_loop_sound` (`skills/s_repair.c`) |
| both | a cargo hold (`Acar`, `Abun`, `Amtc`), Gather (`Aaha`), the Haunted Gold Mine (`Abgm`) | the hold's one-shot at the transport for each unit it takes in or lets out; Gather's once at the Acolyte as it takes its place at the mine; the mine's loop from the mine while an Acolyte works it, ending when the last stops or the mine dies, and never taking or clearing the construction loop that shares the slot | `cargo_add_unit`, `cargo_drop_unit` (`skills/s_cargo.c`); `ai_acolyte_harvest_walk`, `haunted_mine_dome` from `blight_mine_think` and `S_MineOverlayRelease` (`skills/s_goldmine.c`) |

The one-shot plays at the unit target, else the point target, else the caster: where the handlers that played it
before put it (Disenchant at its point, Chain Lightning at its target). 1.29.2's place and moment for a cast are not
measured.

**Loading and mining, measured 2026-12-13** (`tools/oww.py retail MAP --audio F.wav --video F.mkv`: a Zeppelin told
to load a Footman beside it and to unload it 6 s later, then an Acolyte told to mine a Haunted Gold Mine created
beside it; music and the unit, movement, combat, fire and ambient volume groups at 0): the load and the unload each
sound once at the Zeppelin (`LoadUnload`, `Loading.wav`, 0.74 s). The Acolyte taking its place starts
`AcolyteMining.wav` once (a 4.2 s swell), and from then until the mine is removed the mine sounds
`MineDomeLoop1.wav` steadily (its 1.87 s period shows in the loudness; volume 60), while the dome's swirl shows; a
mine nobody works is silent. The sounds were told apart by length, envelope and zero crossings per second: 387 in the
capture's steady part against 384 for the dome loop and 777 for the Acolyte's swell, whose part of the capture has
729.

**Powerups, measured 2026-12-13** (`tools/oww.py retail MAP --audio F.wav`, a Paladin told to pick up Gold Coins,
Bundle of Lumber and Glyph of Ultravision four seconds apart, music and the unit, ambient and combat volume groups at
0, then the same with the UI group at 0 too; onsets from the WAV's 10 ms loudness): each pickup sounds within about
0.1 s, and the sound is the ability's: `ReceiveGold.wav` (0.59 s), `BundleOfLumber.wav` (1.35 s), `Tomes.wav` for
`AIgu`'s `PowerupSound` (1.77 s), matched by length and envelope. Muting the UI group leaves them as loud (a spell
sound, `WANT3D` in `AbilitySounds.slk`); with it on, the quiet `ItemGet` (`PickUpItem.wav`, volume 60) starts just
before. The item abilities that name a one-shot are `AIgo`, `AIlu`, `AIgu`, `AIgf`, `AIrb`, `AIrv` (powerups),
`AIpz` and `AIxk`. Whether a rune that finds no target (Rebirth with no corpse) still sounds is not measured: ours
plays only when the use succeeds.

**A handler that plays the same one-shot is not a second play.** Twelve skill files play their ability's sound
themselves, most in `A_EXECUTE`, just after the cast path played it. `G_CastEffectSound` remembers the ability, frame
and time it played; the next `G_PlayAbilityEffectSound` of that ability in the same frame and time is that sound and
plays nothing. A second cast of the same ability in the frame clears the memory first, so it plays its own.

**A buff's loop follows its art.** Applying the buff again finds the same art and keeps the loop playing;
`G_DestroyEffect` clears `s.sound` when expiry, dispel or death removes it. Banish's `BHbn` (`BanishLoop`), Liquid
Fire's `Bliq`, Cyclone's `Bcyc`, Mana Flare's `Bmfl`, Sleep's `BUsl` and the Fountain auras' `Barm`/`Boar` play
this way. Of the stock buffs only four name a loop and no `TargetArt` in their `*AbilityFunc.txt` section: Cyclone's
`Bcyc`/`Bcy2` (whose art is `AbilityBuffData.slk`'s), Tornado's `BNto` on the Tornado (`TornadoLoop`) and Aerial
Shackles' caster marker `Bmlc`; an art-less buff sounds from a model-less effect (issue #756).

**Creep sleep, measured 2026-12-13** (`tools/oww.py retail MAP --audio F.wav --video F.mkv`: a Furbolg created at
midnight with time suspended, woken by `UnitWakeUp` 12 s later; music and the unit, movement, combat and fire volume
groups at 0): it falls asleep about 3 s after it is created and snores `CreepSleepSnoreLoop` (`CreepSleepLoop1.wav`,
4.96 s, its swells 4.7 to 5 s apart) exactly while its Zzz shows; the snore stops when it wakes and starts again when
it falls back asleep 4 s later. An earlier probe with the ambient group muted too heard no snore: the row is in
`AmbienceSounds.slk` (channel 10, Looping Ambient), not `AbilitySounds.slk`, so the loop takes the player's ambient
volume. Sleep's `BUsl` names the same row and takes the ambient volume too. With a Dreadlord casting Sleep on a
paused Footman at 3 s, muting only ambient sounds from 10 to 16 s silenced the snore between two audible swells.
`GetUnitAbilityLevel` reported `BUsl` throughout. The buff art takes `G_AbilityLoopSoundFlags` just like natural sleep.
The tests in `t_creep_sleep_snore.c` (`wc3_creep_sleep_snore.*`) check that a creep snores on the ambient bus
while asleep at night and stops when it wakes.

**Aerial Shackles, measured 2026-12-13** (`tools/oww.py retail MAP --audio F.wav`: a Dragonhawk Rider shackling a
paused Wind Rider, told to Stop 10 s later; music and the unit, movement, combat, fire and ambient volume groups at
0): during the channel `GetUnitAbilityLevel(caster, 'Bmlc')` is 1 beside the victim's `Bmlt`, and
`MagicLariatLoop1.wav` (3.23 s, its period plain in the loudness) loops from about 1.5 s after the cast's one-shot
until about 1 s after Stop. So `aerial_shackles_execute` puts the `BuffID` pair's first buff on the caster for the
channel's duration with its target art enabled, and the art-less marker sounds the loop; `shackles_unmark` takes it
off when the channel ends, unless a replacing cast of the same caster still channels. Only `Bmlt` locks movement and
attacks (`S_HumanCanAttack`, `S_HumanMoveFactor`).

**Ability loops, measured 2026-12-13** (`tools/oww.py retail MAP --audio F.wav --video F.mkv`, 800x600, the camera
on each case for 5 s with 3 s of quiet between, music and the unit, movement, combat and fire volume groups at 0):

| Case | 1.29.2 | Ours |
|---|---|---|
| Dark Ranger's Life Drain (`ANdr`) on a Footman | `DrainLoop` (`LifeDrain.wav`, a 2.5 s swell) repeating while the beam shows | the channel's thinker sounds it (`siphon_mana_begin_presentation`); the issue's "silent" was wrong |
| A Wisp's Renew (`Aren`) on a Moon Well at 20% | `WispRenewLoop` while it works | the worker sounds it (#756) |
| An Acolyte's Restore (`Arst`) on a Ziggurat at 20% | `AcolyteRestoreLoop` while it works | the worker sounds it (#756) |
| A Fountain of Health (`nfoh`, `ACnr`) created in view without a patient | nothing | nothing |
| A Haunted Gold Mine (`ugol`, `Abgm`) created in view, nobody mining it | nothing | nothing |

So an idle fountain stays quiet, and a mine that nobody works keeps its `MineDomeLoop`
quiet (a second probe found it playing while an Acolyte mines; #756). Each loop's onset was matched to the probe's
log through the video, which shares the audio's clock.
Tests: `t_repair_loop_sound.c` (`wc3_repair_loop_sound.*`: Renew sounds while working and stops when the building is
whole or on Stop; Human repair, whose rows name no loop, sounds none) and `t_drain_loop_sound.c`
(`wc3_drain_loop_sound.*`).

For the measured playback rules, see [creep sleep](https://github.com/saschb2b/open-work-work/pull/1075)
and [loading, unloading and mining](https://github.com/saschb2b/open-work-work/pull/1068). The table above
lists the handlers present in this build.

## Measured in 1.29.2

The recipient probes used `tools/oww.py retail MAP --audio F.wav --video F.mkv` with music, movement, unit,
combat and fire groups muted. The camera stayed on the two units, 200 units apart.

- A Footman at 110 HP beside `nfoh`, then a Paladin at zero mana beside `nmoo`, each produced the same
  `FountainOfLifeLoop` swell while gaining the missing resource. The two sources own `ACnr` and `ANre`.
  The `ANrl` and `ANrm` sections in NeutralAbilityFunc.txt have no matching AbilityData rows.
  See [regeneration auras](regeneration-auras.md#presentation) for the actual sound owners.
- Mal'Ganis (`Umal`, level 10, `SelectHeroSkill` with `ANsl`) accepted `IssueTargetOrder` with
  `soulpreservation` (852242) on a living Zombie (`nzom`) of his own or Neutral Passive. A Footman and a Villager
  were refused. Sampling every 0.1 s after the order at 2 s, `BNsl` first registered at 3.5 s, with one
  `SoulPreservation` swell. The Zombie kept 240 HP until 6.5 s when the buff disappeared and HP went to zero.
  `UnitAddAbility` with the buff itself failed. `CAbilitySoulPreservation` checks the spell's `UnitID`, applies
  its timed `BuffID`, plays the buff's one-shot at the recipient and kills it on expiry. The previous Resurrection
  handler looked for corpses and never applied a buff (#1116).

## Tests

`t_recipient_sound.c` checks Sleep's ambient flag, both fountain loops and their removal, and Soul Preservation's
target, one-shot and expiry with a two-second duration.

`games/warcraft-3/game/tests/t_ability_effect_sound.c` (`wc3_ability_effect_sound.*`): a cast plays its one-shot
once and its buff's loop sounds until expiry; Disenchant, whose handler plays its own, plays it once; rows that name
nothing play nothing. `t_buff_loop_without_art.c` (`wc3_buff_loop_without_art.*`): a buff with a loop and no art
sounds it from an effect without a model until it expires. `t_item_use_effect_sound.c`
(`wc3_item_use_effect_sound.*`): Gold Coins picked up, and an item with the same ability used from the inventory,
play its one-shot once at the unit; a powerup whose rows name nothing plays none. `t_cargo_mine_sound.c` (`wc3_cargo_mine_sound.*`): a
transport sounds each load and unload at itself; an Acolyte sounds its start once and the mine its dome while mined,
until the Acolyte stops or the mine runs dry and dies. `t_shackles_caster_loop.c`
(`wc3_shackles_caster_loop.*`): the caster carries `Bmlc` and its loop until the channel ends, and a replacing cast
keeps its marker when the old thinker ends.
