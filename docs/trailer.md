# One More Game

[Download the Open Work Work trailer](https://github.com/saschb2b/open-work-work/releases/download/v0.21.1/Open-Work-Work-One-More-Game-1080p.mp4)
(1080p MP4, 2:35, 283 MiB) · [English captions](trailer/Open-Work-Work-One-More-Game-1080p.en.vtt)

Save the MP4 and the WebVTT file in the same folder. If your player doesn't pick up the captions
automatically, open the VTT from its subtitle menu.

## Chapter guide

| Time | What to look for |
| --- | --- |
| 0:07 | Two players share an army in a LAN campaign. Each has a separate camera and selection. |
| 0:14 | Daylight and moonlight sweep from classic to enhanced lighting and shadows. Watch the water as the footmen cross. |
| 0:29 | Widescreen controls, mine worker counts, controller shortcuts and Quick Cast. |
| 0:47 | A selection grows from 12 to 24 units, followed by Internet Games and a 12v12 lobby. |
| 0:58 | A player loses the connection and rejoins the same match. |
| 1:07 | The [map browser](map-browser.md) downloads Legion TD Mega. A search for `TD` finds it again on disk. |
| 1:14 | The king defends a lane, ships trade fire, heroes meet at the river and four teams clash. |
| 1:25 | The map editor preview, live observers, Cinema and Tournament view. |
| 1:48 | Eight perspectives on one replay. Switch players, lift the fog, rewind and change speed. |
| 2:06 | The 2,000-unit benchmark opens the final charge. |

The custom maps are **Legion TD Mega 3.44**, **BattleShips PRO 1.187**, **DotA v6.78c** and
**Footman Frenzy v5.0 AI**. The four panels combine separate matches recorded in Open Work Work.
[Compatibility varies by map and version](games/warcraft-3/custom-map-compatibility.md#open-gaps).

The Internet Games list uses sample lobbies. The 12v12 scene shows a LAN host and 23 computer players.
The staged disconnect skips the wait and loading time. The final battle combines the benchmark with
encounters staged for the trailer.

## Editing the trailer

The [v0.21.1 release](https://github.com/saschb2b/open-work-work/releases/tag/v0.21.1) holds the finished MP4.
Keep a working copy under `build/` or outside the checkout.

- Import the [CMX 3600 edit list](trailer/one-more-game.edl) at **30 fps, non-drop frame**, starting at
  `00:00:00:00`. Relink the `OWW1080` reel to the downloaded MP4. The 55 segments cover all 4,644 frames.
  Titles and transitions are part of the picture, and the audio is the finished stereo mix.
- The [chapter markers](trailer/chapters.ffmetadata) use milliseconds. The [YouTube description](trailer/youtube.txt)
  has shorter chapter headings, credits and recording notes. When changing the timing, update both and the captions.
- Import [War Drums](trailer/war-drums.mid) into a MIDI editor with separate instrument tracks. The score runs
  for 86 bars in 4/4 at 133⅓ BPM. Each bar lasts 54 frames. The four custom maps get one bar apiece before
  the split screen. The MIDI uses two ports for 22 instrument parts and a guide for the synthesized bass drum.
  The original mix used FluidSynth with FluidR3 GM. The MIDI contains no recorded voices or samples.

The release MP4 has SHA-256 `22d8ce31d6d2bee0d8c338453ed239d83d041393e7b52df49f0eaf6bb213f3c0`.
