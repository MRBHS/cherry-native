# Cherry Native 1.0.6 (284) — notes

Base: 283 (`2213ad3f6a`), branch `evolved-284`. Reference: `AUDITORIA_283.md`.

No Prepare change, no Switch 1 / Peanuts change, nothing of Fidelity reduced, no uclamp or root. Not run on a phone: no adb was used.

## Part 1: fixes

| Item | What was done | Key (default) |
|---|---|---|
| 1.1 Stamp on content | In `vka_state_op` (`vka_draw.c`), `OP_BIND_TEX/SAMP/IMG` take a new `s_tex[stage]` only when a handle changes (`memcmp` with the slot), and `OP_PUSH_CONST` takes a new `s_push` only when its bytes change. An unset state (`vka_dstate_reset` zeroes the slots) or another program does not need a new stamp, because the segment's fill reads only those handles and bytes (`vka_drv_fill` takes no program). Applies to draws and dispatches. | `DM_VK_STAMP_ON_CHANGE` (1) |
| 1.2 Segment memo ways | `g_dm[stage][bank][8]` with LRU. A stamp match is reused at once. Otherwise the fill is hashed (FNV over 8-byte words) and reused only after `memcmp` of the whole bytes. `drv_memo_reset` still runs every submission (scratch spans). The dispatch c0 is still built every time. | `DM_VK_DRV_MEMO_WAYS` (4; 1 = 283) |
| 1.3 Storage view memo | `vka_vsmemo.h`: 4,096 entries, 4-way sets (LRU), index from a mixed 64-bit hash. Validation unchanged: serial, image object and `VkImage` under the registry lock. Histogram: `empty` (never kept; a seen-bitmap of 65,536 bits tells it from evicted), `evicted`, `dropped`, then the fields. Decision on `vka_tex.c:3310`: **`ser` stays required**, because the hit is validated by the serial (0 = ID not registered). **`g_tver` no longer is**, because with no table the version reads 0 at put and at lookup alike. | `DM_VK_STORAGE_VIEW_MEMO` (1) |
| 1.4 Per-thread ADPF | The worker measures each frame's recording time (`J_SUB` time between two `J_PRESENT`s: `vka_worker_frame_rec_ns`). `tadpf_frame` reports that value, or the previous one when no new frame came; never the 5 s mean. The `tadpf` line shows mean, p90, min and the number of reports. | `DM_VK_THREAD_ADPF` (unchanged) |
| 1.5 Game thread in the main session | `nvnQueueSubmitCommands` calls `vka_perf_game_thread()` once per thread (a weak symbol: the Mac build is unaffected). It joins the main session through `vka_perf_thread`, never the per-thread one (`adpf_owner`). If the session is not made with it, it is made again without it, with one line. Fidelity changes only by adding that tid. | `DM_VK_ADPF_GAME_THREAD` (1) |
| 1.6 Scene filter | `load_f` is now set by a pipeline the recording waited for (`vka_pso_waits` prewarm wait grew by over 1 ms) or by over 16 MB of uploads in a frame. Background pipelines no longer count. The game gives no scene signal the host sees. The other limits stay: p99, 1.4× p50, 3 captures, 10 s apart. | `DM_VK_GPUPROF_SPIKE` (unchanged) |
| 1.7 Readahead | `hle_fs.c` `ReadFile`: `posix_fadvise(WILLNEED)` over the read and up to 8 MB after it, before the `pread`. Linux / Android only. The zstd path is unchanged; packed `.nup` files are served from the decompressed copy. | `DM_FS_READAHEAD` (1) |

## Part 2: measurements (one line per pace window, ~5 s)

