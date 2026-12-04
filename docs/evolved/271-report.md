# Evolved 271 — relatório da Fase 1 (correções da 270 e linha de base)

Data: 2026-11-25. Branch `evolved-271`, a partir de `evolved-270` @ `fc36f6cad4`. Aparelho de referência: RedMagic, Snapdragon 8 Elite, Adreno 830, 12 GB.

## APK

| | |
|---|---|
| Arquivo | `work/v0270/out/BananaNative-Evolved-0.2.23.15-271-arm64.apk` (fora do repositório) |
| Pacote / versão | `dev.nxnative.android.evolved`, versionCode **271**, versionName 0.2.23.15, só `arm64-v8a` |
| Tamanho | 87 153 222 bytes |
| SHA-256 | `05F5DD4A1D2A4AB2D97FDFFDA8BF2FE2CA27E27143B44C4F30676ED341717054` |
| Assinatura | `apksigner verify`: v2, signatário `fc50e41d5f86954fce2c2407d0d1668c6a52d37a463dc7644d3e37e6ba9d4f52` (Android Debug, a mesma chave da 270) |
| Alinhamento | `zipalign -c -P 16 4`: aprovado |

Identidade de shaders **inalterada**: nenhum arquivo da cadeia (`dmsh_*`, `vk_android_*.py`, `dmsh_abi*.h`) nem perfil (`shader_map.tsv` etc.) mudou. **Não precisa de Prepare de novo.**

## O que entrou

| Commit | Origem | O quê |
|---|---|---|
| 4 cherry-picks | `moceure/BananaNative#430`: `c857ef2c`, `ed4e96d3`, `47d146a5`, `715c7dbe` (autor original mantido) | timeouts de espera no relógio monotônico; o packer para quando o split não lê shader e conta os que faltam; caminho com vírgula em `shader_split.py`; o ícone do app com jogo rodando volta ao jogo. Os quatro estavam no changelog da 270 mas **não** no código (inventário §3) |
| `carry_take` | Evolved | ver abaixo |
| README do OoT | Evolved | política Evolved descrita como padrão atual; o padrão oficial (Performance + vegetação off) fica como registro, marcado "resolved for Evolved" |
| Linha de medição | Evolved | `[vk] pace route` + item "Measurement" do overlay |

### `carry_take` (aviso de ponteiro nulo no `memcpy`)

Causa: em `sub_commit` (`vka_exec.c`), `ops` é `NULL` quando o commit não postou nada (`g_npost == 0`). `carry_take` chamava `memcpy(all + m, ops, *n …)` atrás só de `if (*n)`. Com a função inlinada, o GCC viu `ops == NULL` como argumento e avisou (`-Wnonnull`). Também havia um bug real, sem relação com o aviso: o `malloc` de `all` não era checado, e uma falha escrevia através de `NULL`.

Correção: só copia de uma fonte não nula (`n > 0 && ops`). Num `malloc` que falha, descarta os relatórios que seriam juntados (como já fazia o caminho de overflow), libera os batches de timestamp e devolve `NULL, n=0`. Os sanitizadores continuam (`-fsanitize=address,undefined`). A fixture `test_timestamps270.py` ganhou casos de commit sinalizado sem ops, carry só de ops carregadas e OOM na junção.

### Linha de medição (o que você pediu para o overlay e o `[vk] pace`)

- Log, a cada `DM_VK_PACE_LOG` ms (padrão 5000), logo depois das duas linhas `pace` existentes:
  `[vk] pace route up to frame F: mesh compute; driver Qualcomm Technologies Inc. Adreno Vulkan Driver 0x80320040; hold 2 vsyncs; GPU p50/p95 18.2/22.0 ms (300 frames); thermal 1`
  - `mesh`: `native` (VK_EXT_mesh_shader), `compute` (vka_memu) ou `off`, conforme o efetivo em `vka_dev.c`;
  - `driver`: nome e versão reportados (`(custom)` com `DM_VK_DRIVER`);
  - `hold`: hold atual do frame step em vsyncs de 60 Hz (`0` = ainda não decidido);
  - `GPU p50/p95`: tempo ocupado de GPU por quadro na janela do pace (a linha existente continua com p50/p90);
  - `thermal`: `AThermal_getCurrentThermalStatus` (0 nenhum … 4 crítico; −1 indisponível). Headroom, CPU e GPU MHz continuam na linha `pace` de cima.
