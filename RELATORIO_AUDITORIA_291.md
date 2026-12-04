# Auditoria 291 — Cherry Native (somente leitura)

Base: `evolved-290` @ `d5b6548edd`, APK `out/290/CherryNative-1.0.12-290.apk`.
Comparados com:
- Banana Native oficial `banana-native-v0.3.54.apk`;
- Peanuts Native `PeanutsNative-0.1.10.apk`;
- Banana Native Evolved `BananaNative-Evolved-0.2.23.15-271-arm64.apk`;
- o dump do Pokopia em `Downloads/MKW/PPP ROM`.

**Legenda:**
- **[F]** fato verificado, com arquivo:linha, símbolo ou listagem do APK.
- **[H]** hipótese, seguida do que falta para confirmar.

**Material que não estava disponível:**
- os zips de log `pokopia`, `world`, `peanutsa` e `banana`, com os prints. Em `Downloads/MKW` há apenas logs soltos de outro jogo (`shaders.log`, `split(1).log`, `rewrite(1).log`);
- o código-fonte do Peanuts 0.1.10 (GitHub). Não foi baixado; a comparação usa o APK.

O que depende desse material está marcado **[H]**.

---

## 1. Resumo (uma página)

| Jogo | O que impede hoje | Prova |
|---|---|---|
| Todos os Switch 2 menos o Zelda, em instalações migradas da 272 | O pack novo vai para `…/0400486024DEC000-work/<TID>/pack`. A pasta de build padrão herdou a pasta de trabalho do Zelda | [F] `EvolvedMigration.java:89-93` + `PeanutsPrefs.java:107-115` (§2) |
| Pokopia | O Prepare chama `dm/peanuts/reuse/shader_reuse.py`, que não está no `tools.zip` | [F] `PackService.java:898`; listagem do `tools.zip` (§3) |
| Mario Kart World | SIGSEGV dentro do driver em `vkQueueBindSparse` (caminho de residência esparsa) | [F] o código em `vka_sparse.c:274`; [H] a causa exata, porque falta o log |
| Mario Kart World (capa) | O dump em pasta não tem NACP nem ícone, então só sobra a busca online | [H] §6.3 |
| Switch 1 (153 jogos do Peanuts) | Não há host genérico, perfis Switch 1, `libunoodle` nem os scripts do Peanuts. `Profile.missing` recusa o título | [F] §6.2 |
| Páginas de configuração vazias ou duplicadas | As linhas são encaixadas nas páginas pelo título em **inglês**. No pt-BR o título vem traduzido e não casa | [F] `SettingsSections.java:155`, `SettingsPage.java:93` (§5) |

**Ordem recomendada:**
1. Pasta de build por jogo, com migração.
2. `tools.zip` completo e invalidação de jobs antigos.
3. Páginas de configuração (encaixe por chave, não pelo título traduzido).
4. Proteção do caminho esparso do MKW.
5. Capas.
6. Separar as configurações por console.
7. Switch 1 (host genérico).

---

## 2. Ponto 1 — Zelda fixo no código

### 2.1 Origem do `…/0400486024DEC000-work/<outro TID>` — [F]

1. A 272 punha o pack em `<pasta do dump>/<TID>-work/android-pack` (`Pack.java:373`, `Edition.java:69`).
2. Na migração para a interface Peanuts, `EvolvedMigration.apply273` (`EvolvedMigration.java:84-95`) faz `packs = new File(g.packDir).getParentFile()` (linha 89). Para o Zelda isso dá `…/0400486024DEC000-work`, que é gravado como **primeira pasta de build** (`buildDirs`, linha 93 → `PeanutsPrefs.java:68-70`, chave `build_dir`).
3. Desde então, todo pack novo vai para `buildPackDir` = `<build_dir>/<TID>/pack` (`PeanutsPrefs.java:107-115`), e o `AppStorage.pack` o usa quando o pack ainda não existe no armazenamento do app (`AppStorage.java:39-47`).
4. Resultado: `…/0400486024DEC000-work/0400C3F00006E000/pack`, exatamente o caminho do log do MKW.

Isso não é uma constante no código: é uma preferência gravada uma única vez pela migração 273. Ela tratou a pasta de trabalho do Zelda como raiz de builds.

### 2.2 Outros pontos "só Zelda" (Title ID fixo) — [F]

Todos passam por comparação explícita com `0400486024DEC000`, ou seja, já são por jogo. Devem **continuar só Zelda**:

