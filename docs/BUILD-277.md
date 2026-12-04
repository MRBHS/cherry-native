# Banana Native Evolved 277 (0.2.23.21, versionCode 277)

Base: 276 (`f17215545f`). Game: Ocarina of Time (`0400486024DEC000`, v131072). **No new Prepare is needed.** The shader identity is unchanged (DMSH 860e912242b5, Vulkan 1a685f0ad1e7, ABI 2059ca1e9d54). These were not touched: the Switch 1 pipeline and the Peanuts UI, Prepare, Dock, covers, upscalers, `CHUNK` / `CHUNK_PASS`, `QS_STUCK_NS`, the event gates, and `DM_VK_MESH_EMU_COND=1`.

## Items

| Item | What was done | Files | Keys (default) |
|---|---|---|---|
| 1 Occlusion "lights only" | **Identity table approach** (step 3 of the prompt). Each object is identified by the content of its segment's first draw: the 275/276 key (shaders, counts, index, first vertex buffer, vertex uniform bytes excluding the scene buffer). A new object is counted once, and its report address is remembered. A render condition on that address marks its target draw, the next draw. If that target is a light (additive blending, or no colour written, with no depth write), the object goes on the **light** list and is always counted. If not, it goes on the **constant** list: from then on its segment opens no query and the report writes 1, through the same path as `DM_VK_OCCLUSION=0`. An object no render condition reads within 2 frames (read by the CPU) is classed by its own test draw. A light stays a light. The constant list is cleared every 600 frames. The table is 8,192 direct-mapped slots, and a new key takes its slot (single-way replacement, not a strict LRU). A conditional draw that gets skipped teaches nothing (its target was not seen). | `vka_oqclass.h` (new), `vka_exec.c`, `vka_draw.c`, `vka.h`, `SidePanel.java`, `vka_perf.c` | `DM_VK_OCCLUSION` (**2 on OoT**, 1 on other games; live, read once per frame) |
| 2 Two frames in flight at 30 and 60 | `vka_frames_in_flight()`: 2 on OoT at any cap, 1 on other games. The worker's `DM_VK_WORKER_FRAMES` (how many presents the game can be ahead of the replay) was 1, and that serialised recording with the previous frame. It now follows frames in flight (2) unless set. The frame step absorbs a single late frame at 30 and at 60 (two in a row still step up). The present ticket (PQ = 8) and the command-buffer slots (8 per submission) already allowed it. | `vka_worker.c`, `hle_nvn.c`, `vka_perf.c`, `vka.h` | `DM_VK_FRAMES_IN_FLIGHT` (OoT 2; next start) |
| 3 Queue submits and flow | **Measurement**: submits per frame by reason (game end = signal, part, wait, present, held and merged) and queue switches. Flow time by queue pair (record's queue → next record's queue). An `OP_END` is timed up to the next submission's first record, so the 6.5–8.6 ms of "flow" includes commits and the worker's choice between submissions. **Merge**: a part with no wait, signal or fence is held under the queue lock and goes out in one `vkQueueSubmit` with the next submission (its own `VkSubmitInfo` first). Every other submit on the queue hands the held parts over first: present, uploads, sparse binds, frame generation, LSFG, capture, probes and wait-idle. **Flow reorder**: the scheduler already parks only the waiting queue and keeps replaying the others. `DM_VK_FLOW_REORDER` gates the step that puts a queued producer's queue first (276), so 0 lets the park run to its timeout. | `vka_dev.c`, `vka_present.c`, `vka_tex.c`, `vka_mem.c`, `vka_sparse.c`, `vka_framegen.c`, `vka_capture.c`, `lsfg_chain.c`, `vka_exec.c`, `vka_qsched.h`, `vka_worker.c` | `DM_VK_SUBMIT_MERGE` (1, next start), `DM_VK_FLOW_REORDER` (1, live) |
| 4 CPU per dispatch | CPU time split into state+pipeline / resources (tbuf, views) / descriptors (`bind_sets`) / barrier (settle, indirect copy, checks) / driver, plus the top 5 programs. A dispatch whose compute pipeline is the one already bound on the command buffer does not bind it again. Every bind is seen: wrappers over the `vk` table, installed on top of the encoder and `gbar`, track `vkCmdBindPipeline` and `vkBeginCommandBuffer`, and a command buffer begun again forgets its bind. Identical push descriptors were already skipped (`push_same`, `DM_VK_PUSH_DELTA`) and driver segments memoised (`DM_VK_DRV_MEMO`). | `vka_draw.c` | `DM_VK_DISP_STAMP` (1, live) |
| 5 GPU profile | `gpu prof types:` lines split time into depth only, colour, full screen (1 draw), shadow (square ≥ 1000 or layered depth-only), game compute and mesh. `gpu prof fragment N:` lines list the 10 vertex/fragment pairs with the most time; a step's time is shared by its draws. | `vka_gprof.c` | (the button, `DM_VK_GPUPROF_ONCE`) |
| 6 Vegetation | Our translator (`SpirvMeshEntry.cs`) emits `mesh_plane_store` in two forms. **Scatter** is the guarded ladder; for meshes with per-primitive outputs it adds a primitive section behind `!isVertex`, which the Erick recogniser refused (`nploc`, and `OpReturn` required after the ladder). **Copied** has no ladder: it is already a single store into the plane copy, and stays as it is (reason "copied form"). The recogniser now accepts the primitive section: it replaces only the vertex ladder, and the converter's own pass carries on from its end, so the primitive stores are converted as before. Erick's proofs are kept (limits, plane order, destination mapping, z/w mirrors, decorated locals). The log gives the reasons kept by step. | `vka_memu_spv.c`, `vka_exec.c`, `memu_plane_audit.py`, `plane_fixture.py` | `DM_VK_MEMU_PLANE_LUT` (OoT 1) |
| 7 Cleanup | Removed: `DM_VK_OQ_REUSE` (table, exceptions, line), `DM_VK_OQ_BATCH` (counter, line), `DM_VK_MESH_REUSE_PASS` (`vka_memu_reuse.h`, its test, generation, line), and the "Reaproveitar oclusão" and "Draws instanciados" panel rows. `DM_VK_INSTANCE` stays in the code, env only. | as above | — |
| 8 Heat and clocks | With `DM_VK_ADPF_WORK`, the total reported to ADPF is the frame's work (recording + GPU), capped at the interval/span; the target is still the cap period. Log: `adpf: target X ms, reported work Y ms, CPU caps prime P mid M`. The overlay shows "Quente: clock reduzido" (red) at thermal ≥ 3. | `vka_perf.c`, `Overlay.java` | `DM_VK_ADPF_WORK` (1, live) |
| 9 Fast cores | Pins `vk-replay` to the prime core and `vk-enc` to the middle cluster's fastest core (by `cpuinfo_max_freq`); 0 restores each thread's original affinity. Panel: "Núcleos rápidos (experimental)". | `vka_perf.c`, `SidePanel.java` | `DM_VK_FAST_CORES` (0, live) |

