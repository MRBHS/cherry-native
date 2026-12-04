# Notas da Frente A (branch `def-a`, a partir de `d5b6548edd` = 290)

APK de teste: `out/def-a/CherryNative-def-a.apk` (versão 1.0.12, versionCode 290, como o 290; o número de versão não foi alterado por esta frente).

Cada item traz: arquivos, testes rodados aqui, o teste que você faz no telefone e a linha de log que confirma.
Eu não tenho adb e não rodo jogos: tudo que depende do telefone está marcado **[telefone]**.

---

## A1. Crash do Thor (`join_alias`)

**Causa.** `join_alias` (`dm/gfx/vk_android/vka_mem.c`) mapeia de novo, com `MAP_FIXED`, um intervalo como leitura e escrita, mas a sombra de proteções (`vka_protshadow.h`) continuava dizendo "somente leitura" para esse intervalo. A proteção seguinte (`prot_apply`) confiava na sombra, pulava a chamada e deixava o mapa errado: o próximo acesso caía em SEGV.

**Offsets confirmados com `llvm-addr2line-18` no `.so` sem strip do 290 (`ref290/libnxhost_0400486024DEC000.so`):**
- `0x416acc` → `prot_readonly`, inline em `join_alias` (`vka_mem.c:1476`)
- `0x41edb8` → `place` (`vka_mem.c:705`)

**Correção.** `vka_mem.c`, em `join_alias`, logo após o `mmap` que deu certo: `ps_note(lo, n, PROT_READ | PROT_WRITE);`. A sombra passa a dizer o que o mapa realmente é.

**Teste.** `dm/host/tests/t_android_protshadow.c` simula o `join_alias` (runs somente leitura, novo mapa `MAP_FIXED` de um `tmpfile` compartilhado, `ps_set` leitura e escrita, os runs que não são leitura e escrita postos de volta) e compara a sombra com `/proc/self/maps`. **Passa com a correção e falha sem ela** (verificado revertendo a linha).

**[telefone]** Zelda no AYN Thor com Turnip, o mesmo trecho que travava. Não deve aparecer `Fatal signal 11` com `join_alias`/`place` no backtrace.

Commit `a3367cfcc9`.

---

## A2. Driver por jogo (diálogo)

**Arquivos.**
- `GameSettings.java`: só o bloco `// DEF-A: driver (begin)` … `(end)`. Entradas: Recomendado, Sistema, cada driver importado, e "Importar driver…". O diálogo fecha antes de agir.
- `dev/peanuts/ui/DriverActivity.java`: `openPlain(...)` e `importForGame(...)` (extra `import=true` abre o seletor de zip direto). O `installFile` que já existia seleciona o driver instalado para o jogo.
- `GpuDriver.java`: `install(...)` valida o `.so` do zip antes de aceitar: ELF64, little-endian, `ET_DYN`, `e_machine` 183 (AArch64). Se falhar, apaga a pasta e mostra `def_a_driver_bad_abi` com a ABI encontrada. O manifest e a presença do `.so` já eram checados por `DriverZip`.
- Strings novas só em `res/values/strings_def_a.xml` e `res/values-pt-rBR/strings_def_a.xml`.

**Prontidão usa o driver escolhido.** Já era assim: a verificação roda no ambiente de driver do jogo (log do Poco F5, linha L72 do relatório definitivo). Nada a mudar.

**Mali/PanVK.** O hook do libadrenotools troca qualquer biblioteca cujo nome contenha `"vulkan."` (`hook_impl.cpp:54`), então Mali também carrega o driver importado. Nada a mudar.

**[telefone]** Jogo › Driver › Importar driver… › escolher um zip de driver. Com um zip de 32 bits ou de outra arquitetura: mensagem de ABI e nada instalado. Com um zip válido: o jogo fica com esse driver.
Log: `[nxlaunch] driver: ... <nome do driver>` ao iniciar o jogo.

Commit `2bb338884a`.

---

## A3. Vulkan abaixo de 1.3

