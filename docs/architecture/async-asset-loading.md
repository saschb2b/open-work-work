# Asynchronous model and texture loading

Mid-game first-sight unit spawns, spell effects, and UI icons arrive as `svc_configstring` updates on the main thread
(`CL_UpdateConfigString`). Decoding MPQ archives, BLP1 JPEG mip chains, and MDX geometry synchronously stalled the main
thread during gameplay — measured at ~126–240 ms of CPU in DotA 6.83c (#2308) and 231 ms of main-thread `CL_FramePrepare`
time in a 30-unit burst.

Since protocol 83 the names come at the map's start ([named media](named-media.md#named-is-not-loaded)) and a file loads
when something first shows it (`CL_Shown` → `CL_LoadNamed`), in the way described here.

## Measured in 1.29.2

Measured under Wine with `tools/oww.py retail` using two probes (`first_sight_probe.j` and `preload_end_probe.j`), taking
advantage of retail 1.29.2's `PreloadGenStart` / `PreloadGenEnd` trace (which records every file the engine opens and
writes real-time `PreloadEnd(seconds)`):

- **First-sight `CreateUnit` loads synchronously inside `CreateUnit`.** Spawning a unit mid-game immediately opened its
  `.mdx`, all `.blp` textures, PREM child models, command-button icons, shadow texture, and `_portrait.mdx` regardless of
  fog or camera visibility. A 12-unit unseen burst at `t=1.0s` pushed retail's wall-clock `PreloadEnd` to `1.3` s (+0.2–0.3 s
  hitch), while subsequent 1.0 s intervals advanced by exact 1.0 s with zero render-time file loads.
- **`CreateUnit` + `RemoveUnit` in `main()` preloads everything.** Spawning `Hmkg` again at `t=1.0s` opened zero files.
- **`Preload(path)` + `PreloadEnd(0.0)` in `main()` preloads the named asset and its textures.** Calling
  `Preload("Units\\Human\\Knight\\Knight.mdx")` followed by `PreloadEnd(0.0)` preloaded `Knight.mdx`, `Knight.blp`,
  `gutz.blp`, and `Dust3x.blp`; only `Knight_portrait.mdx` and command buttons loaded later on `CreateUnit('hkni')`.
  Calling `Preload(...)` *without* `PreloadEnd(...)` did not preload the model during `main()`.

## Architecture

Asset decoding is split into two stages behind the game-neutral renderer (`renderer/r_async.h`, `renderer/r_async.c`) and
the `refExport_t` async hooks (`client/tr_public.h`):

1. **Worker decode (`asset-decode`, up to 4 SDL threads):** reads archive/loose files through thread-safe
   `ri.FS_ReadFile`, decodes BLP1/STB/PCX pixels into CPU mip buffers (`R_DecodeTextureBLP1`, `R_DecodeTextureSTB`,
   `R_DecodeTexturePCX`), and invokes the game renderer's pure-CPU model decoder (`R_DecodeModel` in
   `games/warcraft-3/renderer/r_game_async.c`, calling `R_ParseModelMDLX_CPU` and `MDX_PackBuffersCPU`). Workers skip
   textures already resident in `r_image_cache` via the leaf-locked `R_TextureIsCached` probe and snapshot the active
   archive scope (`assetScopeSnapshot_t`) on enqueue so they never read mutable renderer state.
2. **Main-thread upload (`R_PollAsyncLoads`):** called from `CL_FramePrepare` (`CL_PollAsyncAssets(2.0)`) after
   `CL_ReadPackets`. Uploads completed GL textures and VBOs/VAOs within a 2.0 ms per-frame budget (always completing at
   least one item) and delivers token-guarded callbacks into `cl.models[]`, `cl.portraits[]`, and `cl.pics[]`.

### Lifecycle and fallbacks

- **Cache-hit fast path:** `re.FindCachedModel` and `re.FindCachedTexture` bind already-resident handles immediately on
  the main thread without queuing worker jobs.
- **Optional companion portraits:** `CL_RegisterModelConfigString` queues `*_Portrait.mdx` with `optional = true`, moving
  even the archive existence probe off the main thread. Missing optional portraits resolve to `NULL` without logging or
  caching a placeholder; corrupt portraits failing `re.GetModelInfo` are released so embedded model cameras remain usable.
- **Map load parallelism:** `CL_PrepLoading` and `CL_PrepRefresh` queue all initial models and images into the same worker
  pool and call `CL_FlushAsyncAssets()` at each loading milestone so multi-core decode runs alongside main-thread GL uploads.
- **Screenshots:** `SCR_DrawScreenField` flushes pending async loads before rendering when `CL_ScreenshotPending()` is set,
  keeping scripted captures (`tools/oww.py shot`) identical to synchronous loading.
- **Teardown and invalidation:** `CL_ClearState`, `CL_Shutdown`, `R_RegisterMapAssets`, `R_SetMapAssetScope` (on change),
  and `R_ForgetFile` call `R_CancelAsyncLoads()`, which bumps the job generation, drops queued/ready work, and waits for
  active workers to exit `FS_ReadFile` before archives or caches are torn down.
- **Synchronous fallback:** `r_async_load 0` (cvar default `1`), thread creation failure, or mock renderers without
  `QueueModelLoad` fall back to synchronous `re.LoadModel` / `re.LoadTexture`.

## Measurements

Release build (`BUILD=release FFMPEG=1 WERROR=1`), Intel Core Ultra X7 358H (16 CPUs), Arc B390, hidden window:

| Workload | Metric | Before | After | Delta |
|---|---|---:|---:|---:|
| DotA 6.83c (`ticks 300..1800`, 500 us CPU profile) | `CL_UpdateConfigString` CPU | 55.5 ms | 2.0 ms | -96.4% |
| DotA 6.83c (`ticks 300..1800`, 500 us CPU profile) | Mid-game main-thread load + GL upload (`CL_UpdateConfigString` + `R_PollAsyncLoads`) | 55.5 ms | 14.0 ms | -74.8% |
| 30-unit stock first-sight burst (`first_sight_bench.w3x`, 500 us CPU profile) | `CL_UpdateConfigString` CPU | 61.5 ms | 0.5 ms | -99.2% |
| 30-unit stock first-sight burst (`com_profile 1`, 60 FPS cap, burst second) | `CL_FramePrepare` wall sum (`prepare_ms`) | 231.4 ms | 63.8 ms | -72.4% |
| 30-unit stock first-sight burst (`com_profile 1`, 60 FPS cap, burst second) | Host FPS during spawn second | 45.7 FPS | 57.6 FPS | +26.0% |

In both profiles, BLP1 JPEG decoding (`stbi_*`), MPQ read/inflate (`SFileReadFile` / `inflate`), and `MDX_PackModelGeometry`
dropped to zero samples on the main thread; only the budgeted GL texture and buffer uploads remain on the main thread.

## Tests

- `python3 tools/oww.py test renderer-model 'renderer_async.*'` (and `--asan`): off-thread BLP1/model decode, main-thread
  upload, cache reuse, optional vs. required missing models, mid-flight cancellation, and `r_async_load 0` fallback.
- `python3 tools/oww.py test mdx-texture` (and `--asan`): WC3 `R_DecodeModel` pure-CPU MDLX parsing and missing-file path.
- `python3 tools/oww.py test wc3-engine 'client_async.*'` (and `--asan`): `CL_UpdateConfigString` queueing, cache-hit fast
  path, slot-overwrite token rejection, invalid portrait drop, a file that was only named, and `CL_CancelAsyncAssets`.

See also: [Threads](threads.md), [Campaign loading and asset resolution](../games/warcraft-3/loading-and-assets.md).
