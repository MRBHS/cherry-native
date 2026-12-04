# Evolved 271 — Fase 0: inventário

Data: 2026-11-25. Base: `evolved-270` @ `fc36f6cad4f6b158f4d15b9f41c57c31575f96d1` (descende de `v0.3.43` = `af1ed5967c`).
Aparelho de referência confirmado: **RedMagic, Snapdragon 8 Elite, Adreno 830, 12 GB de RAM**.
Nenhum código foi alterado nesta fase. Artefatos brutos em `../stage/inv/` (fora do repositório).

Nível de verificação de tudo aqui: **leitura de git / `git apply --check`**. Nada foi compilado nem medido.

## 1. Forma da história oficial (achado que muda o plano)

`git log v0.3.43..v0.3.53-preview` tem 107 linhas (72 commits normais + 35 merges), mas **três releases são commits únicos (squash)**:

| Intervalo | Commits | Observação |
|---|---|---|
| v0.3.43→v0.3.44 | 1 (`f03e6671`) | squash de #429 #430 #431 #432 #434 #440 #441 #447 #449 #452 #453 #457 #458 #459 #463 #411; 264 arquivos |
| v0.3.44→v0.3.45 | 1 (`9c98a63b`) | correção do boot (`patch_nso.py`: `emit_tp` no select de x18) |
| v0.3.45→v0.3.50 | 54 + 26 merges | história normal |
| v0.3.50→v0.3.51 | 14 + 9 merges | história normal |
| v0.3.51→v0.3.52-preview | 1 (`a15d676b`) | squash de 42 PRs; 274 arquivos, +53 784/−43 818 |
| v0.3.52→v0.3.53-preview | 1 (`7ba48a05`) | host compartilhado; 44 arquivos |

Consequência: para 0.3.44 e 0.3.52 a granularidade "por commit" só existe nas **refs de PR** (`refs/pull/N/head`, 266 delas, buscadas como `official-pr/*`). Os ports citam `moceure/BananaNative#NNN` e o commit da PR, conferidos contra o conteúdo da tag (regra: decide a tag, não a página).

`#481` não tem ref no servidor. O conserto equivalente está na tag como `9c98a63b` (v0.3.45). Portanto "#431 só com #481" = **#431 + `9c98a63b`, juntos ou nenhum**.

## 2. Commits de OoT da v0.3.52-preview (pedidos explicitamente)

| Nota da release | PR | Commits | Arquivos |
|---|---|---|---|
| mesh draws on large scenes (Ocarina of Time) | **#620** (drew2388) | `281aaf2a` arena por batch, não por submissão (`DM_VK_MESH_EMU_RESET`, padrão 1); `33225fa4` batch reduzido mantido na execução (`DM_VK_MESH_EMU_BATCH`, adaptativo 128→8; `DM_VK_MESH_EMU_MB` padrão 256, limitado a `maxStorageBufferRange`) | `vka_exec.c`, `vka_memu.c/.h`, `vka_memu_abi.h`, `vka_memu_draw.inc`, `test_vka_memu.py` |
| lower memory caps for OoT on 12 GB phones | **#524** (P1R4N351) | `008f8050`: `low_ram_place_part_mb 64`, `low_ram_img_cache_max_mb 1280` em `game.tsv` | `game.tsv`, README do OoT, `game-patches.md` |

Conflitos previstos: #620 toca `vka_exec.c` e `vka_memu.c`, os dois alterados na 270 (correções `vka_exec.c` + rota compute). Há arquivos `.merge` de `vka_memu*` soltos em `work/v0270/` de uma tentativa anterior, que não serão usados sem revisão. #524 toca `game.tsv` do OoT, também alterado na 270 (só soma linhas, então o conflito é trivial).

Observação: **o RedMagic tem 12 GB?** Os tetos de #524 valem para "12 GB ou menos" (`DM_VK_LOW_RAM`). Se o aparelho tiver 16/24 GB, eles não se aplicam por padrão, e isso afeta a Fase 4.

## 3. O #430 na 270 — o changelog da 270 não confere

Teste: `git show <commit> | git apply --check` (e `-R`) numa worktree de `fc36f6cad4`.

