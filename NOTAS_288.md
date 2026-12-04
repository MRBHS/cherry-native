# Cherry Native 1.0.10 (288)

Base `evolved-287` @ `6b17488086`. Branch `evolved-288`. versionCode 288, tag `Cherry Native 1.0.10 · 288@<commit>`.
No adb, no phone run: compiled (NDK clang on the touched files, Gradle), host tests and APK checks. Prepare, Switch 1 / Peanuts, Fidelity, uclamp, root: untouched. No new NVN stub.
Order A, B, C, F, D, E, one commit each.

```
288 config: DM_VK_PRESET=perf60; DM_VK_PACING=1 (default); DM_VK_PROT_SHADOW=1 (default); DM_VK_POOL_SKIP_ZERO=1 (default); DM_VK_STORAGE_VIEW_MEMO=2 (default); DM_VK_THREAD_ADPF=1 (preset); DM_VK_STAMP_ON_CHANGE=1 (default); DM_DIAG_LEVEL=0 (default); DM_VK_TEX_PREUPLOAD=0 (default); DM_VK_POOL_RESERVE=0 (default); DM_GAME_THREAD_BIG=0 (default); DM_VK_POOL_FAST=0 (default); DM_VK_C0_MEMO=0 (default); DM_TEX_WP_RUN=0 (default); DM_VK_SLOT_MEMO=0 (default); DM_VK_REPASS_DIAG=0 (default); DM_VK_SWAP_IMAGES=0 (default); DM_VK_BUSY_WAIT=1 (preset); DM_VK_MEM_DIAG=0 (default); DM_VK_MAPS_PERIOD_S=60 (default); DM_VK_MAPS_CACHE=1 (default); off by default (the code kept for env tests): ...
```

## A. The GPU spikes every 5 s

