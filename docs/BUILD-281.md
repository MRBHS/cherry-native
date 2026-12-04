# Cherry Native 1.0.3 (build 281)

Base: 280 (`aee4fb0274`), branch `evolved-281`. Game: Ocarina of Time (`0400486024DEC000`, v131072). **No new Prepare is needed.** The shader identity is unchanged.

Kept as they were:
- the 280 selectors, the 280 ADPF report and `PUSH_DELTA=1`;
- occlusion 0/1, `DM_DETAIL`, distances 100/120, 0.67x;
- the system-driver compatibility mode;
- the mesh across conditions, scoped barriers, producer order and single overlay;
- the brand, package, signature and library names.

Not touched: Switch 1 / Peanuts, Prepare, covers, and the GPU clock floor beyond the presets' defaults.

## Items

| Item | What was done | Files | Keys (default) |
|---|---|---|---|
| 1 Per-thread minimum clock | `uclamp.min` is set on `vk-replay` and `vk-enc` with `sched_setattr` (`SCHED_FLAG_UTIL_CLAMP_MIN`, keeping the policy and priority). It is re-applied when the value or the threads change, so it works live. **Fallback if the kernel refuses** (EPERM / EINVAL / ENOSYS): (a) a second ADPF session for those two threads, with a target of half the cap's period, reporting the replay's recording time; (b) the reason is logged. The 280 main ADPF session is unchanged. The replay core's clock (`scaling_cur_freq` of the CPU the thread last ran on) is sampled every 15 frames. Log: `cpu clamp: uclamp.min U on vk-replay/vk-enc (ok/refused: reason); replay core MHz p50 X min Y; fallback F`. | `vka_perf.c` | `DM_VK_UCLAMP_MIN` 768 (live) |
| 2 Slow dispatches | See "Cause of the slow dispatches". Each dispatch whose descriptors take over 100 µs is split into images, buffers and writes, with counts of views made, class conversions and uploads. Log: `slow dispatch: <program> X us = images A (n new views, m conversions, k uploads) + buffers B + writes C; cause: ...`, plus the memo's hits and misses. **Fix:** a memo for shader-image (storage) views, which had none. Unit test: `t_android_vsmemo`. | `vka_tex.c`, `vka_vsmemo.h` (new), `vka_draw.c` | `DM_VK_TEX_MEMO_STORAGE` 1 (live) |
| 3 Pipeline key cache | See "Cause of `key reused 0 %`". The test covers hits, including six programs taking turns. | `vka_drawcache.h`, `vka_draw.c`, `t_android_drawcache.c` | `DM_VK_DRAW_CACHE` 1 |
| 4 Occlusion reports in mode 0 | With `DM_VK_OCCLUSION=0` and no counting open, each samples-passed report writes its record `{1, the time}` from the CPU as soon as the replay reaches it. There is no dispatch settle, no op for the completion thread and no visibility scan. Log: `occlusion mode 0: N reports written as 1 (fills F, CPU writes C)`. | `vka_exec.c` | `DM_VK_OQ_CPU_WRITE` 1 (live) |
| 5 Three presets | Performance 60, Fidelity 30 and Low End 30, as in the table below. Low End 30 appears in the profile selector and in the Recommended card with its line. The Fidelity text carries the requested warning. | `GameDisplay.java`, `ZeldaDefaults.java`, `GameSettings.java` | — |
| 6 Memory level | Low End sets:<br>- an image cache of at most **2,048 MiB or 25 % of the RAM**, whichever is smaller (live, `vka_tex.c`);<br>- at start, unless the player set them: RAM saver Strong (`DM_VK_RAM_SAVER=2`, also set by the preset's `ram_saver_strong`) and upload staging of 64 MiB (`DM_VK_UPLOAD_INFLIGHT_MB`, normally 256).<br>There is no scratch idle key in this tree (the scratch is per submission slot and freed with it). Unused textures are released under memory pressure by the existing PSI rule (`vktl_pressure_limit` / `vktl_evictable`), and that is the path used. The option is "Uso de memória" (Normal / Low End) in the panel and in Game settings, applied at the next start. Log: `memory: level L; image cache limit X MiB (used Y), app RSS Z MiB, MemAvailable W MiB`. | `vka_tex.c`, `vka_dev.c`, `vka_perf.c`, `ZeldaOptions.java` | `DM_VK_MEM_LEVEL` 0 |
| 7 Version | versionName 1.0.3, versionCode 281. APK `CherryNative-1.0.3-281-arm64.apk`. The label is `Cherry Native 1.0.3 · 281@<commit>`. | `gradle273.py` | — |

## The clamp path that worked

This cannot be confirmed without the phone. The code tries `uclamp.min` first, through the `sched_setattr` syscall on the two threads' tids from the process itself; Android kernels 5.4 and later have uclamp. The `cpu clamp:` line says which path is active: `ok`, or `refused: <errno>` with `fallback ADPF session of vk-replay/vk-enc`. Acceptance: `replay core MHz p50` above 2,500 at the 30 cap.

## Cause of the slow dispatches (item 2)

- **Cause.** `vka_tex_id_view_rec` (the recording thread's view memo) skipped every **storage** binding. Each shader image of each dispatch went down `id_view`'s whole path:
  - two registry locks;
  - `vka_tex_get` (the texture lookup with its dirty-page and upload checks);
  - format learning;
  - the storage-upgrade check;
  - `view_of`;
  - writing the pool slot.
- **Not the cause.** `VkImageView`s were **not** being made again: they already live in each image's list in `vka_view`. The new `n new views` counter shows this on the phone.
- **Fix.** A memo of (ID, shape, storage flags) to (image, view).
  - It is valid while the ID's registration (`g_tver`) and the registry's generation (`g_tgen`) are unchanged. `g_tgen` is raised when an image is freed or a mapping is dropped.
  - It applies only once the image has its storage use and memory of its own, and only when it is not an attachment of the open pass.
  - A hit still marks the image GPU-written (`vka_img_written`), as `id_view` did.
- **Logging.** If the line still shows `uploads` or `image resolution` for `9e6b00b050e30801`, the cause it names is the next one to fix.
- **Targets:** `9e6b00…` under 300 µs, the other two under 100 µs, and a dispatch mean under 10 µs (the `dispatch cpu:` line).

## Cause of `key reused 0 %` (item 3)

- **Cause.** The 280 cache kept keys of at most **512 bytes**, but `vka_gkey` is about **990 bytes**: 8 colour formats, 8 attachments, 32 vertex attributes and 33 vertex bindings. So `vkdc_store` refused every key, the cache never held one, and every draw missed. The 280 test passed because its stand-in key was 72 bytes.
- **Second limit.** It held a single entry, so a scene that alternates programs could not hit even with a stored key.
- **Fix:**
  - keys of up to 1,280 bytes, with `vka_draw.c` asserting that `vka_gkey` fits;
  - a table of 256 entries found by a hash of the inputs and checked by comparing them;
  - the cache kept across submissions, since its inputs include the pass's formats.
- **Test.** The stand-in key is now 992 bytes. Six programs and three blend states in turn hit 5,994 of 6,000 draws, and every key equals the one built from scratch.
- **Targets:** `key reused` above 60 %; `images+pass+key` under 0.25 µs, which also includes `walk_all` and `make_images`.

## The three presets

| Option | Performance 60 | Fidelity 30 | Low End 30 |
|---|---|---|---|
| FPS cap / mesh | 60 / off | 30 / on | 30 / off |
| Mode / resolution | Handheld 0.67x | Dock 0.67x | Handheld **0.5x** |
| Upscaler / VRS | FSR1 / Light | FSR1 / Light | FSR1 / Light |
| Occlusion | Desligada (0) | **Precisa (1)** | Desligada (0) |
| Ground plants and stones | Reduced | **Reduced** | Reduced |
| Draw distance / fog | 100 / on | 120 / on | **80** / on |
| Foliage / LOD / shadows | 25 / 0.75 / 100 | 35 / 0.75 / 100 | 25 / 0.75 / 100 |
| Two frames in flight | **On** (at 60 too) | On | On |
| `PUSH_DELTA` | On | On | On |
| GPU clock floor | Automático | Automático | **Desligado** |
| Fast cores | Off | Off | Off |
| Auto distance | Off | Off | **On** |
| Memory level | Normal | Normal | **Low End** |
| RAM saver | off | off | Strong |

## Tests run

- **Host (WSL, `GAME=0400486024DEC000`):** all passed.
  - `t_android_drawcache`: random stream 10,566 of 20,000 from the cache; programs in turn 5,994 of 6,000; every key equal.
  - `t_android_vsmemo` (new).
  - `t_android_gmem_merge`, `t_android_memu_cond`, `t_android_qsched`, `t_android_memu`, `t_android_auto`, `t_detail`, `t_android_resscale`.
- **JVM:** `Evolved280Test` (16 option values, presets including Low End 30, Uso de memória), `Evolved270Test`, `PipelineCatalogTest` and `EvolvedImportJvmTest` pass.
- **Python:** `test_env_switches`, `test_detail_overlay`, `test_advanced_settings`, `test_android_advanced`, `test_android_profile_options`, `test_android_signer`, `test_android_scene_res`, `test_android_res_presets` and `test_android_panel` pass. `env_switches.py --check` and `advanced_switches.py` also pass.
- **Failing before 281, as listed in BUILD-280:** `Evolved271Test`, `test_android_recommend`, and `t_oot_foliage` (x86). `Evolved272/273Test` stop at `R$string`, which the runner here does not provide.
- **Not checked here:** none of the phone-side targets (clock, dispatch times, `key reused`, `counters`, RSS, recording time) can be measured without the device.