## Off, and why

- `DM_VK_FAST_CORES` is off, as required.
- `DM_VK_INSTANCE`: env only, off.
- **Item 6, real helpers**: the library from the current Prepare lives on the phone, not on this machine, so the four named shaders could not be extracted. The recogniser was adapted to our translator's **source**: the C# generator that writes the helper, read line by line. The test uses the fixture with that shape. If the phone's log still says "kept", the "reasons kept" field tells which step differs.
- **Item 3, merge**: holding a part delays its GPU start until the next submission (one part, up to 200 draws). Measure with `queue submits` and the overlap line from item 2. `DM_VK_SUBMIT_MERGE=0` goes back to 276.

## Per-frame resources with 2 in flight (item 2)

| Resource | Treatment |
|---|---|
| Command-buffer slots (`NSLOT` = 8) | Each slot is reused only after its fence (`mtl_sub_begin`), 8 submissions back: more than 2 frames |
| Present (`PQ` = 8 tickets, `NFRAME` = 3 images) | `vka_present_reserve` bounds at 8; the present still waits for `vka_fence_queued()` ("Present waiting for a fence still being recorded") |
| Mesh arena (`vka_memu_arena`) | One per submission, retired by fence (`vka_memu_retire`), `NARENA` in flight |
| Scratch / staging (`vka_scratch`) | Per submission, valid until its fence |
| Uniform rings / inline updates (`ub_flush`) | Copied through scratch from the same submission (fence) |
| Occlusion queries | Ring of 16,384 by sequence; returned by the completion thread in order |
| Timestamps (`SEGQ` per slot) | By slot (fence) |
| Frame step | Holds the presentation only; it does not wait for the previous frame's fence before recording |

## Tests run

- `t_android_oqclass` (**new**: ordinary objects and lights; after learning only lights open queries, the ordinary ones answer 1; CPU-read objects classed by their test draw; relearning after the reset; slot replacement): **OK**.
- `test_memu_plane_lut` (WSL with clang, spirv-as and spirv-val): Erick's tests plus the **new** `test_primitive_section_277`, which checks the same arena words over every valid word and 33 out of range, and that the module changed. **3 OK**.
- `t_android_qsched` (PASS), `t_android_memu_cond`, `t_android_auto` (OK).
- `test_env_switches` (WSL), `test_advanced_settings`, `test_android_profile_options`: OK.
- Not run: `t_oot_wide` (does not compile on x86) and `Evolved273Test` (no runner).