**Cause.** The reads of `/proc` that walk every mapping of the process each hold the address space's lock for the whole walk; with ~35,000 mappings the GPU driver's own memory calls wait for it. 287 read `/proc/self/smaps_rollup` **twice in every pace window** (the `memory:` line: its RSS, and 287's new split), and the maps thread read all of `/proc/self/maps` every 5 s.

**What changed** (`vka_procread.h`, `vka_perf.c`, `vka_mem.c`):
- The pace window reads the RSS from `/proc/self/statm` (the mm counters: no walk). `smaps_rollup` is read **once, at the first window**; then only with `DM_VK_MEM_DIAG=1` (default 0), at most every 60 s.
- The maps thread (`vk-maps`: the count of mappings for the dirty tracker's budget and the compaction) scans every `DM_VK_MAPS_PERIOD_S` = **60 s** (5 before), sooner only when the dirty tracker made over 20,000 protection calls or over 64 pool placements were made since the last scan (counters checked every second; no read). `[m] maps` and the `placed memory` line use that count; no read of their own.
- The `[mem] rss:` thread (`/proc/self/smaps`): at the first frame only, every `DM_MEM_RSSLOG` s only with `DM_VK_MEM_DIAG=1`.

**Test:** `t_android_procread` — an hour of 5 s windows opens `smaps_rollup` once with `DM_VK_MEM_DIAG=0` (one a minute at most with 1), the rss thread never reads after the first frame at 0, the maps thread scans once a minute in gameplay (~250 protections a second) and sooner during a load.

### The periodic reads left (A4)

| Read | Where | How often | Walks the mappings |
|---|---|---|---|
| `/proc/self/statm` | `vka_perf.c` memory block, pace line | once a window (5 s) | no |
| `/proc/meminfo` | `vka_perf.c` memory block (pressure release) | once a window | no |
| `/proc/meminfo`, `/proc/pressure/memory` | `vka_tex.c` image cache limit | every 60 frames (15 under pressure) | no |
| `/proc/meminfo` | `vka_memarb.c` memory arbiter | every 30 presents | no |
| `/proc/self/task/<tid>/stat`, `/sys/.../cpu<N>/cpufreq/scaling_cur_freq` | `vka_perf.c busy_frame` (vk-replay's core clock: the busy-wait decision's input) | every 15 frames | no |
| `/sys/.../cpufreq/policy<N>/scaling_cur_freq` | `vka_perf.c` (the pace line's clocks) | once a window | no |
| `/sys/class/thermal/thermal_zone*/temp` | `vka_perf.c busy_line` | once a window, `DM_DIAG_LEVEL` ≥ 1 only | no |
| `/sys/.../cpufreq` (M10 samples) | hle_nvn.c / vka_worker.c | every 16 / 8 submissions, `DM_DIAG_LEVEL` ≥ 1 only | no |
| `/proc/self/status` (VmRSS) | `[m] memory` line | once a window, `DM_DIAG_LEVEL` ≥ 1 only | no |
| `/proc/self/maps` | `vka_mem.c` maps thread | 60 s, sooner on growth (see above) | **yes** |
| `/proc/self/maps` | `vka_mem.c prot_runs` (pool placement, only when the protection shadow does not know the range) | at placements | **yes** |
| `/proc/self/smaps_rollup` | `vka_perf.c` | once at the start; every ≥ 60 s with `DM_VK_MEM_DIAG=1` | **yes** |
| `/proc/self/smaps` | `vka_mem.c rss_log` | once at the first frame; `DM_MEM_RSSLOG` s with `DM_VK_MEM_DIAG=1` | **yes** |
| `/proc/self/maps` | `nvn_dirty.c` (count after a failed mprotect), `vka_tex.c` / `vka_driver.c` diagnostics | on an error only | yes (rare) |

## B. Frame pacing redone (`DM_VK_PACING`, default 1; 0 = 286)

The 287 pacing (`pc_want`: now + the measured delay, rounded up to the grid) is gone: it fed on itself (a late frame raised the delay that made the next late: 29.8 FPS, 150 of 151 frames held two refreshes).

- **B1. At most one ready frame.** The game's acquire (`hle_nvn.c`, its frame start, before it reads the controller) calls `vka_pacing_gate`: it waits until the frame's **display slot** (the last frame's predicted screen time + the hold: one refresh, or the cap's period when longer) less its **lead** (an average of its start → present time) and one refresh. The CPU and the GPU keep overlapping, so the rate holds; frames do not queue in the swapchain, so the controller is read as late as it can be. A frame's screen time is predicted on the vsync grid (anchored at `actualPresentTime` when display timing exists, else at the first present). A wait never exceeds two holds.
  - The literal rule "do not start while a ready frame waits, until it is on screen" was tried first in the simulation: it lost the rate (51.3 FPS against 57.5, because the GPU sat idle while the CPU waited). The slot-less-lead rule keeps the queue at one ready frame without that loss.
- **B2. At 60, anti-burst only** (with display timing): `desiredPresentTime = max(now, last + 1 refresh)`, untimed when that is now (no measured delay, no rounding up: a ready frame is never held past the next free vsync). Without display timing: B1 only.
- **B3.** A window over 10 % under the cap with more than one ready frame on average turns pacing off for the run, with a `[RED]` line.
- **B4.** `[m] latency:` controller read (`hle_hid.c`, the game's `GetNpadStates`) → on screen (`actualPresentTime`; without display timing the present + 1 refresh, marked estimated), p50 / p90. `[m] frames:` the intervals on screen (≤ 17 / 17–25 / 25–34 / 34–50 / > 50 ms), bursts (≤ 8 ms right after ≥ 33 ms), ready frames mean and max. Both from data the present already has.

```
[m] latency: controller read -> on screen p50 41.2 p90 47.9 ms (300 frames); DM_VK_PACING=1
[m] frames: on screen: <=17 ms 262, 17-25 9, 25-34 26, 34-50 2, >50 0 (of 299); bursts 0; ready frames mean 0.71 max 1
```
(The format; the values come only from a phone run.)

**Test:** `t_android_pacing` simulates the whole path: the game's CPU work, the GPU after it (overlapping across frames), the present when the GPU is done, a FIFO swapchain of 4 images on a 60 Hz panel, `vkAcquireNextImageKHR` blocking, and the game's cap.
- 60 cap, frames of 15, 18, 15, 22, 15, 17 ms for 600 frames: **57.5 FPS** (the 286 path 57.5), at most 1 ready frame, no frame pushed more than one vsync, **no burst**.
- 30 cap, frames of 25–35 ms: controller → screen **73.8 ms against 77.7** for the 286 path.
- B3 fires at under 90 % of the cap with more than one ready frame; off: no time asked (the 286 path).

## C. Defaults

On: `DM_VK_PACING=1` (part B), `DM_VK_PROT_SHADOW=1`, `DM_VK_POOL_SKIP_ZERO=1`, `DM_VK_STORAGE_VIEW_MEMO=2`, per-thread ADPF (`DM_VK_THREAD_ADPF`: the 285 preset rule, on for Low End 30 and Performance 60), `DM_VK_STAMP_ON_CHANGE=1`.
Off (code kept for env tests): `DM_VK_TEX_PREUPLOAD`, `DM_VK_POOL_RESERVE`, `DM_GAME_THREAD_BIG`, `DM_VK_POOL_FAST`, `DM_VK_C0_MEMO`, `DM_TEX_WP_RUN`, `DM_VK_SLOT_MEMO`, `DM_VK_REPASS_DIAG`. The `288 config:` line lists every one with its value and origin.

## F. `DM_DIAG_LEVEL` (default 0)

`vka_diag.h`: one global level, read at the device's start (`vka_dev.c`); each diagnostic site tests it once (a predictable branch on a global int), outside nothing per draw is added at level 0.

| Diagnostic | Where it runs | Level 0 | Note |
|---|---|---|---|
| Basic pace lines, `288 config`, `tadpf`, `busy wait` (without temperature), `gpu floor`, [RED] | pace window | on | |
| `[m] latency`, `[m] frames` | present thread / window | on | data the present has |
| all other `[m]` lines (`fstep`, `vsync`, `present`, `presentq`, `barriers`, `memubarrier`, `barriertime`, `poolneed`, `uploadlead`, `pool`, `upload`, `occlusion`, `segjoin`, `wpfault`, `adpfrefuse`, `clock`, `fs`, `submitters`, `maps`, `gpuclock`, `fencesync`, `repass`, …) | `vka_perf.c m_lines` | off (returns after latency / frames) | |
| `memory:` detailed line | pace window | not printed | the pressure release beside it runs at every level (a decision) |
| GPU clock calibration window (`vka_cal_window`: `vkGetCalibratedTimestamps`) and the fence fallback's samples per submission (`cal_fb_sample`) | `m_lines`, `vka_exec.c` | off | the pacing does not use the conversion: its slot is from the CPU clock and the display timing |
| fencesync ledger (`vka_sync_origin`, `vka_sync_waited`), per fence / wait | `vka_exec.c` | off | |
| M4 ring (`m4_reserved`, `m14_acq`, the M3 / M4 part of `timing_poll`) | `vka_present.c` | off | the part B data in `timing_poll` stays |
| occlusion report ledger and value histogram, per report / query result | `vka_exec.c` | off | |
| full-barrier sites table, per barrier | `vka_tex.c vka_barrier_at` | off | |
| dispatch miss histogram (`segm_classify`, a byte compare per miss) | `vka_draw.c drv_seg` | off | |
| uploadlead registration time (`m9_reg`, a lock per texture registration), `m9_upload` | `vka_tex.c` | off | |
| pool placement counters (`m7_note`, `pn_note`) | `vka_mem.c` | off | |
| write-fault handler's own time and threads (two `clock_gettime` and a TID table per fault) | `nvn_dirty.c on_fault` | off | |
| submitters count and M10 clock samples (sysfs) per submission | `hle_nvn.c`, `vka_worker.c` | off | on when `DM_GAME_THREAD_BIG=1` is set (its pin needs the count) |
| file read counters (`[m] fs`) | `hle_fs.c fsm_note` | off | |
| temperature in `busy wait` | pace window | off | |
| GPU spike capture | `vka_perf.c` | off | level 1: 3 a session; level 2: no limit; an explicit `DM_VK_GPUPROF_SPIKE` works at any level |
| vk-replay core clock (sysfs every 15 frames) | `vka_perf.c busy_frame` | **on** | the busy-wait automatic mode decides with it (`vkbw_auto_step`); kept on so decisions do not change with the level |
| protection shadow, pacing data | | on | engine |

Explicit switches (`DM_VK_MEM_DIAG`, `DM_VK_REPASS_DIAG`, `DM_VK_GPUPROF*`, `DM_VK_QS_TRACE`, `DM_VK_PARTLOG`) work at any level. Costs were not measured here (no device): the user's test below gives them.

**Test:** `t_android_diag` — a frame of 1,500 draws, 3,000 queries, 10 submissions and 50 faults through gated counters increments none at level 0 and prints only `latency` and `frames`; level 1 counts them all and prints every line; the pacing and ADPF decisions for 60 frames are identical at both levels.

**The user's test:** Performance on the same route with `DM_DIAG_LEVEL=0` (default) and `DM_DIAG_LEVEL=1`; the difference of the recording time and FPS in the pace lines is the cost of the measurements.

## D. About

Settings › About is one page with no tabs: the badge, "Cherry Native", the version label **made by the build** (`BuildConfig.VERSION_NAME · VERSION_CODE @ NX_COMMIT`; the old screen showed the text of upstream's About card), "Based on Banana Native, Peanuts Native, Swap2-Native, Anka Native and other projects"; **Made by** Autoridade Tech; **Credits**; **Licenses** with **All notices**, which now shows `android/NOTICE.md` and `NOTICE` inside the app (copied into the APK's assets at every build by a new Gradle task, `nxNoticeAssets`).
Removed: the Games list, "Peanuts cracked", the Peanuts Native contributors and "Everyone on GitHub", and the **Check for updates** and **GitHub** buttons (they pointed at `moceure/BananaNative` (`UpdateCheck.REPO`) and `igawa6/peanuts-native` (`AboutData.REPO`)), and **Questions and answers** (Peanuts' help). The user will give the Cherry Native links.

**Links and licenses used, from the repository:** Banana Native `git.eden-emu.dev/moceure/BananaNative` GPL-3.0-or-later (the former About data); Peanuts Native `github.com/igawa6/peanuts-native`, "under this project's license" (android/NOTICE.md, "Peanuts Native (Evolved 272)"); nxnative `github.com/seedds/nxnative` MIT; Anka Native `github.com/EddizEge/AnkaNative` MIT (android/NOTICE.md); Swap2-Native (Erick) `github.com/erickmendes22/Swap2-Native` (NOTICE: `erickmendes22/Swap2-Native @ dbdc11ceaf49`), MIT (docs/reference/rendering.md, Swap2-Native's `vka_oq_*`); Snapdragon GSR 2 BSD-3-Clause (NOTICE); stb public domain / MIT (android/NOTICE.md); the rest as the former Licenses tab.

**Not found in the repository (the user to give):**
- **Swap2-Native** (the original, not Erick's): no link, no author, no license anywhere in the repository; shown without a link.
- **Peanuts Native's own license file**: the repository says only "under this project's license"; the badge says that.
- **Swap2-Native (Erick)'s license file**: MIT is stated in docs/reference/rendering.md for its occlusion code, no LICENSE copy in the repository.
- **The Cherry Native links** for Check for updates, GitHub and Questions and answers.
- Frame generation, FSR 1, libadrenotools, Zstandard, Noto Sans and Ryujinx point to no page now (the former links were Peanuts Native's repository copies of the notices); their full texts are in All notices.

## E. Settings texts in English

Every visible Portuguese text of the settings screens (the Zelda page, the presets, Experimental optimizations, the in-game panel, the build card) is English now, in `res/values/strings.xml`: `Words.s("key", "English")` in the classes built without a Context (the test `test_android_languages` checks the code's English equals the resource's), `getString` elsewhere. Preset names "Performance 60", "Fidelity 30", "Low End 30"; `DM_*` names unchanged. No PT-BR translation was made. The other languages' files (machine translated) get the new keys in English, as `i18n_xml.py check` asks.

| File | Before | After |
|---|---|---|
| ZeldaOptions.java |  · vale no próximo início |  · applies at the next start |
| ZeldaOptions.java | Oclusão | Occlusion |
| ZeldaOptions.java | Desligada (padrão) | Off (default) |
| ZeldaOptions.java | Precisa | Precise |
| ZeldaOptions.java | Melhor desempenho. O Link pode ter flashes de luz ocasionais. | Best performance. Link may flash with light now and then. |
| ZeldaOptions.java | Desempenho menor: cerca de 25–35% menos FPS nas áreas pesadas, como o centro de Kokiri; quase nenhuma diferença em interiores. Use só se houver muitos erros gráficos. | Lower performance: about 25–35% less FPS in heavy areas such as central Kokiri; almost no difference indoors. Use only if there are many graphical errors. |
| ZeldaOptions.java | Plantas rasteiras e pedras | Ground plants and stones |
| ZeldaOptions.java | Completas (padrão) | Full (default) |
| ZeldaOptions.java | Reduzidas | Reduced |
| ZeldaOptions.java | Mínimas | Minimal |
| ZeldaOptions.java | Todas as plantas e pedras do jogo. | Every plant and stone of the game. |
| ZeldaOptions.java | Sem musgo e pedras pequenas. | No moss or small stones. |
| ZeldaOptions.java | Remove também vegetação rasteira; cortar essas plantas pode deixar de soltar itens. | Also removes ground vegetation; cutting those plants may no longer drop items. |
| ZeldaOptions.java | Otimizar computes do jogo | Optimize the game's computes |
| ZeldaOptions.java | Desligado (padrão) | Off (default) |
| ZeldaOptions.java | Ligado | On |
| ZeldaOptions.java | A biblioteca de shaders já junta essas leituras. | The shader library already merges these reads. |
| ZeldaOptions.java | Tenta juntar as leituras de memória dos computes do jogo (o log diz por que cada módulo foi recusado). | Tries to merge the memory reads of the game's computes (the log says why each module was refused). |
| ZeldaOptions.java | Dois quadros em voo no 60 (experimental) | Two frames in flight at 60 (experimental) |
| ZeldaOptions.java | Um quadro em voo no 60. | One frame in flight at 60. |
| ZeldaOptions.java | Pode aumentar o FPS quando CPU e GPU estão no limite. Acrescenta um quadro de atraso. | May raise FPS when the CPU and GPU are at their limit. Adds one frame of delay. |
| ZeldaOptions.java | Piso de clock da GPU | GPU clock floor |
| ZeldaOptions.java | Automático (padrão) | Automatic (default) |
| ZeldaOptions.java | Sempre ligado | Always on |
| ZeldaOptions.java | Sempre desligado | Always off |
| ZeldaOptions.java | Ligado no limite de 30 e desligado no de 60: no 60 o governador do driver escolhe o clock (esquenta menos). | On at the 30 cap and off at 60: at 60 the driver's governor picks the clock (runs cooler). |
| ZeldaOptions.java | GPU no clock máximo em qualquer limite (comportamento da 279). | GPU at its highest clock at any cap (the 279 behaviour). |
| ZeldaOptions.java | O governador do driver em qualquer limite. | The driver's governor at any cap. |
| ZeldaOptions.java | Distância automática | Automatic distance |
| ZeldaOptions.java | Ligada | On |
| ZeldaOptions.java | A distância de desenho fica a escolhida. | The draw distance stays as chosen. |
| ZeldaOptions.java | Quando o quadro passa do limite por 30 quadros, a distância desce um degrau (até 80); com folga de 20% por 120 quadros, sobe até a escolhida. | When frames run over the cap for 30 frames, the distance drops one step (down to 80); with 20% headroom for 120 frames, it rises back to the one chosen. |
| ZeldaOptions.java | Uso de memória | Memory use |
| ZeldaOptions.java | Normal (padrão) | Normal (default) |
| ZeldaOptions.java | O cache de imagens segue a RAM livre. | The image cache follows the free RAM. |
| ZeldaOptions.java | Cache de imagens até 2.048 MiB (ou 25% da RAM), RAM saver forte e staging menor: para celulares de 8 GB. | Image cache up to 2,048 MiB (or 25% of the RAM), strong RAM saver and smaller staging: for 8 GB phones. |
| ZeldaOptions.java | Evita que o sistema baixe o clock da CPU quando a GPU está no limite. Esquenta um pouco mais. | Keeps the system from lowering the CPU clock when the GPU is at its limit. Runs a little warmer. |
| ZeldaOptions.java | Manter CPU acordada | Keep the CPU awake |
| ZeldaOptions.java | Desligado | Off |
| ZeldaOptions.java | Sempre | Always |
| ZeldaOptions.java |  Liga só quando a GPU passa do período do limite. |  On only when the GPU runs past the cap's period. |
| ZeldaOptions.java | A thread de gravação dorme enquanto espera a GPU (como na 281). | The recording thread sleeps while it waits for the GPU (as in 281). |
| ZeldaOptions.java |  Ligado em qualquer cena. |  On in every scene. |
| ExperimentalOpts.java | Desligado | Off |
| ExperimentalOpts.java | Ligado | On |
| ExperimentalOpts.java | Ordem dos dispatches | Dispatch order |
| ExperimentalOpts.java | barrier: sobrepõe dispatches sem barreira do jogo; erick: a mesma ordem fechada por barreira de compute; serial: uma barreira após cada um | barrier: overlaps dispatches with no game barrier between them; erick: the same order closed by a compute barrier; serial: a barrier after each one |
| ExperimentalOpts.java | Compute 9e6b em 8x4x2 | Compute 9e6b as 8x4x2 |
| ExperimentalOpts.java | uma onda de 64 lanes por grupo no Adreno; os mesmos IDs originais | one 64-lane wave per group on Adreno; the same original IDs |
| ExperimentalOpts.java | Mesh: payload direto | Mesh: direct payload |
| ExperimentalOpts.java | lê o payload da task na arena, sem cópia nem barreira | reads the task payload in the arena, with no copy or barrier |
| ExperimentalOpts.java | Payloads grandes | Large payloads |
| ExperimentalOpts.java | Todos | All |
| ExperimentalOpts.java | Índice de páginas da memória | Memory page index |
| ExperimentalOpts.java | o índice só vale para shaders preparados com DMSH_GMEM_PIDX=1 | the index only applies to shaders built with DMSH_GMEM_PIDX=1 |
| ExperimentalOpts.java | Passes só de profundidade sem cor | Depth-only passes without colour |
| ExperimentalOpts.java | não liga as cores de um pass que não as escreve | does not bind the colour targets of a pass that does not write them |
| ExperimentalOpts.java | Barreiras por anexo | Barriers by attachment |
| ExperimentalOpts.java | o fim de um pass só de anexos espera só os estágios gráficos | the end of an attachments-only pass waits for the graphics stages only |
| ExperimentalOpts.java | Liberar imagens de pools finalizados | Free images of finalized pools |
| ExperimentalOpts.java | imagens que nada mais alcança, depois das suas fences | images nothing reaches any more, after their fences |
| ExperimentalOpts.java | GSR2 temporal (Qualcomm) | Temporal GSR2 (Qualcomm) |
| ExperimentalOpts.java | reconstrução temporal 640x360/960x540 para 1280x720; volta ao SGSR se faltar algo | temporal reconstruction from 640x360/960x540 to 1280x720; falls back to SGSR if something is missing |
| GameSettings.java | Performance 60: 60 fps, mesh off, Portátil 0,67x (853x480) FSR1, distância 100, folhagem 25%, plantas reduzidas, dois quadros em voo.↵ | Performance 60: 60 fps, mesh off, Handheld 0.67x (853x480) FSR1, distance 100, foliage 25%, reduced plants, two frames in flight.↵ |
| GameSettings.java | Fidelity 30: 30 fps, mesh on, Dock 0,67x (1280x720) FSR1, oclusão Precisa, distância 120.  | Fidelity 30: 30 fps, mesh on, Dock 0.67x (1280x720) FSR1, Precise occlusion, distance 120. |
| GameSettings.java | Low End 30: Portátil 0,5x FSR1, mesh off, distância 80 automática, memória Low End.  | Low End 30: Handheld 0.5x FSR1, mesh off, automatic distance 80, Low End memory. |
| GameSettings.java | ↵Recomendado: driver Qualcomm 891.14 | ↵Recommended: Qualcomm driver 891.14 |
| GameSettings.java | Recomendado: Fidelity 30 (Handheld, 1,0x, SGSR1, mesh Auto, 30 fps) | Recommended: Fidelity 30 (Handheld, 1.0x, SGSR1, mesh Auto, 30 fps) |
| GameSettings.java | Otimizações experimentais | Experimental optimizations |
| GameSettings.java | Desligadas por padrão. Valem na próxima partida; cada linha é um switch do host (DM_VK_*). | Off by default. They apply at the next start; each row is a host switch (DM_VK_*). |
| GameSettings.java |  (vale no próximo início) |  (applies at the next start) |
| GameSettings.java | Restaurar padrões do Zelda | Restore Zelda defaults |
| GameSettings.java | Distância 150, névoa no corte, folhagem 35, LOD 0,75, sombras 100, Portátil 720p 1x FSR1, VRS leve, oclusão Desligada, plantas completas, piso de clock Automático. | Distance 150, fog at the cut, foliage 35, LOD 0.75, shadows 100, Handheld 720p 1x FSR1, light VRS, occlusion Off, full plants, clock floor Automatic. |
| GameSettings.java | ↵↵Remove do Extra environment:↵ | ↵↵Removes from Extra environment:↵ |
| GameDisplay.java | Para celulares mais fracos ou com 8 GB de RAM. 30 FPS com o menor custo. | For weaker phones or phones with 8 GB of RAM. 30 FPS at the lowest cost. |
| GameDisplay.java | Oclusão precisa: imagem mais fiel; pode ficar entre 26 e 28 FPS nas áreas mais pesadas. | Precise occlusion: a more faithful picture; it may sit between 26 and 28 FPS in the heaviest areas. |
| GameDisplay.java | Portátil 0,67x FSR1, VRS Light, mesh off, 60 fps, distância 100, folhagem 25%, plantas reduzidas, dois quadros em voo.↵↵ | Handheld 0.67x FSR1, VRS Light, mesh off, 60 fps, distance 100, foliage 25%, reduced plants, two frames in flight.↵↵ |
| GameDisplay.java | Dock 0,67x FSR1, VRS Light, mesh on, 30 fps, oclusão Precisa, distância 120, plantas reduzidas.  | Dock 0.67x FSR1, VRS Light, mesh on, 30 fps, Precise occlusion, distance 120, reduced plants. |
| GameDisplay.java | Portátil 0,5x FSR1, mesh off, 30 fps, distância 80 (automática), folhagem 25%, piso de clock desligado, memória Low End.  | Handheld 0.5x FSR1, mesh off, 30 fps, distance 80 (automatic), foliage 25%, clock floor off, Low End memory. |
| SidePanel.java | Desempenho ao vivo | Live performance |
| SidePanel.java |  (vale no próximo início) |  (applies at the next start) |
| SidePanel.java | Capturar perfil de GPU | Capture a GPU profile |
| SidePanel.java | 1 quadro | 1 frame |
| SidePanel.java | Perfil de GPU: um quadro no log (gpu prof top) | GPU profile: one frame in the log (gpu prof top) |
| SidePanel.java | Muito curta (40) | Very short (40) |
| SidePanel.java | Curta (80) | Short (80) |
| SidePanel.java | Média (150) | Medium (150) |
| SidePanel.java | Longa (300) | Long (300) |
| SidePanel.java | Distância de desenho | Draw distance |
| SidePanel.java | Desligada | Off |
| SidePanel.java | Leve | Light |
| SidePanel.java | Média | Medium |
| SidePanel.java | Forte | Strong |
| SidePanel.java | Névoa no corte | Fog at the cut |
| SidePanel.java | Desligado | Off |
| SidePanel.java | Ligado | On |
| SidePanel.java | Núcleos rápidos (experimental) | Fast cores (experimental) |
| SidePanel.java | Ao vivo. VRS fica na aba Display (próxima partida). | Live. VRS is in the Display tab (next start). |
| Library.java (dev.peanuts.ui) | Parou em … importação (N %) | Stopped at … import (N %) (lib_stopped_at, lib_step_import) |
| AboutPage.java | Baseado em BananaNative, Peanuts Native, Swap2-Native, Anka Native e outros projetos | Based on Banana Native, Peanuts Native, Swap2-Native, Anka Native and other projects (about_based_on) |

## Technical limits

None stopped an item. Two places where the code keeps something on, by rule F2 (decisions never change with the level): the vk-replay core clock sample (the busy wait's automatic mode decides with it) and the submissions count when `DM_GAME_THREAD_BIG=1` is set (its pin needs it).

## Checks

- Host tests: 82 (`t_android_*` and `t_detail`) pass, the new `t_android_procread`, `t_android_pacing` (rewritten) and `t_android_diag` among them; `t_android_fileback` and `t_android_guestmap` fail on WSL as before.
- Python: `env_switches.py --check`, `advanced_switches.py`, `test_env_switches`, `test_nvn_name_table`, `test_android_languages`, `test_android_advanced`, `i18n_xml.py check`. `test_android_game_settings`, `_recommend`, `_settings_slim`, `_shader_delta` and `_shader_state` fail the same way on 287 (`6b17488086`): not changed by this work.
- APK: Gradle build, `check_jni.py`, `apksigner`, `aapt2`, the label in the dex.