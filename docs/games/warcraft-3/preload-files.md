# Preload files

`Preload`, `PreloadGenClear`, `PreloadGenStart` and `PreloadGenEnd` write a text file from a map's script. Maps keep
save codes in these files, and the parity probes (`tools/parity/probes/`) write their traces through them, in retail
and in Open Work Work alike, so one probe script measures both.

| Piece | Where |
|---|---|
| The record, the file text | `games/warcraft-3/game/core/g_preload.c` |
| The natives | `games/warcraft-3/game/api/api_misc.h` (`Preload`, `PreloadGen*`) |
| The folder | `GAME_STORAGE_MAP_DATA` (`common/game_storage.h`), `FS_MapDataPath` (`common/common.c`) |
| Tests | `games/warcraft-3/game/tests/t_preload_gen.c`, `tests/test_map_data_path.c` |

## What 1.29.2 does

Measured with a probe map under Wine (the method in [pathing footprint](pathing-footprint.md#measured-in-1292)). The
probe's `main` called `Preload` before and after `PreloadGenStart`, then `PreloadGenEnd` to five files between the
calls:

- **Every `Preload` call is recorded**, from map start, not only after `PreloadGenStart`.
- **`PreloadGenEnd(name)` writes the whole record and keeps it.** A later `PreloadGenEnd` writes the earlier lines
  again with the new ones.
- **`PreloadGenClear`, `PreloadStart` and `PreloadEnd` empty the record.** Recording continues immediately.
  In 1.29.2, `tools/parity/probes/script-boundaries.j` kept the lines after the start, including the one between
  the two automation markers. `preload-end.j` kept only the line after a standalone `PreloadEnd(0.0)`.
  All three calls use the same host guard. Asset loading and timeout scheduling remain unmodeled.
- **The file is `Documents\Warcraft III\CustomMapData\<name>`.** A name with folders (`sub\x.txt`) gets them created.
- **The text is JASS**, with retail's mixed line endings, byte for byte:

  ```text
  function PreloadFiles takes nothing returns nothing\n
  \r\n
  \tcall Preload( "<string>" )\r\n        one line per recorded call
  \tcall PreloadEnd( <seconds> )\r\n
  \n
  endfunction\n
  \n
  \r\n
  ```

- **A backslash in the string is doubled and a quote is left as it is**: `Preload("a\\b\"c")` writes
  `call Preload( "a\\b"c" )`. A quote therefore ends the string early when the file is read back, which save-code
  maps rely on.
- **`<seconds>` is real time since `PreloadGenStart`**, one decimal, the loading screen included: a timer of 2.5 s
  game time started in `main` wrote 2.7. Before any `PreloadGenStart` it is a meaningless large figure.
- Retail also records the files the engine itself loads while the record is open (`Splats\\SplatData.slk`,
  `UI\\TipStrings.txt`, ...), with the same backslash doubling.

## What Open Work Work does

The same, except:

- `<seconds>` is **game time** since `PreloadGenStart` (time since map start before any): the engine is
  deterministic and has no loading screen inside the game's clock.
- The engine's own loads are not recorded; only the script's `Preload` calls are. A probe that filters its own
  lines (the parity probes prefix theirs) reads the same lines from both.
- The folder is the user folder's `CustomMapData/` (`~/.local/share/warcraft-3/CustomMapData/` on Linux). A name that
  is absolute, has a drive, holds `..` or a character no file name may is refused with a line on stderr, and nothing
  is written.
- **The file is the host machine's.** Every retail machine writes its own, so a line built from `GetLocalPlayer()`
  holds that machine's player: a parity probe's `Preload("local=" + I2S(GetPlayerId(GetLocalPlayer())))` wrote one
  line, `local=0`, on the machine (#1402). A per-player argument runs the native once per lane here, and the record
  takes only the lane of the player whose client is the server's own (`G_OnHostMachine`, `api_misc.h`, as for
  [game-cache stores](jass-local-player.md#game-cache-stores-and-syncstored)); a dedicated server records no such
  line. It used to take all 28. Test: `wc3_preload_lanes.*`.
- The record belongs to the map: `SpawnEntities` and game shutdown clear it. Whether 1.29.2's record outlives the
  map was not measured.
- `PreloadGenClear`, `PreloadGenStart` and `PreloadGenEnd` in one player's context reach the record only from the
  host's context too (`G_OnHostMachine`). A save-code map's guest branch (`PreloadGenClear`, `Preload`, `PreloadGenEnd`
  under `GetLocalPlayer()`) used to empty the host's record and write the host's file under the guest's name. Test:
  `wc3_preload_guest.*`. The guest's own file is not written: a guest machine runs no script.
- `Preloader(file)`, which runs such a file back as a script, does nothing yet, and `Preload` loads no asset.
