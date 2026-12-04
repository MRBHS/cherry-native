# Cherry Native 1.0.5 (283) — notes

Base: 282-fix1 (`49b500ae15`), branch `evolved-283`. No Prepare change, no Switch 1 / Peanuts change, nothing of Fidelity 30's picture reduced, no uclamp, no root.

## Done

### Phase 1 — clock by preset

- **1.1 One owner per thread (`adpf_owner`, `vka_perf.c`).**
  - Every ADPF thread has one owner session: the main one or the per-thread one. The per-thread session takes its threads first, and the main session is rebuilt without them.
  - If the graphics-pipeline session fails, its fallback never takes those threads.
  - Each session made is logged once: `adpf session: <kind>; tids ...; target ...; made / not made`.
  - Suspected cause of error 16 (EBUSY): a thread was in two sessions at once, partly because of 282's "each thread alone" retry.
- **1.2 The per-thread session of `vk-replay` and `vk-enc` is back.** As in 281: target half the cap's period, and each frame reports the replay's recording time.
  - Key `DM_VK_THREAD_ADPF`: 0 off, 1 on, -1 (default) follow the preset.
  - The launcher passes the applied preset as `DM_VK_PRESET` (`perf60` / `fid30` / `low30`, from `GameDisplay`'s profile). That line is written by code, not by a user env.
  - Per-preset defaults:

    | Preset | Per-thread session | Busy wait | GPU floor |
    |---|---|---|---|
    | Low End 30 | on (16.7 ms) | 1 | off (preset, 281) |
    | Performance 60 | on (8.3 ms) | 1 | Automático |
    | Fidelity 30 | off | **2 (always)** | as in 282-fix1 |

  - Fidelity's only change from 282-fix1 is busy wait 2 instead of 1.
- **1.3 Protection.**
  - If making or updating the session returns an error, it is turned off for the run and logged once.
  - The session is made once per run. A preset change only turns its reports on or off.
  - New line every pace window: `tadpf=on/off (preset P, DM_VK_THREAD_ADPF=V); target X ms, reported Y ms a frame on average; replay core MHz now Z`.

### Phase 2 — cleanup

- **2.1 `DM_VK_BUF_RUN_CACHE` removed.** Code, key, structures, test (`t_android_runcache`), header (`vka_runcache.h`), live-table entry and log fields are gone. Lookups go straight to `vka_addr_run` / `vka_gpu_addr_run` as in 281.
- **2.2 Spike capture limited to gameplay.**
  - A frame is skipped when:
    - a scene change or loading came within 60 frames (a new pipeline, or over 4 MB of uploads in one frame);
    - the frame itself uploaded over 4 MB;
    - the window's GPU mean is under 2 ms;
    - it is within the first 600 frames of gameplay.
  - A capture fires only above the window's p99 and 1.4× its p50, at most 3 a session and 10 s apart.
  - Skipped spikes are logged with the reason, up to 8 times.
  - The capture is the panel's existing one-frame GPU profile, which already logs each pass and dispatch with its pipeline key (`gpu prof` lines). It captures the next frame.

### Phase 3 — CPU

- **3.1 Dispatch stamp (`DM_VK_DRV_STAMP_DISPATCH`, default 1).**
  - Why it never hit: `drv_seg` left the compute stage out entirely (`st != 5`). A dispatch's c0 holds its group counts, which an indirect dispatch has the GPU copy into its own c0.
  - Fix: c2 (the 2.5 KB of handles behind `5a2e37058f21c8a5` / `b17c9888c1395220`) and the push bank now use the memo by stamps (`s_tex[5]`, pool bases, `s_push`). c0 is still built for every dispatch. A different binding never shares a segment.
  - Log: `dispatch segments: dstamp hit X %, ..., Y ms a frame`.
  - **Needs the visual check** the prompt asks for. If anything looks wrong, set `DM_VK_DRV_STAMP_DISPATCH=0`.
- **3.2 Storage view memo (`DM_VK_STORAGE_VIEW_MEMO`).** This is 282's `DM_VK_TEX_MEMO_STORAGE`, renamed (one key, one implementation).
  - Measured as the prompt asks: each miss is counted by the first field that differed (none, shape/flags, registration, serial, image object, VkImage, zero-shared, pass attachment, storage use), along with views made per dispatch.
  - Invalidation is already only when the image is let go or remade (282's generation fix). The key correction itself needs this histogram from the phone. See "Not done".
- **3.3 Uploads: measured only.** New line `uploads in recording: N over 2 ms ...; worst X ms, texture serial S, M MB`. Moving uploads out of recording was not done; see below.

## Off by default, and why

- `DM_VK_THREAD_ADPF` is off for Fidelity 30 so that it stays as in 282-fix1.
- Nothing new is off by default, because the parts not done were not given keys (no key that does nothing).

## Not done in 283

These are left for 284. Each needs either the phone's measurements from 283 or work too large to make safe here.

- **3.2 (correction):** the key and invalidation fix depends on the miss histogram above. The likely culprits are "VkImage" (an image remade by the storage format learning) or "pass attachment".
- **3.3 `DM_VK_ASYNC_UPLOAD`:** recording the large uploads into a transfer command buffer before the frame's recording, with the same visibility. Only the measurement is in.
- **3.4 `DM_VK_FLOW_COALESCE`:** measuring each wait between queues (pair, reason, time, top 5) and grouping them. Not started. The existing `flow waits a frame` line still runs.
- **3.5 Draws:** skipping identical state re-sends. Not started. The 282 draw cache by stamps is unchanged.
- **4.1 Diagnosis:** partly covered. The spike capture logs the passes and dispatches with their keys through the existing GPU profile report. The top 5 against the window mean, and the "pipeline made in that frame" flag, are not added.
- **4.2 / 4.3 / 4.4** (background compile of pipelines seen mid-frame, render pass load/store, staging pools idle over 10 s): not started.

## Tests

- **Host (WSL):** `t_android_busywait`, `t_android_occlat`, `t_android_vsmemo`, `t_android_drawcache`, `t_android_qsched` pass.
- **Python:** `test_env_switches` and `test_nvn_name_table` pass. `env_switches.py --check` and `advanced_switches.py` also pass.
- **Phone (short, if one is connected):** see the delivery message.
