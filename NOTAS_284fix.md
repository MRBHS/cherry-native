# Cherry Native 1.0.6 — 284-fix1 (label `284f1@<hash>`, versionCode 284)

Measurements only, on top of 284@d0a38a7ff0. Nothing in Part 1 of 284, Prepare, Switch 1/Peanuts or Fidelity changed; no uclamp, no root, no new switches.
Each `[m]` line is printed once per pace window (~5 s) from aggregated counters: no I/O per frame.

## New and rewritten lines

### M7 — `[m] pool:` (vka_mem.c `vka_m7_pool_line`)

Placements by path (init, need, place, join, contig) and by thread (game, vk-replay, vk-enc, other): count, MB and ms; the `g_pl` lock and the lazy busy wait per thread; the worst placement (path, thread, MB, ms).

```
[m] pool: game need 3 (12.0 MB, 0.4 ms); replay place 5 (20.0 MB, 0.9 ms); replay join 1 (64.0 MB, 2.1 ms); worst replay join 64.0 MB 2.1 ms; lock waits: game 0.0, replay 0.3, enc 0.0, other 0.0 ms
```

`[longframe]` lines gain `; largest placement: <path> on <thread>, <MB> MB, <ms> ms`.

### M7 — `[m] upload:` (vka_tex.c `vka_m7_upload_line`)

For each upload over 2 MB, binned by: in the recording or outside it (by thread: vk-replay is the recording), first upload or re-upload, batch (`vka_up_on`) or the recording's `cb`. Each bin: count, MB, ms = decode (deswizzle) + staging copy + command recording. Then the worst upload with its texture serial.

```
[m] upload: in-recording first cb 2 (9.0 MB, 3.4 ms = decode 2.1 + staging 0.9 + record 0.4); outside re-upload batch 1 (4.0 MB, 1.2 ms = decode 0.7 + staging 0.3 + record 0.2); partial re-uploads 3 (7.5 MB, 2.0 ms; decode/staging/record: not split, ...); worst serial 1234 4.5 MB 2.1 ms (in-recording, first, cb)
```

Missing field: the split of the **partial re-uploads** (rows / parts / bands). Reason: `vka_tex.c` `vka_tex_prepare` → `upload_rows`, `upload_parts` and `bands_tracked` deswizzle and copy band by band inside one loop, interleaving the decode, the staging write and the copy command per band; there is no point between them to time one phase without timing each band (per-band clock reads). They are timed as one block (count, MB, ms) and the line says `no split`.

### M1 — `[m] fencesync:` (vka_exec.c `m1_slot_done`, `vka_m1_take`)

Each FenceSync records the part being recorded when it came and the records after it (at the commit). When the slot's timestamps are read (`gpu_slot_done`): parts after = last part − its part; GPU ms after = (bottom of the last part − bottom of its part) × tick period.

```
[m] fencesync: 2.00 a frame, 50 % at the end of their submission; parts after mean 1.20 p90 3; records after mean 140 p90 420; GPU ms after mean 0.850 p90 2.400, over 2 ms 18 (0 without GPU timestamps)
```

"without GPU timestamps": the slot had no part timestamps (no query pool or the read failed).

### M2 — `[m] signal:` (vka_exec.c calibration, vka_dev.c fence ring, hle_nvn.c wake)

Per submission (fence): GPU end (converted to the host clock) → `vkWaitSemaphores` return → `post_run` end → `g_done` published / waiters woken; and `g_done` → the game's `nvnSyncWait` running again.

```
[m] signal: GPU end -> wait return mean 0.180 p90 0.420 ms; -> post_run end mean 0.050 p90 0.120; -> g_done mean 0.010 p90 0.020; total mean 0.240 p90 0.560 (300 submissions); g_done -> game woken mean 0.090 p90 0.300 (120); calibration calibrated timestamps, deviation 1.2 us, 0 negative; game SyncWait 0.80 ms a frame (2.0 waits), QueueFinish 0.00 ms a frame (0.0)
```

