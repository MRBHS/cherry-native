# Cherry Native 1.0.2 (build 280)

Base: 279 (`99807627d6`), branch `evolved-280`. Game: Ocarina of Time (`0400486024DEC000`, v131072). **No new Prepare is needed.** The shader identity is unchanged (DMSH / Vulkan / ABI). Untouched: Switch 1 / Peanuts, Prepare, covers, the mesh across conditions, the scoped barriers on 891.x, the producer order, the single overlay, the unified settings, "Plantas rasteiras e pedras" (`DM_DETAIL`), "Núcleos rápidos" (off), two frames in flight at 60 (off), brand / package / signature / library names.

## Items

| Item | What was done | Files | Keys (default) |
|---|---|---|---|
| 1 Selectors | Cause: the 279 dialogs set a **message and a list together**; an AlertDialog with a message shows no list (only the text and Cancel). Every option of 277-280 is now defined once (`ZeldaOptions`), and both the panel and Game settings open a list of values with each value's text under its name, no message. Rows fixed or added: Oclusão, Plantas rasteiras e pedras, Otimizar computes do jogo, Dois quadros em voo no 60, Piso de clock da GPU (new), Distância automática (new). Draw distance gained 100 / 120. Already correct and unchanged: Névoa no corte, Núcleos rápidos. | `ZeldaOptions.java` (new), `GameSettings.java`, `SidePanel.java` | — |
| 2 ADPF as 278 with `ADPF_WORK=0` | See "ADPF: 279 against 278". Log: `adpf: target X ms, reported Y ms (span S), CPU caps prime P mid M`. | `vka_perf.c` | `DM_VK_ADPF_SPAN_ANY` 0 |
| 3 Occlusion, two options | Mode 2 removed completely: `vka_oqclass.h`, its table, plan B, the program key in `vka_draw.c`, the render-condition learning in `vka_exec.c`, `t_android_oqclass.c`, the texts and the log line. Options: Desligada 0 (default) and Precisa 1, with the requested texts; a stored 2 now reads as 1. Live (read once a frame). Log: `occlusion mode M: N queries counted a frame, K answered 1 without a query`. | `vka_exec.c`, `vka_draw.c`, `vka.h`, `ZeldaOptions.java` | `DM_VK_OCCLUSION` 0 |
| 4 0.67x and presets | 0.67x is in the factor list (0.25 / 0.5 / 0.67 / 0.75 / 1 / 1.5 / 2). It is two thirds: 853x480 handheld and 1280x720 Dock. The palette overlays `fixed_067` / `fixed_067_dock` **already exist** in the profile (`scene_scale` rows since 272/273), so they are used as they are and no new Prepare is needed. The presets are as in the table below, and the Recommended card has one line per preset. | `GameDisplay.java`, `ZeldaDefaults.java`, `GameSettings.java` | — |
| 5 Gmem merge | See "Merge refusals". Every helper not taken is now counted with its reason. A fixture of **our** helper forms was added to `t_android_gmem_merge` (by value, and the `cache_raw_loads` run helper); both are refused with their reasons. Anka's fixtures and checks pass with 0 differences. **N > 0 is not possible without touching the translator or Prepare**, so the default is now `mode 0`. | `vka_gmem_merge.c/.h`, `vka_shader.c`, `t_android_gmem_merge.c` | `DM_VK_GMEM_MERGE` 0 |
| 6 Distances 100 / 120 | The panel list is Muito curta 40, Curta 80, 100, 120, Média 150, Longa 300, Auto. The Advanced row accepts 100 and 120. The fog at the cut follows any value. The Zelda default without a preset stays 150. | `SidePanel.java`, `advanced_settings.tsv` | `DM_OOT_DRAW_DISTANCE` |
| 7 Foliage 25% | The foliage option accepts 25 (Very short). The host already did (`t_oot_foliage`). Performance 60 uses 25. | `advanced_settings.tsv`, `ZeldaDefaults.java` | `DM_OOT_FOLIAGE_DISTANCE` |
| 8 GPU clock floor | `DM_VK_GPU_FLOOR_MODE` works in `floor_top()`, the path every floor takes (queue hint, KGSL, ADPF): 0 Automático (on at a cap of 30 or lower, the governor at 60), 1 Sempre ligado (279: the floor at any cap and, on OoT, `ADPF_SPAN_ANY` 1), 2 Sempre desligado. Live. Log every pace window: `gpu floor: mode M (cap C): floor on/off; GPU MHz p50 X` (GPU clock sampled every 15 frames). | `vka_dev.c`, `vka_perf.c`, `vka_ctl.c` | `DM_VK_GPU_FLOOR_MODE` 0 (OoT), 1 (others) |
| 9 Per-draw cache | Concept of seedds/nxnative `25346cb0` / `63611f3e` (Metal), applied to `vka_draw.c`. See "Item 9 in detail". | `vka_drawcache.h` (new), `vka_draw.c`, `vka_perf.c`, `t_android_drawcache.c` (new) | `DM_VK_DRAW_CACHE` 1 (live) |
| 10 Auto distance | `DM_OOT_AUTO_DISTANCE=1`: 30 frames in a row over the cap's period lower the distance one step of 300 / 150 / 120 / 100 / 80, never below 80. 120 frames in a row with 20 % of the period free raise it one step, up to the chosen value. It is set by `setenv` as the live option does, and the host reads it at each camera update, so the fog follows. Log: `auto distance: on, current D (chosen C), steps down X up Y this window` (or why it is off). | `vka_perf.c`, `ZeldaOptions.java` | `DM_OOT_AUTO_DISTANCE` 0 |
| 11 `PUSH_DELTA` | Default 1 on OoT, on any driver. The `partial pushes (DM_VK_PUSH_DELTA) wrote N %` line is kept. | `vka_draw.c` | `DM_VK_PUSH_DELTA` 1 (OoT) |
| 12 System driver | See "System driver analysis". `DM_VK_COMPAT_SYSTEM_DRIVER` with `driver caps:` lines. The Zelda card shows "Recomendado: driver Qualcomm 891.14" when the game's driver is not 891.x. | `vka_dev.c`, `GameSettings.java` | `DM_VK_COMPAT_SYSTEM_DRIVER` 1 when the Qualcomm driver is not 891.x |
| 13 Version | versionName 1.0.2, versionCode 280. APK `CherryNative-1.0.2-280-arm64.apk`. The label is `Cherry Native 1.0.2 · 280@<commit>`. | `gradle273.py` | — |