| Line | Content | Example |
|---|---|---|
| `[m] fencesync:` | FenceSyncs a frame, % at the end of their submission, records after them (mean, p90) | `[m] fencesync: 3.10 a frame, 35 % at the end of their submission; records after them mean 420 p90 1800 (parts and GPU ms after: not split by the replay)` |
| `[m] signal:` | completion: wait return → `g_done` and `post_run` (mean, p90); game `SyncWait` and `QueueFinish` ms a frame and count | `[m] signal: wait return -> g_done mean 0.041 p90 0.090 ms; post_run mean 0.030 p90 0.070 ms (1500 passes; …); game SyncWait 9.80 ms a frame (2.0 waits), QueueFinish 0.00 ms a frame (0.0)` |
| `[m] present:` | acquire (sleep_until, present_wait), vk-present fence wait and submit, how far behind, window textures | `[m] present: acquire 1.20 ms each (sleep_until 0.80, present_wait 0.40; 300 acquires); vk-present fence wait 3.10 ms, submit 0.60 ms each (300 presents); behind the game up to 1; window textures 3 …` |
| `[m] fstep:` | % of frames in 1/2/3+ vsyncs; ms over 16.7 in the 2+ frames (p50, p90); the late stage | `[m] fstep: 1 vsync 82 %, 2 17 %, 3+ 1 %; over 16.7 ms in the 2+ frames p50 2.40 p90 7.10 ms; late stage in them: recording 12, GPU 30, game or present 9` |
| `[m] barriers:` | full barriers a frame, top 6 sites (file:line) | `[m] barriers: full barriers 180.0 a frame; vka_draw.c:3801 90.0 vka_exec.c:1340 40.0 … (by site, top 6; …)` |
| `[m] memory:` | RSS, image cache limit and use, MemAvailable, PSI events | `[m] memory: RSS 8600 MiB; image cache limit 7575 MiB, used 5200 MiB; MemAvailable 1400 MiB; PSI pressure events 0 this window …` |
| `[m] clock:` | vk-replay core MHz while recording (p50, min) and the game thread's while it submits | `[m] clock: vk-replay while recording p50 4320 min 3532 MHz (38 samples); game thread while submitting p50 3532 min 2400 MHz (19)` |
| `[m] fs:` | MB read, pread and zstd ms, largest read and thread, readahead | `[m] fs: 12.4 MB read, pread 9.1 ms, zstd 6.0 ms; largest 4.2 MB in 3.0 ms (thread 12345); DM_FS_READAHEAD=1` |

Also new: `segment memo:` (ways, draw hit %, hits by way for draws and dispatches, % of binds and pushes whose stamp was kept) next to `dispatch segments:`, and the storage view memo's split histogram in `slow dispatch:`.

## Incomplete or not done, and why

- **M1:** the parts after a FenceSync and their GPU ms are not split. Records after are counted; parts and GPU time would need a hook in the part commit and the slot timestamps.
- **M2:** "GPU end → wake" cannot be measured: the GPU's timestamps are not on the host clock (no calibrated timestamps, `mtl_gpu_span` returns 0). The line measures from the wait's return.
- **M3:** "present → next vsync" is not measured (no display timing is read).
- **M4:** the late stage is an approximation: the worker's last frame recording time, and the newest GPU time that is in, 2+ frames old.
- **M5 `[m] guestwait:`:** not done. The guest's address waits need the HLE wait code read and instrumented, which did not fit.
- **M6:** counts per site only. The barriers' GPU time in the profiled frame comes from the existing `vka_gp_mark` in `vka_barrier_at`, shown in the profile report.
- **M7 `[m] pool:` / `[m] upload:`:** not done as new lines. 283's `uploads in recording:` (over 2 ms on vk-replay, the worst one) stays. Pool placement by thread needs `vka_mem.c` instrumented, which did not fit.
- **M9:** the start of the log already has the `image cache limit … MemTotal …` line with the inputs of the formula. The formula itself is in `vka_tex.c` (`vktl_limit`) and is not printed as text.

## Tests

- **Host (WSL):** `t_android_vsmemo` (rewritten: 4 ways, empty / evicted / dropped, 1,200 keys kept 1,193), `t_android_drawcache`, `t_android_busywait`, `t_android_occlat`, `t_detail` and `t_android_qsched` pass.
- **Python:** `test_env_switches` and `test_nvn_name_table` pass. `env_switches.py --check` and `advanced_switches.py` also pass.
- **Build:** release compiled. Not run on a device.
