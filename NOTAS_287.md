# Cherry Native 1.0.9 (287)

Base `evolved-286` @ `6c5dc3f896`. Branch `evolved-287`. versionCode 287, tag `Cherry Native 1.0.9 · 287@<commit>`.
No adb, no phone run: compiled (NDK clang on every touched file, then Gradle), host tests and APK checks. Prepare, Switch 1 / Peanuts, Fidelity, uclamp, root: untouched. No new NVN stub.
Order 3, 1, 2, 4, 5, 6, 7, 8, one commit each. Each new switch is on by default; at 0 its code does what 286 did with `POOL_FAST=0`.

```
287 config: DM_VK_PRESET=perf60; DM_VK_POOL_FAST=0 (default); DM_VK_TEX_PREUPLOAD=1 (default); DM_VK_SWAP_IMAGES=0 (default); DM_VK_C0_MEMO=0 (default); DM_VK_STORAGE_VIEW_MEMO=2 (default); DM_GAME_THREAD_BIG=1 (default); DM_TEX_WP_RUN=0 (default); DM_VK_PACING=1 (default); DM_VK_PROT_SHADOW=1 (default); DM_VK_POOL_RESERVE=1 (default); DM_VK_POOL_SKIP_ZERO=1 (default); DM_VK_SLOT_MEMO=1 (default); DM_VK_REPASS_DIAG=0 (default); DM_VK_BUSY_WAIT=1 (preset); DM_VK_MAPS_CACHE=1 (default); off by default since 287: DM_VK_POOL_FAST, DM_VK_C0_MEMO, DM_TEX_WP_RUN; DM_VK_SWAP_IMAGES=0 asks the 285 count
```

## 3. Turn off what did not work

New defaults:
- `DM_VK_C0_MEMO=0` (`vka_draw.c drv_memo_reset`);
- `DM_TEX_WP_RUN=0` (`nvn_dirty.c g_wprun`, now on only for an env value other than 0);
- `DM_VK_POOL_FAST=0` (`vka_mem.c pool_fast`).

The code stays, for tests by env.

Also:
- `vka_memu_bar_n` is now 2 entries long and `g_bc_game_tid` is gone.
- The repass diagnostic is behind `DM_VK_REPASS_DIAG` (default 0). Its `rpx_draw` call in `draw_body` no longer runs, and `[m] repass:` says `off`.
- Its draw count is fixed. A draw is now held pending and committed to the pass that is open at the next draw or at the pass end (`rpx_commit`), so the draw that opens a pass counts in that pass.

**Test:** the existing `t_android_repass`, `t_android_c0memo`, `t_android_wprun` and `t_android_poolfast` (they test the code, which stays).

## 1. Frame pacing at 60 FPS: `DM_VK_PACING` (default 1, every preset)

`vka_pacing.h pc_want`, `vka_present.c`. Every image whose period is at most 1.5 refreshes now gets a `desiredPresentTime`; in 286 these went out untimed. Above 1.5 refreshes and with frame generation, the 286 code is unchanged.

- **1a, timed present:** `want = max(last + max(period, refresh), now + delay)`, rounded up to the vsync grid. The grid is anchored at the last `actualPresentTime` from `vkGetPastPresentationTimingGOOGLE`. `delay` is the previous window's present → screen p90 (`[m] vsync` measures it), clamped to [0, 1 refresh].
- **1b, anti-burst:**
  - never less than `last + refresh`, so after a late frame the next goes to the next free vsync;
  - with more than 2 images waiting in the present queue, the delay is halved until 2 or fewer wait;
  - no image is dropped and the game sees nothing different.
- **1c, protection:** without display timing or a refresh duration, or when `vkGetPastPresentationTimingGOOGLE` fails, pacing turns itself off for the run, with one line in the log.

**Line:**
```
[m] pacing: DM_VK_PACING=1; on screen: 1 refresh 270, 2 22, 3 3, more 1 (of 296); bursts 0; delay mean 15.40 p90 16.67 ms (300 presents timed); shown after the time asked 4
```

**Test:** `t_android_pacing`.
- Frames of 15, 18, 15, 22 and 15 ms (twice) on 60 Hz: every time is on the grid, at least one refresh apart, with no burst.
- A late frame followed by one ready at once.
- A full queue shrinks the delay.
- A 30 FPS period holds two refreshes.
- Off (no refresh known): no time, the 286 path.

