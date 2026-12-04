# Cherry Native 1.0.8 (286)

Base: `evolved-285` @ `1393e1a74b`. Branch `evolved-286`. versionCode 286, tag `Cherry Native 1.0.8 · 286@<commit>`.
No adb, no phone run: compiled, host tests and APK checks only. Prepare, Switch 1 / Peanuts, Fidelity, uclamp and root are untouched. No new NVN stub.
Every `[m]` line is one line per pace window (~5 s), from counters aggregated in memory. Items were done in the order 10, 8, 1, 2, 3, 4, 5, 6, 7, 9, each compiled
(NDK clang on the touched files) and host-tested before the next, one commit each.

The new switches are on by default (9b excepted, see there). With each one at 0 the code takes the 285 path at that point. One line at start lists them:

```
286 config: DM_VK_PRESET=fid30; DM_VK_POOL_FAST=1 (default); DM_VK_TEX_PREUPLOAD=1 (default); DM_VK_SWAP_IMAGES=3 (preset); DM_VK_C0_MEMO=1 (default); DM_VK_STORAGE_VIEW_MEMO=2 (default); DM_GAME_THREAD_BIG=1 (default); DM_TEX_WP_RUN=1 (default); removed in 286: DM_FS_READAHEAD, DM_VK_OCC_IMPRECISE, DM_VK_MEMU_NARROW_BARRIER; DM_VK_SWAP_IMAGES=0 asks the 285 count
```

## 10. Cleanup

Removed with their env and advanced-settings rows:
- `DM_VK_MEMU_NARROW_BARRIER`: `vka_memu_draw.inc memu_bar` is 284's barrier again. The fixed site numbers (102 / 103 / 161) and the counters stay for `[m] memubarrier`.
- `DM_VK_OCC_IMPRECISE` and the report-address prediction (`oq_want_precise`): every query begins as in 284 (precise when the device has `occlusionQueryPrecise`). `[m] occlusion` stays without the precise / imprecise part.
- `DM_FS_READAHEAD` and its `posix_fadvise(WILLNEED)` in `hle_fs.c`. `[m] fs` stays.

## 8. GPU profile

**Cause of "3 passes".** 285 wrote a timestamp before each barrier (`vka_gp_bar_pre`, mark kind 4) and skipped those marks in `report()`. The pass counter is snapshotted in every mark, so the pass's growth landed in the pre-barrier mark. The step after it then compared against that mark and saw no new pass. Every pass followed by a barrier was typed as "nothing recorded".

**Fix.** The kind-4 marks and the carry of their time are gone. `report()` is 284's again. The step typing now lives in `vka_gpstep.h gps_type`, called by `report()`. `[m] memubarrier` and `[m] barriertime` show count, kind and masks only:

```
[m] barriertime: vka_tex.c:1501 3.10 a frame; vka_exec.c:2203 1.00 a frame; each full: global memory barrier, srcStage ALL_COMMANDS dstStage ALL_COMMANDS, srcAccess MEMORY_WRITE dstAccess MEMORY_READ|MEMORY_WRITE (vka_barrier_at)
[m] memubarrier: vka_memu_draw.inc:103 (the batch's last: mesh output to the draws) 12.00 a frame (global; ...); vka_memu_draw.inc:161 (...) 12.00 a frame; between steps (vka_memu_draw.inc:102: ...) 24.00 a frame
```

**Test:** `t_android_gpstep`. Synthetic frames of N passes (1, 3, 66, 700) and M bare barriers (0, 4, 31), with dispatches, a copy and a part start, report N passes, the dispatches, 1 copy and M bare steps. The same frame in the 285 layout reports 0 passes.

## 1. Pool placement: `DM_VK_POOL_FAST` (default 1; 2 = only 1a, 3 = only 1b, 0 = 285)

