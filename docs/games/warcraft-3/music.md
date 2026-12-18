# Warcraft III Music Playback

## Contract

Warcraft music is long-form client presentation, not an ordinary `sound` handle and not positional world audio. The Warcraft game module owns JASS semantics and Warcraft data lookup; the generic client owns playlist playback; the sound mixer owns decoded PCM streams.

```text
war3map.j
    -> SetMapMusic / PlayMusic / thematic natives
    -> games/warcraft-3/game/audio/g_music.c
         -> per-recipient war3skins.txt lookup
         -> Music.slk alias expansion
         -> reliable svc_music
    -> client/cl_parse.c
    -> client/cl_music.c
         -> playlist state
         -> optional FFmpeg decode
         -> S_STREAM_MUSIC
    -> sound/s_sound.c
    -> SDL audio device
```

Do not route background music through `svc_sound`, `S_PlaySoundFile`, unit channels, or a world entity. One-shot WAV and MP3 sounds use the separate sound cache; background music keeps its independent playlist, seek, fade, and streaming lifetime.

## Build Modes

The default build keeps FFmpeg optional. A build without FFmpeg (`FFMPEG=0`, the default on Linux, and the Flatpak)
defines `BZ_MUSIC_MP3` (`games/warcraft-3/game.mk`), as Android does, so the menus' and the launcher's MP3 music
plays either way; only other compressed formats and movies need FFmpeg. With `BZ_MUSIC_MP3` the vendored minimp3 decoder retains compressed VFS bytes,
decodes one frame at a time and resamples stereo PCM into the existing 44.1-kHz music ring.
It supports mono/stereo MP3, seek by decoding/discarding from the start, pause, fades and
playlist EOF handling. Other compressed formats still require FFmpeg. It does not enable
the FFmpeg movie backend. `make test-music-mp3` checks stereo output, seek, pause, EOF and
invalid/missing input using a generated fixture.

The Linux GitHub release must explicitly build with `FFMPEG=1`. The v0.0.10-alpha release workflow invoked
`make BUILD=release EOS=1 ... build` without that flag, so its `CL_MusicOpenTrack` was the stub that always returns false.
This disables menu and map music independently of SDL audio initialization. A local `FFMPEG=1` build therefore has music
where that release is silent; it does not demonstrate an SDL or ordinary WAV/MP3 effect decoder failure.

`dist-scripts/linux/bundle_media.py` verifies that all five media libraries are linked and copies their complete runtime
dependency closure into `release/lib`, setting each copy's RUNPATH to `$ORIGIN`. The executable's RUNPATH alone does not
resolve transitive dependencies. Keep glibc, C++/GCC runtimes and graphics driver interfaces on the host so Ubuntu copies
cannot replace the libraries required by Manjaro's newer Mesa/SDL drivers. Retain Debian package copyright notices under
`licenses/<package>/copyright`, and fail packaging on unresolved dependencies or missing decoder libraries. This avoids requiring
Manjaro's current FFmpeg to provide Ubuntu's older library SONAMEs. The Linux release job in `release.yml`
builds the optimized Linux decoder and verifies the packaged dependency closure; `make test-linux-media-release` covers
missing decoders, missing dependencies, RUNPATHs, notices, and paths containing spaces and UTF-8 characters.

Enable the decoder with:

```bash
make clean
make build -j4 FFMPEG=1
```

The Warcraft III build already uses these pkg-config libraries for pre-rendered movies and now reuses them for music:

```text
libavformat
libavcodec
libavutil
libswscale
libswresample
```

`client/cl_music.c` only requires audio demux/decode/resampling; `libswscale` remains part of the shared Warcraft FFmpeg build because movies need it.

The PortMaster ARM64 package cross-compiles the same pinned minimal LGPL FFmpeg (`dist-scripts/ffmpeg/build.sh`) with
only AVI/MP3/WAV demuxing, MPEG-4 Part 2/MP3/WAV/WebP/MJPEG software decoding, pixel conversion, and audio resampling
enabled. This keeps classic campaign movies and MP3 music while omitting optional hardware acceleration and unrelated
codecs. See [pre-rendered movies](pre-rendered-movies.md) for the movie-side contract and
[PortMaster](../../portmaster.md) for the handheld package.

