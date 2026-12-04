# Code audit of Cherry Native 286 (read only)

Base `evolved-286` @ `6c5dc3f896`. No code changed, no build, no adb, no test run. Evidence is cited as `file:line` (line numbers at `6c5dc3f896`).
Labels:
- **CONFIRMED:** seen in the code;
- **LIKELY:** the code points to it, but only the phone can confirm it;
- **ASSUMPTION:** not enough evidence.

## 1. Executive summary

1. **Pre-upload: 4,025 of 4,027 "failed".** CONFIRMED: `vka_preup.inc:84-86` requires the storage start and size to be multiples of the dirty tracker's protection block (`blk = nvn_dirty_block_bytes()`: 64 KiB on Android once blocks start, `nvn_dirty.c:20`). LIKELY: NVN texture storage almost never meets that, so nearly every job is refused. CONFIRMED: every eligibility refusal is counted as `failed` with no reason (`vka_preup.inc`, `pu_main`). Fix: drop the alignment rule (re-protecting the whole span is enough) and count each refusal by cause. Gain: the 16–51 ms of first uploads inside the recording (`[m] upload`).
2. **`DM_TEX_WP_RUN` makes things worse, not better.** CONFIRMED: the `bnd` marks are found (`nvn_dirty.c fault_run`), but every texture is protected whole (`vka_tex.c:1053-1149`), so a fault already stops at its own texture. With 2 pages per fault, the textures being written are ~2 pages each. CONFIRMED: the 285 run (1 MiB each way, `nvn_dirty.c:174-180`) also released the neighbouring textures in one call. LIKELY: 285 took fewer faults for the same writes. Proposal: default 0, and stop protecting textures rewritten every frame (estimated gain: most of the 12–16 ms of handler time per window).
3. **`DM_GAME_THREAD_BIG` places the wrong thread.** CONFIRMED: `vka_perf.c game_thread_big` runs once (`static done`) on the **first** thread that submits (`hle_nvn.c:1839`), and pins vk-replay only if it already exists. CONFIRMED: `vka_rec_tid()` only exists after the worker records, so it reads "not started yet". LIKELY: the main submitting thread, the one `[m] clock` samples, is another thread. No other code changes affinity (`rg sched_setaffinity` finds only `vka_perf.c` and `vka_preup.inc`).
4. **No frame pacing at 60 FPS.** CONFIRMED: `desiredPresentTime` is only set when the period is over 1.5 refreshes, or with frame generation (`vka_present.c:1137-1149`). At a 60 cap on a 60 Hz panel every image goes out untimed in FIFO: late frames and bursts reach the screen as they are. Proposal: timed presents with a hold of `max(period, refresh)` and anti-burst (ideas 1.1 and 1.2). Gain: the p95 of 21–26 ms becomes regular 16.7 / 33.3 ms steps, with no double display after a burst.
5. **`POOL_FAST` 1 and 3 break the picture.** LIKELY: from the 2 MiB band (1b). The by-parts placement leaves several segments until the join, and a join is refused when a segment is shared with a neighbouring pool (`vka_mem.c` join: "Only segments the pool alone holds"), so whole-range lookups fail. CONFIRMED: `POOL_FAST=2` cannot reuse anything when the address changes (`vka_poolcache.h pc_take`: exact range only). Recommend default 0 until the device log shows the `[RED] joining pool memory` lines.
6. **Pool hitches (110–198 ms):** idea 2.1 fits. CONFIRMED: placing fresh, never-mapped memory at any address is exactly what `place()` already does (`vka_mem.c:568-581`). A background reserve of `VkBuffer` + `VkDeviceMemory` removes the allocation part (`g_ph[0]`, already measured in the `placed memory: N placements: allocation … copy … maps … prefault` line). Idea 2.2: skip the copy of guest pages not resident (`mincore`), because the driver's memory starts zeroed.
7. **c0 at 0 %:** CONFIRMED: c0 holds the dispatch's UBO rows (`vka_bind.c:166-169`). LIKELY: those addresses change every dispatch. The memo only adds a hash and a compare (~2 ms per frame). Recommend `DM_VK_C0_MEMO=0`.
8. **Fidelity occlusion (~3,000 queries, 10 ms vs 1.2 ms):** 1,016 of 1,219 result addresses are never read by a render condition. Idea 4.1 (sampling CPU reads) fits with big changes. The gain can reach ~8 ms per frame in Fidelity, but it is risky (the CPU reads are invisible to the host).

