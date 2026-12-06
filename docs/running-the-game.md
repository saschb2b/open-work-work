# Running the game from a script

How an agent starts the game, a menu scene or a map without a person at the keyboard, and gets a picture or a log
back. Tests come first: a launch is for what no test can show (`.claude/rules/testing.md`). The scene and
screenshot workflow is in [rendering-scene-workflow.md](rendering-scene-workflow.md), the diagnostic commands in
[diagnostic-tools.md](diagnostic-tools.md).

## The short way

`tools/oww.py shot [START] [--roc] [--frame N]` (or the `shot` tool of the project's MCP server) does everything
below: hidden window, your data, one captured frame, the log lines that matter. `tools/oww.py doctor` says where
the data comes from.

`tools/oww.py shot` takes `menu`, any `menu_<scene>` command, or a map path (`Maps/(4)LostTemple.w3m`,
`Maps/Campaign/Human01.w3m`); 60 frames are about one second (menus settle by 360, maps by 900). Any scripted run
needs `+set cl_camera_edge_scroll 0`: with the mouse outside the window the camera scrolls into the fog of war and
the world looks black (oww and lan_pair set it). A running game takes console commands from the file named by
`com_cmdfile` (`click <Frame>` works with `OWW_UI_TEST=1`). The game deletes the file once it has run it: write the
next one only after that, since replacing a file it has not read yet drops those commands (a map list that loads for
over a second is enough). On Windows a built program finds its DLLs through `PATH`; start it from Python with
`env=oww.tool_env()`. The project MCP
server in [.mcp.json](https://github.com/saschb2b/open-work-work/blob/dev/.mcp.json) (`tools/oww_mcp.py`) offers `doctor`, `build`, `test` and `shot` as tools and returns the picture
inline; prefer it to hand-rolled launches. Read the picture before saying a visual change works.

## Command conventions

- **Fast-forward bounded simulations explicitly.** `com_frame_limit` counts main-loop iterations, not 10 Hz server ticks. For AI and other long simulation diagnostics, pass `-com_fast_forward` (or `+set com_fast_forward 1`) together with `+com_frame_limit N`; each loop then advances one fixed `FRAMETIME` (100 ms) server tick without wall-clock pacing. Example: `build/bin/openwarcraft3 -data 'data/Warcraft III' -roc -com_fast_forward +map 'Maps/(2)Rivercross.w3m' +com_frame_limit 10000`. Do not use fast-forward for rendering, input, networking, or frame-pacing validation.
- **SDL display modes are opt-in diagnostics.** Pass `-vid_modes` (or `+set vid_modes 1`) to log the available SDL display modes during renderer startup; normal startup omits the list. It is not saved automatically. Plural `vid_modes` controls logging; singular `vid_mode` selects resolution. See [video modes](build-and-renderer-platforms.md#video-modes).
- The `+` prefix (e.g. `+map`, `+menu_main`) is for **command-line arguments only**. It tells `Cbuf_AddLateCommands` to strip the `+` and queue the command for startup execution.
- In code, use the bare command name when calling `Cbuf_AddText` or `mi.Cmd_ExecuteText`: `"map ..."` not `"+map ..."`.
- **Launch UI scenes directly** with a `+menu_<scene>` late command — there is no `+ui` command. Scene names come from the `menu_*` commands registered via `Cmd_AddCommand` in `games/warcraft-3/menu/menu_main.c` (`menu_main`, `menu_options`, `menu_single_player_campaign`, ...). Example: `build/bin/openwarcraft3 -data 'data/Warcraft III' +menu_main`. See [docs/rendering-scene-workflow.md](rendering-scene-workflow.md).
- **Use the engine screenshot command, not desktop capture.** `screenshot` writes `screenshots/shotNNNN.jpg` (JPEG, quality 90). `screenshot N` captures the Nth fully rendered frame after the command executes. From the command line, place it after the map selector and keep `com_frame_limit` larger than the delay:
  ```
  build/bin/openwarcraft3 -data 'data/Warcraft III' -tft +map 'Maps/(4)LostTemple.w3m' +vid_hidden 1 +screenshot 600 +com_frame_limit 620
  tools/oww.py shot 'Maps/(4)LostTemple.w3m'   # the same, with your data from .wc3data
  ```
  Do **not** remove existing screenshots before running — just read the highest-numbered file after the run. Read the JPEG with the `Read` tool and compare it visually against the reference image before reporting the task done. A black or empty frame means the renderer did not reach the game loop; increase `com_frame_limit` or reduce `screenshot N`.
- **Project-owned config/data layout.** Read-only game defaults ship in `games/<game>/share/config.cfg`, installed to `build/share/<game>/` by `make install-share` (a dependency of `make build` and every `run`/`build-run` target). Engine-wide assets (`fonts/`) stay in `share/`. Writable user state (`config.cfg`, `autoexec.cfg`, saves) resolves to `$XDG_DATA_HOME/warcraft-3/` or `~/.local/share/warcraft-3/` on Unix and `%APPDATA%\warcraft-3\` on Windows, falling back to `share/warcraft-3/` when `$HOME` is unavailable. The game name is the `BZ_GAME` define in `games/warcraft-3/game.mk` (`warcraft-3`); resolve it with `FS_BasePath()` / `FS_HomePath()` / `FS_UserPath()` in `common/common.c`, or the `fs_basepath`/`fs_homepath` cvars. See [docs/architecture/runtime.md](architecture/runtime.md).
- **Auto-quit the app with `+com_frame_limit N`.** When running a game for verification, pass `+com_frame_limit 100`
  (or similar) so it exits without manual intervention. Example: `make run ARGS="+com_frame_limit 100"`; `tools/oww.py shot` does this for you.
- `+com_frame_limit N` makes any manual launch exit by itself; `-com_fast_forward` runs simulation ticks without
  wall-clock pacing for AI and long-simulation diagnostics (never for rendering or input checks).