## Warcraft Data Lookup

### `war3skins.txt`

JASS usually refers to a logical skin name such as:

```jass
call SetMapMusic("Music", true, 0)
```

`Theme_PlayerString()` resolves that value for the represented local player:

1. map-authored `war3mapSkin.txt` `[CustomSkin]` override;
2. race section (`Human`, `Orc`, `Undead`, `NightElf`);
3. `Default` section fallback;
4. versioned `<field>_V0` for RoC or `<field>_V1` for TFT at the same override/base layer;
5. original JASS string as fallback.

The map skin is loaded after the map archive is mounted, so Game Interface overrides such as `Music_V0` / `Music_V1` win over stock `war3skins.txt`. This version fallback matches the existing menu theme resolver instead of making gameplay music invent a second skin policy.

Direct Warcraft paths containing `\\` bypass skin lookup and remain paths.

### `UI\\SoundInfo\\Music.slk`

Retail never shipped `Music.slk` in either MPQ, so the typed loader marks it optional: a missing file stays silent with zero rows, and `G_MusicData` keeps returning its static zero row. `G_MusicResolvePlaylist` (`g_music.c:30-54`) then falls back to the raw skin token as a direct path. The fixture MPQ ships a `Music.slk` with a `TestMusic` row so playlist alias expansion stays covered.

The real per-edition playlist comes from the skin layer, not the SLK. `Theme_PlayerString` first checks map `war3mapSkin.txt` `[CustomSkin]`, then the recipient's stock race/`Default` sections and their versioned `<field>_V0` (RoC) / `<field>_V1` (TFT) aliases. Only the resolved token is checked against `Music.slk` row names before `FileNames` expansion.

`Music.slk` is loaded as typed Warcraft metadata. Only two fields are needed by the current playback contract:

```text
row key
FileNames
```

For each semicolon-delimited skin/JASS token, `g_music.c` checks whether the token is a `Music.slk` row. If so, it substitutes `FileNames`; otherwise the token is retained as a direct path. `FileNames` may itself contain comma-delimited tracks.

The server sends the resulting path/playlist string to the correct client. The generic client then splits both `;` and `,` separators and never needs to understand Warcraft skins or SLKs.

## Startup And `ClientBegin`

`G_LoadMap()` starts `war3map.j main()` before the network client has necessarily completed `ClientBegin`. A packet-only music implementation therefore loses standard startup calls such as `SetMapMusic("Music", true, 0)`.

Music semantics are retained per Warcraft `GAMECLIENT` in `wc3MusicState_t` even while that slot is disconnected. `G_ClientBegin()` calls `G_MusicSyncClient()` after the slot becomes presentation-safe. The sync sends:

- ordinary music volume;
- the script's interface sound group gain;
- thematic music volume;
- stored map music;
- any explicit/thematic current session that supersedes map music;
- paused state where applicable.

This is the same general rule used by other server-authored presentation state: JASS may mutate state before a client can receive layout/presentation packets, so the state must not exist only in the outgoing message buffer.

## Glue Music And User Music Options

The standalone Warcraft glue UI uses the same generic client music stream without routing menu state through the game DLL. `games/warcraft-3/menu/menu_main.c` resolves the stock skin fields and calls narrow menu-import callbacks:

- ordinary glue screens use `GlueMusic`;
- the game-setup/chat screen uses `ChatMusic`, falling back to `GlueMusic` if the chat field is absent;
- clearing the menu screen stops only the client `CL_MUSIC_SOURCE_MENU` session.

`client/cl_music.c` owns one archived user preference, `s_musicvolume` (0.0..1.0, default 0.18); at 0 the music
pauses, as retail's Music checkbox did (the checkbox and its cvar `s_music` are gone,
[Gameplay and Sound options](../../gameplay-and-sound-options.md)). The master volume `s_mastervolume` scales it in
the mixer.

