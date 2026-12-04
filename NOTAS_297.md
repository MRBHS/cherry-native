# 297 — Switch 1 (Peanuts 0.1.11) e Zelda

Branch `s1-297` sobre `296@39dbb52`, versionCode 297. Verificado aqui: `assembleRelease` (com `zeldaEnvCheck`, `settingsSplitTest`, `stringsPtTest`, `uiStringsCheck`, `peanutsJvmTest` 64/64), `check_jni` (102 métodos nativos, 0 faltando), `readelf -d` nas libs `_s1`. Nada foi rodado em aparelho.

## Itens

- **S1. Host do Peanuts 0.1.11 como `_s1`.** A árvore do Peanuts 0.1.11-1 foi copiada para `s1/`, só com os 153 jogos do catálogo. O host é compilado como projeto CMake separado (`android/s1host/CMakeLists.txt`, tarefa `nxS1Host` em `android/app/s1.gradle`).
  - Libs renomeadas: `libnxhost_s1.so`, `libnxlaunch_s1.so`, `libnximport_s1.so`, `libdmsh_xlate_s1.so`.
  - `readelf -d` no APK: o `SONAME` é `_s1`, e `libnxlaunch_s1` tem `NEEDED libnxhost_s1.so`. As demais dependências são só bibliotecas do sistema.
  - Compartilhadas por terem fontes idênticas (diff = 0): `libnxadreno`, `libhook_impl`, `libmain_hook`, `libzbicdec`, `libcra`, `libSPIRV-Tools-shared`.
  - Libs que só o Peanuts tem: `libdmsh_spvn`, `libdmsh_rwspin`, `libunoodle`, `nxpack_worker`, `_nxaes`, `_nxyaz0`, e `lz4.frame` (decodificador Python puro em `tools/lz4frame.py`). São geradas por `work/v0270/s1stage.py`.
  - Um título `0400…` nunca carrega nada `_s1`: `Native.load` só carrega `_s1` para `01…` presente no catálogo S1.
- **S2. Roteamento.** `Native.load`: título `0100…` do catálogo carrega `nxhost_s1` e `nxlaunch_s1`, sem passar por `Profile.missing`. `GameActivity` acrescenta `GenericProfile.envLines`.
  - `Profile.all()` junta as linhas S1 (`S1Config.NX_PROFILES`, gerado por `nxS1Config`) e marca `Profile.s1`.
  - `Switch1Soon` aparece só para `0100…` fora do catálogo.
  - `Chains.java` decide, por título, qual versão de chain/ABI/rewriter/xlate se aplica (S1 ou S2) em Pack, PackCheck, GameSettings, MainActivity, PackUi, PackFind, GameSheet e LayerWatch.
- **S3. `tools.zip`.** Os 153 perfis e os scripts S1 entram em `tools.zip`, sob `s1/`, só pelo kit embutido.
  - `check_tools_zip.py` ganhou uma segunda passada sobre `s1/` (`S1_STEPS`); no log: "Switch 1: 63 scripts under s1/".
  - Perfis de runtime (`.profile.bin`/`.seed`/`.programs`) via `nxS1Profiles`.