## 2. Protection shadow instead of `/proc/self/maps`: `DM_VK_PROT_SHADOW` (default 1)

`vka_protshadow.h`, `vka_mem.c`. One signed byte per page of the guest block holds the protection the host's own calls left there, or "unmapped", or "unknown". It is updated after every call that changes protection or mapping:
- the `mmap` / `munmap` / `mprotect` / `mremap` wrappers of this library;
- through them, the dirty tracker's protections and releases (`nvn_dirty.c mp`, its fault handler included: atomic stores only, signal-safe), `run_protect` and the host's memory SVCs;
- the swaps' calls (`sw_mprotect`, `sw_mmap_fixed`), which cover place, unplace, the give-backs, joins and the kept-memory frees;
- the Vulkan driver's own maps and frees, which this library does not see: they mark their range unknown (`sw_hole_check`), and a successful placed map marks it read-write (place, join, the fd-alias map).

`prot_runs` (the "protections read" step of a placement) answers from the shadow when the whole range is known. Otherwise it reads the 286 way (snapshot or text) and seeds the shadow from the answer.

**Consistency check.**
- Every 256th shadow answer is compared with `/proc/self/maps` for that range. An answer for a range the shadow does not wholly know goes to the text anyway.
- A difference gets a `[RED]` line with the range, the shadow's run and the text's. The shadow is corrected from the text, and the text's answer is used for that placement.
- After 3 differences the shadow is off for the run.

**Fragmentation.** `[m] maps:` gives the count of mappings, the worst of the run and the limit. Joining adjacent mappings further is not possible from the host:
- the host's calls already walk runs, one call per run of one protection (`prot_apply`, `prot_readonly`, `nvn_dirty` `release_pages` and protect);
- the anonymous pieces the host maps back merge with their neighbours (`sw_mmap_fixed`, `MAP_NORESERVE`, noted in 286);
- the kgsl maps of placed memory never merge again once split (`nvn_dirty.c`, the note at `fault_run`): a kernel driver rule.

**Lines:**
```
placed memory: 256 placements: allocation 210 ms, protections read 40 ms (3 lines of /proc/self/maps a placement; DM_VK_PROT_SHADOW on: 241 answers from the shadow, 15 from the text, 0 differences), copy ...
[m] maps: 31200 memory maps now, worst 32484 this run, limit 65530 (50 %); protections: shadow on, 2410 answers from it, 120 from the text, 0 differences
```

**Test:** `t_android_protshadow`, against the test process's own `/proc/self/maps`.
- Mapping, 40 protections, unprotections, a "placement" (made read-write, then the protections put back) and a give-back (unmapped, then mapped again) keep the shadow equal to the text.
- An unknown page sends the read to the text.
- A forced difference is found and corrected.

## 4. Pre-upload without the alignment rule: `DM_VK_TEX_PREUPLOAD` (default 1)

`vka_preup.inc pu_run`, `vka_preup.h pu_check`.
- The rule that the storage start and size be multiples of the tracker's block is gone. The protection covers the texture's pages as `upload_tracked` does. A write to a shared edge page after the stamp reads as written, and the first use then takes the 285 path.
- Refusals are counted by reason in `[m] upload`: unaligned (always 0 now), cancelled, has image, unmapped, sparse, soft, scaled, untracked, pool changed, video, gw, image, alloc, decode, record, submit.
- **Lock.** The checks, `img_create_` and the protection stay under `g_tmu`. `img_create_` adds to `g_img_bytes` and takes image memory from the allocator the recording uses under the same lock (`vka_imem_bind`), so it cannot move out. The time held, and the recording's wait for it (`vka_tex_get` while `vk-preup` holds the lock), are measured.

**Line:**
```
... pre-uploads (DM_VK_TEX_PREUPLOAD=1): queued 400, done 380 (...); not made, by reason: unaligned 0, cancelled 2, has image 5, unmapped 0, sparse 0, soft 3, scaled 0, untracked 10, pool changed 0, video 0, gw 0, image 0, alloc 0, decode 0, record 0, submit 0; vk-preup held the texture lock 18.40 ms, the recording waited for it 1.20 ms (14 times)
```

