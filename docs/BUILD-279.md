# Cherry Native 1.0.1 (build 279)

Base: 278 (`442ba971f5`), branch `evolved-279`. Game: Ocarina of Time (`0400486024DEC000`, v131072). **No new Prepare is needed.** The shader identity is unchanged.

Not touched: Switch 1 / Peanuts, Prepare, the shader identity, covers, Dock; `QS_STUCK_NS`, the event gates, `MESH_EMU_COND=1`, the scoped barriers, the producer order, the single overlay, the unified settings. `DM_VK_FAST_CORES` stays in the panel, off. Identity unchanged: Cherry brand, `dev.nxnative.android.evolved`, the same signing certificate, the same library names. Other games keep their defaults (every new default is keyed on the OoT title ID).

## Items

| Item | What was done | Files | Keys (OoT default) |
|---|---|---|---|
| 1 Zelda defaults | Host defaults in code: `OCCLUSION` 0, `CHUNK_PASS` 0, `ADPF_SPAN_ANY` 1, `GMEM_MERGE` 2, `DM_DETAIL` full; `DISPATCH_ORDER` is already `barrier` when unset; the 277 options are already 1. App defaults (`ZeldaDefaults.firstOpen`, called from `GameDisplay.migrate`): only when the game has no saved display or Advanced value; an existing config gets only the mark `zelda_defaults_279`. Game settings › **Restaurar padrões do Zelda** lists the conflicting Extra environment lines, and on confirm removes them and writes the defaults. | `ZeldaDefaults.java` (new), `GameDisplay.java`, `GameSettings.java`, `vka_exec.c`, `vka_perf.c`, `vka_shader.c` | see the table below |
| 2 Presets | `PERFORMANCE_60` and `FIDELITY_30` changed; `GameDisplay.apply` calls `ZeldaDefaults.extras` on OoT, which writes only the preset's own options. The upscaler is marked chosen so the 273 migration does not swap FSR1 for SGSR1. The Recommended card has one line per preset. | `GameDisplay.java`, `GameSettings.java` | — |
| 3 Occlusion option | The panel row and a new Game settings row, in this order: Rápida (0, default), Só luzes (2), Precisa (1), each with its line of text. Live (`pushLiveEnv`). Overlay `OQ n/frame (mode M)` unchanged. | `SidePanel.java`, `GameSettings.java` | `DM_VK_OCCLUSION` 0 |
| 4 Inverted learning | `vka_oqc_decide`: LIGHT if a light target was seen in the 4 learning frames, else CONST. `vka_oqc_target` promotes a CONST program to LIGHT in the same frame, permanently. `forget_const` (the 600-frame relearning) is removed. **Plan B:** learning above 200 a frame for over 600 frames → `[RED] occlusion mode 2 did not settle: falling back to mode 0 for this session`. Log every 300 frames: `occlusion mode 2: N queries counted a frame (lights L, learning G), K answered 1 without a query; programs known P (light Q, constant R); promoted to light this window X`. | `vka_oqclass.h`, `vka_exec.c`, `t_android_oqclass.c` | — |
| 5 ADPF | `DM_VK_ADPF_WORK` and `vka_adpfwork.h` removed. ADPF is back to the 276 behaviour (the total time, else the interval). Log `adpf: target X ms, reported Y ms, CPU caps prime P mid M`. The "Quente" overlay warning stays. | `vka_perf.c`, `vka_ctl.c` | `DM_VK_ADPF_SPAN_ANY` 1 |
| 6 277 options | Confirmed: `SUBMIT_MERGE`, `FLOW_REORDER`, `DISP_STAMP` and `DISP_DESC_CACHE` default to 1. | — | 1 |
| 7 Two frames in flight at 60 | Panel row "Dois quadros em voo no 60 (experimental)". On writes `DM_VK_FRAMES_IN_FLIGHT=2`; off removes it (the cap's default). Live: it is in the ctl live list and the worker reads it at each present. | `SidePanel.java`, `vka_ctl.c` | unset |
| 8 Ground plants and stones | Port of Anka (below). Levels Full / Reduced (no Moss, Stone) / Minimum (also no Undergrowth4/8); Turf is never touched. Panel and Game settings row "Plantas rasteiras e pedras", applied at the next start (the row says so). Log `detail: level L, N scene files edited, pipelines new this start ~M` (also when full: `0 scene files edited`). | `detail.h`, `hle_fs.c`, `main.c`, `game.py`, `game.tsv` | `DM_DETAIL` full |
| 9 Compute gmem merge | Port of Anka. 0 off, 1 every module, 2 the game's compute modules only. The pipeline cache file name gains `-gm<mode>`. Log every 300 frames `gmem merge: mode M; modules rewritten N (compute C), calls merged X in Y groups; first start compiled Z pipelines`, and GPU memory in use once at start. Row "Otimizar computes do jogo" (Ligado / Desligado), next start. | `vka_gmem_merge.c/.h`, `vka_shader.c`, `vka_pso.c`, `vka_exec.c` | `DM_VK_GMEM_MERGE` 2 |
| 10 Version | versionName 1.0.1, versionCode 279; APK `CherryNative-1.0.1-279-arm64.apk`; label `Cherry Native 1.0.1 · 279@<commit>`; About credits "Anka Native"; `NOTICE`. | `gradle273.py`, `AboutPage.java`, `NOTICE` | — |

Nothing went behind a key instead of the requested behaviour.

## Defaults (new install, or no saved config)

| Option | Value |
|---|---|
| Occlusion | Rápida (0) |
| `CHUNK_PASS` / `DISPATCH_ORDER` / `ADPF_SPAN_ANY` | 0 / barrier / 1 |
| 277 options | 1 |
| Draw distance / fog at the cut | 150 / on (Leve, 1) |
| Foliage / LOD / shadows | 35 / 0.75 / 100 |
| Picture | Handheld 720p, 1x, FSR1, VRS Light |
| Ground plants / compute merge / two in flight at 60 | Full / on (2) / off |

## Presets

| | Performance 60 | Fidelity 30 |
|---|---|---|
| Cap / mesh | 60 / off | 30 / on |
| Picture | Handheld 720p, 0.75x, FSR1, VRS Light | Dock, 0.75x, FSR1, VRS Light |
| Occlusion | Rápida (0) | Só luzes (2) |
| Draw 150, fog on, 35 / 0.75 / 100 | yes | yes |
| Ground plants | **Reduced** | Full |
| Compute merge | on | on |

## Ported from Anka Native

EddizEge/AnkaNative, commit `b2c0f4c`, MIT licence (seedds, EddizEge, Swap2-Native contributors).

- `dm/host/detail.h`: verbatim.
- `dm/host/hle_fs.c`: Anka's detail block, with an attribution comment.
- `dm/gfx/vk_android/vka_gmem_merge.c/.h`: Anka's `vka_gmem.c/.h`, renamed because our `vka_gmem.h` (page-index hints) already exists.
- Tests: `t_detail.c`, `test_detail_overlay.py`, `t_android_gmem_merge.c` and its `gmem/` fixtures.

## Tests

All of these passed:

- Host (WSL, `GAME=0400486024DEC000`): `t_detail`, `t_android_gmem_merge`, `t_android_oqclass` (rewritten for 279), `t_android_qsched`, `t_android_memu`, `t_android_memu_cond` and `t_android_auto`.
- Python: `test_detail_overlay`, `test_env_switches`, `test_advanced_settings`, `test_android_advanced`, `test_android_profile_options` and `test_android_signer`.
- `env_switches.py --check` and `advanced_switches.py`.

Removed with their code: `t_android_adpfwork.c`.
