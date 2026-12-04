# Cherry Native 1.0 (build 278)

Base: 277 (`128dbf6dc5`), branch `evolved-278`. Game: Ocarina of Time (`0400486024DEC000`, v131072). **No new Prepare is needed.** The shader identity is unchanged (DMSH 860e912242b5, Vulkan 1a685f0ad1e7, ABI 2059ca1e9d54).

Not touched:
- Switch 1, the Peanuts UI (apart from the brand text), Prepare, Dock, covers, upscalers, VRS and draw distance;
- `CHUNK` / `CHUNK_PASS`, `QS_STUCK_NS`, the gates, `DM_VK_MESH_EMU_COND`, the scoped barriers, the producer order, the overlay and the unified settings;
- `DM_VK_FAST_CORES`, `DM_VK_SUBMIT_MERGE` and `DM_VK_FLOW_REORDER`.

## Items

| Item | What was done | Files | Keys (default) |
|---|---|---|---|
| 1 Occlusion by program | The class key is now the **program** of the draw that counts: vertex/mesh and fragment shader keys, target 0's blend and colour mask, the depth test/write/compare and the stencil test. The 277 content key (uniform bytes) is gone; only the light test remains. A new key is learned for **4 frames** (all its queries counted, each target noted). A light target (additive blend or no colour, with no depth write) makes it **light**; any other target makes it **constant 1** (no begin/end, copy or read: the `DM_VK_OCCLUSION=0` path). A key read only by the CPU is classed by its test draw. **Safety:** constant keys still record where their reports go, so a render condition with a light target turns the key back into light. The constants are re-learned every 600 frames. The table holds 1,024 keys. | `vka_oqclass.h`, `vka_exec.c`, `vka_draw.c` | `DM_VK_OCCLUSION` (unchanged: 2 on OoT) |
| 2 ADPF | Reported work = `min(cap period, max(frame recording, frame GPU))` (`vka_adpfwork.h`). The recording time is the pace window's mean per frame; the GPU time is the frame's own. 277 added the two together and took the span of overlapping frames (69–81 ms). The target is still the period. | `vka_adpfwork.h` (new), `vka_perf.c` | `DM_VK_ADPF_WORK` (1) |
| 3 Frames in flight | When unset, it now follows the cap in force: **2 at 30, 1 at 60** on OoT, 1 on other games. `DM_VK_WORKER_FRAMES`, unless set, follows it at each present. `DM_VK_FRAMES_IN_FLIGHT=2` still asks for 2 at any cap. "held" is split by cause. | `vka_worker.c`, `hle_nvn.c`, `vka_perf.c` | `DM_VK_FRAMES_IN_FLIGHT` |
| 4 Dispatch descriptors | Per-program log (bindings, images, buffers, array entries, µs, reason) for `b17c9888c1395220`, `5a2e37058f21c8a5` and any other above 100 µs. **Cache:** a dispatch identical to the one before it on the command buffer (program, layout, stamps, uniform bindings, group counts, not indirect) does not rebuild its descriptors when no compute push came in between. A wrapper over `vkCmdPushDescriptorSetKHR` counts every compute push, and the c0 of the same submission stays valid. | `vka_draw.c`, `vka_exec.c` | `DM_VK_DISP_DESC_CACHE` (1, live) |
| 5 "Otimizar vegetação" removed | Removed the `mesh_plane_store` rewrite (recogniser and emitter), `DM_VK_MEMU_PLANE_LUT`, the `mesh plane lookup` line, the "Otimizar vegetação" row, the `test_memu_plane_lut.py` test, `plane_fixture.py` and `memu_plane_audit.py`. Our translator already writes each plane with one store (87 of the 92 OoT helpers are the "copied form"), so there was no gain to be had. | `vka_memu_spv.c/.h`, `vka_exec.c`, `ExperimentalOpts.java`, `Evolved273Test.java` | — |
| 6 Cherry Native 1.0 | See "Brand". | see below | — |

## Item 3: the cause of "held 3 vsyncs 125" at the 60 cap