### Item 9 in detail

- **Pipeline key.** The part of the pipeline key built from the bound state is kept together with all its inputs, compared by value: blend[8], colour, mask, multisample, polygon, depth clamp, rasterizer discard, the stage shaders, the texture classes, topology, mesh, the pass formats and kinds, the colour omission, and the geometry claim. It is reused while the inputs are the same, and the cache restarts at every submission.
  - Why values and not stamps: the 279 state stamps (`s_*`) do not cover blend or colour, and the prepass edits a copy of the state without a record.
  - Unit test: on 20,000 synthetic draws with alternating state changes, the key with the cache equals the key built from scratch for every draw.
- **Uniforms (9.2).** Updating only the changed slot is what `DM_VK_PUSH_DELTA` already does (item 11, now on). The log counts the share of draws whose only records since the previous draw were uniform binds.
- **Dynamic state (9.3).** It is emitted only when its value changed (`DY_SET`, already there). The log counts the share skipped.
  - **Different from the prompt:** not gated on "a `state_op` happened". The viewport and scissor also depend on the pass (resolution scale, origin), so a state stamp alone would miss a pass change.
- **Images (9.1).** The log counts draws whose pass and targets are kept from the previous draw ("images reused"). `make_images` stays per draw.
  - **Different from the prompt:** an image first used by a draw has to be made at that draw.
- **Log every pace window:** `draw cache: key reused X %, images reused Y %, uniform-only updates Z %, dynamic state skipped W %; draw path U us a draw`.

## Defaults and presets (Zelda)