| Arquivo:linha | O que faz | Decisão |
|---|---|---|
| `vka_dev.c:157` | presets fid30/perf60/low30 e busy-wait no OoT | fica (só Zelda) |
| `vka_dev.c:254` | VRS de passes quentes | fica |
| `vka_dev.c:1642` | `DM_VK_GPU_FLOOR_MODE` padrão 0 no OoT, 1 nos outros | fica |
| `vka_draw.c:1914`, `:3914`, `:3973` | push delta, CS retile, GSR2 | ficam |
| `vka_exec.c:258`, `:1099` | consulta de oclusão, chunk pass | ficam |
| `vka_perf.c:265`, `:291`, `:474`, `:663`, `:828` | ADPF span, distância automática, busy-wait, spike | ficam |
| `vka_shader.c:527` | NaN guard | fica |
| `vka_worker.c:63` | 2 workers a 30 FPS | fica |
| `Prefs.java:343` `zelda()` | presets do Zelda na interface | fica |
| `GameSettings.java:467`, `:786` | página do Zelda; Turnip lento | ficam |
| `GameActivity.java:1233` | início do Zelda | fica |
| `ExperimentalOpts.java:18` | opções experimentais do OoT | fica |
| `Ondevice.java:1054` | o Zelda nunca faz "Prepare sem shaders" | fica |
| `EvolvedMigration.java:12`, `:55` | migra presets antigos do Zelda e do MKW | fica, mas a linha 89 precisa de correção (§2.3) |

Não foi achado nenhum outro caminho ou nome do Zelda fixo em Java, C, `scripts/`, `dm/tools` ou nos assets. A busca cobriu 95 ocorrências em 61 arquivos; o restante são testes, documentação e o perfil `dm/games/0400486024DEC000`.

### 2.3 Correção e layout novo — proposta

- **Layout:** `<raiz>/SWITCH2/<TID>/{pack,work}` e `<raiz>/SWITCH1/<TID>/{pack,work}`. Hoje o Switch 1 já usa `SWITCH1/<TID>-work` (`DumpCheck.java:54`).
- **Correção da origem:** em `apply273`, nunca adotar como pasta de build uma pasta cujo nome casa com `[0-9A-F]{16}-work`; usar a pasta-mãe dela.
- **Migração sem refazer o Prepare do Zelda:**
  1. Uma migração `migration291`: se `build_dir` termina em `<TID>-work`, a raiz passa a ser a pasta-mãe.
  2. O pack do Zelda continua onde está: o `AppStorage.pack` e o `Pack.java:373` já acham `<TID>-work/android-pack`. Basta gravar `chosenBuildDir(Zelda)` apontando para ele (`PeanutsPrefs.java:76-80`).
  3. Os packs de outros jogos criados dentro da pasta do Zelda (`…-work/<TID>/pack`) são movidos com `rename` (mesmo volume, instantâneo) para `<raiz>/SWITCH2/<TID>/pack`. Se o `rename` falhar, ficam onde estão e são lembrados por `chosenBuildDir`.
- **Teste no celular:** abrir o app e conferir no log a linha da migração (por exemplo `[m] migration291: build root …`). O Zelda abre sem Prepare, e o Prepare do MKW grava em `SWITCH2/0400C3F00006E000/pack`.

---

## 3. Ponto 2 — Arquivos faltando no `tools.zip`

### 3.1 Como o zip é montado — [F]

`android/app/build.gradle:462-477` (tarefa `nxPackTools`) inclui:
- `scripts/*.py`, `dm/tools/*.py`, `dm/games/*.py`, `dm/gfx/nvn/*.h`, `dm/tools/rewriter_equiv/*`;
- `dm/games/<nxGames>/**` e `dm/games/*/patches.py`;
- `dm/gfx/tools/*.{py,lock,metal,tsv}`, o tradutor e o Ryujinx.

**Não inclui `dm/peanuts/**`.**

### 3.2 Referência versus conteúdo real — [F]

Fontes: listagens com `unzip -Z1` dos quatro APKs, mais as chamadas encontradas no Java.

