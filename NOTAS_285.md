# Cherry Native 1.0.7 (285)

Base: `evolved-284` @ `c2750ba49f` (284-fix1). Branch `evolved-285`. versionCode 285, tag `Cherry Native 1.0.7 · 285@<commit>`.
No adb, no phone run: compiled, host tests and APK checks only. Prepare, Switch 1 / Peanuts, Fidelity, uclamp and root are untouched. No new NVN stub.
Every `[m]` line is one line per pace window (~5 s), from counters aggregated in memory.

## A. Regressions

### 1. Per-thread ADPF: "(0 reports)"

**Cause.** `vka_worker.c`, worker loop: 284's M10 edit appended `// (284 M10: ...)` to the `J_SUB` line. That line also held `else if (j.kind == J_PRESENT) { atomic_store(&g_frec_last, ...); ... }`, so the comment swallowed it. `g_frec_last` was never stored, so `vka_worker_frame_rec_ns()` always returned 0. In `vka_perf.c tadpf_frame`, `last_w` therefore stayed 0, and the rule `if (!g_ts_dead && last_w)` never sent a report. The fault was not the initial value: there was never a frame value at all.

**Fix.**
- The `else if (J_PRESENT)` branch is back on its own line.
- `tadpf_frame` now reports at **every present** (`vka_tadpf.h tadpf_pick`):
  1. the frame's recording time (a new sequence and a value above 0);
  2. else the window's value, `vka_rec_ms_now()` (283);
  3. else the session's target.
- A failed `reportActualWorkDuration` no longer kills the session. It is counted and shown with its code.
- The worst case is 283's behaviour (window values).

**Line:**
```
tadpf=on (preset perf60, DM_VK_THREAD_ADPF=-1); target 8.33 ms; reports by source: frame 290, window 10, target 0; send errors 0 (last 0); reported: mean 14.10, p90 16.20, min 9.80 ms (300 reports); replay core MHz now 4320
```

**Test:** `t_android_tadpf`. It runs 600 presents with frame times, without them (window only), with neither (target only) and with nothing at all. Each case must give 600 reports with none at 0. It fails if any report is 0 or missing.

### 2. Readahead

`DM_FS_READAHEAD` now defaults to 0 (`hle_fs.c fs_readahead`). The code stays. Both `[m] fs:` and `285 config:` show the value, e.g. `DM_FS_READAHEAD=0 (default)`.

## B. 284 measurement bugs

### 3. M2: GPU clock on the host clock

**What was wrong.**
- Every host mark of M2 and M4 is `now_ns()`, which is `CLOCK_MONOTONIC` on Android (`hle_os.c now_ns` → `plat_android.c plat_abs_time` → `plat_clock_ns(CLOCK_MONOTONIC)`). The worker's `wns()` and the present code also use `CLOCK_MONOTONIC`.
- 284-fix1 asked `vkGetCalibratedTimestamps` for the DEVICE domain alone and paired it with `now_ns()` read around the call (`vka_exec.c cal_now`). It never took the driver's own host value.

**Fix.**
- `vka_dev.c` lists the device's time domains (`vkGetPhysicalDeviceCalibrateableTimeDomainsKHR/EXT`) and picks one:
  - `CLOCK_MONOTONIC`, used as is;
  - else `CLOCK_MONOTONIC_RAW`, moved onto `CLOCK_MONOTONIC` by reading both clocks side by side (`gclk_raw_to_mono`);
  - else 284-fix1's read.
- `cal_now` takes DEVICE and the host domain in **one** call and keeps the pair with the smallest `maxDeviation`. That value is the deviation shown.
- DEVICE ticks are masked to the queue's `timestampValidBits`.

**Error check.**
- Each calibrated conversion is checked against its completion's processed time on the host (`gclk_check`). A value negative by more than 1 ms, or later by more than 1 s, is an error and is counted.
- A window whose conversions are mostly errors drops the pair for the completions' offset (the fence fallback).
- After 3 such windows the fallback stays for the run.