**Arquivos.**
- `dm/gfx/vk_android/vka_dev.c`: `vk13_exit(what, api)`. Nas duas recusas (versão da instância e `apiVersion` do dispositivo), o host escreve no registro de saída `state=host_exit`, `rc=78`, `why=vulkan X.Y below 1.3`, dorme 300 ms e sai com `_exit(78)`. Só age quando `NX_EXIT_RECORD` está definido (o launcher define).
- `GameActivity.java`, só a prontidão: quando a falha é `vk.api`, `vk.instance` ou `driver`, abre `vk13Dialog` sem "Tentar mesmo assim". Botões: **Escolher ou importar driver** (abre `DriverActivity` do jogo), **Verificar de novo** (refaz a verificação) e Voltar.

**O Peanuts também exige 1.3?** Sim: `vka_dev.c:137` e `:163` do Peanuts recusam abaixo de 1.3, como o Cherry.

**[telefone]** Num aparelho com driver de sistema 1.1/1.2, ou forçando um driver antigo: o aviso mostra os dois botões novos e não mostra "Tentar mesmo assim". O jogo não fica preso numa tela preta.
Logs: `[RED] vulkan 1.x below 1.3 ...` no host, e `[nxlaunch] [readiness] vulkan below 1.3 ...` no launcher.

Commit `2bb338884a`.

---

## A4. `tools.zip`, pastas de build e jobs antigos

### tools.zip
- `build.gradle`, só o bloco `nxPackTools`: inclui `dm/peanuts/**/*.py` (sem `tests/`). Um `doLast` roda `scripts/check_tools_zip.py`, que **falha o build** se faltar no zip um script citado por `PackService`/`Ondevice`/`ShaderUpgrade` ou importado por eles.
- `scripts/check_tools_zip.py` (novo): as raízes são os literais `"dm|scripts/....py"` do Java. Ele segue `import`, `from … import` e literais `.py` dentro dos scripts.
- Faltavam no Cherry, e vieram do Peanuts (MIT, cabeçalho mantido): `dm/gfx/tools/vk_android_upgrade.py` (`ShaderUpgrade.TOOL`), `ue_ondevice.py` e `ooz_split.py` (split de jogos Unreal).
- **Teste.** O build passa: `check_tools_zip: ok: 51 scripts, every one in tools.zip`. Num zip sem `dm/peanuts/`, falha e lista `shader_reuse.py` e `vk_android_upgrade.py` (rc=1).

Nenhum script exclusivo de Switch 1 foi adicionado, como pedido.

### Pastas de build
- `PeanutsPrefs.buildDir(Context, int console)` e `buildDir(String root, int console)` → `<raiz>/SWITCH1` ou `<raiz>/SWITCH2`. `console(titleId)` devolve 1 para `01…` e 2 para o resto.
- `buildGameDir(root, id)`: se `<raiz>/<TID>` já existe, continua sendo usado (o Zelda nunca muda de lugar). Senão, um build novo vai para `<raiz>/SWITCHn/<TID>/`.
- `roots()` inclui `SWITCH1/` e `SWITCH2/`, para a biblioteca achar `SWITCHn/<TID>/<nome>.nup`.
- `DumpCheck.workOf`: um dump em `SWITCHn/<TID>/` usa `<TID>-work` ao lado dele.

**Diferença do pedido, com motivo:** o pedido era `{pack, work}`. Usei `<TID>/<nome>.nup` + `<TID>/<TID>-work/android-pack`. O nome `-work` é o que `LibraryScanner.workDir()`/`findPack` (`dev/peanuts/ui/LibraryScanner.java:114,219`) e `LibraryWalk.java:34` procuram e pulam. Essas classes estão em `dev/peanuts/ui/**`, que a Frente A não pode editar. Com o nome `work`, a biblioteca entraria na pasta de extração como se fosse jogo, e não acharia o pack.

### Migração
- `EvolvedMigration.apply273`: o bug é que ele adotava o pai do pack, a pasta `<TID>-work`, como pasta de build. Agora usa `BuildRoots.root(packDir, id)`, que nunca devolve uma pasta `-work` nem o armazenamento do app.
- `run291` (uma vez, chamado de dentro de `run273`, porque `MainActivity` não é desta frente):
  - descarta pastas de build `-work` adotadas pelo 273;
  - **Zelda:** o pack fica onde está, lembrado em `chosenBuildDir`;
  - outros jogos: `<raiz>/<TID>` passa para `<raiz>/SWITCHn/<TID>` com um único `rename`, mas só se nenhum job estiver `running`. Os caminhos do `job.json` (escapados ou não) e da lista de jogos acompanham a mudança;
  - qualquer falha (rename recusado, `job.json` que não pôde ser regravado) desfaz tudo, e o jogo fica onde estava, lembrado.
