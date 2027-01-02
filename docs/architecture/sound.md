# Sound Architecture

See the [unit sound system](https://github.com/saschb2b/open-work-work/blob/dev/games/warcraft-3/sounds.md)
and [music playback](../games/warcraft-3/music.md).

Based on Quake 2's sound system. Sound is a client-side subsystem with server-mediated triggering via configstrings and
dedicated `svc_sound` packets.

One-shot sounds load WAV and MP3 files from the virtual filesystem into the same S16 / 44.1-kHz mono cache.

**The codec comes from the file's content, never its extension** (`S_ResampleLoad` in `sound/s_sound.c`). Map
importers keep whatever their encoder wrote, so MP3 frames arrive named `.wav` and RIFF/WAVE files named `.mp3`:

| Content | Decoder |
| --- | --- |
| `RIFF....WAVE`, fmt tag 1 (PCM 8/16/24/32-bit), 3 (32-bit float) or 0xFFFE (extensible, the tag in its SubFormat GUID) | `S_ResampleWav`: every frame's channels are averaged, any channel count |
| `RIFF....WAVE`, fmt tag 0x11 (IMA ADPCM) | `S_DecodeImaAdpcm` to mono PCM16, then `S_ResampleWav`; the `fact` chunk trims the last block |
| `RIFF....WAVE`, fmt tag 0x55 (MPEG Layer III, what Windows' ACM MP3 encoder writes) | the `data` chunk goes to minimp3 |
| `OggS` or `fLaC` (Reforged's sounds, whatever their name says) | `S_SystemDecode` (`sound/s_system.c`): AudioToolbox on macOS. Where it cannot, the classic `.wav` or `.mp3` of a `.flac` name plays, and a sound without one is logged |
| anything else | minimp3 (`sound/s_mp3.c`), which finds the MPEG frame sync past ID3 tags and zero padding |

Any other fmt tag (MS ADPCM 0x02, for one) logs `[sound] <file>: unsupported WAV format (format 0x0002, 1 channels, 4
bits)`; content with neither a RIFF header nor MPEG frames logs `neither a RIFF/WAVE file nor MPEG audio frames`. A
failed decode is remembered for the current sound registration sequence, so each failing file is read and reported
once per map, not every frame. The RIFF walk is bounded by the file: a `data` chunk that claims more than the file
holds plays the bytes that are there. The first `cue ` point's sample offset is the loop start, as in Quake 2.
When a Reforged-era map asks for a `.flac` path that is absent from 1.29.2 archives, `S_ReadAudioFile` and
`CL_MusicOpenTrack` fall back to the same stem with `.wav` or `.mp3` (`sound.flac_path_falls_back_to_wav_or_mp3`).

What the 2026-12 sweep found in practice: retail War3.mpq/War3x.mpq WAVs are all 16-bit PCM, mono or stereo; custom
maps add 8-bit PCM and MP3-in-RIFF files (Castle Fight's `alarm4.wav`, Run Kitty Run's `intheend.mp3`). See
[custom-map compatibility](../games/warcraft-3/custom-map-compatibility.md#fixed).

`s.known_sfx`, the path-keyed table, grows (doubling) instead of Quake 2's fixed 512 slots: Legion TD Mega registers
about 970 sound configstrings and Bleach vs One Piece about 670. Growth moves the table, so code keeps an `sfx_t *`
only within one call.

**A map's sounds load together at the end of its registration.** Between `S_BeginRegistration` and
`S_EndRegistration` (`CL_PrepRefresh`), `S_RegisterSound` only names a path; `S_EndRegistration` then loads every
named sound on up to `S_LOAD_THREADS` (8) threads, the caller among them (`S_LoadRegistered`). Only reading the
compressed bytes is serialized by each archive's lock; unpacking MPQ sectors (the tilesets' 22 MB ambient loops),
MP3 dialogue, IMA ADPCM and resampling run side by side. One at a time, OrcX01's 427 files (149 MP3) took 1.6-2.4 s
and Emerald Gardens' ambient loops about 1 s. A sound named outside a registration (a configstring that arrives
mid-game) loads at once, as before. What a map can play but need not, each unit's answers among it, is only
[named](named-media.md#named-is-not-loaded) at the start and loads when it first plays, in 1 to 3 ms. The table is safe
without a lock because the caller waits for the threads, the
mixer reads only its channels' caches, and the editor (whose FS overlay is single-threaded) never registers. With
`DEBUG_MAP_LOAD`, `client-sound-detail`'s `read-ms` and `*-decode-ms` are summed thread time; `load-ms` is wall time
(`sound.registration_loads_every_named_sound_at_its_end`). `sound/s_mp3.c` uses vendored minimp3, downmixes stereo frames, and resamples MP3 dialogue
without an FFmpeg build dependency.
The vendored Huffman bit reader bounds reads at the main-data buffer end; preserve this guard when updating minimp3
because the upstream report [#145](https://github.com/lieff/minimp3/issues/145) identifies the same unchecked reads.


## Long-Form PCM Streams

Movies and background music use client-owned stereo S16 / 44.1-kHz ring buffers rather than one-shot `sfx_t` channels. `sound/s_local.h` defines generic `S_STREAM_MOVIE` and `S_STREAM_MUSIC` slots; each has independent active, pause, volume, buffer state, and a consumed-frame counter reset by `S_StreamStart()`. `S_StreamPlayedFrames()` exposes that counter under the audio-device lock so presentation code can snapshot the amount actually heard without treating decoded-but-buffered PCM as elapsed playback. The SDL callback mixes both streams before ordinary SFX.

Ordinary one-shot/game SFX have a separate archived user master: `s_sound` gates them and `s_volume` supplies a clamped `0.0..1.0` multiplier. The client samples those CVars on its normal frame thread and publishes the resulting gain to the mixer under the audio-device lock; the callback does not read the CVar registry. Music remains on its independent `S_STREAM_MUSIC` gain, so the legacy Sound and Music sliders do not overwrite authored packet/JASS volumes or each other.

WC3 music is transported separately with reliable `svc_music`: game-specific code resolves `war3skins.txt` and `Music.slk`, while `client/cl_music.c` owns playlist and optional FFmpeg decoding. Movies use `S_STREAM_MOVIE` and temporarily suspend `S_STREAM_MUSIC` without resetting its decoder/buffer. Keep new long-form sources generic at the `client/`/`sound/` boundary; game-specific aliases and metadata stay under `games/<game>/`.

The script's UI volume group (#1983) scales the interface bus independently of the player's slider. In 1.29.2 a
settled scale of 0.5 lowered the labeled InterfaceError by about 13 dB, matching the ordinary script sound gain
at volume 64. The same file played directly as a raw sound kept its level. The game sends the measured linear
gain as a reliable `svc_sound_bus_gain` message to the selected player. The client multiplies its user bus gain
by the authored gain before passing the mix to the audio device. This also applies to sounds already on the bus.
The map's music and UI gains are independent and reset to full gain together when the script calls
`VolumeGroupReset()`.

The ambient volume group uses the same packet for `S_BUS_AMBIENT`. The 1.29.2 Sleep buff's snore measures
approximately 22, 12 and 6 dB below full gain at scales of 0.25, 0.50 and 0.75. The game interpolates between
these measured points and zero and full gain. In the active-loop control, the recorded listener's zero
silenced the snore, another player's zero left it audible, and reset restored the full level without waiting
for a new loop. Saving with an active Sleep buff at half gain restored that gain after reload. Raw effects,
interface sounds and music kept their levels during the ambient changes. Existing ambient bus assignments
remain in use. The Sleep capture verifies the gain and routing without establishing other sources' retail
group membership.

For #2656, the game maps stock SLK channels to script controls. A channel here is the row's admission
group, independent of the user volume slider and of JASS `SetSoundChannel`. Each listener's gain scales
active one-shots and script loops in the mixer. For entity loops `G_CustomizeEntity` scales only that
listener's copy of `sound_damp`. Reset, initial state, replay keyframes and save restore send the full mix.

Measured in 1.29.2 on Lost Temple with `tools/oww.py retail --audio`. Remove the map units, stop ambient
and music, set the camera target to (1280, −6848) and distance to 1000. Start each 3D label at the target
for one second with minimum distance 3000. Reset between passes and mute one group at a time. Repeat with
quarter, half and three-quarter scale. Approximate peak changes in dB relative to each source's default follow.

| Group | Stock controls | SLK Channel | 0.25 | 0.5 | 0.75 |
|---|---|---|---:|---:|---:|
| 0 movement | HumanKnightMovement | 9 | −9.5 | −9.5 | −3.5 |
| 1 units | FootmanWhat, FootmanYesAttack, FootmanYes, FootmanReady | 1–4 | −21 | −13 | −7 |
| 2 combat | MetalHeavyBashFlesh | 5 | −22 | −14 | −7 |
| 3 spells | HolyBolt | 11 | −21 | −13 | −7 |
| 7 fire | HumanFireSmall | 14 | −18 | −10.4 | −5 |

Combat pitch varies. Full-volume rows use the existing script curve. Movement and fire interpolate
the measured steps for the stock Volume 55 and 110 rows. The local zero silenced the five sources,
reset restored them and a Player(1) guard left Player(0) audible. Save at half, mute and load restored
attenuation. Labeled InterfaceError, raw Error.wav and Human1 at 30 seconds stayed near −20, −20 and
−19 dBFS. BlizzardWave (13) stayed audible with spells muted. Keep it independent.

The installed War3x.mpq `Scripts\common.j` defines only groups 0 through 7. Both sweeps entering the
extra cinematic IDs 8–14 from the repository's common.txt ended retail with exit 1. No source mapping
was established for those IDs. Blizzard.j cinematic mode uses the eight ordinary controls.

## Entity Sound Events (One-Shot)

Unit sounds (attack, death, movement) are delivered through `svc_sound`, independently of entity snapshot deltas. Entity
sources carry an entity/channel pair; explicitly positioned sounds carry a packed world origin. Sounds without either
source are non-positional and are still delivered by the server packet path.

### Protocol

1. **Server game code** registers a WAV or MP3 file path via `gi.SoundIndex(path)` → sound index.
2. `gi.Sound` or `gi.PositionedSound` calls the server import boundary with entity/channel, volume, attenuation, and offset.
3. `SV_StartSound` encodes the Quake 2 packet flags and sends `svc_sound` to the selected clients. A `CHAN_OWNER`
   sound goes to its entity's player alone. Any other sound goes to the clients that see its source
   (`SV_ClientHearsSound`): one on an entity while that entity is in the client's snapshot (`game_export.CanSeeEntity`),
   one at a point while the client's player sees the point (`game_export.CanSeePoint`), and one with neither, a 2D
   sound, to every client. A full view (observer, replay) hears all. Every world sound used to reach every client, so
   it carried what the fog hid ([fog leaks](fog-leaks.md), #2203).
4. **Client** (`cl_parse.c`) decodes the packet, resolves configstring path and entity-relative origin, then calls `S_PlaySoundPacket`.
5. `S_PlaySoundPacket` loads and normalizes the WAV or MP3 from the MPQ, then mixes it with the packet's volume and attenuation.

A sound created during gameplay can emit its first `svc_sound` before the frame queues its filename. If the
configstring is still pending, or a sequenced UDP connection has reliable bytes that may hold it, the server
puts the existing `svc_configstring` opcode ahead of `svc_sound` in the same recipient's payload. Delayed viewers
use their existing delay stream. The ordinary configstring publication still reaches the rest of the clients
(#1926).

### Explicit admission policy

`gi.SoundIndexAlias(path, alias)` gives game-authored labels independent server
indices even when they share a filename. Alias keys remain server-side; the
ordinary sound configstring carries the filename, and the mixer still shares
one decoded cache per path. An empty alias is ordinary `gi.SoundIndex` behavior.
This separates request metadata identity from sample/duplicate-file identity.

Games can call `gi.SoundPolicy` with a `soundPolicy_t` alongside the ordinary
sound arguments. The server transports its 32-bit priority/user, admission flags,
completion cooldown and channel/global/filename budgets using `SND_POLICY`.
The mixer enforces these under the audio lock, independently of positional
routing. WC3 populates them from sound SLKs and its recovered channel defaults;
shared code contains no WC3 channel table. Protocol 12 requires matching builds.
A nonzero policy `request` opts into ACCEPTED/STARTED/ENDED/REJECTED receipts.
The mixer buffers them without calling game or network code from its callback;
`CL_SendSoundEvents` forwards `sound_event user request event` through reliable
`clc_stringcmd` messages, retaining unsent events under backpressure. Games own
request identity, authorization and interpretation. A zero request leaves other
games and ordinary one-shots without feedback. STARTED means first mixed sample,
not physical speaker latency; ENDED also covers preemption and explicit stop.
See [WC3 arbitration](https://github.com/saschb2b/open-work-work/blob/dev/games/warcraft-3/sounds.md#authored-admission-and-response-timing)
for rules, evidence, tests and remaining gaps.

### Playback controls

Protocol 75 adds optional `SND_PLAYBACK` metadata to `svc_sound`. The tail carries a server-allocated group,
start sequence, source rate, and repeat flag. The server allocates groups for its process lifetime. Reliable
`svc_sound_control` messages address a group through a start sequence. A stop reaches all earlier voices from
that group, including overlapping starts. A newer start remains eligible when an older control reaches the
mixer. Admission policies and their receipt IDs are independent of these playback identifiers.

`CreateSoundFromLabel` keeps the catalog key on the handle and uses that row's base Pitch on its first start and
after a save/load. Two labels can point at one waveform and have different base rates. Runtime `SetSoundPitch`
overrides the rate for that handle until reload. In the 1.29.2 control, attached normal and Avatar Mountain King
warcry handles played the same clip at roughly 1.0 and 0.9. The Avatar handle kept its rate through restart and save
restore. Applying `SetSoundParamsFromLabel` to an existing raw handle kept its rate. The label's PitchVariance and
`RANDOMPITCH` behavior are still open under [#1962](https://github.com/saschb2b/open-work-work/issues/1962).

A rate control keeps the PCM cursor and changes how far it advances per output frame. The mixer interpolates
fractional source positions. A stop can end immediately or provide gain steps at a fixed interval; the game
authors those gains and the mixer applies them in device time under the audio lock. Tagged repeats use the
one-shot channel pool and preserve the separate snapshot loop admission and lifetime.

Protocol 77 carries a seek as an absolute source position in milliseconds for one tagged start. The client
applies it only to the exact group and sequence, preserving the rate and excluding a later restart even if its
start arrived first. It consumes the command without touching the mixer when fast-forwarding a replay. The game
accepts an in-range seek on a live scripted one-shot or loop. A global seek updates the transient source clock used by
`GetSoundIsPlaying`. A `GetLocalPlayer()`-guarded seek reaches that listener's mixer and leaves the shared clock
alone. A new start begins at zero, and `GetSoundDuration` still reports the source duration.

The 1.29.2 four-tone control sought to 2800 ms after one second of playback and skipped the second tone. The
same request before the first start left all four tones audible. Two distinct handles for the same file kept
independent positions, corroborated with staggered `Error.wav` starts. The repeated starts on a single handle
did not establish a second overlapping voice in the seek runs. Fades and overlapping same-handle seeks remain open.

For `tools/parity/probes/loop-seek.j`, import a four-second mono `tones.wav` with successive one-second
431, 661, 877 and 1111 Hz bands. At five seconds of playback, after the first wrap, the 2500 ms seek
lands halfway through 877 Hz. Three seconds later the 500 ms seek lands halfway through 431 Hz.
Both times retail reaches the next band about half a second later and continues looping on the same handle.
Elapsed playback can exceed the file length. The requested offset still has to fit inside the source.

### Legacy Entity Event Types (`entity_event_t` in `common/shared.h`)

| Value | Name | Trigger |
|-------|------|---------|
| 0 | `EV_NONE` | No event |
| 1 | `EV_ATTACK` | Attack swing began |
| 2 | `EV_DEATH` | Unit died |
| 3 | `EV_MOVE` | Footstep / movement sound |

`CHAN_OWNER` is a sound-channel delivery bit, not an entity event; it is stripped before the packet is sent.

### WC3 Sound Registration

At map load, `G_RegisterUnitSounds` reads the unit's `usnd` label from `unitUI.slk` and caches authored `What`, `Yes`, `Ready`, and death assets. `YesAttack` and `Pissed` are selected from `UnitAckSounds.slk` at the interaction that owns them rather than being treated as weapon-swing sounds. WC3 also loads `UnitCombatSounds.slk`, `UISounds.slk`, and optional `AmbienceSounds.slk`, `AbilitySounds.slk`, `AnimSounds.slk`, and `DialogSounds.slk`. JASS sound-label constructors resolve those catalogs plus UnitAck/UnitCombat labels; SLK-backed one-shots retain authored row volume. Construction `BuildingSoundLabel` uses the generic snapshot-synchronised loop channel, construction-complete and command-error sounds resolve through the local player's `war3skins.txt` fields, and basic attack impacts combine the attacker's weapon-sound class with the target armor material. See `games/warcraft-3/sounds.md` for the full lookup chains and current gaps.

WC3 acknowledgements and ready sounds use `CHAN_OWNER | CHAN_RELIABLE`. When game code passes the connected client's own edict (for example local UI, dialogue, or minimap presentation), the server resolves that exact edict to the connection first; it must not assume the game's Warcraft player number equals the engine client slot. For ordinary unit-source owner sounds, it falls back to the entity's player ownership. World events such as attacks, death, and tree impacts use ordinary entity-relative `gi.Sound` calls.

Owner matching uses `client->edict->client->ps.number`, the game-published identity used by snapshots, rather than
the server's lobby `playernum`. A spawned connection without a bound game client cannot receive owner-routed
world-entity sounds. The packed entity/channel field is unsigned on decode; its high bit belongs to the entity
number, not a sign. See the [unit-sound regression notes](https://github.com/saschb2b/open-work-work/blob/dev/games/warcraft-3/sounds.md#unit-acknowledgement-and-completion-sounds).

### Key Files

| File | Role |
|------|------|
| `games/warcraft-3/game/units/g_monster.c` | `G_RegisterUnitSounds` — sound index registration at spawn |
| `games/warcraft-3/game/audio/g_sound.c` | WC3 keyed sound tables, owner-only UI sounds, ability/effect and combat-impact sounds, JASS label resolution, and command-error dispatch |
| `client/cl_view.c` | reconciles persistent snapshot `entityState_t.sound` loops by entity number |
| `sound/s_sound.c` | one-shot packet playback plus generic persistent loop mixing |
| `sound/s_mp3.c` | MP3 frame decoding and conversion to the one-shot mono PCM cache |
| `client/cl_fx.c` | `CL_EntityEvent` — fires sounds on event |
| `sound/s_sound.c` | `S_PlaySoundFile` — raw MPQ path playback |



## Snapshot-Synchronised Looping Entity Sounds

Persistent world effects use ordinary `entityState_t.sound` rather than repeatedly emitting `svc_sound`. During scene construction, `CL_AddEntities` begins a loop-generation pass, reconciles every active entity carrying a sound configstring through `S_UpdateLoopingSound`, then retires loop channels that were not seen in the current snapshot. This makes start, movement, sound-alias replacement, entity removal, channel interruption, and save/load convergence follow authoritative snapshots without WC3-specific state in the mixer.

The generic mixer owns only the resolved sound path, source entity number, current XY origin, attenuation, and generation. When the sample reaches its end, a persistent channel returns to the WAV cue `loopstart` when valid and otherwise loops from frame zero. Game-specific code remains responsible for resolving authored aliases into a server sound configstring and putting that index on the presenting entity. WC3 currently uses this for `BuildingSoundLabel` construction loops and for effect-owned `Effectsoundlooped` paths.

This path is intentionally separate from one-shot `svc_sound`: an ability may play `Effectsound` once at cast/effect start while a persistent area-effect entity carries `Effectsoundlooped` until that entity disappears or clears `s.sound`.

A positioned loop occupies a mixer slot only inside the spatializer's 3000-unit cutoff. Moving the listener
releases distant slots before the next snapshot pass. Updating a moving source can release its slot during that
pass. The same snapshot state can start a loop again when it comes into range. An everywhere loop has no distance
cutoff. A one-shot, with or without an admission policy, takes a loop's slot when all slots are busy and its own
rule would find none, and a policy's limits count one-shots only. Lost Temple's distant creep loops used to leave
script sounds with zero available slots (#1925). Policy sounds kept counting loops until #2913, so 24 loops near
the camera silenced campaign speech.

The game keeps a sound's rules, volume and length by its sound number, and the server numbers the sounds of each map from
1 again. `G_SpawnEntities` therefore clears them with `G_ResetSoundPresentationState` before the map names its sounds.
While only the game's start cleared them, a cutscene line whose number was a unit's reply in the mission before kept that
reply's channel, which `SetCineModeVolumeGroupsBJ` mutes: Cenarius was silent in the opening scene of Orc05.

### Stacked regional and weather ambient loops

Campaign rivers, lakes and shores register multiple regions on one sound handle with `RegisterStackedSound`
(`audio/stacked_sound.c`, #3460), and enabled weather effects resolve `TerrainArt\Weather.slk`'s `AmbientSound`
column through `UI\SoundInfo\AmbienceSounds.slk` (`AmbientSoundRain` for `RAhr`/`RAlr`/`RLhr`/`RLlr`,
`AmbientSoundTestWind` for snow and wind rows). Measured in 1.29.2 (`tools/oww.py retail --audio` on flat probes):
four overlapping `LakeLoop` regions stack into one loop with no additive gain (~`-48.0 dBFS`), fade in over ~1.5 s
when the viewer's camera enters within `DistanceCutoff` (900 for `LakeLoop`/`StreamLoop`, 1000 for `AmbientSoundRain`)
of the nearest rectangle's edge, pan toward the nearest region when 3D (`L-R = +2.33 dB` at dx = `-600`, `+4.54 dB` at
dx = `-1200`), stay centered with no distance attenuation for non-`WANT3D` weather sounds (`AmbientSoundRain` at
`-53.1 dBFS`), and fade out over ~1.0 s when leaving cutoff, unregistering, or disabling weather.

A sound that neither loops nor is 3D is not registered, and a position counts only on a 3D sound, as `common.j` says.
`NightElf06Interlude` gives Furion's first line both a position and a region. It was out of earshot when he spoke,
then repeated. A unit attachment also leaves a 2D line centered and keeps its volume
(`wc3_api.a_unit_attachment_does_not_position_a_2d_line`).

Each distinct active sound index owns one model-less carrier edict. `G_RunStackedAmbientSounds` advances every viewing
machine's fade envelope once per server frame; `G_CustomizeStackedAmbient` writes each viewer's `sound`, `sound_damp`,
`origin2`, and `EF_SOUND_EVERYWHERE` flag read-only during snapshot customization, reusing the existing snapshot loop
wire path with no protocol change. Registered stacked regions are saved beside `level.weather_effects`; carrier edicts
are derived and omitted from saves.

Positioned ambient loops use lateral displacement along the listener's right vector for stereo balance.
Normalizing by the source distance made a loop just off center completely silent in the opposite ear.
The fitted pan fraction is lateral displacement divided by 4800 world units. This is a symmetric fit to
the measured balance, not an audible range. The existing attenuation and cutoff still apply.

On Lost Temple, `tools/parity/probes/sleep-pan.j` moves the same sleeping unit every two seconds.
Compare right minus left in dB after the cast, with the listener at (1280, −6848). Retail 1.29.2
gave +0.28/−0.43 at ±84 units, +1.16/−1.31 at ±336 and +2.37/−2.49 at ±672, then zero at center.
The fit gives ±0.30, ±1.22 and ±2.45 dB. A separate positioned mono tone stayed in both channels
at camera distances 1000 and 2000, with a different slope. Its unpositioned control was centered.
The fit applies only to ambient snapshot loops. For native SDL disk audio use the offscreen video
driver, `+set vid_hidden 0` and `+set cl_camera_edge_scroll 0`. A hidden run skips audio initialization
and an offscreen pointer at the corner can scroll the listener out of range.

## Renderer-authored one-shot sounds

Model animation sounds are client presentation, not server simulation state. The shared renderer contract exposes a generic positional one-shot callback (`refImport_t.PlaySoundAt`); the Warcraft III renderer resolves MDX `SND` events through `AnimLookups.slk` / `AnimSounds.slk` and invokes that callback when an animation crosses the authored event key. The shared client and mixer do not know WC3 event names or SLK keys.

WC3 evaluates these event tracks before frustum culling so a client-visible model may still be audible while off-screen. The renderer owns event-key de-duplication per entity/model and resolves the animated event node to world space through the existing MDX node matrices. This local path currently passes authored volume; pitch variance and authored panner distances require a future generic mixer/API extension rather than WC3-specific client branches.

UI sprites (`DrawSprite`: glue panels, button particles) render with `RDF_UI_SPRITE`. They all carry entity number 0, so their event state is keyed by `renderEntity_t.instance_id` (the sprite's owner id), exactly like entity-camera views; only `SND` events are dispatched, and they are passed to `PlaySoundAt` with a NULL origin, which the client plays non-positionally. A sprite's first sighting counts as entering its sequence, so keys on the first frame of a glue `Birth`/`Morph` (e.g. `SNDXALPD`, `LeftGlueScreenPopDown`) still play.

## Named interface sounds

Menus play named kits through the imported `PlaySoundByName`. `S_LoadSoundEntries` registers `UI\SoundInfo\UISounds.slk` rows as kits through a `slkField_t` schema (label, `FileNames` variants, `DirectoryBase`, `Volume` on the SLK's 0..127 scale). The WC3 glue menu plays `GlueScreenClick` on every completed button/checkbox click. Kit lookup is case-insensitive, and an unknown name is reported once on stderr. Each play picks one file variant (uniform over the SLK's comma-separated `FileNames`) and loads it through the path-keyed `sfx_t` table, so kit variants share the normal registration/eviction lifetime.


## Assets

Standard mono WAV files stored under `sound/` relative to the game search path. Names are relative paths (e.g. `"infantry/infpain1.wav"` resolves to `sound/infantry/infpain1.wav`).

**Sexed sounds** use a `*` prefix (e.g. `"*pain25_1.wav"`) and are resolved per player model at play time to `#players/<model>/<base>`, falling back to `player/male/<base>`.

## Registration (two-tier)

### Server side

`SV_SoundIndex(name)` (`server/sv_init.c`) assigns a 1-based index and stores the name in `sv.configstrings[CS_SOUNDS + i]`. The game DLL calls this through `gi.soundindex(name)`.

### Client side

`CL_RegisterSounds()` (`client/cl_parse.c`) iterates all `CS_SOUNDS` configstrings and calls `S_RegisterSound()` for each. This creates an `sfx_t` record but **does not load WAV data** until the sound is actually played (lazy loading).

## Playing a sound

Game code calls:

```c
gi.sound(entity, channel, soundindex, volume, attenuation, time_offset);
```

For owner-only/player-local presentation, the game must only issue the sound when the target player has a connected client. Warcraft III JASS loops may set a local-player context for all authored player slots; disconnected slots are simulation identities, not network recipients, and must be skipped before `gi.sound()`/`gi.positioned_sound()`.

### Pipeline

| Step | Function | File | Description |
|------|----------|------|-------------|
| 1 | `gi.sound()` | game DLL | Game initiates the sound |
| 2 | `PF_StartSound()` | `server/sv_game.c` | Wraps entity, calls `SV_StartSound` |
| 3 | `SV_StartSound()` | `server/sv_send.c` | Encodes `svc_sound`, multicasts via PHS |
| 4 | `CL_ParseStartSoundPacket()` | `client/cl_parse.c` | Client reads the network message |
| 5 | `S_StartSound()` | `client/snd_dma.c` | Validates, loads WAV if needed, creates `playsound_t`, inserts into sorted pending queue |
| 6 | `S_PaintChannels()` | `client/snd_mix.c` | Mixer picks up playsounds when their time arrives |
| 7 | `S_IssuePlaysound()` | `client/snd_dma.c` | Picks channel, spatializes, assigns to `channel_t` |
| 8 | `S_PaintChannelFrom8/16()` | `client/snd_mix.c` | Mixes PCM samples into paintbuffer with volume scaling |
| 9 | `S_TransferPaintBuffer()` | `client/snd_mix.c` | Writes mixed samples into DMA output buffer |
| 10 | `SNDDMA_Submit()` | `win32/snd_win.c` / `linux/snd_linux.c` | Submits DMA buffer to audio driver |

## Pain / Hurt sounds

### Player pain

Triggered in `P_DamageFeedback()` (`game/p_view.c:132`), not in `player_pain()` (which is empty). Called at end of each frame:

```c
r = 1 + (rand()&1);
player->pain_debounce_time = level.time + 0.7;  // 0.7 sec throttle

if (player->health < 25)      l = 25;
else if (player->health < 50) l = 50;
else if (player->health < 75) l = 75;
else                          l = 100;

gi.sound(player, CHAN_VOICE,
         gi.soundindex(va("*pain%i_%i.wav", l, r)),  // e.g. "*pain50_2.wav"
         1, ATTN_NORM, 0);
```

Pre-registered at map load in `game/core/g_spawn.c`:

```c
gi.soundindex("*pain25_1.wav");  gi.soundindex("*pain25_2.wav");
gi.soundindex("*pain50_1.wav");  gi.soundindex("*pain50_2.wav");
gi.soundindex("*pain75_1.wav");  gi.soundindex("*pain75_2.wav");
gi.soundindex("*pain100_1.wav"); gi.soundindex("*pain100_2.wav");
```

### Monster pain

Each `game/m_*.c` file caches pain sound indices at spawn and plays them from AI pain frames:

```c
// Registration (spawn)
sound_pain1 = gi.soundindex("infantry/infpain1.wav");
sound_pain2 = gi.soundindex("infantry/infpain2.wav");

// Trigger (pain AI frame)
gi.sound(self, CHAN_VOICE, sound_pain1, 1, ATTN_NORM, 0);
```

## Key structs

| Struct | File | Purpose |
|--------|------|---------|
| `sfx_t` | `client/snd_loc.h` | Sound asset record: name, registration sequence, cache pointer |
| `sfxcache_t` | `client/snd_loc.h` | Loaded/resampled PCM data: length, loopstart, speed, width, trailing sample data |
| `playsound_t` | `client/snd_loc.h` | Pending sound in the queue: sfx, volume, attenuation, entity, origin, begin time |
| `channel_t` | `client/snd_loc.h` | Active mixing channel: sfx, left/right volume, end time, entity info |
| `wavinfo_t` | `client/snd_mem.c` | Parsed WAV header: rate, width, stereo, loopstart, numframes |

## Design principles

- **Lazy loading:** WAV data is not loaded until the sound is first played or during `S_EndRegistration` cleanup.
- **Playsound queue:** `S_StartSound` does not play immediately. It creates a `playsound_t` sorted by time into `s_pendingplays`. The mixer picks them up when their time arrives.
- **32 mixing channels** (`MAX_CHANNELS`). `S_PickChannel` uses priority: same entity+channel always overrides; monster sounds never override player sounds; otherwise the channel with least time remaining is evicted.
- **Spatialization:** Every frame, `S_Update` re-spatializes all active channels based on listener position. Sounds from the player entity always play at full volume.
- **Configstring indexing:** Game code uses integer indices; server stores names in configstrings; client resolves indices to `sfx_t` pointers via `cl.sound_precache[]`.

## Key files

| File | Role |
|------|------|
| `client/sound.h` | Public API: `S_Init`, `S_StartSound`, `S_RegisterSound`, etc. |
| `client/snd_loc.h` | Private structs: `sfx_t`, `sfxcache_t`, `playsound_t`, `channel_t` |
| `client/snd_dma.c` | Core manager: registration, `S_StartSound`, channel picking, spatialization |
| `client/snd_mem.c` | WAV loading and caching: `S_LoadSound`, `GetWavinfo`, `ResampleSfx` |
| `client/snd_mix.c` | PCM mixing: `S_PaintChannels`, `S_PaintChannelFrom8/16` |
| `client/cl_parse.c` | Client network: `CL_ParseStartSoundPacket`, `CL_RegisterSounds` |
| `server/sv_send.c` | Server: `SV_StartSound` — encodes and multicasts sound events |
| `server/sv_init.c` | `SV_SoundIndex` — configstring index assignment |
| `server/sv_game.c` | `PF_StartSound` + import table wiring (`gi.sound`, `gi.soundindex`) |
| `game/game.h` | `game_import_t`: `gi.sound`, `gi.soundindex`, `gi.positioned_sound` |
| `game/p_view.c` | Player pain sound trigger: `P_DamageFeedback()` |
| `game/m_*.c` | Monster pain sounds (each monster file) |