The Music slider of both Options screens updates it immediately. The slider uses the min/max/step authored by its FDF instead of replacing them with a code-defined range, then maps that authored range to the archived `0.0..1.0` preference. The user gain multiplies, rather than replaces, Warcraft's JASS music/thematic `0..127` volumes. Music at zero pauses the long-form stream and its fade clock so raising it resumes the same decoder/playlist position instead of silently advancing the soundtrack.

The factory setting applies about −15 dB of music gain (#1985). On Lost Temple, matched Human1 and Orc1 windows
landed within 0.6 dB of 1.29.2 after the change. The Error one-shot peaked within 0.1 dB of the retail recording.
Saved user values supply their own gain. The 1.29.2 script volume curve (#1985) was measured with the same
Human1 passage starting at 30 seconds for every level. Compared with 127, 64 lowered the peak by 7.8 dB,
32 by 14.8 dB, and 8 by 26.9 dB. The tested values 4, 1, and 0 produced digital silence.
The game interpolates between the measured levels and sends the resulting linear gain. It keeps the original
script value for joins and saved games, so each sync applies the curve once. The raw Error sound served as the
independent effects control. Repeating the 100, 64, and 32 settings against the same Orc1 passage put each
peak within 0.6 dB of retail, and Orc1 was also silent at 4 and 0.

`VolumeGroupSetVolume(SOUND_VOLUMEGROUP_MUSIC, scale)` scales the script's ordinary music level before the
volume curve is applied. On the same Human1 passage, half group gain at script volume 127 matched script
volume 64 with the group at full gain (−26.9 dBFS peak). Applying both put the peak at −33.9 dBFS.
Matching the waveform over the full measurement window put both the 0.75 group scale and explicit level 96
about 3.3 dB below full gain.
`VolumeGroupReset()` restored it to −26.9 dBFS, keeping the script value of 64. Each player keeps their own
group setting across a save and reload. The local Music slider still supplies its own multiplier.

The in-game F10 Options button opens the stock `EscMenuOptionsPanel` category page; the Sound button switches to the Sound page (`hud_menu_sound.c`, [In-game Options](../../gameplay-and-sound-options.md#in-game-options)) by hiding the category/navigation frame. The shared `BottomButtonPanel` is hidden on the category page and shown with Sound, keeping OK/Cancel on the Sound page. Slider and checkbox edits preview live; OK accepts them and Cancel restores the entry values (a transaction over every cvar the window edits). This transaction spans ordinary options-window changes and ends on a full client-state clear without applying a stale snapshot. Sound controls edit only cvars registered `CVAR_UI`, so a multiplayer server cannot select or overwrite unrelated local preferences. `NetworkPanel` is a separate direct child of `EscMenuOptionsPanel`, so it must be explicitly hidden alongside the Gameplay/Video/Sound siblings; `game/generated/esc_menu_options_panel.h` must be generated from the retail `War3x.mpq` FDF so that this panel is bound.

## JASS Semantics Implemented

### Map music

```text
SetMapMusic(name, random, index)
```

Stores the default map playlist. If no music is currently active, it also becomes the active source, which makes generated map startup music audible after `ClientBegin`. If a map-music track is already audible, changing the map list does **not** cut that track off: the client retains the current list until that track reaches EOF, then starts the newly configured map list using its requested random/index policy.

```text
ClearMapMusic()
```

Clears the stored default playlist. It does not forcibly destroy an already audible current map track; that track is allowed to finish, then EOF becomes silence instead of advancing the old list.

### Explicit music

```text
PlayMusic(name)
```

Starts a temporary explicit playlist. Open Work Work treats Warcraft's random flag as **random initial song only**: the first playable entry is chosen randomly, then the remaining entries advance sequentially from that point. The explicit list is one-pass; after every playable entry in that pass has completed, map music is started again from the stored map-list policy. This is a compatibility policy inferred from Blizzard's "random initial song" terminology plus mapper observations; direct retail measurement can still revise it.

```text
PlayMusicEx(name, frommsecs, fadeinmsecs)
```

Uses the same one-pass lifecycle, starts the initial track from `frommsecs`, and applies a linear fade from zero to the configured music volume over `fadeinmsecs`.

### Stop / resume

```text
StopMusic(fadeOut)
ResumeMusic()
```

`StopMusic(false)` pauses the stream immediately while preserving decoder position and buffered data.
`StopMusic(true)` applies a linear one-second fade from the music's current effective gain to silence, then
pauses the same decoder. `ResumeMusic()` cancels any in-progress stop fade and resumes the same track at the
configured music volume.

The 1.29.2 `sound-music.j` recordings reached silence about 1.0–1.1 seconds after the call (#1984). The engine
uses a one-second ramp before output buffering. A stop during a `PlayMusicEx` fade-in starts from the current
fade factor.

### Position and volume

```text
SetMusicVolume(0..127)
SetMusicPlayPosition(milliseconds)
```

Volume maps linearly to `0.0 .. 1.0` at the music stream. Seeking uses FFmpeg's stream timestamp seek and resets decoder/resampler/PCM-buffer state before refill.

### Thematic music

```text
PlayThematicMusic(name)
PlayThematicMusicEx(name, frommsecs)
EndThematicMusic()
SetThematicMusicVolume(0..127)
SetThematicMusicPlayPosition(milliseconds)
```

Thematic music uses the one physical music stream but separate logical source/volume state. It is a temporary **one-shot** overlay:

- beginning thematic music snapshots the ordinary map/explicit session that it interrupts;
- thematic EOF automatically restores that session instead of advancing/looping the thematic playlist;
- `EndThematicMusic()` performs the same restoration early;
- a `SetMapMusic` / `ClearMapMusic` change made while an interrupted map track is underneath the theme remains pending and takes effect when that restored map track later reaches EOF.

The client snapshots the interrupted track index and the audible playback position before replacing its decoder. The generic PCM stream counts frames actually consumed by the audio device, so the snapshot excludes decoded-but-not-yet-heard buffered PCM. A `music_snapshot` acknowledgement writes that position and selected track back into the persisted `GAMECLIENT` restore descriptor; `EndThematicMusic()`, natural thematic EOF, reconnect, and save/load therefore restore the same ordinary session at the best available audible position. Exact sample-level retail behavior is not claimed, because FFmpeg seeks may land on an earlier codec key/frame boundary.

### Sound-file duration query

```text
GetSoundFileDuration(path) -> milliseconds
```

`GetSoundFileDuration` is synchronous JASS/server state, so it deliberately does **not** call the optional client FFmpeg decoder. `games/warcraft-3/game/audio/g_audio_duration.c` reads the mounted VFS asset once and extracts duration from container/frame metadata without decoding PCM:

- RIFF/WAVE: prefers a `fact` sample count when present (for compressed WAV), otherwise uses `fmt ` byte rate plus accumulated `data` chunk sizes;
- MP3: skips ID3v2 and scans MPEG 1/2/2.5 Layer I/II/III frame headers, summing samples at each frame's sample rate so VBR files do not assume one bitrate;
- Ogg Vorbis: reads the identification-header sample rate and final page granule position;
- FLAC: reads STREAMINFO sample rate and total-sample count.

Every length is rounded to the nearest ms, as 1.29.2 answers (#1839): `Warning.wav` (41983 frames at 22050 Hz,
1903.99 ms) is 1904 and `FootmanWhat1.wav` 600, where truncation gave 1903 and 599. The MP3 scan sums each frame's
length in nanoseconds; summing truncated microseconds lost 0.45 us a 44.1 kHz frame, and `Human1.mp3` (10452
frames, 273031.84 ms) read 273027 where 1.29.2 reads 273032.

Missing, malformed, or unsupported files return `0`, matching the safe native fallback. This metadata path is available in both default and `FFMPEG=1` builds and keeps game/JASS ownership independent of client decoder availability.

`GetSoundDuration(s)` answers the same length for the handle's file (`G_JassSoundLength`, `audio/g_sound.c`), read
once per sound index and map (`G_ResetSoundPresentationState` forgets it). 1.29.2 reads the file's length from a new
sound on, after `StartSound` too, and `SetSoundDuration` changes nothing readable: `Warning.wav` read 1904 after
`SetSoundDuration(s, 1234)` (the discovery session's sound-natives probe, #1838). The set value is kept in
`gsound_t.duration` and still times `TriggerWaitForSound`, and a sound whose file has no length answers it (not
measured; 1.29.2 read 0 for a missing file that set nothing).

`GetSoundIsPlaying(s)` is the game's own answer from the handle (`G_ScriptSoundIsPlaying` / `G_JassSoundIsPlaying`,
`audio/script_playback.c` and `audio/g_sound.c`), not the mixer's: true from `StartSound` until that length has
passed, for a looping sound until `StopSound`, never for a file without a length. `StopSound` clears
`gsound_t.started`, so it reads false at once, as 1.29.2 does (#1836); a stopped sound's `TriggerWaitForSound` then
waits as for one never started.

`KillSoundWhenDone(s)` matches 1.29.2 (`G_KillScriptSoundWhenDone`, `audio/script_playback.c`): calling it before the
handle has ever started invalidates the handle at once (`GetSoundDuration` becomes `0` and `StartSound` is ignored);
calling it on a started handle (active, finished, or looping) leaves the audible mixer voice playing to completion
while immediately clearing `GetSoundIsPlaying`, retaining `GetSoundDuration`, and refusing later `StartSound` calls.
Measured in 1.29.2 with `oww retail --audio` on warm `GoodJob.wav` (2548 ms): the audio capture played ~2.5 s to
completion while `GetSoundIsPlaying` flipped false immediately and `GetSoundDuration` remained `2548`. Calling
`KillSoundWhenDone` before `StartSound` cleared `GetSoundDuration` to `0`, and starting a second handle of the same
file in the same frame after `KillSoundWhenDone` was still refused (`0, 0`). `CreateMIDISound` read `playing=0`,
`loading=0`, `duration=0` in 1.29.2 before and after `StartSound`. A missing file with `SetSoundDuration(s, 3000)`
read `duration=3000` in 1.29.2 and never became `playing=1` (left as a known fallback because existing transport tests
supply synthetic paths with `SetSoundDuration`).

Not modelled: 1.29.2 kept reading true about 50–300 ms past the length (GoodJob.wav, 2548 ms, false at +2.60–2.85 s),
and `GetSoundIsLoading` reads true for a variable 50 to 200 ms on the first `StartSound` of a cold file (or one poll
on the first attempt of a missing path) while 1.29.2's local async loader reads it. Open Work Work preloads map sounds
during registration and decodes mid-game sounds synchronously on the client, so the shared game module never enters an
async loading state and `GetSoundIsLoading` answers false rather than synthesizing a fixed delay or driving shared JASS
from a listener's mixer receipt. The two-listener retail `--lan` control requested in #1836 remains blocked where
unprivileged user namespaces are disallowed.

### Pitch on a sound created from a label

`CreateSoundFromLabel` draws once for a row with the complete `RANDOMPITCH` flag and positive
`PitchVariance` (#2655). The transient VM playback rate belongs to that handle. Assigning the handle
to another variable or restarting it keeps the rate. The first start after a restore draws again from
the saved creation label. The private generator starts at game initialization and advances independently
of both simulation streams. The existing sound message carries the result.

The 1.29.2 TFT control used a 250 ms mono 1400 Hz tone, one file per row, attached to a stationary
Peasant. Map-local `UI/SoundInfo/UnitAckSounds.slk` alone gave zero-length labels. Use an isolated copy
of the installation with the synthetic table in both archives, including the installation's
`redist/miles` drivers, and record with `python3 tools/oww.py retail MAP --audio FILE --result rate.txt`.
Divide the measured frequency by 1400. At pitch 0.8 the four zero-variance and four unflagged controls
all gave 0.8. With variance 0.2 and the flag, 160 clean windows spanned 0.602–0.998, mean 0.798,
standard deviation 0.111. A uniform additive interval of ±0.2 fits these data (maximum empirical CDF
distance 0.051). At base 1.2 the range included 1.015 and 1.341. The exact retail generator and seed
are unknown. Reseeding JASS to 42 gave the same next real (0.945) after creation and after starting.
The measurements distinguish a handle from a start. Binding at construction makes start order irrelevant.

Two aliases gave 0.876 before saving and 0.873 after the load event. Another handle went from
0.692 to 0.758. A handle first played after saving went from 0.857 to 0.622 on reload.
This wider control resolves the apparent persistence of the narrow ±0.01
warcry in #1962. A varied loop stayed at 0.855 through a live 1.4 setter and restart. A plain raw file
went from 1 to 1.4. Applying `SetSoundParamsFromLabel` alone to a raw file left it at 1.

## Playlist Behavior

The generic client stores at most 32 resolved paths for one active playlist. `random=true` affects only the initial selection. After the client reports the chosen track with `music_selected`, retained server state records that exact index and marks the current session sequential while leaving the stored map policy unchanged.

Persistent map music loops sequentially from that selected start point:

```text
playlist A B C D
random initial = C
C -> D -> A -> B -> C -> ...
```

Explicit `PlayMusic` / `PlayMusicEx` uses the same random-initial-then-sequential order but tracks which entries have already played. It does not replay a successful entry during the current pass; after the final playable entry, it restores map music. Missing/undecodable entries are skipped without consuming a successful-entry slot, so an `A(valid), B(missing), C(valid)` pass plays A/C once each rather than replaying A to compensate for B.

Thematic music is one-shot regardless of playlist length: the selected theme track restores the interrupted ordinary session at EOF rather than advancing.

These random-initial and explicit-one-pass rules are deliberate compatibility assumptions based on the strongest available Warcraft editor/community evidence, not a claim of direct retail instrumentation. They should be revised if a bounded retail test demonstrates different post-initial ordering.

When a selected path cannot be opened/decoded, the client scans the remaining playlist entries. An all-invalid map playlist becomes silent rather than indexing an empty array or terminating the map; later map replacement/clear acknowledges that silent session immediately because no EOF can arrive. An all-invalid explicit/theme request immediately completes its temporary lifecycle and restores the appropriate underlying/map state. No per-track debug logging is part of this path.

## Optional FFmpeg Decoder

`client/cl_music.c` follows the proven movie-audio pattern:

1. ask `FS_ResolveLoosePath()` for a normal disk path;
2. otherwise extract the virtual Warcraft asset to `oww-music.tmp` under the user path;
3. `avformat_open_input()` and locate the best audio stream;
4. open the codec with libavcodec;
5. resample incrementally to stereo S16 / 44.1 kHz with libswresample;
6. queue PCM into `S_STREAM_MUSIC`;
7. detect decoder EOF and advance the playlist after queued PCM drains.

The decoder does not load the full song into RAM. It targets roughly half a second of queued PCM while the mixer stream itself has a two-second capacity.

A future `AVIOContext` backed directly by the virtual filesystem could remove temporary extraction, but that is not required for correct first-pass playback.

## Generic PCM Streams

The former singleton movie `S_Raw*` buffer is now a generic pair of long-form PCM streams:

```text
S_STREAM_MOVIE
S_STREAM_MUSIC
```

Each stream independently owns:

- ring buffer;
- active flag;
- pause flag;
- volume;
- a monotonic consumed-frame counter reset by `S_StreamStart()`.

`S_StreamPlayedFrames()` is presentation timing, not simulation time. Music combines it with the last explicit seek/start millisecond to snapshot the position the audio device has actually consumed before thematic replacement.

The SDL callback mixes both streams before one-shot sound channels. Starting/stopping a movie stream therefore no longer resets music-buffer state.

Movies suspend music while they own full-screen presentation, then restore the previous music pause state when the movie ends or is skipped. See [pre-rendered-movies.md](pre-rendered-movies.md).

## Network Contract

`svc_music` is a reliable server-to-client presentation message. `musicCommand_t` is game-neutral and contains no Warcraft race/unit/spell identifiers.

The session synchronization fields are part of the current `svc_music` payloads, and the raw `GAMECLIENT` music record is persisted by the versioned save format. This is a deliberate compatibility boundary: clients and saves from before the session-state change are rejected by their existing exact-version checks rather than being decoded with the wrong field layout. Any future compatibility work must add an explicit version or negotiation path before changing these records again.

Current payloads:

| Command | Payload after command byte |
|---|---|
| `MUSIC_CMD_SET_MAP` | `byte random`, `long index`, `long session_id`, `string playlist` |
| `MUSIC_CMD_CLEAR_MAP` | none |
| `MUSIC_CMD_PLAY` | `byte random`, `long index`, `long start_ms`, `long fade_ms`, `long played_mask`, `long session_id`, `string playlist` |
| `MUSIC_CMD_STOP` | `byte fade_out` |
| `MUSIC_CMD_RESUME` | none |
| `MUSIC_CMD_PLAY_THEMATIC` | `long index`, `long start_ms`, `long session_id`, `string playlist` |
| `MUSIC_CMD_END_THEMATIC` | none |
| `MUSIC_CMD_SET_VOLUME` | `long 0..127` |
| `MUSIC_CMD_SET_POSITION` | `long milliseconds` |
| `MUSIC_CMD_SET_THEMATIC_VOLUME` | `long 0..127` |
| `MUSIC_CMD_SET_THEMATIC_POSITION` | `long milliseconds` |

Each new map/explicit/thematic session receives a per-client nonzero `session_id`. Client lifecycle acknowledgements echo this opaque id instead of reconstructing identity from playlist text or selected indexes; this avoids false rejection when `Music.slk` comma lists normalize differently, a random initial song is not index 0, or an undecodable entry falls through to a later path. Reliable client commands are:

| Client command | Meaning |
|---|---|
| `music_selected <session> <index> <position_ms> <played_mask>` | selected/advanced to a playable track; updates retained exact index, one-pass progress, and start/seek position |
| `music_snapshot <theme_session> <restore_session> <index> <position_ms> <played_mask>` | theme has suspended an ordinary session at this audible position and one-pass progress |
| `music_finished <session>` | one-pass/theme/deferred-map session reached its lifecycle boundary |

The Warcraft game module resolves each recipient's skin before serialization. `GetLocalPlayer()`-scoped JASS uses `currentplayer`; global calls update/send each game-client slot independently. Reliable command ordering lets the client finish an old session, start the replacement locally, send `music_finished` for the old id, then `music_selected` for the replacement; the server commits the lifecycle transition before accepting the new selection. Stale ids are ignored after a newer session supersedes them.

## Important Files

| File | Role |
|---|---|
| `games/warcraft-3/game/audio/g_music.c` | Warcraft JASS music state, skin/SLK resolution, per-recipient sync |
| `games/warcraft-3/game/audio/g_audio_duration.c` | synchronous WAV/MP3/Ogg/FLAC metadata duration for `GetSoundFileDuration` |
| `games/warcraft-3/game/player/g_commands.c` | internal client acknowledgements for natural music state transitions |
| `games/warcraft-3/game/api/api_sound.h` | Music native implementations |
| `games/warcraft-3/game/core/g_metadata.c` | Typed `Music.slk` loading |
| `games/warcraft-3/game/hud/hud_write.c` | map override plus race/default/versioned skin lookup |
| `common/shared.h` | generic `musicCommand_t` presentation commands |
| `common/common.h` | `svc_music` network opcode |
| `client/cl_parse.c` | `svc_music` decode |
| `client/cl_music.c` | playlist, menu source, user gain/enable, optional FFmpeg decode, seek/fade/EOF handling |
| `games/warcraft-3/menu/menu_main.c` | `GlueMusic` / `ChatMusic` skin selection and menu-source lifecycle |
| `games/warcraft-3/menu/screens/options_menu.c` | Music checkbox/slider -> archived client cvars |
| `sound/s_local.h`, `sound/s_sound.c` | independent long-form PCM stream mixer |
| `client/cl_movie.c` | movie/music suspend interaction |

## Compatibility Assumptions And Remaining Gaps

Open Work Work now implements three behaviors as explicit **best-evidence compatibility assumptions**, rather than leaving internally inconsistent placeholder behavior: `random=true` randomizes the initial song only and then proceeds sequentially; explicit `PlayMusic` is a one-pass override that returns to map music; and thematic music restores the interrupted track at its client-observed audible position. These choices are documented hypotheses and should change if direct retail measurement contradicts them.

The remaining unresolved areas are:

- codec seeking is millisecond/stream-time based rather than sample-exact; the consumed-frame snapshot identifies what the mixer heard, but FFmpeg may decode from an earlier seek boundary.
- the continuously advancing ordinary playback head is reported when tracks are selected and when thematic music snapshots it, not every frame; a save taken during ordinary music can therefore resume from the last reported start/seek rather than the exact current millisecond. A synchronous save-time client query would require an explicit prepare/acknowledge phase and is intentionally not faked.
- the in-game F10 Options Sound page now reuses the archived local music/SFX preferences; Ambient/Movement/Unit/Subtitles/environment/positional category controls remain disabled until their underlying routing is implemented.
- builds play MP3 music through FFmpeg or, without it, minimp3 (`BZ_MUSIC_MP3`); other compressed formats need FFmpeg. `GetSoundFileDuration` does not share that limitation because it reads metadata in the game module.

## Verification

`tools/oww.py test music-mp3` checks the gain, stop, and fade controls with generated audio. The `sound-music.j`
probe supplies equivalent controls for recordings with original game data.

Build with music decoding:

```bash
make FFMPEG=1
```

Useful behavioral cases:

1. Start a Human campaign map whose generated script calls `SetMapMusic("Music", true, 0)`; music should begin after connection without requiring a later trigger.
2. Repeat with another race and confirm the playlist follows that player's `war3skins.txt` section.
3. Exercise `SetMapMusic(..., true, 0)` with at least four tracks; note the random initial entry, then confirm subsequent EOF transitions advance sequentially and wrap.
4. While a map track is playing, call `SetMapMusic` with a different list; the audible track should finish before the new list starts. Repeat with `ClearMapMusic`; the audible track should finish and then stop.
5. Start map music, call `PlayMusic` with a multi-track list, and let the explicit list complete; each playable explicit track should occur once in sequential order from the random initial entry, then map music should return.
6. Start explicit or map music, note the audible timestamp, play a thematic track, and let it reach EOF without calling `EndThematicMusic`; the interrupted track should return at approximately the same audible position.
7. Repeat the thematic test with an early `EndThematicMusic()` and with a `war3mapSkin.txt` `[CustomSkin]` music override.
8. Exercise `PlayMusicEx` with a nonzero start position and fade-in.
9. `StopMusic(false)` then `ResumeMusic()`; the same track should continue rather than select the next track.
10. Call `StopMusic(true)` during steady playback and during a `PlayMusicEx` fade-in. Volume should ramp from its current gain to silence over approximately one second, and `ResumeMusic()` should continue the same track.
11. Call `GetSoundFileDuration` for representative retail WAV and MP3 assets and compare the returned milliseconds with an external media-info tool; malformed/missing files should return `0`.
12. Enter the main menu/options/game-setup screens: `GlueMusic` should persist across ordinary glue navigation, `ChatMusic` should replace it in game setup when authored, and starting gameplay should clear menu music before map music takes ownership.
13. In Options -> Sound, move the Music slider; `s_musicvolume` should update immediately, zero should pause rather than advance the current menu/game track, and raising it should resume it.
14. Play a pre-rendered movie while music is active; movie audio should play alone and music should resume afterward.
15. Build without `FFMPEG=1`; maps should still run without a music-decoder/link dependency, and `GetSoundFileDuration` metadata queries should still work even though compressed playback is silent.