| Chamado por | Caminho esperado | Existe no fonte? | No `tools.zip` do Cherry 290? | Peanuts 0.1.10 | Banana 0.3.54 |
|---|---|---|---|---|---|
| `PackService.java:898` (passo de shaders, não simulado) | `dm/peanuts/reuse/shader_reuse.py` | sim | **não** | sim | não (não chama) |
| `shader_reuse.py` / `rewrite_reuse.py:160`, `split_reuse.py:48` | `dm/peanuts/reuse/{rewrite,split}_reuse.py` | sim | **não** | sim | não |
| `PackService.java:693` (MSG_UPGRADE) | `dm/gfx/tools/vk_android_upgrade.py` | **não** | não | sim | não |
| `PackService.java:1015-1018` (DM_UE_DECODE, Unreal) | `dm/gfx/tools/ue_ondevice.py` (+ `ooz_split.py`) | não | não | sim | não |
| `pack_app` (import em script do zip) | `dm/mac/pack_app.py` | — | não | — | — (só no Mac) |
| geração de perfil Switch 1 (`GenericProfile`) | `dm/peanuts/profile/gen_runtime_profile.py` | não | não | sim | não |
| leitura de RomFS de NSP | `dm/peanuts/nsp_romfs.py` | não | não | sim | não |

**Totais:**
- Cherry: 935 entradas e 12 perfis com `game.tsv`.
- Banana 0.3.54: 931 entradas; é um subconjunto do Cherry (nada falta em relação a ele).
- Peanuts 0.1.10: 1032 entradas e **153 perfis Switch 1**.
- Das entradas do Peanuts fora de `dm/games` que o Cherry não tem, **44 também não existem no fonte do Cherry** e só 3 existem (`dm/peanuts/reuse/*`).
- 13 `patches.py` Switch 1 do Peanuts não existem no fonte.

### 3.3 Correção — proposta

1. Em `nxPackTools`, acrescentar `include 'dm/peanuts/**/*.py'`.
2. Um passo de verificação no build, que falha se algum `.py` citado no Java não estiver no zip. É um script de Gradle (`Exec`) sobre a lista acima; não é teste novo de app.
3. Os arquivos que nem existem no fonte só entram junto com a etapa Switch 1 (§6.2), copiados do Peanuts 0.1.10 com a licença (§6.5): `vk_android_upgrade.py`, `ue_ondevice.py`, `ooz_split.py`, `gen_runtime_profile.py`, `nsp_romfs.py`, os `patches.py`.
4. **Invalidar jobs antigos:**
   - **Fato:** `PackService.java:195-199` já usa `j.apkChanged()` para a checagem de reuso.
   - **Proposta:** na abertura de um job com `state != done` e `versionCode` gravado menor que o atual, apagar `work/` (`Job.fileOf`) e recomeçar. O pack pronto não é tocado.
   - **Teste:** o Prepare do Pokopia recomeça do zero e o log não mostra `FileNotFoundError`.

---

## 4. Ponto 3 — Texturas esparsas (Mario Kart World)

### 4.1 Caminho do Cherry — [F]

1. **Capacidade do dispositivo:** `vka_dev.c:187-195` exige `sparseBinding`, `sparseResidencyImage2D`, `residencyStandard2DBlockShape`, `residencyNonResidentStrict` e uma fila com `SPARSE_BINDING`. Isso liga `V.sparse_res`. `vks_on()` (`vka_sparse.c:48`) também respeita `DM_VK_SPARSE_RES=0`.
2. **Quem vira imagem esparsa:** `vka_tex.c:485-492`. Precisa ser 2D ou 2D-array amostrada, com 1 amostra, níveis tiled do NVN e tamanho a partir de `DM_VK_SPARSE_RES_MB` (32).
3. **Criação:** `vka_tex.c:589-606` consulta o formato com `SPARSE_BINDING|SPARSE_RESIDENCY` e cai para imagem densa se não houver propriedades esparsas. `vka_tex.c:622-637` cria a imagem, reserva espaço virtual (`vks_va_take`, `vka_sparse.c:51-54`, limite `sparseAddressSpaceSize`) e chama `vks_new`.
4. **Tamanho do tile:** `vks_new` (`vka_sparse.c:130-144`) compara o `imageGranularity` do driver com o tile do NVN (`nvn_tex_sparse_tiles`). Se não bate, registra `[RED] sparse image: the driver's tile (WxH…) is not NVN's …: dense images instead` e devolve NULL. Em `vka_tex.c:630-632` a imagem é então destruída e o chamador refaz densa.
5. **Memória:** blocos de 64 MiB com slots de 64 KiB (`vka_sparse.c:20-21`, `75-93`), sem alias.
6. **Bind:** em fila; vai ao driver por `vkQueueBindSparse` em `vka_sparse.c:274`, antes da próxima submissão, com timeline própria (`vka_sparse.c:10-13`).
7. **Fallback denso:** `vka_tex.c:496-527` limita a imagem densa a `DM_VK_SPARSE_DENSE_MB` (128 MiB), começando no nível mais fino que cabe.