- Teste: `dm/tools/tests/test_android_buildroots.py` com `BuildRootsJvmTest` (layout antigo, pack ao lado do dump, `SWITCH1`/`SWITCH2`, pack `-prepare-`, armazenamento do app, caminhos de JSON movidos). OK.

### Jobs antigos
- `Job.restartPlan()` e `Job.restart(plan)`, aplicados em `PackService.work()` antes de qualquer outra coisa:
  - job `done`: **nunca é tocado**. O pack do Zelda joga como está; **sem Prepare de novo**;
  - `dmsh_chain` diferente: recomeça do zero (todos os passos);
  - `failed` com `version_code` menor que o atual: recomeça do passo shaders.

Log no build do jogo: `[jobs] the job is from another shader chain (dmsh_chain): starting it from the first step` ou `[jobs] the job failed under an older app version: starting it again from the shaders step`.

**[telefone]**
1. Pokopia ou Mario Kart World, que paravam em `FileNotFoundError: …/shader_reuse.py`: Prepare passa do passo shaders.
2. Depois de instalar: o Zelda abre direto, sem Prepare. No logcat (tag `evolved`): `[migration291] 0400486024DEC000: stays in …`.
3. Outro jogo com pack em `<raiz>/<TID>`: `[migration291] <TID>: moved to …/SWITCH2/<TID>/…` e o jogo abre.

Commits `ac0a2437f8`, `de517c8817`.

---

## A5. Textura sparse: cauda de mip

`vka_tex.c`:
- `res_candidate`: com `base > 0` e `ntl - base <= 1` (sobra só a cauda de mip), não tenta imagem de residência. Antes, a tentativa gastava espaço de endereço sparse e era recusada com `no sparse residency … NVN tiled levels N from N`.
- Agora vai para a imagem densa limitada (`dense_floor`) e registra:
  `[RED] sparse texture serial … : K tiled level(s) from level B, no residency image for a mip tail; dense from level N`

**[telefone]** Mario Kart World: essa linha aparece, e a linha `no sparse residency … NVN tiled levels` para o mesmo serial não aparece mais. O Zelda não usa pools sparse.

Commit (A5).

---

## A6. BuildLogShare

- `BuildLogShare.java:278` (o `:276` do pedido, deslocado): o título do resumo é o nome do app (`loadLabel`, "Cherry Native"), não mais "Peanuts Native".
- `:168-176`: a busca do job segue o console do TID. Switch 1 procura em `<pasta>/SWITCH1/<TID>-work`, como `DumpCheck.workOf`.

**[telefone]** Compartilhar o log de build de um jogo Switch 1: o `summary.txt` começa com "Cherry Native build log of …" e lista o job.

Commit `6103035134`.

---

## A7. Perfis do Banana (`dm/games/04*`, sem o `0400486024DEC000`)

Regras seguidas:
- nos arquivos de engine alterados pelos dois, ganha o Cherry;
- `vka_perf.c`, `vka_present*`, `vka_dev.c`, `vka_mem.c`, `vka_exec.c` e `vka_worker.c` não recebem nada do Banana;
- arquivo só do Banana entra apenas com prova de que um perfil precisa dele.