## 2. List A: ideas that fit

| # | Title | Gain | Risk | Effort | Preset |
|---|---|---|---|---|---|
| 2.4 | Fix the pre-upload (alignment, reasons) | 16–51 ms of first uploads leave the game thread / recording | low | small | all |
| 1.1 + 1.2 | Timed present + anti-burst at 60 | p95 21–26 ms → 16.7/33.3 steps; fewer microhitches | medium | medium | Performance |
| 2.7 | Place the right thread (the one that submits most) and pin vk-replay when it appears | game thread from ~2,900 to 4,320 MHz: maybe −2–4 ms of recording (ASSUMPTION) | low | small | all |
| 2.6 | `DM_TEX_WP_RUN=0`, and stop protecting textures rewritten every frame | 12–16 ms per window (~0.2 ms per frame) | low | small | all |
| 2.1 | Background reserve of new memory for pools | `allocation` share of 110–198 ms (to be measured) | medium | medium | all |
| 2.2 | Skip non-resident pages in the copy (`mincore`) | `copy` share of the placement | medium | small | all |
| C0 | `DM_VK_C0_MEMO=0` | ~2 ms per frame (measured: 0 % hits) | low | trivial | all |
| 3.3 | Skip the slot write when the slot already has that view | part of ~13,000 writes per window | low | small | all |
| 1.7 | 40 FPS cap | 25 ms steady (needs a 120 Hz panel to look even: see 1.7) | — | — | — |

## 3. List B: ideas that fit with big changes