Calibration method:
1. **Calibrated timestamps** (`VK_KHR_calibrated_timestamps`, else `VK_EXT_…`): once per window `vka_cal_window` takes three `vkGetCalibratedTimestamps` reads (DEVICE + host monotonic) and keeps the one with the tightest host window; offset = host − tick × period; deviation = that window / 2 (µs).
2. **Fence fallback** (no extension): each completion gives host-processed-time − last tick × period; the smallest of the window is the offset (a completion is never seen before the GPU ends it); deviation = window p50 − smallest.

"negative": submissions whose wait returned before the converted GPU end (calibration error); that segment is counted as 0.
GPU ends arrive when the slot is reused (its timestamps are read then), so a fence's segments come in a few submissions late; that is why they are aggregated per window.

`mtl_gpu_span` now returns the frame's GPU start/end on the host clock (0 while there is no calibration).

### M4 — `[m] fstep:` (vka_present.c ring of 128 by present ticket)

Marks per game frame: game CPU start (acquire return, hle_nvn.c) and end (`vka_present_reserve`), recording start/end (the worker's first J_SUB start to last J_SUB end before its J_PRESENT), last fence, GPU end (`vka_m2_gpu_ns`), `g_done` (`vka_m2_done_ns`), present on vk-present (after `vkQueuePresentKHR`), display time (M3). A frame is classified 8 presents later (by then its GPU end is in). Vsyncs from the present-to-present interval; for 2+ vsyncs the late stage is the one most over its budget:

| stage | measured | budget |
|---|---|---|
| game | acquire → present call | 16.7 ms |
| recording | first submission start → last end | 16.7 ms |
| GPU | GPU end − max(recording start, previous frame's GPU end) | 16.7 ms |
| signal | GPU end → g_done | 1.0 ms |
| present | max(GPU end, recording end) → present | 4.0 ms |

If none is over its budget, the stage closest to it (highest ratio) is counted with excess 0.

```
[m] fstep: 1 vsync 82 %, 2 15 %, 3+ 3 %; over 16.7 ms in the 2+ frames p50 16.90 p90 34.10 ms; late stage: game 4 (excess 3.10 ms) recording 20 (excess 5.40 ms) GPU 18 (excess 4.20 ms) signal 0 (excess 0.00 ms) present 2 (excess 1.10 ms); GPU end not in for 0 of them
```

"GPU end not in": no calibration yet or the slot not read yet; GPU and signal are not judged for those frames.
The vsync is the display's only when M3 is active; otherwise vsyncs are counted from present-to-present on the host.

### M3 — `[m] vsync:` (vka_present.c `timing_poll`, `vka_m3_disp_take`)

With `VK_GOOGLE_display_timing`: present → `actualPresentTime` (mean, p90) and the presents shown more than half a refresh after their `desiredPresentTime`.

```
[m] vsync: present->vsync mean 9.80 p90 15.20 ms (290 presents), 3 of 290 shown after the time asked for
```

Without it: `[m] vsync: present->vsync: not available (no display timing)`. (On Linux display timing stays off unless `NX_VK_DISPLAY_TIMING=1`.)

The old `[m] present:` line drops its "no display timing read" note.

### `284 config:`

A second `284 config:` line at device creation:

```
284 config: M2 calibration VK_KHR_calibrated_timestamps; display timing on (M3 present->vsync from vkGetPastPresentationTimingGOOGLE)
284 config: M2 calibration fence fallback (no calibrated timestamps: smallest completion deviation); display timing off (M3 not available)
```

## Missing fields

- M7 upload: the partial re-uploads (rows / parts / bands) are not split into decode / staging / record; the reason is given in the M7 upload section above.
- Nothing else is missing for M1, M2 or M4.

## Checks

Release build compiles. Host tests: env switches and the NVN name table. No adb and no phone run.
