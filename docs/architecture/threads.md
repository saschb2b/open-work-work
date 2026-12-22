# Threads

A listen host (single player, the LAN host) runs its local server on a second thread while the main thread
prepares and draws client frames. Simulation and snapshot building stay on one thread. This page records what
runs where, what threads share, how that state is protected and how to check a change against it.

## What runs where

| Thread | Runs |
|---|---|
| Main | SDL events and input, `CL_FramePrepare` (packets from the server, commands to it, console commands, session requests, asset registration), `CL_FrameRender` (`SCR_UpdateScreen`), map loads, save loads, shutdown |
| Server (`server-frame`, `common/main.c`) | `SV_FrameWorker`: reading client packets, one `G_RunFrame` tick when it is due, building and sending snapshots |
| Replay output (`replay-write`, `common/replay_output.c`) | Writes compressed blocks and flushes completed keyframes for one [server recording](replays.md#lifecycle), including dedicated servers and fast-forward runs |
| Audio (SDL) | the mixer callback, as before |
| Sound loading (`sound-load`, `sound/s_sound.c`) | `S_LoadRegistered` at the end of a map's sound registration: up to seven threads beside the waiting main thread read and decode the named sounds, then end ([sound architecture](sound.md)) |
| Asset decoding (`asset-decode`, `renderer/r_async.c`) | Up to four background workers read MPQ/loose files, decode BLP1/STB/PCX textures, and parse/pack MDX geometry off the main thread; the main thread uploads completed payloads to GL within a 2 ms per-frame budget ([async asset loading](async-asset-loading.md)) |
| Game file copies between launchers (`lan-share-host`, `lan-share-copy`, `common/lan_share.c`) | Launcher only. The host's thread waits for a request, hashes and sends files; the receiver's connects, writes and checks them. The launcher's frames read their state through a mutex and atomics ([copying from another launcher](../launcher-lan-share.md)) |

`com_server_worker` (archived; default 1 on Linux, Windows and macOS, 0 in the browser, on Android and on iPad)
switches the server thread on. With 0, or for a dedicated server, the loop is the old serial one: `SV_Frame`, then
`CL_Frame`.

## The main loop

`Main_Frame` in `common/main.c`, with the server thread:

1. Take a finished server frame (`Com_ServerWorkerCollect`): write the control-group checkpoints saves queued, set
   the deferred `paused` cvar. A frame still running is **not** waited for.
2. If no server frame is running, free the cvar strings `Cvar_Set` replaced meanwhile and handle what the last frame
   requested (`SV_ProcessPendingRequests`: map change, quit).
3. `CL_FramePrepare`, while the server frame may still be running.
4. If no server frame is running, post the next one with all the time that passed since the last post
   (`server_worker.owed`). Otherwise the time keeps adding up.
5. `CL_FrameRender`.

So the client never waits for a slow tick: it keeps drawing the last snapshot it has and picks up the next one when
it arrives, like a LAN guest. A tick of 60 ms used to freeze the host's picture for 60 ms ten times a second.

The server thread is used only when `Com_ServerWorkerWanted` (cvar on, not dedicated, not an Internet session,
not `com_fast_forward`) and `Com_ServerWorkerReady` (the local client is in the world: `CL_LocalServerWorkerReady`,
`SV_LocalClientReadyForWorker`, no SC2API controller). Signon, loading screens and map changes run serially.
Fast-forward stays serial because it promises one tick per loop. The multiplayer start hold
(`SV_HoldForLoadingPlayers`) runs in every server frame, on whichever thread runs it; while it holds, the host gets no
snapshots and stays on the loading screen, so the server is still on the main thread until every player has loaded.
The loading screen's own state (`cl.loading_waiting`, `cl.loading_alternate`) is the client's alone.

## Waiting for the server frame (joins)

The main thread may touch server state only between server frames. Every main-thread path into the server calls
`Com_ServerWorkerJoin()`, which waits for a running frame and settles it as in step 1; on the server thread it does
nothing.

| Path | Where it joins |
|---|---|
| Any console command, bind, `com_cmdfile` line, menu command | `Cmd_ExecuteString` (`common/cmd.c`) |
| Shutdown, map, lobby, load, init | `SV_Shutdown`, `SV_Map`, `SV_StartLobby`, `SV_LoadGame`, `SV_Init` |
| Cinematic pause, session transitions, local session requests | `SV_SetPaused`, `SV_ExecuteSessionTransition`, `SV_RequestSession` |
| Session mailbox (movies, transitions the game asked for) | `CL_TakeServerSessionRequests` skips while `Com_ServerWorkerBusy()` |
| The worker turned off, an Internet session, fast-forward | `Main_Frame` waits at step 1 |

A new function the client calls into `server/` must join first, or work only on state the server thread never
touches. A new periodic client read of server state must not exist: the server talks to the client through packets.

## Shared state and its protection

| State | Users | Protection |
|---|---|---|
| MPQ archive stream, sector buffer, lookup cache (`common/mpq.c`) | renderer and menu load assets; the game reads map files, SLKs, scripts | `sysMutex_t lock` in each `mpqArchive_t`. The engine, renderer, game and menu each link their own copy of `mpq.c`, so the lock lives in the archive, not in a static. Open file handles belong to one thread. A sector-compressed read holds the lock only while it reads the compressed bytes and unpacks them into its own buffer after, so readers of one archive decompress side by side; stored and single-unit reads stay whole under it |
| Search path: `archives[]`, `priority_archive`, map sources (`common/common.c`) | every `FS_*` lookup | `fs_lock`. Archives are added and removed only while the server runs serially |
| `FS_ReadFile` empty-placeholder fallback | both | Used to clear `priority_archive` for a nested read; now an argument (`FS_ReadFileLayered`) |
| Cvars (`common/cvar.c`) | both read; both create; `Cvar_Set` from both | `cvar_lock` in every public function. While the thread exists (`Cvar_SetConcurrent`) a replaced string is retired, not freed, and freed at step 1, so a `Cvar_String` pointer stays valid through a server frame |
| `paused` cvar | the game pauses on the server thread | Deferred: `SV_SetPaused` on the server thread records it, step 1 sets it (`SV_ApplyDeferredPauseCvar`) |
| SLK scratch pools (`games/warcraft-3/sheet/sheet.c`) | renderer and game parse SLKs | `sheet_pool_lock` around `Stb_SlkLoad*` |
| Loopback queues (`common/net.c`) | server sends snapshots, client sends commands | Spinlock per queue (already there) |
| `Netchan_Transmit` packet buffer | both sides transmit | One static buffer per `NETSOURCE` |
| `Netchan_OutOfBandPrint`, `NET_AdrToString`, `MSG_ReadString2` scratch | both | Heap buffer, thread-local buffers |
| Game random numbers | game | Own generator `G_Rand`/`G_SeedRandom` (`g_utils.c`) instead of libc `rand()`, which the renderer's particles also draw from and which Windows keeps per thread |
| Control-group checkpoints of a save | saved on the server thread, written by the client | Queued (`Com_CommitLocalCheckpoint`), written at step 1 |
| `Com_Error` in a server frame | raised on the server thread, handled by the main thread | The server thread's own abort frame (`com_abortframe` is per thread); the code and text go back with the call and `Com_ServerWorkerCollect` raises them again on the main thread ([errors](runtime.md#errors)) |
| Sound listener | main thread sets it, the mixer reads it | `S_Lock` (ThreadSanitizer found the unlocked write; it predates the server thread) |
| Resident texture cache (`renderer/r_texture.c`) | main thread inserts/evicts; `asset-decode` workers probe via `R_TextureIsCached` | Leaf lock `r_image_cache_lock`; `R_CancelAsyncLoads` drains active workers before map/scope changes or shutdown |

Lock order: `sheet_pool_lock`, then `fs_lock`, then `cvar_lock` or an archive lock. `FS_ReadFileAll` picks its
layers under `fs_lock` and runs the callbacks without it, so a callback may parse an SLK.

`common/sys_lock.h` is the lock: a recursive mutex on `pthread_mutex_t` or a Windows SRW lock, statically
initialised with `SYS_MUTEX_INIT`, header-only so every module's copy of `mpq.c` locks the same way.

## Replay output

`Replay_Begin` opens the file and writes the initial header synchronously. A server recording then starts its
own SDL worker, independent of `com_server_worker`. A guest and direct `Replay_Create` callers keep synchronous
output. If a worker cannot start, the recorder logs why and continues synchronously.

The producer alone runs zlib. Each of the 16 slots holds a copy of up to 64 KiB of compressed output or a
zero-length flush request. The worker keeps the head occupied until the write or flush finishes and releases
the mutex during I/O. If all slots are occupied, the producer waits for one to become free. This bounds memory
at 1 MiB of payload per server recording without dropping records or borrowing game buffers.

`Replay_Close` queues the output of `Z_FINISH`, signals the worker to drain and joins it before seeking back
to mark the header complete. A failed write or flush wakes a blocked producer and fails close, even if the
last block failed while the producer was stopping. `Replay_End` then removes the failed part and leaves the
previous replay in place. Successful close precedes rename and autosave.

Run `python3 tools/oww.py test server-net 'server_replay*'`. The output tests lock one file while a second
writer finishes, compare a long stream with synchronous output and exercise disk errors on Linux. The crash
test joins the worker without finishing zlib or issuing another flush, then copies the partial file. Counting
server frames alone cannot establish that the worker has run, especially on one CPU.

## Determinism

The simulation order is unchanged: the game runs one tick at a time, on one thread. Client commands reach it
through the loopback queue in the order they were sent, read at the start of the next server frame. The game's
random numbers now depend only on the seed and the simulation (see the table); the seed is taken from the clock
once per run (`G_InitGame`), `SetRandomSeed` and the SC2API seed set it, and in-engine tests start from seed 1.

## What stays single-threaded

- **The server frame.** Unit thinks and movement (`entities`, about 90% of a tick at 2,000 units), pathing, fog of
  war, scripts and snapshots run one after another on the server thread. A tick over 100 ms still slows game time.
  Snapshot building per client and fog per player could run in parallel but are small (measurements below); the
  entity pass is order-dependent.
- **Rendering**, input and asset loading, on the main thread.
- **Map and save loading**, signon and the loading screen: serial.
- **The simulation and client loop together** on dedicated servers, in Internet (EOS) and SC2API-controlled
  sessions and in `com_fast_forward` runs. Replay output still has its own worker.

## Measurements

Release build, Intel Core Ultra X7 358H (16 cores), Arc B390, hidden 1280×720 window, VSync off, `com_maxfps 0`,
`tools/make_stress_map.py --cap N --wave 20` (Lost Temple, four players spawning until N units are alive). Median
and 10th percentile of the one-second `SCR_FPS` samples after the first minute, mean `wc3_frame_profile` tick.

| Units | Frame cap | Server | Host FPS median | 10th percentile | Tick average |
|---:|---|---|---:|---:|---:|
| 1,000 | none | main thread (`dev` before this change) | 299 | 261 | 16.4 ms |
| 1,000 | none | main thread (`com_server_worker 0`) | 315 | 251 | 16.9 ms |
| 1,000 | none | own thread | 427 | 394 | 30.6 ms |
| 2,000 | none | main thread (`dev` before this change) | 116 | 59 | 60.0 ms |
| 2,000 | none | main thread (`com_server_worker 0`) | 145 | 92 | 49.2 ms |
| 2,000 | none | own thread | 277 | 238 | 57.3 ms |
| 2,000 | 120 | main thread (`com_server_worker 0`) | 68 | 52 | 46.2 ms |
| 2,000 | 120 | own thread | 120 | 120 | 56.1 ms |

With one thread every tick holds the picture: at a 120 cap a 50 ms tick ten times a second leaves time for about 60
frames. With the server thread the host draws at the cap.

The tick itself varies by 10–20% between runs, because the crowds form differently (the seed now comes from the
clock); that is the whole difference between the two main-thread rows at 2,000 units. Beside the renderer it is still about 20% slower than alone (two runs at 1,000 units: 31 and 25 ms against
16–17 ms; 56 against 46 ms at 2,000 with the cap). Locks are not the cause: a counting build saw about 22,000
`cvar_lock` acquisitions a second, 50–100 of them contended, and no file lookups during play. Pinning the game to
the four performance cores (`taskset -c 0-3`) gave 25 ms. Two busy cores and a busy integrated GPU share one power
budget, cache and memory bandwidth on this laptop; the tick stays far below the 100 ms budget at 2,000 units.

Snapshots and packet reading on the server thread cost about 2.5 ms per tick for the one local client
(`server_worker_ms` minus ten ticks); fog of war is about 1 ms per tick at 2,000 units (`wc3_frame_profile`).

## Checking a change

```bash
make test-renderer-frame test-commands test-server-net   # scheduler, joins, archive and cvar threads
build/bin/openwarcraft3 ... +set com_profile 1           # COM_FRAME: server_worker_ms, async=1 when posted
build/bin/openwarcraft3 ... +set com_server_worker 0     # the serial loop, to compare
```

`test-commands` reads the same MPQ files from two threads and creates cvars from two threads; without the locks the
first returns mixed bytes and the second corrupts the heap.

ThreadSanitizer finds what the tests do not cover. In a scratch copy of the tree (it needs its own build):

```bash
make -j BUILD=release CC="gcc -fsanitize=thread -g" build
TSAN_OPTIONS="log_path=/tmp/tsan history_size=4 report_signal_unsafe=0" build/bin/openwarcraft3 -data "$WC3DATA" -roc \
  +set vid_hidden 1 +set cl_camera_edge_scroll 0 +set com_cmdfile /tmp/cmd.txt +map 'Maps/(4)FrenzyStress1000.w3m'
```

and feed it `pause`, `save x`, `load x`, `map ...` through the command file. The 1 December 2026 runs reported only
a race inside Mesa's own driver thread (`libgallium`) and the sound listener (fixed). The game runs at about 20 FPS
under it.

See also: [runtime](runtime.md) (startup and session requests), [server](server.md) (the server frame),
[long spawn games](../games/warcraft-3/long-spawn-games.md) (the stress map),
[ARM worker experiments](../games/warcraft-3/parallel-work-investigation.md) (earlier fine-grained workers).