| | Default (no preset, new install) | Performance 60 | Fidelity 30 |
|---|---|---|---|
| FPS cap | (game's) | 60 | 30 |
| Mesh shaders | — | Off | On |
| Mode / resolution | Handheld 720p, 1x | Handheld 0.67x (853x480) | Dock 0.67x (1280x720) |
| Upscaler / VRS | FSR1 / Light | FSR1 / Light | FSR1 / Light |
| Occlusion | Desligada (0) | Desligada (0) | Desligada (0) |
| Draw distance / fog at the cut | 150 / on | **100** / on | **120** / on |
| Foliage / LOD / shadows | 35 / 0.75 / 100 | **25** / 0.75 / 100 | 35 / 0.75 / 100 |
| Ground plants and stones | Full | Reduced | Full |
| Game compute optimisation | Off (mode 0, item 5) | Off (mode 0, item 5) | Off (mode 0, item 5) |
| GPU clock floor | Automático | Automático (off at 60) | Automático (on at 30) |
| Auto distance / `PUSH_DELTA` / draw cache | Off / 1 / 1 | Off / 1 / 1 | Off / 1 / 1 |

**Different from the prompt:** the preset table asks for "Otimizar computes do jogo: Ligado". Item 5.4 asks for mode 0 as the default when N > 0 cannot be reached, so the presets leave the code's default (off). The player can still turn it on, and the log then shows each refusal reason.

## ADPF: 279 against 278

- **278:** the code ran with `DM_VK_ADPF_WORK=0`, which reports `s_total` (span) or else the interval between presents (`w - w0`). In 278, `DM_VK_ADPF_SPAN_ANY` defaulted to **0**.
  - With the KGSL floor on the Adreno 830, `span_pct()` was therefore 0, and each report was the **interval between presents** (26.90 ms at ~37 fps) against the cap's period.
  - That report can exceed the target, and that kept the CPU at 4320 / 3532 MHz.
- **279:**
  - Removed `ADPF_WORK` and kept the same expression.
  - **But** it also changed `DM_VK_ADPF_SPAN_ANY` to 1 on OoT (`span_pct()`). With the floor on, the report became the newest frame's **span** (recording start to GPU end) against the shortest period: `reported 11.13 ms` against 16.67. The system then lowered the CPU to 2841 / 2400.
- **280:**
  - `DM_VK_ADPF_SPAN_ANY` is 0 again (1 only with "Piso de clock: Sempre ligado").
  - The report is the 278 interval again.
  - The log adds the span for comparison: `(span S)`.
- **Acceptance:** with the frame over the target, the interval is the frame time, so Y ≥ X.

## Merge refusals (item 5)

Our library (Prepare) is built by `vk_android_spv.py`, which already handles these loads before the module reaches the device:

1. **`simplify_helpers`** passes the address words **by value**. Anka's pass requires two pointer-to-int Function parameters, so it refuses this as `helper form`.
2. **`cache_raw_loads`** replaces the calls with run helpers. These keep the pool entry in Private words and read up to 4 words of one base at once, which is what Anka's merge does. Each run helper writes Private words, so it is refused as `cached run`.
3. **`loop_pool_search`** turns the search into a loop. The rare helpers left in Anka's form are taken.

Reasons in the log: `helper form F, address variable A, side effect S, cached run K, shape H, too few calls T`. Changing this would mean changing the translator or Prepare, which the rules forbid. So the merge has nothing left to do on our modules, and `mode 0` is the default.

## System driver analysis (item 12)

- **Drivers.** Qualcomm encodes `driverVersion` as 512.minor.patch:
  - 891.14 is `0x8037b00e`.
  - The phone's system driver is `0x80320048`, which is **800.72**.
- **What could not be done.** The two sessions' `[readiness]` / `[vk]` lines were not available here, so the cause could not be confirmed. The symptoms (missing objects, a white blow-out) appear **with or without `PUSH_DELTA`**, so partial pushes are ruled out.
- **What the compatibility path does.** `DM_VK_COMPAT_SYSTEM_DRIVER` (restart; default 1 on a Qualcomm proprietary driver that is not 891.x) turns off, unless the player set them, the features that 272-280 turned on and that an 800.x driver may handle differently.

Turned off on the system driver:

| Feature | Switch | Since |
|---|---|---|
| Scoped render-pass barriers | `DM_VK_RP_SCOPE` | 276 |
| Barrier dedup | `DM_VK_BAR_DEDUP` | 276 |
| Dispatch descriptor cache | `DM_VK_DISP_DESC_CACHE` | 278 |
| Dispatch stamps | `DM_VK_DISP_STAMP` | 277 |
| Submission merge | `DM_VK_SUBMIT_MERGE` | 277 |
| Flow reorder | `DM_VK_FLOW_REORDER` | 277 |
| Draw cache | `DM_VK_DRAW_CACHE` | 280 |
| Fragment shading rate | `DM_VK_VRS`, `DM_VK_OOT_HOTPASS_VRS` | 272/276 |
| Driver segment stamps | `DM_VK_DRV_STAMP` | — |

- **Kept on every driver:**
  - the mesh across conditions (rule 8);
  - `PUSH_DELTA` (item 11);
  - occlusion and the FSR1 NaN guard (unchanged);
  - the render-target formats (unchanged).
- **Log.** Each feature gets one line at start: `driver caps: <feature> on/off (reason)`, plus `driver caps: Qualcomm 800.72 (0x80320048) — recommended: Qualcomm 891.14`.
- **To test on the system driver:** run with the default (all off). If the scene is right, turn the features back on one by one with `DM_VK_<switch>=1` in Extra environment to find the cause.

## Tests run

- **Host (WSL, `GAME=0400486024DEC000`):** all passed.
  - `t_android_gmem_merge`: Anka's fixtures with 0 differences, plus our two helper forms refused with their reasons.
  - `t_android_drawcache` (new): 10,311 of 20,000 draws came from the cache, and every key was equal.
  - `t_android_memu_cond`, `t_android_qsched`, `t_android_memu`, `t_android_auto`, `t_detail`, `t_android_resscale`.
- **JVM tests:**
  - Pass: `Evolved280Test` (new: 14 option values, preset factors, `fixed_067`), `Evolved270Test`, `PipelineCatalogTest`, `EvolvedImportJvmTest`, and `AdvancedTableJvmTest` (via `test_android_advanced`, which now expects 6 draw distances).
  - `Evolved272Test`: passes its factor and combination checks (updated for 0.67x), then stops at `R$string`, which the runner here does not provide. `Evolved273Test` stops at the same point, as in 278.
- **Python:** `test_env_switches`, `test_detail_overlay`, `test_advanced_settings`, `test_android_profile_options`, `test_android_signer`, `test_android_scene_res` and `test_android_res_presets` pass. `env_switches.py --check` and `advanced_switches.py` also pass.
- **Failing before 280** (code not touched here):
  - `Evolved271Test` (MeasureText order);
  - `test_android_recommend` (two checks: the `"custom_card"};` text in `Prefs.java`, and a `ValueError`);
  - `t_oot_foliage` (does not compile on x86, like `t_oot_wide`).
- **Removed with its code:** `t_android_oqclass.c`.