### 4.2 Banana oficial — [F] parcial

As strings de esparso do `libnxhost_0400C3F00006E000.so` do Banana 0.3.54 e do Cherry 290 são **idênticas**: as mesmas chaves `DM_VK_SPARSE_RES`, `_RES_MB`, `_DENSE_MB` e `_LEVELS`, a mesma mensagem "is not NVN's" e a mesma chamada `vkQueueBindSparse`. O Cherry só tem uma string a mais, `sparse tiles`. Portanto, o Banana trata o descompasso de tile do mesmo jeito: cai para imagem densa.

**[H]** Se o Banana roda o MKW nesse mesmo driver: não dá para afirmar sem o zip `banana`. Para confirmar, comparar no log do Banana:
- as linhas `sparse: binding … standard 2D block shape …` (`vka_dev.c:188`) e `GPU driver …`;
- se aparece `sparse residency image: serial …` (`vka_tex.c:635`).

### 4.3 Hipótese do crash — [H]

O aviso de descompasso (driver 16384×16384 contra NVN 512×512) prova que **essa** imagem caiu para densa. O SIGSEGV em `vkQueueBindSparse` então vem de **outro** bind:
- (a) uma imagem de outro formato cujo tile bateu, com bind opaco da mip tail (`vks_new`, depois da linha 155) que o driver não suporta de fato;
- (b) a textura escrita pela GPU (`sparse_gpu`, `vka_tex.c:1356-1363`).

Falta o log para separar os dois: a última linha `sparse residency image: … format …` antes do crash, e se é `sparse GPU-written texture`.

### 4.4 Correção proposta

1. Se o driver reporta qualquer `imageGranularity` diferente do bloco padrão (ou uma flag `NONSTANDARD`) para algum formato, desligar a residência esparsa **para a execução inteira**, e não só para aquela imagem. Fica com `[RED]` no log, e `DM_VK_SPARSE_RES=1` força o modo atual. Um driver que mente sobre `residencyStandard2DBlockShape` não é confiável para os outros formatos.
2. Com isso, toda textura esparsa usa o fallback denso já existente (`dense_floor`, `DM_VK_SPARSE_DENSE_MB`).
3. **Custo de memória (8192²×68, ASTC 8×8, 16 B por bloco):**

   | Nível | Por camada | ×68 camadas |
   |---|---|---|
   | 0 | 1024×1024 blocos = 16 MiB | 1088 MiB |
   | 1 | 4 MiB | 272 MiB |
   | 2 | 1 MiB | 68 MiB |
   | 2 em diante | ≈1,33 MiB | **≈91 MiB** |

   Com o teto de 128 MiB, a imagem densa começa no nível 2: **≈91 MiB por array**, contra 1,45 GB da imagem inteira (`vka_sparse.c:3-4`). O array BC6H de 6 GB cai no nível em que cabe em 128 MiB.
   - **Low End / RAM saver [H]:** sugerir `DM_VK_SPARSE_DENSE_MB=64` no Low End. A textura fica mais borrada de perto, sem crash.
4. **Teste:** MKW, 20 s na primeira pista. No log: `sparse: … off for this run` e `dense from level 2`, sem SIGSEGV.

---

## 5. Ponto 4 — Interface: Cherry 290 contra Peanuts 0.1.10

### 5.1 Como as páginas são montadas — [F]

- **Passo 1:** a página longa original é construída e depois recortada em linhas (`SettingsPage.java:309-314`, `Item(view, title, heading)`).
- **Passo 2:** cada linha vai para a seção e o grupo cujo **título em inglês** é igual ao texto da linha (`SettingsSections.place`, `SettingsSections.java:155`, chamado em `SettingsPage.java:93`).
- **Passo 3:** linhas desconhecidas vão para "More", na seção do cabeçalho (`SettingsSections.java:156`, `161-162`); um cabeçalho desconhecido cai em **App**.
- As seções e linhas esperadas estão em `SettingsSections.java:54-86`.

### 5.2 Causa das linhas que faltam ou se duplicam — [F]