| Jogo | Trazido | Deixado de fora (prova) |
|---|---|---|
| `0400D1D02399A000` The Duskbloods Network Test | O perfil inteiro (game.tsv, readiness `bring-up`, shader_map/facts/pairs, pso_*, online_http.tsv, bf_want, README) e `nxGames` | A pilha online do Banana: `dm/host/online/*` + `hle_online.c` (905 linhas), mbedTLS 4 e nghttp2 baixados no build (`android/host/OnlineDeps.cmake`, `scripts/fetch_online_deps.py`), ganchos em `hle_net.c`/`hle_fs.c`/`hle_time.c`/`hle_account.c`/`loader.c` (alterados pelos dois, ganha o Cherry) e `DM_ONLINE_*` em `GameActivity` (fora da prontidão). Sem essa pilha, as linhas `online_hosts`/`bcat_seed` do perfil não têm leitor: o teste de rede do jogo deve parar no login. Fica para uma frente própria (ver "Pendências"). |
| `040032B023CA4000` Orbitals | game.tsv do Banana (região de alias de 16 GB, recomendação de Turnip, `gpu_timestamps segment`, `ue_lod_scale 2`, `vrs_passes`, 3 `ue_set` fixos e 8 opções `DM_UE_*`), readiness `bring-up`, `nxGames`. Engine: `hle_uecvar.c` e `ue_cvar.py` (o Cherry nunca os alterou: o `git log` só mostra importações do Banana), os trechos `ue_lod_scale`/`ue_set` de `game.py`, 3 ticks fracos + 1 chamada em `hle_nvn.c` | `occlusion_stop` (está em `vka_exec.c`, que não recebe nada do Banana; linha comentada no perfil). `vrs_passes` reescrito com `;` (o `game.py` do Cherry só aceita `;`; o `vka_draw.c` aceita `,` e `;`). |
| `0400245021D2C000`, `040057C02159A000`, `040077201BE50000` | readiness.tsv (`bring-up`), `nxGames` (game.tsv já igual) | — |
| `04003F40232DE000` | readiness.tsv do Banana (`playable`, medido em 71 min) | — |
| `040074A01BF12000` Donkey Kong Bananza | patches.py (gate do lens, tipo 5, Vert+ abaixo de 16:9) e `dm/host/android/dkb_wide.c` (o Cherry nunca o alterou) | `vk_prewarm_compute.tsv` (sem leitor no Cherry). shader_map.tsv: as linhas `#varN` do Banana vêm da nova ordem do seu `shader_split.py`; com o split do Cherry, o mapa do Cherry é o que bate. |
| `04007EF01F8AE000` Fire Emblem Fortune's Weave | patches.py (correções v37/v38 da UI 4:3, checagens exatas de `L_Info`) | Variante `219` (21:9), `shape_table 219`, `genwide.py`, `wide.prog`: precisam do `shape_apply` largo do `loader.c` do Banana (443 linhas de diferença; alterado pelos dois, ganha o Cherry). Os `VARIANT_CUTS['219']` do patches.py ficam sem uso, porque nenhuma linha `variant 219` os pede. As linhas `nonuniform_texture_arrays` e `fg_*` do Cherry ficam. |
| `0400D4201C6EA000` | — | `recommend keep_gpu=on`: o `Recommend.java` do Cherry não tem essa configuração, e ele está fora dos arquivos desta frente. |
| `0400A3A01EE4C000` | — | Só comentários diferem: fica o do Cherry. |
| `0400380020056000`, `04008E001F098000` | — | shader_map: mesma razão do DKB (ordem do split do Banana). |
| Os demais `04*` | — | Iguais, ou só o README difere. As notas do Cherry ficam. |

### Guarda do Zelda (`libnxhost_0400486024DEC000.so` contra o do 290)
Comparação com `llvm-nm-18` entre `ref290/libnxhost_0400486024DEC000.so` (290, sem strip) e o `.so` do build def-a (`merged_native_libs`, sem strip).

Os arquivos de host alterados desde o 290 (`git diff --stat d5b6548edd -- dm/host dm/gfx android/host`) e o motivo de cada um:

