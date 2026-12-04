# Evolved 272 — relatório

APK: `BananaNative-Evolved-0.2.23.16-272-arm64.apk`, versionCode 272, `dev.nxnative.android.evolved`, só arm64-v8a, assinado com `fc50e41d…4f52`. O SHA-256 e a saída de `scripts/evolved_verify_272.py` vão ao lado do APK (`work/v0270/out/*.sha256`, `*.verify.txt`), porque dependem do binário. Instala por cima da 271 e mantém os dados.

**Identidade de shaders inalterada** (DMSH `c87c663335cf`, Vulkan `19662e4c4a25`, ABI `4fbeb79f5ab7`): não precisa de Prepare para os shaders. O OoT ganhou linhas `scene_scale fixed_*` no perfil, então os overlays de cena por fator só existem depois de um **Prepare de novo do pack**. Antes disso o launcher avisa "Prepare de novo" e usa a paleta do jogo.

Legenda: **feito**, **parcial**, **impossível** (nesta entrega). A última coluna diz **não** para tudo: nada foi medido no aparelho.

| Item | Estado | Prova | Medido no aparelho? |
|---|---|---|---|
| §4 carry_take (`memcpy` nulo, malloc sem checagem) | feito | `vka_exec.c` carry_take; `dm/gfx/tests/test_timestamps270.py` com ASan/UBSan, sem `-Wnonnull` | não |
| §4 três skips da lista de jogos | feito (justificados) | precisam de dumps reais (DKB pasta, DKB .nup, MKW romfs): regra 6. Cobertos por `test_layouts` e `test_list_and_build_check` | não |
| §4 README do OoT na política Evolved | feito | `dm/games/0400486024DEC000/README.md` | não |
| §4 commit embutido | feito | `-PnxCommit/-PnxBranch/-PnxDirty` (build.gradle); verify: NX_COMMIT no DEX | não |
| §5.1 Modo (Portátil/Dock) | feito | `GameDisplay` + linhas `display_mode` no `game.tsv`; `Evolved272Test` | não |
| §5.2 Fator 0,25–2,0x com rótulos reais | feito | `GameDisplay.factorLabel`; `Evolved272Test` (12 rótulos) | não |
| §5.2 OoT ≤1,0x pela paleta (`scene_res/fixed_<fator>`) | feito | `scene_scale fixed_025…fixed_100`; `GameDisplay.env` com `DM_ROMFS_OVERLAY`; overlay faltando → `[RED]` "Prepare again" | não |
| §5.2 >1,0x e jogos sem paleta: `DM_RES_SCALE` do Peanuts | feito | `vka_resscale.h/.inc` + hooks em draw/exec/present/tex/shader/framegen (peanuts@35811b11, @4eae465a, @3ae4b494); `ResScale.java`; `t_android_resscale` com 0,25x | não |
| §5.2 "acima de 1,0x indisponível" | parcial | a interface lê `ressc_denied@<id>`, mas nada grava essa chave ainda. Precisa da linha `res scale:` de uma execução real | não |
| §5.2 migração dos presets (tabela, 0,67x só para migrados) | feito | `GameDisplay.migrate`; `Evolved272Test` (8 presets, chaves antigas mantidas, uma vez só) | não |
| §5.3 Upscaler FSR1/SGSR1/NDSR/Bilinear, sem upscale duplo | feito | `DM_VK_NDSR` 2/4/0/1, sempre `DM_VK_FSR=0`; `Evolved272Test` (144 ambientes) | não |
| §6 VRS via #607 (`DM_VK_VRS*`, `vrs_passes`, `turnip_env`, `place_coalesce_pct`) | feito | cherry-picks 08cbcfd4, ba5afa37, 68cc21c7; 2x1 por `DM_VK_VRS_RATE=21` | não |
| §6 VRS por pipeline do Erick (`DM_VK_OOT_HOTPASS_VRS`, `DM_VK_VRS_EXCLUDE_FS`) | feito (porte por ideia) | `vka_vrs_hot.h`, `vka_pso.c vrs_pipe_rate`, fallback 2x1→1x1 com `[RED]`; `t_android_vrs_hot` | não |
| §6 seletor VRS e `DM_VK_VRS_PATH` (padrão erick) | feito | `GameDisplay` / `SidePanel.displayRows` | não |
| §6 perfis Desempenho 60 / Fidelidade 30 | feito | `GameDisplay.PERFORMANCE_60/FIDELITY_30`; `Evolved272Test`. Padrão de quem nunca escolheu: Fidelidade 30. O §5.1 (Portátil) e o §6 (Dock 0,67x) conflitam; segui o §6 | não |
| §6 RAM Saver × buracos (Hokkaido 949a461) | parcial | Desempenho 60 desliga o RAM Saver. O teste de buracos é visual e está no roteiro de aparelho | não |
| §7 #612 frame step | feito | 8 commits; t_fstep não rodou (sem clang aqui) | não |
| §7 #548 cap → piso de GPU / ADPF | feito | 80457bb8 + 9835f37c (v0.3.51) | não |
| §7 #604 `DM_VK_PRESENT_ORDER`, `DM_LSFG_PACE_GAME`, `present latency:` | feito | 87c2c14b sobre o merge da v0.3.51; strings no host (verify) | não |
| §7 #549 com os guards do revisor | feito | `vka_tex.c storage_mode` | não |
| §8 #620 mesh em cenas grandes, #524 tetos de memória do OoT | feito | cherry-picks; `low_ram_*` no `game.tsv` | não |
| §8 shaders sem espera, tela de 90 s, trava em 18%, backup de saves, escrita segura, render pass clássico no Qualcomm | feito | merge da v0.3.51 (bea54057, ba6094da) + #575/#576 | não |
| §8 #463 atrás de switch | feito | `DM_VK_CS_ASYNC_RETYPE` (padrão 0) | não |
| §8 #431 só com #481 | feito | ambos na tag (9c98a63b = conserto da #481) | não |
| §8 #430 restante | feito | via merge da v0.3.44 | não |
| §9 Erick: `DM_VK_OOT_DISPATCH_OVERLAP`, `MEMU_PLANE_LUT`, `OOT_CS_RETILE`, `MEMU_DIRECT_PAYLOAD`, `GMEM_PIDX`, `UNUSED_COLOR`, `ATTACHMENT_PARTS`, `RETIRE_DEAD_IMAGES`, `OOT_GSR2` | impossível nesta entrega | o código do Erick depende de funções que este replay não tem (`dispatch_write_barrier`, `rp_begin` com omissão de cor, `img_forget_locked`, a rota de payload do memu, os assets do GSR2). Portar exigiria reescrever cada um, e nenhum entrou com um switch que não faz nada. A seção "Otimizações experimentais" não existe | não |
| §10.1 40 FPS em ticks de 1/120 s (`FRAME_STEP_120`) | impossível nesta entrega | nxnative 5fc927d5ed dá 33 conflitos, e o stub do rewriter do OoT diverge (`FRAME_STEP` por build aqui, `MATCH_FRAME_STEP` lá). Revertido para não arriscar o ritmo já medido. A opção "40 (painel 120 Hz)" não existe | não |
| §10.2 `DM_NVN_VIS_NEED` | impossível nesta entrega | só existe no backend Metal (`nvn_mtl.m`, `t_vis_need.m`); a reimplementação no replay Vulkan não foi feita | não |
| §10.3 `DM_NVN_DISPATCH_BARRIER` | impossível nesta entrega | idem (Metal) | não |
| §10.4 `DM_NVN_PASS_SPLIT` | feito (por ideia) | `vka_exec.c`: dá o número de draws do corte de passe existente; sem a variável, 600 como antes | não |
| §10.4 `PARTIAL_UPLOAD`, `RT_DEAD`, `ARENA_TRIM` | impossível nesta entrega | Metal | não |
| §10.5 Castle Town (buscas repetidas, stand-ins nunca desenhados) | não verificado | — | não |
| §11 Longshot (falhas por driver, compute sem otimizador, névoa 3D, árbitro de memória) | impossível nesta entrega | não implementado | não |
| §12 interface do Peanuts | parcial | entraram `dev/peanuts/importer`, `dev/peanuts/ui/{ImportActivity,AutoCover,SwitchOne}` e o crédito em `android/NOTICE.md`. **A interface do Peanuts não substituiu a da 270** (Home, página em áreas, gaveta, overlay em pílula): ela depende do fork da Banana que o Peanuts tem por baixo (`PEANUTS.md`, centenas de hooks) e de companion e Miis, que ficam fora | não |
| §12 capas automáticas | parcial | `AutoCover` pelo NACP (`nx_icon.c`), só para containers de Switch 1 importados; não aparecem na Home | não |
| §13 import Switch 1 (chaves, NSP/XCI/NSZ/XCZ → .nup) | feito | `dm/peanuts/import` + `libnximport.so` + `ImportActivity`; ctest 6/6 | não |
| §13 pastas separadas e filtro | parcial | pastas `switch1/*` e `SwitchOne.filter`; a Home não tem o filtro | não |
| §13 `dm/peanuts/reuse`, `android_builds`, perfis 0100…, `DM_RES_SCALE` nesses jogos, NSP direto | impossível nesta entrega | sem perfis de Switch 1 no APK, o `.nup` importado ainda não roda | não |
| §14 `scripts/evolved_verify_272.py` | feito | o script existe e **reprova este APK** em `FRAME_STEP_120` e `DM_NVN_VIS_NEED` (itens acima), sem afrouxar nenhum check | — |

## Testes
- JVM: `Evolved270Test`, `Evolved271Test`, `Evolved272Test` (935 checks), `PipelineCatalogTest`, `EvolvedImportJvmTest`.
- C (gcc, sanitizadores): `t_android_vrs_hot`, `t_android_resscale`. Importador: ctest 6/6.
- Python: `test_env_switches`, `test_advanced_settings`, `test_game_profile`, `test_android_gamelist` (3 skips justificados), `test_docs`.
- Não rodaram: `make -C dm/host/tests` e `dm/gfx/tests` inteiros (incluindo `t_fstep`), porque o WSL daqui não tem `clang` (a instalação via apt não terminou). `test_android_saves` falha igual na 270 neste WSL1.
- Mudanças na documentação: nos conflitos com a v0.3.51 ficou o texto da 270 em `.md`; as tabelas de switches foram refeitas como união.