**Test:** `t_android_preup`.
- A texture at `0x12340200`, `0x30a00` bytes (not aligned to 64 KiB, nor to 4 KiB) passes the checks.
- Ready and unwritten, it is used; written after the stamp, it takes the 285 path.
- Untracked and GPU-written content are refused by name.

## 5. The right game thread on the fast cores: `DM_GAME_THREAD_BIG` (default 1)

`vka_perf.c`, `vka_bigcore.h bc_choose`, `hle_nvn.c` (`vka_perf_submit_note` at every submission).
- Submissions are counted per thread (16 slots, atomics).
- At each window's end the busiest thread is pinned to the fast cores. Another one replaces it only after submitting over twice as much for 2 windows in a row; the one left gets every core back.
- vk-replay is pinned to its fast core, apart from the game thread's, at the first window where its thread exists.
- Each affinity is read back with `sched_getaffinity` and logged.
- `[m] clock` samples the pinned thread only and prints its TID.

**Lines:**
```
game thread placement (DM_GAME_THREAD_BIG=1): thread 5130, 3011 submissions of 3120 this window, on cpus 0x80 (set; sched_getaffinity 0x80)
game thread placement: vk-replay 5201 on cpu 6 (set; sched_getaffinity 0x40), apart from the game thread's cpus 0x80
[m] submitters: 3120 submissions this window; thread 5130 3011 (97 %) pinned; thread 5123 109 (3 %); DM_GAME_THREAD_BIG=1, pinned 5130 (cpus 0x80), vk-replay pinned
```

**Test:** `t_android_bigcore`.
- The first window pins the busiest thread.
- 1.5× more submissions do not take its place; over 2× for one window does not either; over 2× for two windows does.
- An empty window moves nothing.

## 6. Memory reserve and untouched pages

**6a. `DM_VK_POOL_RESERVE` (default 1)** (`vka_memres.h`, `vka_mem.c mres_*`).
- **Sizes:** every placement's size is learned and saved in `DM_TEMP/vk_pool_sizes.txt` (the scheme of `vk_view_formats.txt`), then loaded at the next run.
- **The thread:** `vk-memres` runs on a middle core and keeps one new block (`VkBuffer` + `VkDeviceMemory` of the guest type, bound, **never mapped**) of each size seen at least twice, the most placed first, up to 600 MB.
- **A placement** of that size takes the block instead of `seg_buffer` + `vkAllocateMemory` + bind on its own thread, and the thread makes the next one.
- **Safety rule:** a block enters the reserve only when the thread makes it (`mr_put_new`), and leaves it for good (`mr_take`). Once mapped, its free is the give-back's (`unplace`), because of the Adreno `vkFreeMemory` rule (`vka_mem.c`, the note at `unplace`). A never-mapped block has no range, so it is freed directly.
- **Pressure:** below 1,024 MiB of MemAvailable everything is freed and nothing is made for 30 s. The reserve appears in the `memory:` line.

**6b. `DM_VK_POOL_SKIP_ZERO` (default 1)** (`vka_mem.c copy_readable_`).
- Into **new** memory, the pages `/proc/self/pagemap` shows neither present nor swapped (untouched: they read zero) are not copied. The pagemap is read with one `pread` per 512 pages.
- Not over file-backed pieces (`fb_overlaps`: their pages come from the file), not into memory reused from a finalized pool, and not when the pagemap cannot be read.
- At the first use, a 64 KiB allocation of the guest type is checked to read zero. If it does not, the switch is off for the run, with one line in the log.

**Line:**
```
placed memory: reserve (DM_VK_POOL_RESERVE=1): 6 placements from it (1012.0 MB; allocation saved on the placing thread est. 455 ms), 8 blocks made on vk-memres, 507.9 MB held; copy (DM_VK_POOL_SKIP_ZERO=1, new memory zero): 640.3 MB of untouched pages skipped, pagemap 9 ms
```

**Test:** `t_android_memres`.
- Sizes seen twice are wanted, the most placed first, under the 600 MB cap.
- A taken block is gone for good and is not taken again; another memory type is not taken; the drain empties the reserve.
- On the test process's own pagemap, 2 written pages of 16 are copied and 14 skipped.
- The rule keeps swapped pages, present pages and unread entries.