**1a. Reuse of finalized pools' memory** (`vka_poolcache.h`, `vka_mem.c` `reuse_*`).
- On `mtl_pool_del` (MemoryPoolFinalize), each segment only that pool held keeps its `VkDeviceMemory` and `VkBuffer`, unmapped, in a cache instead of being freed. This happens only once the GPU is known done with it (the same fence wait as before).
- A later placement of exactly the same range and size, with the same memory type, takes it back. There is no `vkCreateBuffer` or `vkAllocateMemory`; the driver's allocation, which commits and clears the pages, is the large part of a placement.
- **Content:** `place()` still copies the guest's bytes into the memory before mapping it over the range (`copy_readable`). The new pool's content is what the game wrote, never the old pool's.
- **Which case OoT uses.** The replay never imports a host pointer: no `VK_EXT_external_memory_host`. A pool is driver memory mapped over the guest range with `VK_EXT_map_memory_placed` (`V.placed`), or an exported fd alias (`V.fd_alias`) on drivers without placed maps. OoT's pools take the placed path. With an fd alias the cache is off: the 285 path.
- **Why only the same address.** The Adreno driver's `vkFreeMemory` takes down the range of the memory's last placed map (`vka_mem.c unplace`, the DKB bug). Memory reused at another address would take the wrong range down when freed. At the same address, its last map is the only range it ever had.
- **Freeing kept memory.** The guest's anonymous pages are over the range by then, so the free is made inside a swap (`reuse_free`), as a give-back is: the range's pages are copied out, the memory freed, anonymous pages mapped back and the bytes copied in. On a driver known to keep its reservations (`g_resv == 1`), the free is made alone.
- **Ordering.** An entry is freed before anything else is placed over its range (`reuse_take`, under the placement lock) and before the host gives the range back (`vka_mem_release`). While it is being freed outside the lock, its range is a pending give-back (`pend_add` / `pend_done`), so a placement there waits.
- **Bounds.** At most 512 MB and 64 entries, least recently kept freed first. Everything is freed when MemAvailable drops under 1,024 MiB (`vka_perf.c`, next to the image cache's pressure rule).
- **Failure.** If the placed map of reused memory fails, the memory is kept, not freed (its free would take the guest range down), with one `[RED]`. That placement then takes the 285 failure path.

**1b. Pools placed by ranges.**
- Pools from 16 MiB up to the smaller of the parts minimum and the join cap (256 MiB) are placed in 2 MiB ranges, only those the GPU is given an address in.
- They use the existing by-parts machinery with a per-pool granule (`pool_ent.gran`, `.band`). The 285 parts band (1 GiB pools, 16 MiB granules) is unchanged.
- A joining ask (a buffer, the pool's own address: looked up in one piece) on such a pool takes the 285 path, the whole pool, when no range was placed yet.
- When ranges were already placed (textures), the rest of the pool is placed and the whole pool is joined into one segment at the replay's next submission. It always fits one join, because the band stops at the join cap. Both cases count as fallbacks.

**Line** (`[m] pool:` gains):
```
[m] pool: game need 3 (201.9 MB, 120.4 ms); ...; DM_VK_POOL_FAST=1: reused 2 (201.9 MB), kept 2 (201.9 MB), freed from the cache 0 (0.0 MB), cache 1 (100.9 MB); placed by ranges 14 (28.0 MB) vs whole 201.9 MB, 2 pools by ranges with 150.0 MB not placed; est. saved 182.3 ms (0.596 ms/MB); fallbacks 1 (ranged pool asked whole 1, rest + join 0, not kept 0)
```

**Test:** `t_android_poolfast`.
- Finalize then remake the same range and size: the memory is reused, and its content is the new pool's bytes, not the old ones.
- Another size at the same address: not reused, and the kept entry is freed first.
- The same size at another address: not reused.
- The cap pushes out the oldest entries; an entry over the cap or overlapping another is not kept; switched off, nothing is kept.
- The band limits (8, 16, 202, 256 and 300 MiB, the 285 band) and the 2 MiB range an ask places; a whole-pool ask is the 285 path.

## 2. Texture uploads in the background: `DM_VK_TEX_PREUPLOAD` (default 1)

`vka_preup.h` (decisions), `vka_preup.inc` (the `vk-preup` thread, included in `vka_tex.c`).

**Queueing.** On registration (`treg`, not shader-image slots), a texture is queued when:
- its target is 2D, 2D array, cube or cube array; one sample; not linear, display or shader-image;
- it is at least 256 KiB;
- no image of it exists yet;
- there are at most 256 MiB of staging and untaken images in flight. Past that the registration is refused and counted.

**The thread.** `vk-preup` runs on a middle core (`vka_cpu_mid`), at normal priority. Under the texture lock it checks the same things the first use would:
- the storage is mapped, not sparse, not a residency candidate, not soft, not scaled, not video;
- the storage is tracked in whole protection blocks;
- the pool generation is unchanged and no GPU-written content is waiting for it (`gw_content`).

It then makes the image with `img_create_`, the call the first use makes, dense from level 0. It takes the tracker's stamp and write-protects the storage, as `upload_tracked` does: stamp, protect, then read.

Outside the lock it deswizzles every level and layer into its own host-visible staging buffer, with the pool held (`nvn_pool_use`). It records the layout change (UNDEFINED to GENERAL), the copies and a transfer-to-all barrier in its own command buffer, and submits on the queue (`vka_submit_flush_locked` first) signalling a timeline semaphore.

**First use** (`vka_tex_get`, before `img_create`). The image is taken only when `pu_decide` says `PU_USE`:
- the 285 path would make this same image and upload it from the storage: mode `ST_TRACK`, not soft, base 0, not scaled, not NaN-scan, a command buffer to record into;
- the pre-upload was submitted;
- the same storage, size, descriptor hash and pool generation;
- no write to the storage since the stamp (`nvn_dirty_since`) and no GPU-written content.

Its first use (`pu_first_use`) leaves the state `img_first_use(ST_TRACK)` leaves (tracked, span, the pre-upload's stamp, edges) and records the same `vka_barrier` the 285 upload leaves behind. Not finished yet: `late`. Changed: `changed`. In both cases the 285 path runs (upload in the recording) and the pre-upload is cancelled.

**Order.** The image is never read before its copy. The pre-upload's submission reaches the queue before the command buffer that adopts the image is even recorded, and the barrier recorded at the adoption has every earlier command on the same queue in its first scope (Vulkan: a pipeline barrier's first synchronization scope includes all commands earlier in submission order), the pre-upload's copy included. The timeline semaphore tells the thread when the staging, and a cancelled pre-upload's image, can be freed.

This is a different mechanism from the prompt's "add only the semaphore wait to the submission": waiting on the semaphore from the replay's own submissions would change `vka_exec.c`'s submit path for no gain on one queue. With two queues, the semaphore would be needed.

**Invalidation.**
- A CPU write after the pre-upload faults on the protected pages, so `nvn_dirty_since` is true and the 285 path runs. Once adopted, the image is tracked like any other: later writes re-upload it.
- A render target or storage first use is not `ST_TRACK`: not adopted (`notfit`).
- A finalized pool, a released texture or memory pressure cancels its jobs.

**Line** (`[m] upload:` gains):
```
[m] upload: in-recording first cb 3 (18.4 MB, 21.0 ms = ...); ...; pre-uploads (DM_VK_TEX_PREUPLOAD=1): queued 41, done 39 (112.3 MB, 61.2 ms on vk-preup), used 30 (88.0 MB), discarded (changed) 2, late (not ready) 1, not fit 3, refused (256 MB in flight) 0, failed 0; in flight 12 (40.1 MB); still in the recording: first uploads 3 (18.4 MB, 21.0 ms)
```

**Test:** `t_android_preup`, on a model of the tracker.
- Register, pre-upload, then a first use with no write: the ready image.
- Register, a write after the stamp, then the first use: the 285 path. A write before the stamp is still used.
- Queued or deswizzling: late. A first use that does not fit: not fit.
- Another storage, size, descriptor or pool generation: changed. A cancelled job is never used.
- The budget, the size floor and the switch off.

## 3. Swapchain of 3 images on the 30 FPS presets: `DM_VK_SWAP_IMAGES`

The default is 3 on Fidelity 30 and Low End 30. Everywhere else (Performance 60 included) it is 0, which asks the 285 count: at least 3, and 4 images in Performance 60's 285 logs. `vka_swapq.h swq_pick` keeps the count between the surface's minImageCount and maxImageCount and under the arrays' length.

Nothing else assumes 4 images: every per-image array is `MAXIMG` (8) long and walked to `g_nimg`, and frames in flight (`NFRAME`) and the present queue (`PQ`) do not depend on it.

Asked and obtained are logged. Android's swapchain (`libvulkan`) makes minImageCount − 1 + the window's minimum undequeued buffers, so the obtained count can stay above the asked one on some devices. The line shows it:
```
swapchain images (DM_VK_SWAP_IMAGES=3, preset): asked 3 (the 285 request: 3), obtained 4; surface minImageCount 3, maxImageCount 0
```
The effect is in `[m] presentq:` / `[m] vsync:`.

**Test:** `t_android_swapq`.

## 4. The dispatches' c0: `DM_VK_C0_MEMO` (default 1)

`vka_c0memo.h`. c0 is one driver segment of 0xA00 bytes bound as one uniform buffer. It holds the compute stage's storage buffer rows, its uniform buffer rows, and the workgroup counts at `DMSH_C0_DISPATCH` (0x200), plus `DMSH_C0_DISPATCH_NVN2` (4) for NVN2. The shader reads the counts from that same buffer, so they cannot be moved to another binding without changing the shader ABI.

**Direct dispatches.**
- c0 is filled, hashed and compared in full against ways of its own (`DM_VK_DRV_MEMO_WAYS`).
- If it is equal, the way's span is bound: no new scratch span, no copy.

**Indirect dispatches.**
- The bytes compared are the part the GPU does not write: the count words are zeroed in the key.
- If they are equal, the way's span is bound again and the GPU copies this dispatch's counts into it right before the dispatch, as in 285.
- When the span was another indirect dispatch's, an execution barrier COMPUTE_SHADER → TRANSFER is recorded before the copy. The earlier dispatches' reads then finish before the counts are overwritten, whatever barrier settled them (a game's compute-to-compute barrier leaves the transfer stage out).
- Each dispatch reads the counts its own copy wrote. Directs and indirects never share a way.

The memo is emptied at each submission's start, like the others.

**Line:**
```
dispatch segments: c0 (DM_VK_C0_MEMO=1, 4 ways each): direct 118 a frame, hit 92 % (0.210 ms a frame); indirect 2 a frame, fixed part reused 50 % (0.004 ms a frame; its counts copied by the GPU into the span it binds, every time)
```
The `dstamp` line above it now counts c2 and the push bank only.

**Test:** `t_android_c0memo`, on a model of the GPU.
- 102 identical direct dispatches use 1 span; another count or buffer gets another span.
- Six indirect dispatches with the same fixed part share 1 span, and each reads its own counts, never an earlier one's.
- A direct dispatch after them reads its CPU counts.
- Switched off, every dispatch gets a fresh span.

## 5. Storage view cache by image: `DM_VK_STORAGE_VIEW_MEMO=2` (new default; 1 = the 285 memo by ID, 0 = none)

`vka_vsmemo2.h`, `vka_tex.c storage_view_rec2`. The key:
- the image object and its `VkImage`;
- the texture's serial;
- two independent 64-bit hashes of the registration's view fields: the descriptor, the storage address and size, the swizzle, the slot kind and the registration's view;
- the shader's dimension and the storage flags.

The texture ID is not in it.

**Skipped on a hit:**
- the texture's image lookup and first-use path (`vka_tex_get`);
- the view format and class checks;
- the storage upgrade;
- the view list search (`id_view`).

**Still done on a hit:**
- the serial → image lookup and its validation (same object and `VkImage`, no zero-shared memory, not an attachment of the open pass, storage use);
- the registration's pool check (`treg_dead`);
- the GPU-write mark (`vka_img_written`) and the use stamps;
- the pool table slot of a texture ID the view was not bound under yet (`slot_refresh_rec`: the texture's own view, written as `id_view` writes it). Shaders that read the pools by ID read that slot, and with a key that no longer contains the ID, nothing else would write it. This is the cost a hit cannot skip.

**Line:**
```
slow dispatch: storage view memo by image (DM_VK_STORAGE_VIEW_MEMO=2): hit 97.4 % (12931 of 13276), 0.41 us a hit, 6.80 us a miss; pool slots written on a hit (a new texture ID) 6800; evictions 0, puts 345; entries 345 of 4096 in 331 sets of 1024
```

**Test:** `t_android_vsmemo2`. 40 images bound under a new ID every frame for 300 frames hit 99.7 %; the 285 key gets no hits. Another view format, dimension, storage flags, a remade `VkImage`, another serial or a destroyed image all miss.

## 6. Game thread on the big cores: `DM_GAME_THREAD_BIG` (default 1)

`vka_bigcore.h bc_pick`, `vka_perf.c game_thread_big`. When the first game thread submits (`vka_perf_game_thread`):
- with two or more cores at the highest max frequency, vk-replay goes on the first of them and the game thread on the others: they never share a core;
- with one such core, vk-replay keeps it and the game thread takes the next cluster;
- with one cluster, nothing moves.

Only `sched_setaffinity`, as `DM_VK_FAST_CORES`. vk-enc is left where it is. The placement is logged once:
```
game thread placement (DM_GAME_THREAD_BIG=1): game thread 5123 on cpus 0x80 (set), vk-replay 5201 on cpu 6 (set), vk-enc 5202 left where it is; max MHz: fastest 4320, cpu 6
[m] clock: vk-replay while recording p50 4320 min 4320 MHz (60 samples, cpu p50 6); game thread while submitting p50 4320 min 3110 MHz (30, cpu p50 7; DM_GAME_THREAD_BIG=1, cpus 0x80)
```

**Test:** `t_android_bigcore`: the 8 Elite layout (6 × 3.53 + 2 × 4.32 GHz), one fast core, one cluster, and nothing known.

## 7. Cheaper write faults: `DM_TEX_WP_RUN` (default 1)

`nvn_wprun.h wpr_run`, `nvn_dirty.c`.
- 285 already released the run of protected pages around a faulting page, capped at `DM_DIRTY_FAULT_RUN_KB` (1 MiB) each way.
- Now `nvn_dirty_protect` marks the first page of each protection, and the page after its last, in a per-range byte array (`bnd`, allocated with the range like `ever`).
- The fault walks to those marks: the texture's whole protection is released at its first fault, up to a hard bound of 64 MiB each way that holds even without marks.
- The handler stays signal-safe: atomic loads of arrays the range owns, no lock, no allocation. No fallback was needed because the range can always be found that way.
- The whole texture is stamped written, so its next use uploads it again.

**Line:**
```
[m] wpfault: 120 write faults on tracked texture storage, 3.70 ms in the handler, worst frame 40; by thread: 5123 120; pages released 30720 (256.0 a fault), faults avoided (est., against the 285 run of 1 MiB each way) 0 (DM_TEX_WP_RUN=1: a fault releases its texture's whole protection)
```

**Test:** `t_android_wprun`.
- A fault in a 12 MiB texture releases exactly its 3,072 pages, never the texture next to it. That is 5 faults avoided against the 285 run.
- The 285 run is capped and crosses texture bounds.
- Pages already released end the run.
- The hard bound holds with no marks.

## 9. The second Fidelity pass

**9a, diagnosis (on).** `vka_repass.h`, `vka_draw.c rpx_*`. Every pass of a frame keeps:
- its draws, the occlusion queries begun in it, its distinct pipelines (program triples) and its attachments;
- three order-sensitive hashes over its draws:
  - `geo`: the vertex / mesh programs, counts, firsts, base vertex, instances, index and indirect addresses;
  - `full`: geo plus the pixel program, depth function and colour mask;
  - `src`: each draw's op record in the submitted command memory, set by `vka_exec.c` before the draw.

At the frame's end, the two passes with the same `geo` and the most draws (at least 64) are reported:
- **identical:** `full` equal;
- **made by:** the game when `src` differs (it recorded the draws twice), the replay when it is equal within one submission, or the game submitting the same command memory again;
- **used:** whether the second pass's attachments are sampled or bound again later in the frame (`vka_rpx_read` from the texture bindings and pass begins).

Draws the replay itself adds (`prepass_draw` / `prepass_side`, the mesh prepass workaround) are counted apart as "replay-made".

```
[m] repass: frames with a repeat 150 of 150; last in frame 9123 (41 passes): pass 7 [att 7a1c... 0 0, 1449 draws, 1399 queries, 38 pipelines, 0 replay-made] and pass 9 [att 7a1c... 7a2f... 0, 1449 draws, 1399 queries, 52 pipelines, 0 replay-made]; commands identical: no (the same geometry; another pixel program, depth function or colour mask); made by the game (other op records: the game recorded the draws twice); second pass's attachments read later in the frame: yes
```
(An example of the format; the values come only from a phone run.)

**Test:** `t_android_repass`.
- A depth prepass and its colour pass over the same 1,450 draws: a repeat by the game, not identical.
- The same op records twice in one submission: the replay, identical.
- The same command memory submitted again: the game.
- Small passes and different draw sets are not reported.

**9b, removal (`DM_VK_SKIP_REPASS`): not implemented, by the item's own rule.** The code shows the replay does not make the repetition.
- `vka_exec.c exec` handles each draw op of a command memory once per submission of it (`OP_DRAW` / `OP_DRAW_IDX` → `vka_draw`).
- `vka_rp_resume` goes on after a park; it does not repeat.
- The only places one guest draw is recorded twice are `vka_draw.c prepass_draw` and `prepass_side`, the mesh prepass workaround (`DM_GAME_MESH_PREPASS_CUT`). They run only on Qualcomm's own driver without mesh emulation. They add one depth draw for a listed colour draw, or run a cut prepass draw with rasterizer discard: not a second pass of 1,450 draws, and counted apart.
- So the second pass is the game's own: OoT's depth prepass and colour pass (the pairs `DM_GAME_MESH_PREPASS_CUT` lists), or its occlusion pass. Removing it would drop draws the game asked for.
- `[m] repass` will say which on the phone. Without that proof the key is not added. It would be a switch that removes the game's own draws.

## What changed against 285, by preset

| | Fidelity 30 | Low End 30 | Performance 60 | No preset |
|---|---|---|---|---|
| Readahead, imprecise queries, narrow mesh barrier | removed (all were off by default in 285) | removed | removed | removed |
| GPU profile | 284's report (passes counted again) | same | same | same |
| `DM_VK_POOL_FAST` | 1 | 1 | 1 | 1 |
| `DM_VK_TEX_PREUPLOAD` | 1 | 1 | 1 | 1 |
| `DM_VK_SWAP_IMAGES` | 3 | 3 | 0 (285 request) | 0 |
| `DM_VK_C0_MEMO` | 1 | 1 | 1 | 1 |
| `DM_VK_STORAGE_VIEW_MEMO` | 2 (was 1) | 2 | 2 | 2 |
| `DM_GAME_THREAD_BIG` | 1 | 1 | 1 | 1 |
| `DM_TEX_WP_RUN` | 1 | 1 | 1 | 1 |
| New lines | `[m] repass`, `286 config`, `swapchain images`, `game thread placement`, the c0 and view-memo dispatch lines | same | same | same |

Fidelity itself is unchanged: resolution, occlusion, distance, mesh and effects are as in 285.

## Technical limits (rule 2)

- **Item 3, the count obtained.** Android's swapchain (`frameworks/native/vulkan/libvulkan/swapchain.cpp`, `CreateSwapchainKHR`) makes `minImageCount − 1 + the window's minimum undequeued buffers` images. A request below the surface's `minImageCount` is invalid Vulkan. So asking for 3 may still give 4 on a device whose window keeps two buffers undequeued. The request is made and the obtained count logged. Whether it is 3 on the phone is only known from a run.
- **Item 9b.** Not applied, as above. That is the item's own condition, not a shortcut.
- None of the other items left anything out.

## Checks

- **Host tests:** 76 tests pass (the `t_android_*` tests and `t_detail`), the 9 new ones included (`t_android_gpstep`, `poolfast`, `preup`, `swapq`, `c0memo`, `vsmemo2`, `bigcore`, `wprun`, `repass`).
  - `t_android_fileback` (hole punching) and `t_android_guestmap` (mapping names) fail on this WSL kernel. They fail the same way on the 285 commit `1393e1a74b`, so they are environment failures, not regressions.
  - The full `make run` does not build here: `t_language` needs macOS's `qos_class_t`.
- **Python:** `env_switches.py --check`, `advanced_switches.py`, `test_env_switches`, `test_nvn_name_table`.
- **Build and APK:** NDK clang on every touched file, then the Gradle build, `check_jni.py`, `apksigner`, `aapt2` and the label in the dex.