- **Páginas vazias no pt-BR.** Os títulos usam `Tx.s(R.string.…)`. Exemplos: `common_gpu_driver` vira "Driver da GPU" (`values-pt-rBR/strings.xml:58`), `common_frame_rate_cap` vira "Limite de FPS" (`:55`), `common_resolution` vira "Resolução" (`:72`). Nenhum casa com "GPU driver", "Frame rate cap" ou "Resolution" em `SettingsSections.java:64-67`. As linhas caem em "More" da seção do cabeçalho. O cabeçalho também vem traduzido, então `ofHeading` devolve **App** (`:161-162`), e Library, Controls, Screens, Help e Developer ficam vazias.
  - Isso **continua na 290**: o revert dos `jx_` só tirou os literais convertidos. Os `R.string` antigos seguem traduzidos no `values-pt-rBR` da 289.
  - Na 289, os `jx_` agravaram o problema: eles traduziam também os literais em inglês que ainda casavam.
- **"Resolution" e "Upscaler" duplicados.** Há duas linhas de cada:
  - "Resolution": `GameSettings.java:389` (preset) e `:397` (janela);
  - "Upscaler": `GameSettings.java:417` e `GameDisplay.java:383`.
  - Na tabela, todas têm o ícone `search` (`SettingsSections.java:65`).
- **Users ausente:** removido de propósito na 273 (`SettingsSections.java:77`, comentário "EVOLVED: 273 — no Users section"), apesar de `SettingsPage.java:406` ainda saber preenchê-la.
- **Controls só com "Mods tab":** essa linha é um literal em inglês (`LibrarySettings.java:150`) e casa; as outras são `R.string` traduzidas.
- **Console sem relógio:** a linha "Time of day" está na tabela (`SettingsSections.java:62`), mas só é criada nas áreas **por jogo** (`GameAreas.java:78`). Nenhuma linha global "Time of day" é construída no Cherry. **[H]** O Peanuts 0.1.10 a constrói; confirmar no fonte do Peanuts (`Library.java` / `LibrarySettings.java` dele).
- **App não aparece [H].** Pelo encaixe, App deveria receber tudo. Para confirmar, ver no print se a lista mostra "Aplicativo" (traduzido) e o `SettingsPage` com o hub.

### 5.3 Correção sem rebase

Encaixar pela **chave do recurso**, não pelo texto. Por exemplo, `Row(title, icon, @StringRes id)` em `SettingsSections`, com o `place()` comparando também `Tx.s(id)`. Também os cabeçalhos via `R.string`. São 2 arquivos e cerca de 60 linhas, e funciona em qualquer idioma. Remover a linha duplicada de "Upscaler" (`GameDisplay.java:383` só no hub do Zelda) e de "Resolution" (`:397` só no modo avançado). Reativar Users removendo a linha 77.

### 5.4 Mudanças nossas a reaplicar num eventual rebase no Peanuts 0.1.10 — [F]

Commits da série `evolved-28x` a `290` sobre a interface:
- **Visual cereja e ícones:** `295ca36a05`; recursos `cherry_colors.xml`, `bg_cherry_tile`, `ic_cherry`, mipmaps; `Ui`/`PUi`/`StatsView`.
- **Capas:** `68cc61dcd6`; `CoverArt.java`, `LibraryScanner.icon`, `Library.coverChanged`, `LibrarySettings`.
- **PT-BR:** `values-pt-rBR`, `Languages.java`, `locales_config`, `i18n_xml`; sem os `jx_`.
- **Presets do Zelda:**
  - `ZeldaDefaults.java`, `ZeldaOptions.java`, `GameDisplay.java` (Fidelity / Performance / Low End, 30/60, piso automático da 290);
  - `Prefs.zelda`, `ExperimentalOpts`;
  - RAM saver (`DM_VK_MEM_LEVEL`, `DM_MEM_FB_SHADOW_GUARD`), `DM_DIAG_LEVEL`;
  - About (`AboutPage`).
- **Switch 1:** `DumpCheck.pipeline` / `SWITCH1/`; o relatório `RELATORIO_SWITCH1_289.md`.
- **Migrações:** `EvolvedMigration` 270 e 273.

### 5.5 Conclusão: consertar, não rebasear

- O Cherry **já é** a interface do Peanuts: os pacotes `dev.peanuts.ui`, `SettingsSections` e `SettingsPage` vieram dele. O defeito é localizado (encaixe por texto) e a correção é pequena (§5.3).
- Rebasear exigiria reaplicar as mudanças de §5.4: dezenas de arquivos, com risco nos presets do Zelda e no pacing.
- **[H]** Contagem exata de diferenças contra o Peanuts 0.1.10: o Peanuts tem 604 entradas no APK contra 221 do Cherry. A maior parte são assets, como os 153 perfis e os ícones. Para a contagem por classe, rodar `dexdump` nos dois APKs e comparar as classes `dev/peanuts/ui/*`.