## 7. Slot memo by ID: `DM_VK_SLOT_MEMO` (default 1)

`vka_slotmemo.h`, `vka_tex.c storage_view_rec2`. Before `slot_refresh_rec` (`view_of`, then `g_tmu`), a per-ID entry is checked with atomic loads, without the lock. The entry holds the key whose view this slot holds: the image object, its serial and the registration's view hash. If it is the same, the slot write is skipped.

`slot_put_locked` clears the ID's entry on any write of the slot by any path. A new serial or image is another key.

**Line:**
```
slow dispatch: slot memo (DM_VK_SLOT_MEMO=1): slot writes avoided 11800 (0.05 us each), refreshed 1200 (2.10 us each); storage view memo by image ...
```

**Test:** `t_android_slotmemo`.
- 100 refreshes of the same ID and view: 1 write.
- A new serial writes.
- A write by another path clears the entry, so the next refresh writes.
- Switched off, every refresh does the work.

## 8. Measurements

- **`[m] presentmodes:`**, once, when the first swapchain is made: the modes the surface offers (`vkGetPhysicalDeviceSurfacePresentModesKHR`), and the one used (FIFO).
- **`memory:`** now lists: placed pools (guest), arenas, staging, images, pipelines, Vulkan buffers, native heap, **pool reserve**, **pre-uploads**, and the rest as "not identified".
  - Next to it, `/proc/self/smaps_rollup` splits the RSS into anonymous (the guest's unplaced RAM is in it), file, and shared / driver maps. It is read once per window, on the pace thread.
  - The guest's unplaced RAM and the driver's own memory cannot be told apart from the rest with a cheap read. smaps_rollup's anonymous / shared split is the closest, and that is what the line gives.
- **`busy wait`** gains the spin as a share of one core over the window, and the hottest thermal zone at the window's start and end.

## What changed against 286, by preset

| | Performance 60 | Fidelity 30 | Low End 30 |
|---|---|---|---|
| Timed presents (`DM_VK_PACING`) | **new**: at 60 every image timed (286: none) | images up to 1.5 refreshes timed; 30 FPS holds as in 286 | as Fidelity |
| `POOL_FAST`, `C0_MEMO`, `WP_RUN` | 1 → 0 | 1 → 0 | 1 → 0 |
| Protection shadow | on | on | on |
| Pre-upload | without the alignment rule (now runs) | same | same |
| Game thread | busiest thread, vk-replay pinned | same | same |
| Pool reserve and skip | on | on | on |
| Slot memo | on | on | on |
| Repass diagnostic | off (was on) | off | off |

Fidelity's quality settings are as in 286.

## Technical limits (rule 2)

- **Item 4, `img_create_` out of the lock.** Not possible. `img_create_` adds to `g_img_bytes` and takes image memory from `vka_imem_bind`, which the recording thread uses under `g_tmu` (`vka_tex.c img_create_`, the `vka_imem_bind` / `g_img_bytes` lines). Moving it out would let two threads use the allocator at once. The lock time and the recording's wait are measured instead, which is the fallback the prompt names.
- **Item 2, merging mappings.** No more is possible than what is described above; kgsl maps never merge again (a kernel driver rule).
- **Item 8, the full RSS.** smaps_rollup does not separate the driver's memory from other shared memory or the guest's anonymous RAM from other anonymous memory. The line shows its split, and the remainder as not identified with its value.

Nothing else was left out.

## Checks

- **Host tests:** 80 tests (the `t_android_*` tests and `t_detail`) pass, including the new `t_android_pacing`, `t_android_protshadow`, `t_android_memres` and `t_android_slotmemo` and the extended `t_android_preup` and `t_android_bigcore`.
  - `t_android_fileback` and `t_android_guestmap` fail on WSL with the same messages as on 286 and 285 (kernel: hole punching and mapping names).
- **Python:** `env_switches.py --check`, `advanced_switches.py`, `test_env_switches`, `test_nvn_name_table`.
- **APK:** Gradle build, `check_jni.py`, `apksigner`, `aapt2` and the label in the dex.
