# Evolved 273 — progresso

Branch `evolved-273` (de `evolved-272` @ 95328c3985). Ferramentas em `work/v0270`: `gradle273.py assembleRelease` (build; rodar da pasta que contém `work/`, com `subst V:` apontando para `work/v0270/source`), `jvm273.py` (JVM; mesma pasta), `ctest.sh` (todos os testes C; WSL2 `Evolved273`; `GFX_TESTS` lista os de `dm/gfx/tests`), `ct1.sh <t_android_x>` (um teste C de `dm/host/tests`), `sw.sh` (switches; arquivo novo precisa de `git add` antes, o scanner só lê arquivos rastreados), `addtest.py` (regra em `dm/host/tests`), `gfxtest.py` (move para `dm/gfx/tests`), `gc.sh` (commit), `xlate273.py` (refaz `stage/lib/libdmsh_xlate.so` do tradutor desta árvore: NativeAOT bionic com o clang do NDK; obrigatório após mexer em `dm/third_party/ryujinx` ou `dm/gfx/tools/dmsh_xlate`). O contrato está em `work/v0270/prompt273.md`. Editar arquivos com Python ou com o Edit, nunca com o PowerShell (cp1252, BOM).

## Feito
- Ambiente: clang 18, WSL2 (distro `Evolved273`); testes C passam (host + gfx).
- §4.1 compute retry + `driver_faults`; §4.2 `DM_VK_NAN_GUARD`; §4.3 SGSR1 padrão; §4.4 NoContraction.
- §5 Dock 1920x1080, rótulos medidos, `ressc_denied`.
- §6.1 perfis; §6.2 `DM_VK_DISPATCH_ORDER` (`t_android_dorder`); §6.3 Erick: `UNUSED_COLOR`, `RETIRE_DEAD_IMAGES`, `MEMU_PLANE_LUT`, `OOT_CS_RETILE`, `GMEM_PIDX` (tradutor + lib refeita), `ATTACHMENT_PARTS`, `MEMU_DIRECT_PAYLOAD`, `OOT_GSR2` e a seção "Otimizações experimentais" (`ExperimentalOpts`); §6.4 térmica e modo de jogo.
- §7.1 present fora do lock; §7.2 `DM_NVN_PARTIAL_UPLOAD` (t_partup), `RT_DEAD` (t_rtdead), `ARENA_TRIM` (t_arenatrim), `VIS_NEED` (t_visneed), "other records" por tipo + `DM_VK_UB_BATCH` (t_ubbatch: 1.850 → 290 barreiras).
- §8, §9, §10, §11 (`FRAME_STEP_120`), §16.

- §12 identidade: #534 #467 #515 #608 #537 #555 + DMSH_GMEM_PIDX ligado; DMSH 860e912242b5, Vulkan 1a685f0ad1e7, ABI 2059ca1e9d54 (Prepare de novo). Também #588-#618, #605, #599, #592, #570/#571, #578-#583, #556.

- §14 interface do Peanuts (dev/peanuts, hooks por merge 3-way contra v0.3.26, Library.fill na Home, EvolvedMigration.run273, NOTICE); compila.

## Falta
- §13.3 névoa 3D como array 2D; §13.4 árbitro de memória.
- §12 PRs oficiais, PRs de identidade (Prepare de novo), host único.
- §14 interface do Peanuts; §15 Switch 1.
- `scripts/evolved_verify_273.py`, 273-report.md, 273-device-check.md.