- **S4. Maxwell × sm86.** Jobs S1 rodam o `dmsh_build`/`pack_android` de `s1/` (Maxwell) por meio de `scripts/pack_run.py` e `PackNative.repo()`. O `sm86` do Cherry continua ligado ao conteúdo NVN2 (`0400…`). `dmsh_build.py` não foi tocado, então `DMSH_CHAIN` fica igual.
- **S5. Build S1 pelo botão Build.** `PackService` chama `Chains.use(titleId)` ao ler o job e no `work()`. Com isso, as ferramentas vêm de `repo/s1`, o xlate é `libdmsh_xlate_s1.so` e `DM_NXIMPORT_LIB=libnximport_s1.so`. O pack vai para `SWITCH1/<TID>/` (Folders) e o Play abre o host S1.
- **S6. `check_jni`: OK, 0 faltando.** Os natives do `Bridge` vêm do `nxhost_s1` e os do importador do `nximport_s1`. `Native.pinThreads(boolean)` é declarado para o host S1.
- **S7. Menu rápido.**
  - Jogo `0100…`: grupos de opções do Peanuts (`Profile.optionGroups`, um rádio por grupo com "Padrão" primeiro; `SidePanel.optionGroupRows`, `Prefs.gameOptionGroup`). Os membros de grupo saem da lista de checkboxes.
  - `fpsVariant`: nota no menu. Na partida (`GameActivity`), `DM_PATCH_VARIANT` e `DM_PRESENT_INTERVAL=display`, com a RomFS da variante à frente do `DM_ROMFS_OVERLAY`. Se a variante estiver incompleta, o jogo inicia em Game owned e uma linha `[nxlaunch]` explica.
  - Os grupos e a variante aparecem só para `.s1`. Jogos `0400…` continuam com o menu S2.
  - Bug 296 corrigido: "Limite de FPS" mostrava dois "60 fps", porque `GAME_OWNED` também virava "60 fps", e nenhum ficava marcado. Agora a linha se chama "Game owned", 120/90 aparecem como salvos (`Prefs.paceMenuValue`) e exatamente uma linha fica marcada.
- **Z1. Sessão ADPF no Zelda.** `DM_VK_THREAD_ADPF` passa a ter padrão 0 no Zelda (`vka_perf.c` `tadpf_policy`, `vka_dev.c` na linha "285 config").
  - A sessão `graphics-pipeline` é fechada (`g_pipe_off`) quando o total reportado fica abaixo do tempo de GPU ou do frame registrado, ou seja, quando não cobre o frame inteiro.
  - O erro 16 (10 Pro) segue o caminho de antes.
- **Z2. Piso de GPU.** `vka_floor_mode_set` lia o padrão do `VKA_ENV` já em cache, calculado antes de `V.perf_hint` existir, e por isso dava 0 no Perf60. Agora o padrão é lido com sentinela `-1` e decidido a cada chamada: no Perf60 com a extensão, o piso é 100%. `span_pct` segue o mesmo modo.
- **Z3.** `zelda_env_ref.tsv` ganhou as linhas `@engine` dessas regras, e `zeldaEnvCheck` passa no build.

## Não feito / não verificado

- Nada disso foi testado em aparelho: o host S1, o build S1 no aparelho, o menu e o Zelda (sem adb, por regra).
- `PackCheck.codeNow` não julga packs S1 (retorna "desconhecido"), porque a chave do rewriter S1 vive em `s1/` no `tools.zip`.
- Linhas do menu exclusivas do S2 (Zelda, otimizações experimentais) não foram auditadas uma a uma para jogos S1, além dos grupos e da variante.

## Roteiro de teste (~15 min)

1. Instale o APK por cima do 296. Abra o app; os jogos S2 (Zelda) devem aparecer como antes.
2. **Zelda, Perf60** (12 Pro): jogue 1 min. No log, procure "GPU clock floor: 100 %" (≠ 0) e "DM_VK_THREAD_ADPF=0 (preset)". Se aparecer "graphics-pipeline session closed", a sessão foi fechada pelo motivo certo.
3. **Zelda no 10 Pro**: deve se comportar igual ao 296 (erro 16 → sem sessão).
4. **Jogo S1 do catálogo** (`0100…`, ex. um com dump/NSP seu): a página do jogo não pode mostrar "Switch 1 em breve". Toque em **Build**. A notificação do PackService deve correr até o fim, e o pack deve aparecer em `SWITCH1/<TID>/`.
5. Toque em **Play**: o jogo abre. No log, `nxhost_s1` deve ser carregado, sem nenhuma linha `Profile.missing`.
6. **Menu rápido no S1**: "Limite de FPS" mostra uma linha marcada. Troque para 30 e confirme que a marca muda. Se o jogo tiver grupos de opções, cada grupo aparece como rádio com "Padrão". Num jogo com variante de FPS (ex. Animal Crossing), a nota de 60 fps aparece.
7. **Menu rápido no Zelda**: nenhum grupo S1 e nenhuma nota de variante. "Limite de FPS" com exatamente uma linha marcada.
8. Um título `0100…` fora do catálogo deve mostrar "Switch 1 em breve".
