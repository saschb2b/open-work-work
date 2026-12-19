# Running the game from a script

How an agent starts the game, a menu scene or a map without a person at the keyboard, and gets a picture or a log
back. Tests come first: a launch is for what no test can show (`.claude/rules/testing.md`). The scene and
screenshot workflow is in [rendering-scene-workflow.md](rendering-scene-workflow.md), the diagnostic commands in
[diagnostic-tools.md](diagnostic-tools.md).

## The short way

`tools/oww.py shot [START] [--roc] [--frame N]` does everything
below: hidden window, your data, one captured frame, the log lines that matter. `tools/oww.py doctor` says where
the data comes from. To click, type, cheat and take several shots, give it an [input script](#input-scripts)
instead of writing a driver of your own.

`tools/oww.py shot` takes `menu`, any `menu_<scene>` command, or a map path (`Maps/(4)LostTemple.w3m`,
`Maps/Campaign/Human01.w3m`), or `editor:<map path>` for the map editor on that map (a copy in `--home`'s `Maps/`:
the editor saves in place; its input verbs are the [editor's scripted control](editor/scripted-control.md));
60 frames are about one second (menus settle by 360, maps by 900). Any scripted run
needs `+set cl_camera_edge_scroll 0`: with the mouse outside the window the camera scrolls into the fog of war and
the world looks black (oww and lan_pair set it). A running game takes console commands from the file named by
`com_cmdfile` (`click <Frame>` works with `OWW_UI_TEST=1`). The game deletes the file once it has run it: write the
next one only after that, since replacing a file it has not read yet drops those commands (a map list that loads for
over a second is enough). On Windows a built program finds its DLLs through `PATH`; start it from Python with
`env=oww.tool_env()`. That environment also sets `SDL_AUDIODRIVER=dummy` (unless it is already set), so a game a
tool starts is silent while its mixer still runs; export `SDL_AUDIODRIVER` to hear one. Prefer `tools/oww.py shot` to hand-rolled launches. Read the picture before saying a visual change works.

`tools/oww.py shot START --base [REF]` shoots the scene twice, with this checkout's build and with REF's (default:
the merge-base with `origin/dev`), built in one detached worktree that every worktree shares, the main checkout's
`build/baseline/src`, so only the first baseline build on the machine is a full one; a lock lets one session check
it out, build and shoot at a time, and another waits. With `--do` the script runs on both builds. `tools/oww.py compare A B [C] [--crop x,y,w,h] [--zoom N]` puts pictures side by side
and prints where and how much they differ, in place of a throwaway Pillow script; `tools/oww.py media PR FILE...`
puts them on `pr-media` ([pull requests](pull-requests.md#the-pr-media-branch)).

## Input scripts

`--do "..."` (or `--do-file FILE`; both given, `--do` runs first) replaces the single frame with a script, and
`tools/oww.py retail MAP --do "..."` runs the same verbs against retail 1.29.2, so a parity scene is one script on
both sides. The answer names every shot; a failing step stops the run and names its line.

```sh
tools/oww.py shot 'Maps/(4)LostTemple.w3m' --size 1024x768 \
    --do "wait 2; shot start; console greedisgood 500; drag 380 240 640 440; shot selected; rclick 760 220; wait 3; shot moved"
tools/oww.py retail "$WC3DATA/Maps/FrozenThrone/(4)LostTemple.w3x" --size 1024x768 --do "wait 25" --do-file scene.txt
tools/oww.py shot menu --roc --home "$(mktemp -d)" --do-file tools/parity/scenarios/menu-custom-game.txt
```

Statements are split by `;` or line breaks; `#` starts a comment to the end of its line.

| Verb | Does | Both engines |
|---|---|---|
| `wait S`, `wait Nf` | Seconds (`1.5`) or frames (`90f`), at 60 frames a second | yes |
| `click X Y`, `rclick X Y`, `dclick X Y` | Left, right (an order) or double click | yes |
| `move X Y` | The pointer there, no click | yes |
| `drag X1 Y1 X2 Y2` | Left button held from one point to the other: a box select | yes |
| `key K` | `Escape`, `Return`, `Tab`, `Space`, `F1`..`F12`, arrows, `PageUp`, a letter or digit, `kp0`..`kp9` (the number pad; `key numlock` first), with `ctrl+`, `shift+`, `alt+` | yes |
| `type TEXT` | Text into the focused field (a profile name, a chat line already open) | yes |
| `console TEXT` | A chat line as a player types it: cheats such as `greedisgood 500`, `iseedeadpeople` | yes |
| `shot NAME` | The frame as `NAME.jpg` (ours, beside the log in `build/shots/<time>/`) or `NAME.png` (retail, `build/retail/shots/<time>/`) | yes |
| `cmd TEXT` | Any engine console command (`uidump`, `units`, `status`); its lines land in the log | ours |
| `uiwait FRAME [S]` | Until a menu frame is visible, enabled, interactive and hit at its centre (20 s) | ours |
| `uiclick FRAME` | Click a menu frame by name; fails unless the game answers `UICLICK ok` (tries again while a screen slides in) | ours |
| `mark`, `waitlog S REGEX` | Until a log line after the last mark matches | ours |

- **Coordinates** are pixels of the shot: the window of `shot --size` (1920x1080 unless given) or the screen of
  `retail --size` (1024x768), from the top left. Give both runs the same `--size` for one scene on both.
- **Our engine** runs the script as console commands, frame-exact, once START is on screen (a map's script starts
  after its loading). The input verbs become the scripted-input commands of `client/cl_editor_input.c`
  (`ed_click`, `ed_key`, `ed_type`, ...; the game registers them under `OWW_UI_TEST=1`, which `--do` sets); each
  takes a frame of its own (a click two) on top of the waits. A key's binding runs at once, even while a script's
  `wait` holds the rest of the buffer (`Cbuf_ExecuteNow`). The steps that need an answer (`uiwait`, `uiclick`,
  `waitlog`) cut the script into batches; the run sends each through `com_cmdfile` once the game has `echo`ed the
  end of the one before. The run is bounded by `+com_frame_limit` and a wall-clock timeout from the script's waits,
  and ends the game on every way out.
- **Retail** runs the verbs as XTest input on the run's own Xvfb (`tools/oww_clicks.py`) and takes shots with
  ffmpeg. It runs fullscreen (windowed 1.29.2 maps the pointer wrongly), its waits count from the game's launch,
  so start with one that covers the map's loading (`--do "wait 25"` before `--do-file`), and the run ends when the
  script does. `--driver CMD` stays for what the verbs cannot say.
- **State**: your own user folder can change what a menu shows (the profile list on Single Player). Menu scripts run
  in an empty `--home`.
- `tools/oww_input.py` holds the parser and both runners; `make test-oww-input` checks them against a fake game.

## What sessions leave behind

A session leaves nothing outside its checkout's `build/`. The agent apps make a git worktree per session and none
removes it after the pull request merges; on 2026-12-14 one machine had 123 worktrees of this repository, 99 of them
finished (36 GB), and its disk was 98% full. `tools/oww.py clean` lists what finished sessions left, with sizes and
the reason for each, and removes it with `--yes`:

- worktrees under the apps' folders (`~/.t3/worktrees`, `.claude/worktrees`, `~/.gemini/antigravity/worktrees`,
  `~/.codex/worktrees`, `<main>-codex`) or nested in a worktree's `build/`, whose HEAD is in `origin/dev` or
  `origin/pr-media` or whose branch's pull request merged or closed with HEAD as its head, with an empty
  `git status --porcelain`, no process working inside, no HEAD move in the last two hours, and every nested worktree
  going too. Branches stay. The shared `build/pr-media-upload` and `build/baseline/src` of the main checkout stay.
- the test programs' `<temp>/openwarcraft3-tests-<pid>` folders whose run has ended. Each run holds the lock of its
  folder's `.owner` file and removes the folders of ended runs when it starts (`Test_SweepStale` in
  `shared/test.c`): a run killed by a signal, a timeout or a closing sandbox never reaches `atexit`, and a pid says
  nothing across pid namespaces, while a lock does.
- gcc's `cc*` temp files a day old, and agent scratch under `<temp>/claude-<uid>/` in which nothing changed for a day.

`tools/oww.py media` and `shot --base` keep one checkout each in the main checkout's `build/`, for every worktree
(`tools/oww_shared.py`). `tools/oww.py doctor` warns when the disk of the checkout or of the temp folder is over 90%
full.

## A script owns the games it starts

A script that starts the game, the editor or `openwarcraft3-tests` ends them on every way out: a normal end, an
exception, Ctrl-C, SIGTERM or SIGHUP. Prefer `tools/oww.py shot`; otherwise start the run through
`oww.run_owned` (`tools/oww.py`), which stops the child and everything it started on each of those, and call
`oww.stop_on_signals()` first so SIGTERM and SIGHUP unwind instead of killing Python on the spot. It sends the
child's process group SIGTERM and, after 5 s, SIGKILL to whatever is left of the group, even when the child itself
has ended: a grandchild that ignores SIGTERM outlives its parent otherwise. By hand:

```python
import subprocess, sys
sys.path.insert(0, "tools")
import oww

oww.stop_on_signals()                       # SIGTERM/SIGHUP raise oww.Stopped: every finally below runs
cmd = [str(oww.BINARY), "-data", str(oww.data_dir()), "+set", "vid_hidden", "1",
       "+menu_main", "+com_frame_limit", "600"]  # bounded: it ends by itself even if nothing else works
done = oww.run_owned(cmd, timeout=300, env=oww.tool_env())  # a wall-clock bound too; the game is stopped on timeout
```

With `subprocess.Popen` of your own: `+set vid_hidden 1`, a bounded `+com_frame_limit`, a timeout on every wait,
and `finally: proc.terminate(); proc.wait(5)`, then `proc.kill()` if it is still there. Never `&` a game into the
background from a shell and leave.

The engine backs this up: a hidden run (`vid_hidden 1`) and the test program quit by themselves within about a second
when the process that started them is gone (`com_exit_with_parent`,
[runtime](architecture/runtime.md#runs-that-end-with-their-parent)), so even a SIGKILLed script leaves nothing
running. Set `+set com_exit_with_parent 0` only for a run meant to outlive its script.

A hidden run is also silent: with `vid_hidden 1`, `S_Init` (`sound/s_sound.c`) opens no audio device and logs
`[sound] off: a hidden run (vid_hidden 1) opens no audio device`, for the game, the launcher and the editor alike, so a
script's run never plays music or sounds on the desktop's speakers. Sound then behaves as on a machine without a
device: nothing plays, music tracks do not open, and a sound the game waits on is answered "rejected" at once.
`s_mastervolume` and the other archived sound settings stay as they are; do not `+set` them to silence a run, since a
saved config keeps them. A run that must hear our sound needs a visible window. `tools/oww.py retail` records retail's
own sound from a PipeWire sink and is not affected.

## Command conventions

- **Fast-forward bounded simulations explicitly.** `com_frame_limit` counts main-loop iterations, not 10 Hz server ticks. For AI and other long simulation diagnostics, pass `-com_fast_forward` (or `+set com_fast_forward 1`) together with `+com_frame_limit N`; each loop then advances one fixed `FRAMETIME` (100 ms) server tick without wall-clock pacing. Example: `build/bin/openwarcraft3 -data 'data/Warcraft III' -roc -com_fast_forward +map 'Maps/(2)Rivercross.w3m' +com_frame_limit 10000`. Do not use fast-forward for rendering, input, networking, or frame-pacing validation.
- **SDL display modes are opt-in diagnostics.** Pass `-vid_modes` (or `+set vid_modes 1`) to log the available SDL display modes during renderer startup; normal startup omits the list. It is not saved automatically. Plural `vid_modes` controls logging; singular `vid_mode` selects resolution. See [video modes](build-and-renderer-platforms.md#video-modes).
- **`map` starts a single-player game with no lobby.** The editor's test-play starts maps this way too.
  You take the first User slot. With adjustable settings, the first remaining User or Computer slot gets a Normal
  computer. Maps with fixed settings keep their authored computers and leave the other User slots empty.
  For a different roster or LAN play, set up a lobby first (`lobby_start_local`, `lobby_slot`,
  [X Hero Siege](games/warcraft-3/hero-siege.md#driving-a-run)).
  In a 1.29.2 `-loadfile` Lost Temple probe, logging slot state, controller, difficulty, name and team before
  any melee triggers ran showed WorldEdit on team 0 and Computer (Normal) on team 1. Players 2 and 3 were empty.
  Setting the W3I fixed player settings bit left only WorldEdit. The controller set by `config()` is a default,
  so the Test Map opponent must keep its computer controller through that call for `MeleeStartingAI` in `main()`.
  Worm War also seats a computer on team 1 despite having no melee flag. Monolith keeps four named computers
  with fixed settings (`0xd460`). Clearing just `0x20` empties those slots and seats a Normal computer in slot 1,
  on the local player's team as assigned by the custom forces. Making slot 1 Neutral in both W3I and `config()`
  moves that computer to slot 2. The launch fixtures exercise both settings with the same controller defaults.
- The `+` prefix (e.g. `+map`, `+menu_main`) is for **command-line arguments only**. It tells `Cbuf_AddLateCommands` to strip the `+` and queue the command for startup execution.
- **A command line holds at most 1024 arguments** (`MAX_NUM_ARGVS`): about 250 `+screenshot N +wait N` steps. A longer line is refused with `too many arguments` and exit status 1; put a longer tour into a config file and run it with `+exec <file>` ([runtime](architecture/runtime.md#command-line-arguments)).
- In code, use the bare command name when calling `Cbuf_AddText` or `mi.Cmd_ExecuteText`: `"map ..."` not `"+map ..."`.
- **Launch UI scenes directly** with a `+menu_<scene>` late command — there is no `+ui` command. Scene names come from the `menu_*` commands registered via `Cmd_AddCommand` in `games/warcraft-3/menu/menu_main.c` (`menu_main`, `menu_options`, `menu_single_player_campaign`, ...). Example: `build/bin/openwarcraft3 -data 'data/Warcraft III' +menu_main`. See [docs/rendering-scene-workflow.md](rendering-scene-workflow.md).
- **Use the engine screenshot command, not desktop capture.** `screenshot` writes `screenshots/shotNNNN.jpg` (JPEG, quality 90). `screenshot N` captures the Nth fully rendered frame after the command executes. From the command line, place it after the map selector and keep `com_frame_limit` larger than the delay:
  ```
  build/bin/openwarcraft3 -data 'data/Warcraft III' -tft +set vid_hidden 1 +map 'Maps/(4)LostTemple.w3m' +screenshot 600 +com_frame_limit 620
  tools/oww.py shot 'Maps/(4)LostTemple.w3m'   # the same, with your data from .wc3data
  ```
  Do **not** remove existing screenshots before running — just read the highest-numbered file after the run. Read the JPEG with the `Read` tool and compare it visually against the reference image before reporting the task done. A black or empty frame means the renderer did not reach the game loop; increase `com_frame_limit` or reduce `screenshot N`.
- **Project-owned config/data layout.** Read-only game defaults ship in `games/<game>/share/config.cfg`, installed to `build/share/<game>/` by `make install-share` (a dependency of `make build`, every `run`/`build-run` target and `test-assets`, which `make test-commands` and `tools/oww.py test` build: the editor's tests read `build/share/warcraft-3`, so a run after a pull that added strings never reads an older build's copy). Engine-wide assets (`fonts/`) stay in `share/`. Writable user state (`config.cfg`, `autoexec.cfg`, saves) resolves to `$XDG_DATA_HOME/warcraft-3/` or `~/.local/share/warcraft-3/` on Unix and `%APPDATA%\warcraft-3\` on Windows, falling back to `share/warcraft-3/` when `$HOME` is unavailable. The game name is the `BZ_GAME` define in `games/warcraft-3/game.mk` (`warcraft-3`); resolve it with `FS_BasePath()` / `FS_HomePath()` / `FS_UserPath()` in `common/common.c`, or the `fs_basepath`/`fs_homepath` cvars. See [docs/architecture/runtime.md](architecture/runtime.md).
- **Auto-quit the app with `+com_frame_limit N`.** When running a game for verification, pass `+com_frame_limit 100`
  (or similar) so it exits without manual intervention. Example: `make run ARGS="+com_frame_limit 100"`; `tools/oww.py shot` does this for you.
- `+com_frame_limit N` makes any manual launch exit by itself; `-com_fast_forward` runs simulation ticks without
  wall-clock pacing for AI and long-simulation diagnostics (never for rendering or input checks).