**Lines.** `285 config: M2 calibration VK_KHR_calibrated_timestamps, host domain CLOCK_MONOTONIC (every host mark: CLOCK_MONOTONIC); display timing off (M3 not available)` and:
```
[m] gpuclock: host domain CLOCK_MONOTONIC; conversions checked against the completions: 0 negative (over 1 ms), 0 over 1 s; calibrated pair rejected 0 times this run
```

**Test:** `t_android_gpuclock`.
- A synthetic GPU timestamp converted with a `CLOCK_MONOTONIC` pair lands within 1 ms of the expected host time.
- So does one converted with a `CLOCK_MONOTONIC_RAW` pair 3.65 s ahead, once moved.
- The raw pair used as is gives 100 of 100 "negative" errors.
- A pair 3.65 s behind gives 100 of 100 "over 1 s" errors.

**Not proven on the device.** Without a run, it is not known whether 284's constant ~3,650 ms came from pairing with `now_ns()`, from a different counter base, or from something else. Either way the error check now counts it, and the rejection replaces the pair with the fallback, so the constant can no longer show as "GPU end → wait return".

### 4. M4 `fstep`

- **Limit by preset.** The limit is the period of the FPS cap (`m4_period`, from `dm_fps_cap_get()`): 33.3 ms at 30 (Fidelity, Low End), 16.7 ms at 60 (Performance).
  - A frame is late when it is past the limit by more than 4 ms.
  - The game, recording and GPU budgets are the same period.
  - The vsync histogram stays.