- At the 60 cap the frame's GPU time was 26.2 ms, above the 16.7 ms of one vsync.
- The frame step (`fstep_tick`) does what it was designed to do: it steps the hold up to 2 vsyncs (30 fps) for frames that do not fit. With Hold 60 off, that is the expected behaviour, not a lock-up.
- The 277 counter, at the 60 cap, counted **every** frame held beyond one vsync as "held 3", so the 125 were frames held for 2 vsyncs because of a late GPU. The label was wrong.
- Two in flight cannot overlap a GPU-bound frame. The 42.5 ms span (recording start to GPU end) is the extra frame in the queue: latency, not overlap.
- The present ticket does not wait for frame N−1. The queue allows 8 tickets, and the present waits only for `vka_fence_queued()`.
- **Fix:**
  - the default goes back to 1 at the 60 cap (2 at the 30 cap);
  - the line splits "held" into late GPU / late recording / pacer;
  - 2 at the 60 cap remains available through `DM_VK_FRAMES_IN_FLIGHT=2` for measuring.

## Item 4: the two programs' descriptors

The phone's log will give the exact numbers. The `dispatch descriptors:` line every 300 frames reports, for each of the two programs, the bindings, images, buffers, array entries and µs, plus the reason.

The 277 measurement put almost all of the cost in descriptors (9.2–24.4 µs on average; 714–1,970 µs for these two programs per frame, one dispatch each). Push descriptors were already sent only when they changed (`push_same`), so the cost lies in **building** the writes (`stage_writes`: one view and one write per binding).

The cache added here skips a **repeated** dispatch. A program dispatched once per frame does not repeat, so for these two it needs the **persistent set for large arrays**, updated only in the entries that changed. That is not done in this version: the binding layout must first be confirmed on the phone (the `reason:` field says whether it is "an array of many entries" or "many images"). The 200 µs target therefore depends on the next measurement.

## Brand (item 6)

| Where | Was | Now |
|---|---|---|
| App name (`app_name` through `-PnxLabel`) | BananaNative Evolved | **Cherry Native** |
| `strings.xml` (12 locales: the default, ar, de, es, fr, it, ko, pl, tr, uk, zh-rCN, zh-rTW) | Banana Native / Peanuts Native | Cherry Native |
| The game's top-left label and the home screen chip (`Signer.buildTag` / `Prefs.buildTag`) | `Peanuts Native test · evolved-277@128dbf6` | `Cherry Native 1.0 · 278@<commit>` |
| The log's first line (`NX_BUILD_TAG`) | the build tag | `Cherry Native 1.0 (278) · Cherry Native 1.0 · 278@<commit> · signer …` |
| About (`AboutPage`) | Peanuts Native | Cherry Native + "Baseado em BananaNative, Peanuts Native, Swap2-Native e outros projetos"; credits (`AboutData`) and licences unchanged |
| Library bottom panel, companion screen, build log subject, "details" copy (`BottomPanel`, `CompanionPage`, `BuildLogUi`, `PUi`, `Ui`) | Peanuts / Banana Native | Cherry Native |
| `versionName` / `versionCode` | 0.2.23.21 / 277 | **1.0 / 278** |
| APK | BananaNative-Evolved-… | `CherryNative-1.0-278-arm64.apk` |

Unchanged:
- the package `dev.nxnative.android.evolved` and the certificate;
- `libnxhost_*` / `libnxlaunch_*`;
- the data folders;
- the internal log tags;
- the update repository addresses (`moceure/BananaNative`) and `NOTICE.md`.

## Tests run

- `t_android_oqclass` (**rewritten**): the same programs with different uniforms every frame are learned once (4 frames); afterwards only the light ones are counted (8 out of 1,038), and the rest answer 1. It also covers CPU-only reads, a constant key going back to light, and re-learning after the reset. **OK**
- `t_android_adpfwork` (**new**): recording 10 and GPU 15 at the 60 cap give 15; recording 40 and GPU 30 give 16.67. **OK**
- `t_android_memu` (the converter without the plane LUT), `t_android_qsched`, `t_android_memu_cond`, `t_android_auto`: OK.
- `test_android_signer` (5 OK, expectations moved to Cherry Native), `test_env_switches`, `test_advanced_settings`, `test_android_profile_options`: OK.
- `test_ui_strings`: 2 failures, which already happen on the 277 tree without these changes (`PackService.java` strings).
- `t_oot_wide` does not compile on x86, and `Evolved273Test` has no runner here.