| Item do changelog | Commit da #430 | Na 270? |
|---|---|---|
| timeouts de espera (relógio monotônico) | `c857ef2c` | **Não.** O patch aplica limpo para frente |
| checagem de shaders no packer | `ed4e96d3` | **Não.** Aplica limpo para frente |
| caminhos com vírgula | `47d146a5` | **Não.** Aplica limpo para frente |
| voltar ao jogo em execução | `715c7dbe` (`GameReturn.java`) | **Não.** `GameReturn.java` não existe na 270 |

A 270 também não tem uma implementação própria equivalente. O diff da 270 em `pack_android.py` é outra coisa (cópia por conteúdo para exFAT), e `GameActivity`/`MainActivity` só ganharam Mesh/cena/catálogo. Os 4 itens (e o resto da #430) **chegam junto com a v0.3.44** (`f03e6671`). Proposta: entram na Fase 1 ou 2 como merge da 0.3.44, com teste. O changelog da 270 precisa ser corrigido.

## 4. Mapa de conflitos: 270 × oficial

A 270 muda **46 arquivos** contra v0.3.43 (+1391/−126, 4 commits). O oficial v0.3.43→v0.3.53-preview muda 602. **Sobreposição: 30 arquivos.**

| Arquivo da 270 | Oficial que também toca | Risco |
|---|---|---|
| `vka_exec.c` | 0.3.44, 0.3.50, 755697d5, 94009e1d, 3ce1aadf, 32df8688, 775d00ae, 0.3.52 (#591 #620 #571 #605 #607) | **alto**: as correções Evolved (slot_ready, timeout, device lost, fence reset, timestamps) precisam de teste de fixação antes do merge |
| `vka_pso.c` | 0.3.44 (#459 #463), f46ad9b4, 3aa31580, b6f635de, 94009e1d, 0.3.52 (#575 #576 #605 #607) | **alto**: Mesh Auto no prewarm e catálogo de pipelines Evolved |
| `vka_draw.c` | quase todo commit de replay | alto |
| `vka_dev.c` | 9835f37c, 80457bb8 (#548), 94009e1d, 0.3.52 (#607 #608 #613 #618 #605), 0.3.53 | médio-alto |
| `vka_memu.c`, `vka_memu_spv.c/.h` | 0.3.52 (#620) | médio (rota compute Evolved) |
| `vka.h`, `vka_tex.c` | muitos; `vka_tex.c` em 37ca4b51 (#549), a747ae81 | médio |
| `vka_pwbusy.h`, `vka_pwlist.h`, `vka_smap.h`, `t_android_pwbusy.c`, `t_android_smap.c` | 0.3.44 (#459 #463) | médio: a 270 portou partes de #459 à mão |
| `GameActivity`, `GameSettings`, `MainActivity`, `Prefs`, `SidePanel`, `GameUpscaler`, `strings.xml` | 0.3.44, 0.3.50, 0.3.51, 0.3.52 (#578–#583 #556 #576), 0.3.53 | **alto** para a UI; a Fase 8 (Peanuts) troca boa parte disso |
| `Job`, `Ondevice`, `PackService` | 0.3.44, 0.3.50, 0.3.52 (#534 #579) | médio |
| OoT `game.tsv`, `README.md` | 9835f37c, 0.3.50, 0.3.52 (#524 #537 #612 #598 #515) | baixo (texto/linhas) |
| `scripts/pack_android.py` | 0.3.44 (#430), 77f35219, 152b3521, 0.3.52 (#534) | baixo |
| `docs/agents/symptoms.md`, `docs/reference/memory.md`, `dm/host/tests/Makefile` | quase tudo | baixo (concatenação) |

Arquivos só da 270 (sem conflito): `EvolvedMigration.java`, `PipelineCaches.java`, `PipelineCatalog.java`, `SelectedShaderMap.java`, `vka_timestamps268.h`, os testes `Evolved270Test`, `EvolvedImportJvmTest`, `PipelineCatalogTest`, `test_mesh265_typed.py`, `test_timestamps270.py`.

## 5. Identidade de shaders (regra 3): aviso antecipado

Dois PRs da 0.3.52 **mudam o `shader_map.tsv` do OoT** (renumeração de ~3000 linhas):
- **#537** (stray BAHS descriptors, upstream PR #2943), que tira um vertex `ce0eba6c3584814d` lido de uma seção de controle;
- **#515** (raw loads por entradas mantidas), que muda a biblioteca Vulkan (`vk_android_spv.py`), não o mapa.

Também mudam o gerador: **#534**, **#608** (texel buffers uniformes, `dmsh_abi_vk.h`, `vka_abi_compat.h`) e **#467**. Adotar qualquer um deles **muda a identidade DMSH/Vulkan/ABI** e exige novo Prepare. A recomendação é deixar #537/#608/#515/#467/#534 para uma fase própria, com o relatório pedindo Prepare. Eles não entram por arrasto na Fase 3.

## 6. Inventário por área

Legenda: **E** entra · **J** já está na 270 · **C** conflita (entra com merge e teste) · **F** fica fora.

### Frame pacing / energia
| Origem | O quê | Decisão | Motivo |
|---|---|---|---|
| 0.3.44 #452 | piso de clock de GPU via KGSL | E/C | base do #548; toca `vka_dev.c` |
| 9835f37c | ADPF contra o período mais curto com piso ligado | E/C | pré-requisito de #548 |
| 80457bb8 (#548) | piso de GPU / ADPF pelo cap | E (Fase 2) | com as condições da revisão (intervalo dinâmico, caps 20/40/45, FG) |
| eeae863e, b1852320 | cap a velocidade total no motor Shin'en | F | não afeta OoT; entra com a 0.3.50 inteira só se o merge for por tag |
| #612 (0.3.52, 8 commits) | frame step nxnative atual + `dm_movie_picture` | E (Fase 2) | `t_fstep` 117/117; preservar Hold60 |
| #604 (0.3.52) | `DM_VK_PRESENT_ORDER`, `DM_LSFG_PACE_GAME` | E (Fase 2) | |
| 38570ee1 (#430) | tempo de present depois das esperas | E/C | via 0.3.44 |

### Vulkan replay
| Origem | O quê | Decisão | Motivo |
|---|---|---|---|
| 37ca4b51 (#549) | proteção de página adiada | E (Fase 2) | com os 4 guards da revisão |
| 755697d5 | opcodes BeginQuery/EndQuery | E/C | `vka_exec.c`; necessário para VIS_NEED na Fase 6 |
| 94009e1d | depth bounds test | E/C | |
| 3ce1aadf | QUADS indiretos não indexados em compute | E/C | |
| b6f635de, a87e0229, 775d00ae | background pipeline skip; `DM_VK_IND_PEEK`; retipo de texel buffer | E/C | robustez |
| 32df8688 | gravações mantêm bytes de upload CPU | E | |
| 3aa31580, f46ad9b4 | dispatch espera brevemente seu pipeline compute | E/C | conflita com o prewarm Evolved em `vka_pso.c` |
| ccd1131c, fda07551, 04471281, e62de350 | cubo inválido = zeros; alpha do DLSS stand-in; 32 atributos | E | |
| 2d091f12, ae809777, 4d1ee5e3 | frame generation | E | toca `vka.h` |
| #588 #589 #590 #591 #601 #613 #614 #618 (0.3.52) | correções de replay para outros jogos | E (pós-Fase 3) | sem efeito esperado em OoT; reduzem divergência |
| #605 (0.3.52) | `DM_CTL poke`, perf | E | ferramenta de medição |
| #570 #571 (0.3.52) | linhas `fg_*` no perfil | E | |

### Mesh
| #620 | arena por batch, batch adaptativo | E (Fase 3) | ver §2 |
| #463 (0.3.44) | compute retipado em segundo plano, prewarm por driver, pilhas de 8 MiB | E atrás de switch (Fase 3) | excluído na 270; precisa de relatório Adreno 830 |
| #459 (0.3.44) | prewarm pula compile especulativo inacabado | J parcial | a 270 tem `vka_pwbusy.h`; reconciliar com a versão da tag |

### Memória
| #524 | tetos OoT 12 GB | E (Fase 3) | ver §2 |
| a747ae81 | `DM_VK_RAM_SAVER` → `vktl_saver_cap` | E | relevante ao achado do Hokkaido (Fase 4) |
| #599 #592 (0.3.52) | pool NVN compartilhado; enumeração de módulos | E | host |

### Shaders / Prepare
| #576 #575 (0.3.52) | tela "Compilando shaders", teto de 90 s | E (Fase 3) | |
| #534 #537 #608 #515 #467 #555 (0.3.52) | biblioteca e mapas | F por ora | mudam a identidade (§5) |
| 0.3.50: 1a83ff21, 6fcfcad7, de2dbaa7, dca56305, 2000ab45, 3d0c2135, eb991434, c2186d34 | `shader_split`/packer | E | só ferramenta de pack; o OoT não reprepara a menos que o mapa mude |
| ed4e96d3, 47d146a5 (#430) | packer para sem shader; vírgula | E | faltam na 270 (§3) |
| d474e825 | Fast Fusion Prepare | E | outro jogo |
| "trava em 18% no Prepare" | **a localizar** | Fase 3 | não aparece por esse nome nos subjects; procurar no squash 0.3.52 |

### Launcher / UI
| 0.3.50 bea54057 | canais Stable/Hotfix/Preview, backup de save antes de atualizar | E/C | backup pedido na Fase 3 |
| 213e8b6a (#456), 7ce38bff, aac4a13e, 88e3c5ff | log de boot, menu-gaveta, LayerWatch fora da thread principal | E/C | a Fase 8 (Peanuts) substitui a UI; portar só a lógica |
| #578–#583, #556 (0.3.52) | Home, recência, Edition, configurações por jogo | C | decidir junto com a Fase 8 para não fazer duas vezes |
| 715c7dbe (#430) | voltar ao jogo em execução | E | falta na 270 |
| #529 / "1080p padrão em portátil" | | **F** | política Evolved (pedido explícito) |

### Switch 1 / host
| 0.3.44 #429 #432, 0.3.50 18e1426e 6b821561 677f3a5c b41fd80a 1463fee7 bd929626, 0.3.52 #593 #596 #597 #598 | serviços HLE, perfis S1 | E | baixo risco; #598 tira 4 `[RED]` do OoT |
| 0.3.44 #431 + `9c98a63b` | NOP padding e select x18 | E juntos ou F | §1 |
| 1d7e201e | dedup de log de commit de save | E | |

### Linux / iOS / outros jogos
| 20c69fdc, e78a8eff, 3e478d82, #561, #447, #457 | Linux | F (não toca o APK) | entram por arrasto no merge, sem custo |
| 72cdee8c | `nxoodle` no aparelho | E | |
| Fortune's Weave, Pokopia, DK Bananza, Mario Tennis, Hyrule Warriors, Orbitals (#470 #587 #606 #607-perfil, eeeeef67, a0932214) | perfis de outros jogos | E (dados) | fora do caminho do OoT |
| docs (`bc0ed388`, `c730589c`, `46834e1d`, `a993f5aa`, `ff43e371`, `8db28462`, Fast Fusion `077a6a94` `190b2683` `4948d5c9` `7c174258` `bfa14085` `e0f75d06` `ffafe237`) | documentação / Fast Fusion | E | |

### Host único (0.3.53)
| `7ba48a05` | `libnxhost.so` + perfil por jogo | Fase 10 | como pedido |

## 7. VRS: o que a #607 é de fato

A #607 é uma PR de **18 commits de bring-up do Orbitals**. Só três são infraestrutura: `08cbcfd4` (`DM_VK_VRS`, `_RATE`, `_PASSES`, `_COARSE`), `ba5afa37` (`turnip_env`) e `68cc21c7` (`place_coalesce_pct`). Os outros são perfil do Orbitals e Unreal (`ue_set`, `DM_UE_DYNRES_MIN`), que não interessam ao OoT, e a parte Unreal é compartilhada com a #606. Na Fase 4 só esses três commits entram, por cherry-pick.

## 8. Pendências para as próximas fases

1. ~~Confirmar a RAM do RedMagic~~ Confirmado: **12 GB**. Os tetos de #524 (`low_ram_*`) valem por padrão no aparelho de referência, e a Fase 3 os mede nele.
2. Achar o commit da "trava em 18% no Prepare" dentro do squash 0.3.52.
3. Corrigir o changelog da 270 sobre o #430.
4. Remotes de Erick, nxnative, Hokkaido e Peanuts ainda não foram buscados. Ficam para as fases que precisam deles (4–9).