| # | Title | Gain | Risk | Effort | Requires |
|---|---|---|---|---|---|
| 4.1 | Skip occlusion queries nobody reads | up to ~8 ms per frame (Fidelity) | high | large | sampling CPU reads (read-protection in sample frames); fall back on any read |
| 3.1 | Segment memo per frame (ring retired at the frame's fence) | the c2 / push misses at the start of each of the ~10 submissions | medium | large | a staging ring of its own, retired by the frame's fence |
| 3.2 | Fewer submissions per frame | fewer resets and fences | medium | large | see 3.2: cuts by parts / flow |
| 4.2 | Narrower global barriers | GPU ms in Fidelity (112–138 per frame) | high | large | per-site proof of what each one protects |
| 1.3 | Game clock aligned to the display | pacing | high | large | proof of how the game measures time |
| 4.6 | Dynamic resolution in Performance | FPS | medium | large | a live scale change (today read at start) |

## 4. List C: ideas that do not fit

| # | Title | Reason |
|---|---|---|
| 1.4 | FIFO_RELAXED / MAILBOX | the code always asks FIFO (`vka_present.c:~716`, `.presentMode = VK_PRESENT_MODE_FIFO_KHR`) and does not query the modes. LIKELY: on Android only FIFO and MAILBOX exist, and RELAXED is rarely offered. MAILBOX drops frames (judder at a 54–58 FPS rate); RELAXED tears. Neither helps a 60 Hz panel more than 1.1 / 1.2 |
| 2.3 | Copy the pool on several threads | the copy runs inside the swap with the range read-only and the dirty tracker held (`vka_mem.c place`: `swap_begin`, `prot_readonly`, `nvn_dirty_hold`). Parallel threads are possible, but the gain is bounded by memory bandwidth and 2.2 removes more. Not worth it before 2.2 |
| 1.6 | Present waiting on the GPU instead of the CPU | the present already waits on a semaphore (`g_sdone`, `vka_present.c:1150`). The CPU wait at `:989` is the frame slot fence (`g_fr[k]`), which bounds frames in flight; dropping it removes the back-pressure |

## 5. List D: free findings

### D1. Performance
- **CONFIRMED, c0 memo with no hits** (`vka_draw.c drv_seg`, 286 item 4): fill, hash (0xA00 bytes) and compare against up to 4 ways. Measured: 2 ms per frame and 0 %. Proposal: default 0.
- **CONFIRMED, `vka_preup.inc` holds `g_tmu` during the checks and `img_create_`.** The recording waits on that lock. With the alignment fixed, measure the wait.

### D2. Pacing and hitches
- **CONFIRMED, untimed presents at 60** (summary 4).
- **LIKELY, every pool placement is on the game thread** ("need" path; measured 0 ms between Initialize and first access): the design point of 2.1.

### D3. Visual errors and crashes
- **LIKELY, `POOL_FAST` 1 / 3** (summary 5). Look for `[RED] joining pool memory` and `which are not joined` in the log.
- **LIKELY, kept memory whose placed map failed is leaked** (`vka_mem.c place`, the `reused` branch): rare.

### D4. Memory
- **CONFIRMED, pre-uploads that are never taken keep their image** until the pool is finalized, the texture released, or MemAvailable drops under 1 GiB (`vka_preup.inc`). Up to 256 MiB more at peak.

### D5. Wrong or ambiguous metrics and logs
- **CONFIRMED, pre-upload `failed` mixes every eligibility refusal** with real failures (`pu_main`).
- **CONFIRMED, `[m] wpfault` "faults avoided"** compares against a 285 run that also crossed into neighbours. That estimate is never negative, so it cannot show the regression in summary 2.
- **CONFIRMED, `[m] clock` "game thread"** samples whichever thread submits, not the one `game_thread_big` pinned. The `cpus 0x80` it prints is the pinned thread's mask, not the sampled thread's.
- **CONFIRMED, `[m] repass` counts a pass's first draw in the previous pass.** `rpx_draw` runs before the pass opens (`vka_draw.c draw_body`). The order hashes stay comparable, but the draw counts are off by one.

### D6. Dead code and waste
- **CONFIRMED, `vka_memu_bar_n[2]`** is no longer used since 286 (`vka_memu_draw.inc`).
- **CONFIRMED, `g_bc_game_tid`** is written and never read (`vka_perf.c`).

## 6. Detail by idea

### 1.1 Constant delay with display timing
- **How it works today.** CONFIRMED: `vka_present.c:1137-1149` sets `want` (desiredPresentTime) only when `period > 1.5 × refresh` or frame generation is on. At 60 FPS on 60 Hz, `want = 0`.
- **Where it goes.** The same block. `want = max(last + max(period, refresh), now + delay)`, with delay = p90 of present → screen (`[m] presentq` already measures it). At 60 FPS with an 18 ms frame, the image is shown at a fixed point rather than "whenever FIFO frees up".
- **Gain.** Regular steps. Present → screen latency rises by the chosen delay (~1 refresh).
- **Risk:** medium (more latency). **Check:** `[m] vsync` / `[m] presentq` (they exist: misses of desired vs actual, `vka_present.c:864-865`).

### 1.2 Anti-burst
CONFIRMED: there is no minimum spacing at 60, because `g_last_desired = 0` in the `else` (`:1147`). A queue of up to `PQ = 8` items (`:71`) lets several images be presented in a row after a late one. Same place as 1.1: `want ≥ g_last_desired + refresh`. Low risk once 1.1 is in.

### 1.3 Game clock
- LIKELY: the game's speed follows its frame controller (sead), which the host can decouple (`hle_fpslock.c:763`, `DM_FPS_DECOUPLE`).
- ASSUMPTION: whether it reads `GetSystemTick` once per frame. Not audited: `hle_svc.c` has the tick SVC, and counting the calls needs a run.
- Without that proof, handing the game the predicted display time risks desyncing audio and physics. Verdict: big change.

### 1.4 FIFO_RELAXED: see List C.

### 1.5 `fstep` hysteresis
- CONFIRMED: `m4_period` uses the cap (`vka_present.c:790`).
- NOT AUDITED: whether the "hold N vsyncs" decision flips between 1 and 2 every frame. In the code, `hold` comes from `it->hold` / `it->period` (`:1135`), which the game sets for each present.

### 1.6: see List C.

### 1.7 40 FPS cap
- CONFIRMED: `dm_fps_cap_get` (`hle_fpslock.c:758-762`) takes any integer limit (`nxhost_fps_limit_get`). There is no 30 / 60 restriction in the code.
- On 60 Hz, 40 FPS shows as 2,1,2,1 refreshes (33 / 17 ms): uneven. Rule 6 rules it out as a pacing fix on 60 Hz. It is only useful as a GPU-load cap.

### 2.1 Pre-allocated memory reserve
- **Never-mapped memory is safe at any address.** CONFIRMED: the Adreno bug (`vka_mem.c unplace`, comment at `:680-686`) is that `vkFreeMemory` takes down the range of the **last placed map**. Memory that has never been mapped has no range. `place()` already allocates new memory and maps it where needed (`:568-581`).
- **What it avoids:** `seg_buffer` + `vkAllocateMemory` + bind, the `allocation` share of `g_ph[0]`. The copy, the placed map and the prefault stay. The split is already measured: `placed memory: N placements: allocation X ms, protections read, copy, maps, prefault, protections back` (`vka_mem.c:627`, every 256 placements).
- **Requirement:** read that line on the phone to know the allocation's share of the 110–198 ms.
- **Risk:** medium (reserved memory: count it under pressure and free it when the image cache presses).

### 2.2 Skip copying zero pages
- CONFIRMED: `copy_readable` copies every readable page (`vka_mem.c:472-474`).
- Proposal: `mincore()` over the range. A non-resident page of anonymous memory reads as zero, and the driver's memory comes zeroed (LIKELY for kgsl). `unplace` already skips zero pages when giving back (`:705-708`).
- Risk: a page swapped out (zram) is not resident but has data. Use `/proc/self/pagemap` (swapped bit) instead of `mincore` to tell them apart.

### 2.3: see List C.

### 2.4 Pre-upload: why 4,025 failures (priority)
Path: `treg` → `pu_queue_locked` (queued) → `pu_main` → `pu_run`. `pu_run` returns 0 and `pu_main` counts `failed` (it is not `cancel`) whenever `ok` is 0 at `vka_preup.inc:84-87`. The candidates:
1. **`!((uintptr_t)t->mem % blk) && !(t->L.size % blk)`.** CONFIRMED that it exists. `blk` is the tracker's block (64 KiB on Android, `nvn_dirty.c:20`, once blocks start: after `DM_DIRTY_BLOCK_AT` regions or the memory-maps budget, `vka_mem.c:1669`), or 4 KiB before that. LIKELY to be nearly all the failures: NVN storage is 512-byte aligned and its sizes are not multiples of 64 KiB. The rule is not needed: `upload_tracked` itself protects spans that are not aligned.
2. `nvn_dirty_tracked` / `dm_guest_unmapped` / `gw_content`: possible, but they would not hit nearly 100 %.
3. `res_candidate` only applies to large sparse textures.

Proposal:
- remove item 1;
- count every condition separately (`unaligned`, `untracked`, `sparse`, `soft`, `gw`, `alloc`, `submit`) in `[m] upload`.

Confirm on the phone with that breakdown.

### 2.5 File reads off the game thread
- CONFIRMED: `hle_fs.c` ReadFile does `pread` on the caller's thread.
- A RAM cache of the romfs fits without changing semantics (the romfs is read-only), but it costs RAM: the opposite of the 12 GB goal.
- Read-ahead was already tried and removed (285 / 286 item 10). Verdict: not a priority.

### 2.6 `DM_TEX_WP_RUN`: why 2 pages
- CONFIRMED: the marks are written at every `nvn_dirty_protect` (`nvn_dirty.c`, 286 item 7) and are found.
- Every caller protects the whole texture (`vka_tex.c:1053, 1066, 1089, 1117, 1149`; `hle_nvn.c:759`; `run_protect` at `hle_nvn.c:3505`). So the run stops exactly at the texture.
- 2 pages per fault means ~8 KiB textures (or partial runs when part of the texture was already released).
- CONFIRMED: the 285 run went up to 256 pages each way across neighbours (`nvn_dirty.c:174-180`), releasing several small textures at one fault.
- LIKELY: with `WP_RUN=1` there are **more** faults than in 285 for the same writes (~550 per window).
- Proposal: `DM_TEX_WP_RUN=0`. Then, for a texture rewritten in N consecutive frames, stop re-protecting it and upload it every frame (like an untracked texture).

### 2.7 `DM_GAME_THREAD_BIG`
- CONFIRMED: `game_thread_big` runs once (`atomic_exchange(&done, 1)`), on the first thread that calls `vka_perf_game_thread` (`hle_nvn.c:1839`, the first submission of each thread).
- CONFIRMED: no other code sets affinity, and `SetThreadCoreMask` is bookkeeping only (`hle_thread.c:1076`). Nobody overwrites the affinity.
- LIKELY: the main submitting thread is a different one (several game threads submit), and `[m] clock` samples it (`vka_m10_sample(1)`).
- **vk-replay "not started yet"** (CONFIRMED): `vka_rec_tid()` is only set when the worker records its first submission, which follows the game's first submission.
- Proposal: pick the thread with the most submissions in a window (counter per TID), then pin vk-replay on the first frame where `vka_rec_tid() > 0`. Log both.

### 3.1 Segment memo per frame
- CONFIRMED: the spans live in the submission's scratch and retire at its fence, so the memo is emptied at each submission (`vka_draw.c drv_memo_reset`, called from `vka_draw_sub_begin`).
- For the memo to outlive a submission, the spans need memory retired by the frame's last fence (a ring of their own). Big change, medium risk.

### 3.2 ~10 submissions per frame
NOT AUDITED in detail. Known cuts: parts by draw count (`DM_VK_CHUNK`, the `pace parts … cut by the draw count` line, `vka_perf.c`), the game's own submissions, and queue waits (flow). The existing `parts per frame: X (Y cut by the draw count)` line tells them apart.

### 3.3 Skip the slot write
- CONFIRMED: `slot_put_locked` already returns 0 when the slot holds the same view (`vka_tex.c:3303`; `put` only if it changed).
- But `slot_refresh_rec` first computes `sv` with `view_of` (a search of the view list) and takes `g_tmu`.
- Proposal: a per-ID cache `{view, serial}`, checked without the lock before `view_of`.

### 3.4 Flow waits on the GPU
NOT AUDITED (issue #98 not looked up). ASSUMPTION.

### 3.5 Draw path (~2 µs)
NOT AUDITED in depth. CONFIRMED (seen in passing): 286 added `rpx_draw` to every draw (3 mixes and a 16-entry search), always on. Small, but optional: put it behind its own switch.

### 3.6 More work on vk-enc: NOT AUDITED.

### 4.1 Occlusion queries nobody reads
- CONFIRMED: the CPU reads of results are invisible to the host (`vka_exec.c`, the 285 comment above `oqa_ent`).
- Proposal: in sample frames, protect the result pages against reads (`PROT_NONE`) and record the read addresses in the fault handler; skip queries for addresses with no read in K sample frames, and return to precise on any read.
- Cost: a few read faults per sample frame. Risk: high (a rare read missed means the object disappears). Gain: up to (10 − 1.2) ms in Fidelity.

### 4.2 Global barriers in the top 6
NOT AUDITED site by site (they need a per-site reading of what follows). Today all of them are `ALL_COMMANDS → ALL_COMMANDS` (`vka_tex.c vka_barrier_at`). Verdict: big change, after a per-site proof.

### 4.3 Load / store
- CONFIRMED (seen in passing): the depth attachment is always `LOAD` / `STORE` (`vka_draw.c:789`).
- NOT AUDITED: when colour uses `CLEAR` or `DONT_CARE`.

### 4.4 "Steps with nothing recorded" in Fidelity
- CONFIRMED: in `vka_gpstep.h` this type is any step with no pass, no compute and no op / draw growth: barriers, uploads, writebacks, the mesh emulation's barriers and helpers.
- NOT AUDITED: which of them dominates in Fidelity. The `gpu prof top` line splits barriers+uploads+writebacks / mesh / other.

### 4.5 The 239-draw pass in Performance
- CONFIRMED: `[m] repass` only checks whether it is read **in the same frame** (`vka_rpx_read`, cleared in `rpx_frame_end`). Nothing in the code proves it is not read in the next frame.
- Removing it would need the same tracking across 2 frames. ASSUMPTION about its use.

### 4.6 Dynamic resolution
NOT AUDITED: `vka_resscale.inc` reads `DM_RES_SCALE` (PEANUTS). Changing it live means remaking render targets.

### 5. Memory
CONFIRMED where it is measured: `vka_perf.c:758`, the line `memory: … RSS = guest + arenas + staging + images + pipelines + vk buffers + native heap + other`. It already gives the split. Big consumers by the code:
- placed guest memory (pools);
- the image cache (limit in `vka_texlimit.h`);
- scratch / staging blocks (`vka_dev.c vka_scratch`, blocks of at least 16 MiB);
- the driver's maps ("other").

286 adds the kept-memory cache (≤512 MB, only with `POOL_FAST` 1 / 2) and pre-uploads (≤256 MB). For 12 GB phones: `DM_VK_MEM_LEVEL=1` already exists. Read the device's `memory:` line before choosing.

### 6. Clock and power
NOT AUDITED in depth:
- the per-thread ADPF target (`vka_perf.c tadpf`);
- the "Always" busy wait: its time is measured in `busy wait: … spun X ms a frame` (`vka_perf.c:612`), and that line answers it.

## 7. Priorities (fluidity and FPS)

| Item | Gain | Risk | Effort | Preset |
|---|---|---|---|---|
| 1.1 + 1.2 timed present / anti-burst | microhitches at 54–58 FPS | medium | medium | Performance |
| 2.4 fix the pre-upload | 16–51 ms of first uploads | low | small | all |
| 2.1 + 2.2 pool reserve and non-resident pages | 110–198 ms hitches (part of them) | medium | medium | all |
| `POOL_FAST=0`, `C0_MEMO=0`, `WP_RUN=0` | correct picture; ~2 ms per frame; fewer faults | low | trivial | all |
| 2.7 place the right thread | recording 2,900 → 4,320 MHz | low | small | all |
| 4.1 unread queries | ~8 ms per frame | high | large | Fidelity |
| 3.1 / 3.2 memo per frame, fewer submissions | CPU ms | medium | large | all |

## 8. Measurements only the phone can give

| What | Line | Exists? |
|---|---|---|
| Placement split (allocation / copy / maps / prefault) | `placed memory: N placements: …` | yes (every 256 placements) |
| Pre-upload refusal reasons | `[m] upload: pre-uploads …` | no (only `failed`) |
| Join refused under `POOL_FAST` 1 / 3 | `[RED] joining pool memory …` / `… not joined` | yes |
| Which thread submits most | per-TID submission counter | no |
| Faults with `WP_RUN=0` vs 1 | `[m] wpfault` | yes |
| Present modes the surface offers | — | no (not queried) |
| The 239-draw pass read in the next frame | `[m] repass` across 2 frames | no |

## 9. Not audited
3.2 in detail, 3.4 (issue #98), 3.5 and 3.6, 4.2 site by site, 4.3 for colour, 4.4 on the phone, 4.6, 1.5 in detail, 6 (ADPF and busy wait), and the per-call `GetSystemTick` count for 1.3. They were left out to keep the reading targeted. Each one needs reading of `vka_exec.c` / `vka_draw.c` beyond the points cited.