---

## 6. Ponto 5 — Dois motores e a nova navegação

### 6.1 Switch 2: Banana 0.3.54 contra Cherry 290 — [F]

Os dois APKs trazem **os mesmos 12 hosts** `libnxhost_<TID>.so` e o mesmo `libnximport.so`. O Evolved 271 traz 10 (sem `04003F40232DE000` e `040041E0212AE000`). O `tools.zip` do Banana é subconjunto do Cherry.

| TID | Jogo | Banana | Cherry | Falta no Cherry |
|---|---|---|---|---|
| 040015100B514001 | Super Mario Bros. Wonder NS2 | sim | sim | — |
| 0400380020056000 | Splatoon Raiders | sim | sim | — |
| 04003F40232DE000 | Hyrule Warriors: Age of Imprisonment | sim | sim | — |
| 040041E0212AE000 | Fast Fusion | sim | sim | — |
| 0400486024DEC000 | Zelda: Ocarina of Time | sim | sim | — |
| 04004D300C5AE001 | Kirby Forgotten Land NS2 | sim | sim | — |
| 040074A01BF12000 | Donkey Kong Bananza | sim | sim | — |
| 04007EF01F8AE000 | Fire Emblem Fortune's Weave | sim | sim | — |
| 0400A3A01EE4C000 | Pokémon Pokopia | sim | sim | `shader_reuse.py` no zip (§3); a pasta de build (§2) |
| 0400C3F00006E000 | Mario Kart World | sim | sim | a proteção do caminho esparso (§4); a pasta de build (§2) |
| 0400D4201C6EA000 | Mario Tennis Fever | sim | sim | — |
| 0400E88025B1A000 | Star Fox | sim | sim | — |

**[H]** Correções por jogo que o Banana 0.3.54 tenha e o Cherry não: o fonte do Banana não foi comparado. Para confirmar, comparar os `dm/games/<TID>/game.tsv` e os `patches.py` do `tools.zip` dos dois. São textos, então dá para fazer `diff` direto.

### 6.2 Switch 1 com o host genérico do Peanuts

- **[F]** O Peanuts 0.1.10 traz um só `libnxhost.so` (7,9 MB) e `libnxlaunch.so`, mais `libunoodle.so`, `libdmsh_rwspin.so` e `libdmsh_spvn.so`, além de 153 perfis `0100…` no `tools.zip`.
- **[F]** O Cherry não tem `libunoodle`, `libdmsh_rwspin` nem `libdmsh_spvn`, e tem `libnxadreno` e `libzbicdec` iguais em nome.
- **[F]** Falha atual:
  - `Native.load` chama `Profile.missing` (`Native.java:20`) e lança "This app version does not include …" (`Profile.java:658-659`), mostrado por `GameActivity.java:131-134`.
  - O `NX_GENERIC_HOST` já existe (`Native.java:25`, `PackService.java:1021`), mas é **global**: ligado, todos os títulos usariam `libnxhost.so`.
- **Proposta:**
  1. Empacotar o host do Peanuts com **outro nome**, `libnxhost_s1.so` / `libnxlaunch_s1.so`, para não colidir com `libnxhost.so`.
  2. Em `Native.load`: `0100…` carrega `nxhost_s1` + `nxlaunch_s1`, sem passar por `Profile.missing`, mas exigindo o `profile.bin` do `GenericProfile`. `0400…` segue o caminho atual sem mudança.
  3. Processo separado: cada jogo já roda em um processo (`RunGuard`), então os símbolos dos dois hosts não se misturam no mesmo processo. **[H]** Confirmar no manifesto que o `GameActivity` roda em `:game`.
  4. **Bibliotecas compartilhadas [H]:** `libnxadreno`, `libzbicdec`, `libSPIRV-Tools-shared` e `libdmsh_xlate` têm tamanhos diferentes entre os APKs. O `libdmsh_xlate` do Peanuts traduz Maxwell e o do Cherry traduz `sm86`. Empacotar as do Peanuts com sufixo `_s1` onde diferirem, e conferir com `readelf -d` os `NEEDED` do `libnxhost.so` do Peanuts para renomeá-las junto.
  5. **Tradutor:** `dmsh_build.py:504-508` fixa `arch='sm86'`. O job Switch 1 precisa passar sem `sm86`, que é o padrão Maxwell (`Program.cs:9`), condicionado a `DumpCheck.pipeline(id)==1`. Não muda o Switch 2.