- **Slot waits count as GPU.** `slot_ready` (the wait for a command buffer slot's GPU work) is timed in `g_slot_wait_ns`. The worker gives each frame its share. It is taken off the recording and added to the GPU.
- **Signal only when valid.** If a frame's GPU end is missing or invalid (`gclk_check` against `g_done`), the frame counts as "not judged", never as "signal".

```
[m] fstep: 1 vsync 2 %, 2 95 %, 3+ 3 %; limit 33.3 ms (the cap's period); 6 frames past it by 4+ ms, over it p50 9.10 p90 16.80 ms; late stage: game 1 (excess 2.00 ms) recording 2 (excess 4.10 ms) GPU 3 (excess 5.20 ms) signal 0 (excess 0.00 ms) present 0 (excess 0.00 ms); not judged 0 (...); slot waits counted as GPU
```

### 5. M1 `fencesync` on the wait side

**Cause.** The game's waits go through `nvnSyncWait` on syncs fenced by `nvnQueueFenceSync` or by an acquire. Those never pass the instrumented `OP_FENCE_SYNC`, so the line read `0.00 a frame`.

**Change.**
- Every sync now has an origin, set by `vka_sync_origin`:
  - `QueueFenceSync` (hle_nvn.c);
  - `OP_FENCE_SYNC` (vka_worker.c, then vka_exec.c);
  - acquire (`AcquireTexture`);
  - host-signalled (`nvn_host_signal_sync`).
- Each game wait (`nvnSyncWait`, including already-signalled ones; `nvnQueueFinish`) is joined to its sync and the fence it waits for (`vka_sync_waited`).
- After the signal point:
  - `OP_FENCE_SYNC`: parts, records and GPU ms after it in its submission, from the slot's timestamps (`m1_slot_done`);
  - `QueueFenceSync`: 0 parts, 0 records and 0 GPU ms, because its point is the end of the last submission by definition;
  - acquire and `QueueFinish` wait for a present or the whole queue, so they have no "after".
- The 284 line stays, renamed `[m] fencesync (OP_FENCE_SYNC records):`. The new line:
```
[m] fencesync: waits a frame by origin: QueueFenceSync 1.00 (8.10 ms a frame) acquire 1.00 (0.40 ms a frame); after the signal point (150 waits joined): parts mean 0.00 p90 0, records mean 0 p90 0, GPU ms mean 0.000 p90 0.000, over 2 ms 0, no GPU time 0
```

### 6. Dispatch stamp: 2 % and hits "600/0/0/0"

**Why 284 did not use the ways.** The premise is not exact. 284 already sent dispatches through the same N-way LRU memo (`vka_draw.c drv_seg`: `g_dm[5][bank][way]`, `cs_ok` for c2 and the push bank, with the full byte compare after the hash).
- "600/0/0/0" counts the dispatch hits by way: every hit was in way 0. Dispatches almost never matched an older entry.
- The memo is emptied at every submission start (`drv_memo_reset` from `vka_draw_sub_begin`), because its scratch spans retire with the submission's fence.
- So a dispatch can only hit a dispatch from the same submission.

**Change.**
- The way choice and the compare are now in `vka_segmemo.h`, the same logic as before: LRU, bytes compared in full before a reuse.
- Each dispatch miss is classified against the most recently used way: memo empty, stamp and bytes changed, or bytes only. A miss served by the bytes ("stamp only") counts too.
- The first 8-byte word that differs (the handle slot in c2) goes into a histogram. Nothing is logged per miss.
- The line also gives the submission starts of the window (the memo resets).

```
dispatch segments: ways 4 (LRU, bytes compared in full before a reuse; the memo is emptied at each of the 1500 submission starts this window); misses c2: memo empty 1200, stamp only (served by bytes) 30, stamp and bytes 400, bytes only 0, word 21 (byte 0xa8) 300 ...; push: ...
```

**Test:** `t_android_segmemo`.
- 4 programs alternating in 4 ways give 396 hits of 400; 1 way (283) gives 0.
- A miss names the changed word (21).
- A hash match with other bytes is not reused.

### 7. Storage view cache: ~9,000 "evicted"

**Cause.** The set calculation was correct (`vka_vsmemo.h vsm_hash % VSM_SETS`, 4 ways, LRU). The count was wrong.
- "Evicted" was read from a 65,536-bit bitmap (`seen`) keyed by the key's hash. A bit was set when a key was first kept and never cleared.
- Once the run had kept tens of thousands of distinct keys (texture IDs the game registers anew), almost every bit was set. A key never kept before then read as "evicted".
- Hits stayed fixed at 300 a window because the misses are keys new to the table, not pushed out.

**Change.**
- "Evicted" now needs the exact key in a record of the keys pushed out of their set (`vsm_tab.ev`, 8,192 entries).
- The real evictions are counted.
- `vka_tex.c` records the sets looked up in each window.
- New line next to the existing `slow dispatch:` one:
```
slow dispatch: storage view memo sets used this window 47 of 1024, entries in use 1800 of 4096 (900 sets), kept 9000, pushed out of a full set 0 this window
```

**Test:** `t_android_vsmemo50`.
- 50 keys with the OoT shape (IDs, dims 1–4, storage and read-only flags) over 100 frames: hit 99.0 %, 0 evictions.
- After 200,000 other keys, a never-kept key misses as "empty".
- A key just pushed out misses as "evicted".

## C. New diagnostics (on by default)

| Item | Line | Content |
|---|---|---|
| 8 | `[m] poolneed:` | Pools placed at their first access (`pool_need`): count, MB, ms, MemoryPoolInitialize → first access p50 / p90 / min, threads. `pool_ent.t_init` is set in `mtl_pool_add`. |
| 9 | `[m] uploadlead:` | First uploads over 2 MB: the texture's first registration (`vka_tex_register`, by serial) → first use in the recording, p50 / p90; mean decode; % where the lead is longer than the decode. |
| 10 | `[m] occlusion:` | `DM_VK_OCCLUSION`; queries a frame and a draw; counted reports a frame (% at an address a render condition read); report addresses by use (render condition as more-than-zero, counts compared, no render condition); render conditions of the window by kind; values written: 0 / 1–15 / 16–255 / 256+; device precise; queries begun precise / imprecise. |
| 11 | `[m] memubarrier:` | `vka_memu_draw.inc:103` (the batch's last barrier, wide and narrow), `:161` (setup, full) and `:102` (between steps): type, stages and access masks, count a frame, GPU time of the barrier alone in the profiled frame. |
| 12 | `[m] barriertime:` | The window's top 6 full-barrier sites (as `[m] barriers`): GPU time of each barrier alone in the last profiled frame, plus its type and masks (all are `vka_barrier_at`: global, ALL_COMMANDS → ALL_COMMANDS, MEMORY_WRITE → MEMORY_READ \| MEMORY_WRITE). |
| 13 | `[m] segjoin:` | Joins over 1 ms at a submission's start (`vka_mem_join_due`): count, total ms, worst case, vk-enc state counts, causes and the most frequent one (details below). |
| 14 | `[m] presentq:` | Swapchain images; presents in the queue at each present (tickets reserved and not shown), mean and max; `vkAcquireNextImageKHR` time on vk-present, mean and max; with display timing, shown − asked. |
| 15 | `[m] wpfault:` | Write faults on tracked texture storage per window (`nvn_dirty.c on_fault`, signal-safe counters): count, ms in the handler, worst frame's burst, by thread (vk-replay and vk-enc named). |
| 16 | `[m] adpfrefuse:` | Every refusal of a graphics pipeline session (with all threads and each alone): code, threads, TIDs and seconds since the first; the run's codes with counts. |

**Item 13, worst case.** It gives the queue's idle-wait part, vk-enc's busy time, the KB of calls pending at the start, the calls made during the join, and the submission before (draws, ops, parts).

**Item 13, vk-enc state.** "Running" means busy for more than half of the join. "Asleep" means its sleep flag was set. Anything else is "blocked".

**Barrier GPU time (items 11 and 12).** In the profiled frame, a timestamp is written just before each barrier (`vka_gp_bar_pre`, mark kind 4). The barrier's own time runs from that timestamp to the mark after the barrier. The report's step times are unchanged: the work before the pre-timestamp is carried into the step.

**Profiled frames only.** A profiled frame needs `DM_VK_GPUPROF`, the panel's capture or a GPU spike. Otherwise the line says `no profiled frame yet`.

**Item 16 codes.** `vka_perf.c` takes them from `APerformanceHint_createSessionUsingConfig` as errno values.
- NDK 28's `android/performance_hint.h` documents EPIPE (32) for the other session calls only: "communication with the system service has failed". It does not declare `createSessionUsingConfig` at all (API 36), and the repository loads it with `dlsym`.
- EBUSY (16) is the errno for "resource busy". The meaning the platform gives it here is not documented in the headers available. The likely reading, the graphics pipeline thread limit, follows 282's notes and is not confirmed.

Examples:
```
[m] poolneed: 3 pools placed at their first access, 96.0 MB, 4.2 ms; MemoryPoolInitialize -> first access p50 812.0 p90 2400.0 ms (min 15.0); threads: game 0, replay 3, enc 0, other 0
[m] uploadlead: 5 first uploads over 2 MB: registered -> first use p50 120.0 p90 900.0 ms, decode mean 2.10 ms; the lead longer than the decode in 100 %
[m] occlusion: DM_VK_OCCLUSION=1; queries 310.0 a frame, 0.120 a draw; counted reports 300.0 a frame (40 % of them at an address a render condition read); report addresses 600: render condition as more-than-zero 240, counts compared 0, no render condition (CPU read or not read: not known to the host) 360; render conditions this window: more-than-zero 36000, counts 0; values written: 0 20000, 1-15 3000, 16-255 9000, 256+ 13000; device precise yes; begun precise 46500, imprecise 0 (DM_VK_OCC_IMPRECISE=0)
[m] memubarrier: vka_memu_draw.inc:103 (...) 12.00 a frame wide (...) and 0.00 narrow (...; DM_VK_MEMU_NARROW_BARRIER=0), GPU 0.410 ms in 12; vka_memu_draw.inc:161 (...) 12.00 a frame, GPU 0.300 ms in 12; between steps (...) 24.00 a frame, GPU 0.120 ms in 24 (profiled frame 4512)
[m] barriertime: vka_draw.c:279 0.950 ms in 40 (0.024 each); vka_exec.c:1292 ...; each: global memory barrier, ...; GPU time of the barrier alone in the last profiled frame 4512
[m] segjoin: 12 joins over 1 ms, 72.40 ms; worst 7.50 ms (queue idle 7.10, vk-enc busy 0.20, 64 KB pending, 300 calls made in it; the submission before: 900 draws, 2400 ops, 4 parts); vk-enc running 0, asleep 11, blocked 1; causes: queue idle 12, vk-enc draining 0, join work 0 (most: queue idle wait)
[m] presentq: swapchain 3 images; in the present queue at each present mean 1.10 max 2 (150 presents); vkAcquireNextImageKHR mean 0.050 max 1.200 ms (150); shown - asked: not available (no display timing)
[m] wpfault: 40 write faults on tracked texture storage, 0.35 ms in the handler, worst frame 12; by thread: 10234 30 10240 10
[m] adpfrefuse: refusal codes this run: 16 EBUSY x1 32 EPIPE x2; all 16 at 0.0 s: 4 threads (10234,10240,10301,10302); alone 32 at 0.0 s: 1 threads (10301)
```

## D. A/B switches (off by default)

### 17. `DM_VK_OCC_IMPRECISE` (default 0)

With 1, a query is begun without `VK_QUERY_CONTROL_PRECISE_BIT` only when the report it will feed has only ever been read by render conditions as "more than zero" (item 10). That report is predicted as the one that followed the previous report's address last time; the chain restarts at each samples-passed reset.

Queries stay precise when:
- a count is compared with another count;
- an address has no render condition (its CPU use cannot be known);
- or there is no prediction.

The `[m] occlusion` line counts both kinds. With 0, every query is begun as in 284 (precise when the device has `occlusionQueryPrecise`).

### 18. `DM_VK_MEMU_NARROW_BARRIER` (default 0)

With 1, the batch's last barrier (site `vka_memu_draw.inc:103`) becomes:
- **Buffer barriers** on the batch's own buffers: the arena (indices and vertices), the records (draw arguments and per-draw words) and the control words.
  - From compute shader writes (plus transfer writes: the indirect records copied in) to `DRAW_INDIRECT` / `VERTEX_INPUT` / `VERTEX_SHADER`, with `INDIRECT_COMMAND_READ | INDEX_READ | VERTEX_ATTRIBUTE_READ | SHADER_READ`.
- **A global memory barrier for what the wide one also protected.**
  - The wide barrier's own comment (vka_memu_draw.inc) names two things it covered besides the mesh buffers:
    - the mesh shaders' own storage writes into the game's buffers and images;
    - the transfers that uploaded images first used in the batch.
  - The global barrier goes from `COMPUTE_SHADER | TRANSFER` (`SHADER_WRITE | TRANSFER_WRITE`) to `DRAW_INDIRECT | VERTEX_INPUT | VERTEX_SHADER | FRAGMENT_SHADER | COMPUTE_SHADER | TRANSFER` (`SHADER_READ | SHADER_WRITE | INDIRECT_COMMAND_READ | TRANSFER_READ | TRANSFER_WRITE`).
  - What it drops are the colour and depth attachment accesses implied by `ALL_COMMANDS` / `MEMORY_READ | MEMORY_WRITE`, which made Turnip flush the CCU.
- **Not changed:**
  - No layout transition (images keep their own image barriers).
  - No other queue (the batch records on the replay's single command buffer).
- With 0, the barrier is 284's, unchanged.

## What changed against 283 and 284

| Behaviour | 283 | 284 | 285 | Low End 30 | Performance 60 | Fidelity 30 |
|---|---|---|---|---|---|---|
| Per-thread ADPF reports | window mean (`vka_rec_ms_now`) | frame value, never sent (worker bug): "0 reports" | every present: frame / window / target; errors counted | on | on | off (policy) |
| `DM_FS_READAHEAD` | — | 1 | **0** | 0 | 0 | 0 |
| GPU → host calibration | — | DEVICE paired with `now_ns()` | driver's DEVICE + host pair (MONOTONIC or RAW moved), errors counted, rejection → fallback | same | same | same |
| M4 limit | — | 16.7 ms fixed | cap period (33.3 / 16.7); slot waits → GPU; invalid → not judged | 33.3 ms | 16.7 ms | 33.3 ms |
| fencesync | — | `OP_FENCE_SYNC` only | + game waits by origin | same | same | same |
| Dispatch segment memo | 1 entry | N ways (4) | N ways (4), unchanged; miss histogram | same | same | same |
| Storage view memo "evicted" | direct-mapped | 4-way, bitmap count (false) | exact eviction record; sets used | same | same | same |
| New `[m]` lines 8–16 | — | — | on | on | on | on |
| `DM_VK_OCC_IMPRECISE` | — | — | 0 (284 behaviour) | 0 | 0 | 0 |
| `DM_VK_MEMU_NARROW_BARRIER` | — | — | 0 (284 behaviour) | 0 | 0 | 0 |
| Busy wait, stamp on change, 4-way draw memo, game thread in ADPF, scene filter, pool / upload / fs / memory / clock / barriers / vsync lines | 283 | 284 | unchanged | | | |

## Real technical limits (rule 2)

1. **Item 10: whether the game's CPU reads a result, and what it does with the value.**
   - `vka_exec.c oq_report` / `oq_done` write the 16-byte record into guest memory with `memcpy`. That is ordinary host memory, mapped read-write.
   - A CPU load from it makes no system call and no fault. `nvn_dirty.c on_fault` returns at once for reads (`if (!is_write) return 0;`), and nothing protects those pages against reads.
   - Seeing the reads would take read-protecting every report page, a fault on each read of the game. That changes the timing being measured.
   - The line therefore gives what the host sees: render condition reads (more-than-zero or count compare), addresses no render condition read ("CPU read or not read: not known to the host"), and the value histogram.
   - **Missing fields:** "read by the game" / "never read", and the use of the value on the CPU.
2. **Item 9: "written by the game".**
   - The CPU's writes into a texture's storage are seen as write faults on page runs (`nvn_dirty.c release_pages`), with no texture identity in the handler (signal context, no lock, no lookup).
   - The lead is therefore measured from the texture's first registration (`vka_tex_register`).
   - **Missing field:** the time of the game's last CPU write before the first use.
3. **Item 13: "waiting on a lock".**
   - `vka_enc.c` exposes the encoder's busy time and its sleep flag (`g_csleep`). A thread that is neither busy nor asleep may be blocked on a lock or inside the driver.
   - The kernel's thread state (`/proc/self/task/<tid>/stat`, field 3) reads `S` both for a lock wait (a futex) and for the encoder's own sleep on `g_cseq`, so it cannot tell them apart.
   - `wchan` was not used: whether it is readable on the phone's kernel cannot be checked without a device run.
   - The line says "blocked" for anything that is neither busy nor asleep.
   - **Missing field:** lock versus driver.
4. **Item 3: the cause of 284's 3,650 ms on the phone.** This is not proven without a device run (see item 3). The fix makes it impossible for the constant to show undetected.
5. **Item 16: the meaning of EBUSY (16) for `createSessionUsingConfig`.** It is not documented in the NDK headers here (see item 16).

## Checks run

- Release build: `BUILD SUCCESSFUL`.
- Host tests passed:
  - new: `t_android_tadpf`, `t_android_gpuclock`, `t_android_segmemo`, `t_android_vsmemo50`;
  - existing: `t_android_vsmemo`, `t_android_drawcache`, `t_android_busywait`, `t_android_occlat`, `t_detail`, `t_android_qsched`.
- `test_env_switches`, `test_nvn_name_table`, `env_switches.py --check` and `advanced_switches.py` passed.
- `check_jni.py` ran with the NDK's `llvm-nm` and build-tools' `dexdump`.