- Overlay: novo item **"Measurement: mesh route, driver, frame hold, GPU p50/p95, thermal"** (Configurações do overlay), **desligado por padrão**. Mostra `Mesh compute` / `Qualcomm 0x80320040` / `Hold 2` / `GPU 18.2/22.0 ms` / `Therm 1`. O GPU p50/p95 vem da última janela do pace, então mostra `none` nos primeiros 5 s ou com `DM_VK_PACE_LOG=0`.
- Plumbing: `nxhost_measure_status` (`vka_perf.c`, exportado), `Native.measureStatus` (`nxlaunch.c`), `MeasureText` (formatação, sem Android), `nvn_fstep_hold_now` (`hle_nvn.c`).

## Os três skips da suíte de lista de jogos — justificativa

`dm/tools/tests/test_android_gamelist.py` (6 testes, 3 pulados):

| Teste | Precisa de | Por que fica pulado |
|---|---|---|
| `GameListJvm.test_real_dkb_folder` | `NX_TEST_DKB_DIR`, um dump real em pasta do Donkey Kong Bananza | regra 6: nada de jogos no repositório nem nos testes |
| `GameListJvm.test_real_dkb_nup` | `NX_TEST_DKB_NUP`, um `.nup` real | idem |
| `ProfileRows.test_mkw_dump` | `NX_TEST_MKW_ROMFS`, a RomFS real do Mario Kart World | idem |

A lógica que eles exercitam já está coberta com dados sintéticos por `test_layouts` (layouts de dump) e `test_list_and_build_check` (lista e checagem de build), que passam. Os três são testes de integração opcionais para quem tem o próprio dump. Ficam como estão, sem conserto, porque consertar significaria embutir dados de jogo.

## Testes — o que rodou e o que não

| Nível | Resultado |
|---|---|
| Compila | APK completo: Gradle `apk` com os 10 hosts e 10 launchers recompilados pelo CMake; os símbolos novos conferidos dentro de `libnxhost_*.so` |
| Fixture sintética | `test_timestamps270.py` passa com ASan/UBSan e **sem o aviso** `-Wnonnull` |
| Unidade (Python) | `test_android_gamelist` (3 ok, 3 skip justificados), `test_docs`, `test_split_path_list`, `test_android_exitnotice`: passam |
| Unidade (JVM) | `Evolved270Test`, **`Evolved271Test`** (novo: linhas do overlay), `PipelineCatalogTest` (216), `EvolvedImportJvmTest` (18): passam |
| Falha pré-existente | `test_android_saves` (3 casos): falha **igual** num checkout limpo da 270 neste ambiente (WSL1, kernel 4.4: `flock` e `rename` entre processos). Não é regressão; precisa de Linux real |
| Não rodou | `make -C dm/host/tests` e `dm/gfx/tests` em C (`t_fstep`, `t_pollwait`): o WSL daqui não tem `clang`. Ficam para a Fase 2, onde `t_fstep` 117/117 é exigido. `test_pack_android_shader_work.py` não existe na 270: veio de outro commit da #430 (`5e0a3c4f`), que não foi portado nesta fase |
| Medido no aparelho | **nada ainda** — é a próxima etapa, com você |

## Roteiro de medição da linha de base (RedMagic)

Instale o APK 271 por cima da 270. As preferências e o pack ficam, e não precisa de Prepare. Mantenha a configuração **Fidelidade** atual: Balanced, vegetação on, cap 30, Mesh Auto, driver do sistema.

1. Em Configurações › Overlay, ligue **Measurement**, que vem desligado.
2. Deixe o aparelho esfriar abaixo de 40 °C, ou anote a temperatura de partida.
3. Em cada lugar, fique **60 s parado** e depois faça **60 s do percurso**:
   - **Casa do Link**: do centro até a porta;
   - **Kokiri Forest**: da casa do Link até a loja, ida e volta;
   - **Castle Town**: praça central, de dia;
   - **Hyrule Field**: da saída da cidade correndo para o sul;
   - **Caverna de Death Mountain**: entrada até a primeira câmara.
4. Colete do log (`android/tools/nxctl.sh` ou o log do app):
   - `[vk] pace up to frame` (fps, GPU p50/p90, clocks);
   - `[vk] pace route up to frame` (mesh, driver, hold, **GPU p50/p95**, thermal);
   - `[vk] pace cost` (onde vai o tempo de gravação);
   - qualquer linha `[RED]`.
5. Por lugar, anote a mediana e o p95 do frametime (o overlay mostra o `ms`) e o p50/p95 de GPU da linha `pace route`.
6. Uma rodada extra opcional em Kokiri com o Turnip (`DM_VK_DRIVER`), como pede o `AGENTS.md`, para ter a referência de driver.

Com esses números eu fecho a linha de base e começo a Fase 2 (#612, #548, #604, #549).