- **Catálogo do Peanuts 0.1.10:** 153 títulos, lista completa (ID e nome) em `work/v0270/pcat.txt`, extraída de `dm/games/*/game.tsv` do `tools.zip` do Peanuts. Exemplos: `0100000000010000` Super Mario Odyssey, `0100000011D90000` Pokémon Brilliant Diamond, `010003F003A34000` Pokémon Let's Go Pikachu. **[H]** O status de cada um (jogável ou não) não aparece na linha `status` do `game.tsv`; confirmar no README do Peanuts.

### 6.3 Capas

- **[F]** A ordem atual (`LibraryScanner.icon`, F da 289) é:
  1. personalizada (`<TID>.custom.png`);
  2. ícone do NACP do arquivo, via `nximport_icon` (`nximport.c:68`), que só existe em `.nup`, NSP ou XCI;
  3. Nintendo Europe (`CoverArt.fetchOnline`), filtrando `system_names_txt` com "switch 2".
- **[H] MKW sem capa:** um dump em pasta (`base/exefs`, `base/romfs`, como o do Pokopia em `PPP ROM/base`) não tem `control.nacp` nem ícone, então só resta a busca online. Ela pode ter falhado por: preferência "online" desligada, sem rede, ou título sem resultado com "Switch 2" no campo. Para confirmar, ver o logcat (`CoverArt`) ou o cache `icons/` no aparelho.
- **Proposta:**
  - Para dumps em pasta, procurar também `base/control/*.dat` e `icon_*.dat`, se existirem.
  - Com Switch 1 entrando, o filtro passa a ser **pelo console do TID** (`0100…` → "Nintendo Switch", `0400…` → "Switch 2").

### 6.4 Configurações separadas por console

- **[F]** Hoje há dois armazenamentos:
  - `Prefs.of(c)` ("launcher"), com chaves por jogo `…@<TID>`;
  - `PeanutsPrefs.of(c)` ("peanuts"): `build_dir`, `gameDir`, `setupDone` (`EvolvedMigration.java:68-95`).
- As globais (sem `@TID`) valem para os dois consoles: driver de GPU, upscaler padrão, cap de FPS padrão, controles e pastas.
- **Proposta:**
  - Prefixo `s1.` / `s2.` nas chaves globais de motor (Graphics, Console, Library, Advanced).
  - As de App (Controls, Screens, Users, Help, Developer, About) continuam sem prefixo.
  - Migração única: copiar cada chave global de motor para `s2.<chave>`. O Switch 1 começa nos padrões do Peanuts.
  - Chaves `@TID` não mudam, porque o TID já diz o console.

### 6.5 Licenças — [F] parcial

O repositório tem `LICENSE`, `NOTICE` e `android/NOTICE.md` (108 linhas). Para a integração:
- **No About:** a GPL-3.0-or-later, com o crédito ao Banana Native (moceure), Peanuts Native (igawa6) e nxnative (seedds), e o link para o código-fonte desta build.
- **No repositório:**
  - `NOTICE` com as versões incorporadas: Peanuts 0.1.10 (tag) e Banana 0.3.54;
  - os avisos de copyright mantidos nos arquivos copiados;
  - o código-fonte correspondente a cada APK distribuído (GPL §6).

**[H]** Conferir se o About atual (`AboutPage`) já mostra a GPL e os três créditos.

---

## 7. Extra: pacote mesclado do Pokopia

- **[F] O dump.** `PPP ROM` só tem `base/` (`exefs/{main,main.npdm,rtld,sdk,subsdk0}`, `romfs/`). O build ID do `main` é `76a489f3bd3642fa5e18bd83d32c98ba`. Ele é exatamente a linha `build v655360` do perfil (`dm/games/0400A3A01EE4C000/game.tsv`), ou seja, o código do update 655360 está dentro de `base/`. O Title ID do `npdm` é `0400A3A01EE4C000`.
- **[F] O Cherry já lida com isso.**
  - `DumpLayout.find` procura a linha de build cujos IDs batem com os módulos de cada versão e grava `f.version=v; f.build=<linha>` (`DumpLayout.java:293`, `:371`).
  - O RomFS é checado pela versão do build (`DumpLayout.java:427`), e `DumpCheck` repassa `r.build` (`DumpCheck.java:28`, `:82`).
  - O teste `EvolvedImportJvmTest.java:64-77` cobre os casos "pokemon base", "separado" e "mesclado", incluindo a recusa quando falta `subsdk0`.