| Arquivo | Item | Efeito no Zelda |
|---|---|---|
| `vka_mem.c` (+3) | A1 | É a correção do crash do Zelda: a única mudança de comportamento pretendida |
| `vka_dev.c` (+21) | A3, A8 | `vk13_exit`: só roda abaixo do Vulkan 1.3 (o Zelda nem abriria). `vka_floor_mode_set`: `ZELDA_OR_OPT` dá 0 no Zelda, como antes |
| `vka.h` (+4) | A8 | Macros `VKA_IS_ZELDA`/`ZELDA_OR_OPT`: no Zelda, o `strcmp` decide antes de qualquer leitura de `DM_OPT_*` |
| `vka_draw.c`, `vka_exec.c` (2), `vka_perf.c` (4), `vka_shader.c`, `vka_worker.c` | A8 | Os mesmos valores padrão no Zelda (ver A8) |
| `vka_tex.c` (+11) | A5 | Só texturas de pools sparse com `base > 0`. O Zelda não usa pools sparse |
| `hle_nvn.c` (+6) | A7 | Três ticks a mais por frame (`dm_ue_dynres/lod/set_tick`). No Zelda, cada um sai na primeira checagem: `DM_UE_DYNRES_MIN` não definido, `DM_GAME_UE_LOD_SCALE` 0.0, sem `DM_GAME_UE_SET`. O cabeçalho do Zelda ganhou só `#define DM_GAME_UE_LOD_SCALE 0.0f` (diff do `game_profile.h` gerado antes e depois) |
| `hle_uecvar.c` (+120) | A7 | O `dm_ue_cvar_tick` do Zelda (pool de texturas, `ue_texture_pool` 0) tem a mesma lógica; o resto é inerte, como acima |
| `dm.h` | A7 | `module_t.ue_cvar` de 8×32 para 16×48 (o loader usa `sizeof`). Com o `ue_cvar.py` novo (14 nomes), um jogo Unreal com mais de 8 cvars faria o loader parar; o teste `test_ue_cvar` pegou isso. O Zelda não tem linhas `UE_CVAR` |
| `dkb_wide.c` (+48/−) | A7 | Só é chamado pelos gates de observação do patches.py do Donkey Kong Bananza (build `v458752`). O Zelda não tem esses gates |

**Símbolos novos no `.so` do Zelda:**
- `vk13_exit` (A3);
- `dm_ue_dynres_tick`, `dm_ue_lod_tick`, `dm_ue_set_tick`, `float_tick` (A7, inertes);
- `camera`, `g_lenses` (`dkb_wide.c`, inertes);
- estáticos locais renumerados (`*.c_.NNN`, `*.once_.NNN`, `img_create.n.296` do log do A5);
- veneers `__CortexA53843419_*` do linker.

**Símbolos removidos:** só estáticos renumerados e veneers. Nenhuma função exportada (`Java_*`) mudou: `check_jni` OK.

Presets, pacing 30/60, ADPF, RAM saver, padrões e opções do Zelda: sem diferença de comportamento. Fidelity intacto.

---

## A8. Otimizações só do Zelda

Classificação, com prova (arquivo:linha no 290).

**Genéricas.** Viraram opções por jogo, desligadas por padrão. A condição é `ZELDA_OR_OPT("X")` = `zelda || DM_OPT_X=1` (`vka.h`). No Zelda a condição é decidida antes de ler a opção, então o Zelda não muda.

| Chave | Onde | O que faz |
|---|---|---|
| `DM_OPT_PUSH_DELTA` | `vka_draw.c:1914` | Push descriptors incrementais (só o que mudou) |
| `DM_OPT_OCCLUSION_OFF` | `vka_exec.c:258` | Relatório de oclusão sem query (sempre 1). No Zelda, a GPU caiu de 26,6 para 17,8 ms. |
| `DM_OPT_CHUNK_PASS0` | `vka_exec.c:1099` | Sem divisão de passes em pedaços de 200 |
| `DM_OPT_FLOOR_AUTO` | `vka_dev.c:1656` + `vka_perf.c:265` | Piso de clock da GPU no modo automático (piso com cap ≤ 30, governor no cap 60), e o span ADPF ligado a ele |
| `DM_OPT_BUSY_WAIT` | `vka_perf.c:474` | Espera ativa automática (modo 1). O modo 2, do Fidelity 30, é só do preset do Zelda. |
| `DM_OPT_GPUPROF_SPIKE` | `vka_perf.c:663` | Perfil de GPU nos picos (diagnóstico) |
| `DM_OPT_NAN_GUARD` | `vka_shader.c:527` | Guarda contra NaN (bloom/exposição). Exige reiniciar o jogo. |
| `DM_OPT_FIF2_AT30` | `vka_worker.c:63` | 2 frames em voo com cap de 30 |

