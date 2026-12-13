# Ability Effect Sounds

An ability's, buff's or effect object's `Effectsound` and `Effectsoundlooped` ("Effect Sound" and "Effect Sound
(Looping)", object fields `aefs`/`aefl`) name a row of `UI\SoundInfo\AbilitySounds.slk`. This page says where Open
Work Work plays them. Art is in [Ability And Item Effects](ability-and-item-effects.md); sounds that a model carries
as `SND` events are in [MDX event objects](mdx-event-objects.md).

## Lookup

`G_AbilitySoundAlias` (`games/warcraft-3/game/g_sound.c`) resolves a rawcode's field in this order:

1. the rawcode's section (`FindConfigValue`: map object text, then `Units\*AbilityFunc.txt`);
2. the section of its `AbilityData` `code`, when that differs;
3. the `AbilityBuffData` row of that rawcode (buffs and effect objects such as `XHbz`), then that row's `code`.

An empty value, `-` or `_` names nothing. `G_AbilityEffectSoundIndex` registers the `AbilitySounds.slk` row (its
`FileNames`, `DirectoryBase` and `Volume`, out of 127); `G_PlayAbilityEffectSound` plays the one-shot at a point.

To list the 1.29.2 sections that name a sound:

```sh
for f in Campaign Common Human Item Neutral NightElf Orc Undead; do build/bin/mpqtool -data "$WC3DATA" cat "Units/${f}AbilityFunc.txt"; done | tr -d '\r' | awk '/^\[/{s=$0} tolower($0)~/^effectsound(looped)?=[^-_]/{print s, $0}'
```

## Where they play

| Field | Of | Plays | Code |
|---|---|---|---|
| `Effectsound` | the cast ability | once, when the cast takes effect: after its `EVENT_PLAYER_UNIT_SPELL_EFFECT` triggers, unless they cut the cast | `spell_effect_due` (`skills/s_spell.c`) calls `G_CastEffectSound` (`g_ability_sound.c`) |
| `Effectsoundlooped` | a buff | from the buff's art entity (`s.sound`) while the buff lasts, or from an effect on its holder that shows nothing when the buff has no `TargetArt`; it stops with the buff | `G_BuffHasLastingEffect`, `G_SpawnStatusEffectTarget` (`g_effects.c`) |
| both | effect objects, areas, channels | where each ability's code plays them (Blizzard's waves, Rain of Fire, Earthquake, Death and Decay, Siphon Mana, Life Drain, Locust Swarm, Stampede, Wisp harvest) | the `skills/s_*.c` handlers |
| `Effectsoundlooped` | a repair ability (Renew `Aren`, Restore `Arst`) | from the worker (`s.sound`) while it works on the building; walking back into range, finishing, Stop and any other order end it | `repair_loop_sound` (`skills/s_repair.c`) |

The one-shot plays at the unit target, else the point target, else the caster: where the handlers that played it
before put it (Disenchant at its point, Chain Lightning at its target). 1.29.2's place and moment are not measured.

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

**Ability loops, measured 2026-12-13** (`tools/oww.py retail MAP --audio F.wav --video F.mkv`, 800x600, the camera
on each case for 5 s with 3 s of quiet between, music and the unit, movement, combat and fire volume groups at 0):

| Case | 1.29.2 | Ours |
|---|---|---|
| Dark Ranger's Life Drain (`ANdr`) on a Footman | `DrainLoop` (`LifeDrain.wav`, a 2.5 s swell) repeating while the beam shows | the channel's thinker sounds it (`siphon_mana_begin_presentation`); the issue's "silent" was wrong |
| A Wisp's Renew (`Aren`) on a Moon Well at 20% | `WispRenewLoop` while it works | the worker sounds it (#756) |
| An Acolyte's Restore (`Arst`) on a Ziggurat at 20% | `AcolyteRestoreLoop` while it works | the worker sounds it (#756) |
| A Fountain of Health (`nfoh`, `ANrl`) created in view | nothing | nothing |
| A Haunted Gold Mine (`ugol`, `Abgm`) created in view, nobody mining it | nothing | nothing |

So a created fountain plays its `FountainOfLifeLoop` nowhere, and a mine that nobody works keeps its `MineDomeLoop`
quiet (a second probe found it playing while an Acolyte mines; #756). Each loop's onset was matched to the probe's
log through the video, which shares the audio's clock.
Tests: `t_repair_loop_sound.c` (`wc3_repair_loop_sound.*`: Renew sounds while working and stops when the building is
whole or on Stop; Human repair, whose rows name no loop, sounds none) and `t_drain_loop_sound.c`
(`wc3_drain_loop_sound.*`).

## Not played yet

- **Aerial Shackles' caster marker** `Bmlc` (`AerialShacklesLoop`): the channel applies only the target's `Bmlt`
  (`aerial_shackles_execute`), so the caster carries nothing to sound from.
- **Creep Sleep's snore** (`Asla`/`ACsp`, `CreepSleepSnoreLoop`): not measured; no handler plays it.
- **Abilities that are not cast:** item powerups used on pickup (`A_ITEM_USE`, `PowerupSound`, `ReceiveGold`),
  loading and unloading (`LoadUnload`), Acolyte mining.
- **A buff's one-shot** (`BNsl`, `SoulPreservation`).

## Tests

`games/warcraft-3/game/tests/t_ability_effect_sound.c` (`wc3_ability_effect_sound.*`): a cast plays its one-shot
once and its buff's loop sounds until expiry; Disenchant, whose handler plays its own, plays it once; rows that name
nothing play nothing. `t_buff_loop_without_art.c` (`wc3_buff_loop_without_art.*`): a buff with a loop and no art
sounds it from an effect without a model until it expires.