- **[H] O Evolved 271.** Não foi decompilado; o Cherry é descendente direto (prefixo `EVOLVED:` nos comentários). Para confirmar se ele fazia algo além, rodar `dexdump` no APK 271 e procurar `DumpLayout`/`build` e diferenças em `scripts/pack_android.py` dentro do `tools.zip` 271 contra o 290.
- **Conclusão:** **não** há evidência de correção de pacote mesclado perdida. A falha do Pokopia é explicada pelo `shader_reuse.py` ausente (§3) e pela pasta de build (§2). **[H]** Confirmar no log do Pokopia que o job leu `build 655360` (linha `pipeline: switch2` e a versão do `pack.tsv`).
- **Os dois formatos para todos os jogos:** o mecanismo `DumpLayout` por build ID já é geral, mas depende de o perfil ter a linha `build`. Para Switch 1, os perfis do Peanuts trazem as próprias linhas `build`. Basta manter `DumpLayout` como está e garantir que os 153 perfis entrem no `tools.zip`.

---

## 8. Plano da build 291 (etapas pequenas)

| # | Etapa | Arquivos | Risco | Teste no celular (20 s, 2 min de pausa entre execuções) | O que olhar no log |
|---|---|---|---|---|---|
| 1 | Pasta de build por jogo e migração 291 | `EvolvedMigration.java`, `PeanutsPrefs.java` | baixo (não move o Zelda) | abrir o app; o Zelda joga sem Prepare | `migration291`; o caminho do pack do MKW |
| 2 | `tools.zip` com `dm/peanuts/**` e verificação no build; invalidar jobs antigos | `build.gradle`, `Job.java` | baixo | Prepare do Pokopia | sem `FileNotFoundError`; `shader_reuse` executado |
| 3 | Encaixe das configurações por chave; remover as duplicatas; reativar Users | `SettingsSections.java`, `SettingsPage.java`, `GameDisplay.java`, `GameSettings.java` | baixo (só interface) | navegar nas páginas em pt-BR e em inglês | — (visual) |
| 4 | Esparso: desligar na execução se o tile não bater | `vka_sparse.c`, `vka_tex.c` | médio (só afeta MKW e jogos esparsos; o Zelda não passa por ali) | MKW, primeira pista | `[RED] sparse … off for this run`; `dense from level` |
| 5 | Capas: console pelo TID; ícone do dump em pasta | `CoverArt.java`, `LibraryScanner.java` | baixo | biblioteca | capa do MKW e do Pokopia |
| 6 | Configurações por console (`s1.`/`s2.`) e migração | `Prefs.java`, `PeanutsPrefs.java`, `SettingsPage.java`, tela inicial | médio | trocar uma opção em "2" e ver que "1" não muda | — |
| 7 | Switch 1: host `_s1`, perfis, scripts e `arch` por pipeline | `build.gradle`, `Native.java`, `dmsh_build.py`, `tools.zip` | alto (novo motor; o Switch 2 fica isolado pelo TID) | um jogo 2D simples do catálogo | `pipeline: switch1`; carga de `libnxhost_s1.so` |

Nenhuma etapa toca no pacing de 30/60 FPS, nos presets do Fidelity nem nos padrões do Zelda.

---

## 9. Sem confirmação, e o que falta para confirmar

1. A causa exata do SIGSEGV do MKW. Falta o zip `world`: a última imagem esparsa criada e o tipo (amostrada ou escrita pela GPU).
2. Se o Banana roda o MKW no mesmo driver. Falta o zip `banana`: as linhas `sparse:` e `GPU driver`.
3. As opções exatas de cada página do Peanuts 0.1.10. Falta o fonte (tag 0.1.10) ou os prints do zip `peanutsa`.
4. A contagem de classes da interface entre Peanuts e Cherry. Falta rodar `dexdump` nos dois APKs.
5. Os `NEEDED` do `libnxhost.so` do Peanuts e os conflitos de nome de biblioteca. Falta rodar `readelf -d`.
6. O que o Evolved 271 fazia com pacote mesclado além do `DumpLayout`. Falta rodar `dexdump` e comparar o `tools.zip` 271 contra o 290.
7. Por que o MKW ficou sem capa. Falta o logcat de `CoverArt` e a preferência "online" no aparelho.
8. O status jogável de cada um dos 153 títulos do Peanuts. Falta o README do Peanuts.