**Específicas do Zelda.** Ficam como estão:
- `vka_dev.c:171`: presets `DM_VK_PRESET` (nomes de preset do Zelda);
- `vka_dev.c:268`: VRS do hot pass do OoT (formas de pass do Zelda);
- `vka_draw.c:3914`: retile do compute `9e6b` do OoT (chave de shader do Zelda);
- `vka_draw.c:3973`: `DM_VK_OOT_GSR2` (pass do Zelda);
- `vka_perf.c:291`: distância automática (`DM_OOT_DRAW_DISTANCE`, o patch de distância do próprio jogo);
- `hle_fpslock.c:731` e `hle_net.c:78`: só comentários.

Sem telas: a Frente B cria as configurações por jogo que definem `DM_OPT_*=1`. Até lá, as chaves podem ser ligadas pelo controle ao vivo (`env DM_OPT_X=1`) ou pelo ambiente do jogo.

### Plano de medição (para você)
Para cada chave, num jogo que não seja o Zelda (sugestão: Mario Kart World e Fire Emblem), no AYN Thor, com Turnip e com o driver do sistema:
1. Rodar 60 s no mesmo trecho com a chave desligada e com ela ligada (`env DM_OPT_X=1`). Anotar a média e o p10 de fps, o tempo de GPU (overlay ou `[perf]` do log) e a temperatura.
2. Manter ligada se o ganho for de pelo menos 3 % sem defeito visual. Em `OCCLUSION_OFF`, olhar se aparecem objetos que deviam estar escondidos. Em `NAN_GUARD`, procurar pontos brancos.
3. `FLOOR_AUTO` e `BUSY_WAIT`: medir também o consumo (Battery Historian ou `dumpsys batterystats`) em 10 min.

---

## Testes rodados aqui
- **Host (`dm/host/tests`, `t_android_*`, GAME=Zelda, WSL):**
  - 83 de 85 passam, incluindo o novo teste do A1 em `t_android_protshadow`.
  - `t_android_fileback` e `t_android_guestmap` falham **igualmente no 290** (worktree em `d5b6548edd`): dependem do kernel/sistema de arquivos (`punch hole`, nomes de mapas que o kernel do WSL não tem).
- **Python + JVM (`dm/tools/tests`):** rodei a suíte inteira no def-a e no 290 e comparei as falhas.
  - Falhas novas, todas corrigidas:
    - strings do def-a (o teste passou a ler `values/strings_*.xml`);
    - linha do Duskbloods na tabela de jogos;
    - `test_ue_cvar` (veio a versão do Banana, mais o `dm.h` acima);
    - `env_switches.tsv` (12 chaves novas, com significado);
    - binding de `ue_lod_scale` em `docs_patches.py` e o índice `game-patches.md` regenerado. Este último já falhava no 290 e agora passa.
  - Falhas que continuam iguais às do 290:
    - módulo `lz4` ausente no WSL (`test_fuzz_corpus`, `test_boot_nro`);
    - testes só de Mac/iOS (`test_nsp*`, `test_host_msl`, `test_il2cpp_sym`, `test_nso`);
    - `test_android_recommend` wiring;
    - links quebrados em notas de jogos Switch 1 (`test_docs` links).
  - Teste novo: `test_android_buildroots` OK.
- **Build:** `assembleRelease` OK. O `nxPackTools` imprime `check_tools_zip: ok: 51 scripts`.
- **check_jni:** OK (92 métodos nativos, 92 símbolos JNI, 45 bibliotecas).
- **APK:** `out/def-a/CherryNative-def-a.apk`, 159.760.600 bytes, SHA-256 `16A3D79900362FA969B209D7847A53871A4582DC8B2915BE0BE746F023621F54`.
- **Guarda do Zelda:** ver A7.

## Pendências (com motivo)
- A pilha online para The Duskbloods (ver A7).
- A variante 21:9 do Fire Emblem (`loader.c`, alterado pelos dois).
- `occlusion_stop` do Orbitals (`vka_exec.c`).
- `keep_gpu` como recomendação (`Recommend.java`).
