# Cherry Native 1.0.4 (build 282)

Base: 281 (`083111f8ae`), branch `evolved-282`. Game: Ocarina of Time (`0400486024DEC000`, v131072). **No new Prepare is needed.** The shader identity is unchanged.

Kept as they were:
- the three 281 presets; Fidelity 30 loses nothing (Precisa occlusion, Dock 0.67x, distance 120, mesh on);
- `PUSH_DELTA=1`, the selectors and the 280 main ADPF session (span);
- ground plants and stones, distances, 0.67x / 0.5x, the system-driver compatibility mode;
- the mesh across conditions, scoped barriers, producer order and single overlay;
- the brand, package, signature and library names.

Not touched: Switch 1 / Peanuts, Prepare and covers.

## Items

| Item | What was done | Files | Keys (default) |
|---|---|---|---|
| 1 Busy wait | While the mode is on, `vk-replay` and `vk-enc` spin instead of sleeping when they wait for the GPU: they poll with `yield`, and call `sched_yield` every 64 polls. They never use `nanosleep`, a futex or a Vulkan wait with a timeout. After 50 ms a wait goes back to blocking. The mode is decided once a frame from the GPU p50 of the last 60 frames against the cap and from the replay core's clock. The option "Manter CPU acordada" (Automático / Desligado / Sempre) is in the panel and in Game settings. Unit test: `t_android_busywait`. | `vka_busywait.h` (new), `vka_perf.c`, `vka_dev.c`, `vka_exec.c`, `vka_worker.c`, `ZeldaOptions.java` | `DM_VK_BUSY_WAIT` 1 on OoT (live) |
| 2 Game Mode | `android:appCategory="game"` was already in the manifest. Added `res/xml/game_mode_config.xml` (performance and battery modes, no ANGLE) and its `meta-data`. `GameState` is set on every run, not only Performance 60: `MODE_CONTENT` (loading) at start, then `MODE_GAMEPLAY_INTERRUPTIBLE` at the first frame (Performance 60 keeps 273's uninterruptible state). The system mode is read with `getGameMode`. No new permissions. | `AndroidManifest.xml`, `game_mode_config.xml`, `GameActivity.java` | — |
| 3 `uclamp` removed | `DM_VK_UCLAMP_MIN`, the separate ADPF session for the replay and encoder threads, and the `cpu clamp` line are gone. The replay core's clock is now in the `busy wait` line. | `vka_perf.c`, `vka_ctl.c` | — |
| 4 Graphics pipeline ADPF | See "Graphics pipeline ADPF refusal". The report gives CPU (the replay's recording time) and GPU (busy time) separately through `reportActualWorkDuration2`. The total is still the 280 value. | `vka_perf.c` | `DM_VK_ADPF_PIPELINE` 1 |
| 5 Previous-frame occlusion | In mode 1 the counted report is written with the **previous frame's** count for its address as the replay reaches it (1 the first time). The query still runs every frame, and its count goes to a table (`vka_occlat.h`). Render conditions are evaluated on the CPU at replay time (`rc_known`, reading the record), so they also see that count with no wait. Unit test: `t_android_occlat`. | `vka_exec.c`, `vka_occlat.h` (new) | `DM_VK_OCC_LATENCY` 1 (live) |
| 6 Texture pool reads | The time spent, the waits and the thread are measured. The 281 log's "every slot waiting" was the **label of the put-off count**, not a wait: no thread waits on a readback unless `DM_VK_POOL_EAGER=1`. With `DM_VK_TEXPOOL_ASYNC=1` it does not wait even then, except for the very first readback. If the new line shows less than 0.1 ms a frame, the code stays as it is (rule 6). | `vka_tex.c`, `vka_exec.c` | `DM_VK_TEXPOOL_ASYNC` 1 (live) |
| 7 Slow dispatches | See "Cause of the storage memo's 0 hits". Buffers now resolve their whole range from the segment that holds them, cached by (address, length) and tied to the segment map's generation (`vka_runcache.h`). The `slow dispatch` line splits buffers into lookups, driver segments, raw memory table and other, and names the largest as the cause. Unit tests: `t_android_runcache` (same result as a page-by-page walk) and `t_android_vsmemo` (invalidation). | `vka_tex.c`, `vka_vsmemo.h`, `vka_runcache.h` (new), `vka_draw.c` | `DM_VK_TEX_MEMO_STORAGE` 1, `DM_VK_BUF_RUN_CACHE` 1 |
| 8 Key cache by stamps | See "Item 8 result". | `vka_drawcache.h`, `vka.h`, `vka_draw.c`, `t_android_drawcache.c` | `DM_VK_DRAW_CACHE` 1 |
| 9 Counters with occlusion off | The samples-passed report is written as 1 and dropped as the first step of the replay, **before** the record profile (`rp_mark`). 281 dropped it after, so it was still counted in `counters 0.54`. | `vka_exec.c` | `DM_VK_OQ_CPU_WRITE` 1 |
| 10 Memory | See "What uses the memory". | `vka_perf.c`, `vka_tex.c`, `vka_shader.c`, `vka_dev.c` | `DM_VK_MEM_LEVEL` |
| 11 GPU profile on a spike | A frame above 1.5× the p50 and 20 ms requests one capture through the button's path. That captures the next frame, because the button's capture cannot go back in time. At most one every 2 minutes and 3 a session. Log: `gpu prof spike: frame N GPU X ms (p50 Y)`. It appears only when a capture is made, not every 300 frames. | `vka_perf.c`, `vka_gprof.c` | `DM_VK_GPUPROF_SPIKE` 1 on OoT (live) |
| 12 Safe cache writes | `fflush` and `fsync` before the `rename` in `pc_write_atomic` (pipeline cache, its `.lib` stamp, the prewarm list) and in `unf_write`. Leftovers from an interrupted run are now discarded with a normal line, not `[RED]`. Log every 300 frames: `pipeline cache: N entries, M discarded as incomplete`. | `vka_pso.c` | — |
| 13 Stubs | `nvnWindow(Builder)Set/GetAcquireTimeout` exist: the setters keep the value per object, and the getters return it (`UINT64_MAX`, no timeout, by default). The present does not wait on it. `mtl_vbuf_stats` is now one normal line per session, not `[RED]`. | `hle_nvn.c`, `nvn_protos.h`, `android_stub.c` | — |
| 14 Version | versionName 1.0.4, versionCode 282. APK `CherryNative-1.0.4-282-arm64.apk`. Label `Cherry Native 1.0.4 · 282@<commit>`. | `gradle273.py` | — |

### Item 1: wait points changed

| Point | Before | Now (mode on) | Log site |
|---|---|---|---|
| Command buffer slot (`slot_ready`, own fence) | `vkWaitForFences` | `vkGetFenceStatus` spin | slot |
| Command buffer slot (timeline fence) | `vka_wait_done`: `pthread_cond_timedwait` | spin on the completion counter | slot |
| Submission fences (`vka_wait_done`, every caller on these threads) | `pthread_cond_timedwait` | spin on the completion counter | fence |
| Timeline (`vka_tl_wait`) | `vkWaitSemaphores` | `vkGetSemaphoreCounterValue` spin | fence |
| Flow waits between queues (the worker parked, `vka_worker.c`) | `pthread_cond_timedwait` of 1 ms | unlocked spin for that millisecond, until a job or a signal | flow |
| Present ticket (`vka_present_fill` on the worker) | the fence waits above | the same spins | present |

### Graphics pipeline ADPF refusal (item 4)

- **What is logged now:** the error code and the full list of tids. Then each thread is tried in a session of its own, and the session is rebuilt from the threads the system accepts. The `adpf` line shows `session graphics-pipeline/plain (threads T, refused R: reason)`.
- **Probable cause (to confirm in the log):** the platform limits graphics-pipeline threads (API 36 config). A thread it does not count as frame work, or one beyond its limit, makes the whole call fail. Before, one refusal threw away the pipeline session for every thread.

### Cause of the storage memo's 0 hits (item 7)

- **Cause:** 281 validated each entry against the registry's generation `g_tgen`. `unref_locked` raised it on **every reference let go, even when the image stayed alive**, many times a frame. So the memo never hit.
  - The same generation also emptied the sampled-texture memo (`vm_hit`). That is the "full texture lookup of each image" behind `1c2548f4c2ad048a` (7.1 ms).
- **Two fixes:**
  - `g_tgen` now moves only when the image is actually released (its last reference).
  - The storage memo checks the texture's serial, the live image object and its `VkImage` under the registry lock, with no global generation.
- **View creation:** the views made at the dispatch (`f8965bff…`, 39 at a time) come from those misses, and are now served by the same memo.
- **Target:** hits above 80 %; the line shows hits and misses per window.

### Item 8 result

- **What changed:** the cache's inputs are now the stamp `vka_dstate.s_pso`, raised by every record the key reads (programs, bound state, depth clamp, rasterizer discard). Two fields the prepass edits without a record are compared by value. The inputs went from about 700 bytes to 272.
  - A hit copies only the part of the key that `vin_build` does not write.
- **Test:** `t_android_drawcache` still gives every key equal to one built from scratch.
- **Not decided yet:** whether the cache stays on can only be told from the phone's `images+pass+key` (target below 0.35 µs).
  - The default stays **on** (`DM_VK_DRAW_CACHE=1`).
  - If the line shows 0.52 µs or more, set `DM_VK_DRAW_CACHE=0` (live). Making that the default is a one-line change in `vka_draw.c` (`VKA_ENV("DM_VK_DRAW_CACHE", 1)`).

### What uses the memory (item 10)

- **The line:** every pace window, `memory: level L; RSS R MiB = guest G + arenas A + staging S + images I + pipelines P + vk buffers B + native heap N + other O; MemAvailable W MiB`. The parts come from:

| Part | Source |
|---|---|
| RSS | `smaps_rollup` |
| guest | the guest's placed Vulkan memory |
| arenas | static blocks |
| staging | per-submission scratch, uploads included |
| images | the image cache |
| pipelines | last saved size of the pipeline cache |
| vk buffers | counted inside guest and arenas, so 0 |
| native heap | `mallinfo` |
| other | the rest, including the driver's own mappings |

- **Low End now:** RAM saver Strong, upload staging at 32 MiB (was 64), no prewarm (which compiled the whole list into memory at start), and the 2,048 MiB image cache limit.
- **Why Low End was larger in 281:** we cannot tell without the split. Low End was 0.5x and had minimum plants, but its RSS (9,089 MiB) was larger than Normal's. The new line shows which part grows. If it is `other` (the driver's mappings) or `guest`, it cannot be reduced without touching Prepare or the game's memory.
- **Under pressure:** with `MemAvailable` below 1,024 MiB, the native heap is released (`M_PURGE`) and the image cache is held at three quarters of its use until memory returns. Log: `memory: pressure, released X MiB`.

### Game Mode (item 2)

On every run the launcher logs `game mode: category game; system game mode M (performance/battery/standard/unsupported); game state calls N`. The result depends on the phone (the RedMagic's game mode).

## Tests run

- **Host (WSL, `GAME=0400486024DEC000`):** all passed.
  - New: `t_android_busywait`, `t_android_occlat`, `t_android_runcache`.
  - Updated: `t_android_vsmemo` (serial / image invalidation) and `t_android_drawcache` (stamps).
  - Others: `t_android_gmem_merge`, `t_android_memu_cond`, `t_android_qsched`, `t_android_memu`, `t_android_auto`, `t_detail`, `t_android_resscale`.
- **JVM:** `Evolved280Test` (19 option values, including "Manter CPU acordada"), `Evolved270Test`, `PipelineCatalogTest` and `EvolvedImportJvmTest` pass.
- **Python:** `test_env_switches`, `test_detail_overlay`, `test_advanced_settings`, `test_android_advanced`, `test_android_profile_options`, `test_android_signer`, `test_android_scene_res`, `test_android_res_presets` and `test_android_panel` pass. `env_switches.py --check` and `advanced_switches.py` also pass.
- **Failing before 282 (unchanged):** `Evolved271Test`, `test_android_recommend`, and `t_oot_foliage` (x86). `Evolved272/273Test` stop at `R$string`.
- **Not checked here:** every phone-side target (clocks, FPS, µs, RSS, Game Mode).

## fix1

- **Symptom:** 282 aborted (SIGABRT) every time the game was opened, inside a static constructor of `libnxhost_0400486024DEC000.so` during `System.loadLibrary`, before the game's log was created. The registers held pieces of `[dm] FATAL NVN implementation %s is not in main's name table`.
- **Cause:** item 13 registered `nvnWindowSetAcquireTimeout`, `nvnWindowGetAcquireTimeout`, `nvnWindowBuilderSetAcquireTimeout` and `nvnWindowBuilderGetAcquireTimeout` as normal NVN implementations (`NVN(...)` in `hle_nvn.c`). The host checks every registered implementation against main's name table (`nvn_thunks.S` `_nvn_names`, generated by `gen_protos.py` from the names the game imports) when the library loads (`nvn_init_slots`). The game looks these four up only at run time through the NVN loader, so they are not in that table, and the check called `die`.
- **Fix:** the four stubs were removed, along with their table entries (the `NVN(...)` lines and the `acq_*` table in `hle_nvn.c`) and their prototypes (`nvn_protos.h`). Their run-time lookup goes back to the plain `NVN address lookup of an unknown name` line of 281. The rest of item 13 stays: `mtl_vbuf_stats` is still a normal line, not `[RED]`. Nothing else in 282 changed.
- **Check of 280 to 282:** the only NVN implementations added or changed between `aee4fb0274` (280) and `4e6937d33c` (282) were these four (`git diff`, `+NVN(` lines). No other one was added, and no empty implementation (`g_nops`) was added.
- **Test:** `dm/tools/tests/test_nvn_name_table.py` (new) makes the same check as the host at load. Every `NVN(...)` implementation and every `g_nops` name must be in `_nvn_names`, and none may be in both. It passes on fix1 and fails on 282 with the four names.
