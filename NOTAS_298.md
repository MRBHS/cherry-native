# 298 — Cherry Native 1.1.0: página do jogo do Peanuts nos dois consoles, Switch 1

Branch `page-298` sobre `3040400b62`. versionName 1.1.0, versionCode 298. Cada bloco teve commit e build próprios. Testes rodados: `assembleRelease` (com `zeldaEnvCheck`, `settingsSplitTest`, `stringsPtTest`, `uiStringsCheck` e `peanutsJvmTest`, este incluindo `GameAreasJvmTest`) e `check_jni`. Nada foi rodado em aparelho.

## Itens

1. **`nxpack_worker`.** Na 297, `PackNative.repo()` passou a devolver `repo/s1` nos jobs S1, e por isso `repo().getParentFile()` apontava para `repo/` em vez de `pack/<versão>/`. Daí o erro `.../repo/python/bin/nxpack_worker`.
   - Correção: `PackNative.home()` (a pasta do empacotador, igual ao `getParentFile()` do Peanuts) agora alimenta `DM_SPLIT_WORKER` e `DM_UE_HOST`, e a extração dá `chmod 755` em `python/bin/*` (`PackEngine.java`, `PackService.java`).
   - Binários chamados pelos scripts S1: só `sys.executable` (o próprio Python), `nxpack_worker` via `/system/bin/linker64` (por `DM_SPLIT_WORKER`, `DM_UE_HOST` e `DMSH_VK_WORKER`, todos em `<pack>/python/bin/`) e `git rev-parse` (opcional; `pack_android.py:1287` tolera a falha).
2. **`Catalog.supported(titleId)`** (`Catalog.java`): verdadeiro para `0400…` com perfil S2 e para `0100…` do catálogo S1 (`S1Config.NX_PROFILES`). É a fonte de `Upstream.profiles()`/`hasProfile`, que alimentam o `LibraryScanner`, a faixa NO SUPPORT (`CoverMarks`, pelo status) e os filtros da Home, e também do `Native.load`.
3. **Página do Peanuts para todo jogo.**
   - O `GameSettings.build` do Cherry tinha perdido os ganchos do Peanuts (`GamePagePort.build`, `harvesting`). Eles foram religados, então todo caminho que passa por `gameSettings` (cartão, biblioteca, busca, engrenagem) abre o `GamePage` nos estados "sem build" e "com build".
   - `GameAreas`: entraram os grupos S2 (Preset, Picture, Speed, Game options, Controls, Shaders, Details, Live e Tester), com ajuda para cada linha em `GameHelp`. Nenhuma linha aparece em dois cartões: `group()` lança exceção se aparecer.
   - `GameAreas.shows()` e `GamePage.has()` escondem Mods, amiibo e Companion no S2. O `settingsSplitTest` foi estendido para cobrir isso.
   - Build: o `GameSheet`/`BuildService` já usa o `PackService` (Prepare) para os dois consoles, com `Chains` por título.
   - Cores: o acento amarelo dos temas do Peanuts (`YellowDark`, `Black`, `GameArt`, a primeira cor do `CustomTheme`) passou para a cereja.
4. **Menu rápido S2.**
   - Na aba de resolução, um `0400…` mostra Mode, Resolution factor, Upscaler e VRS. São as mesmas linhas do cartão Gráficos (`GameDisplay.s2Rows`, extraído do `rows`) e os presets escrevem nelas.
   - O `0100…` mantém o que o Peanuts tem.
   - Cereja no lugar do amarelo: `SidePanel` (aba selecionada, foco) e `ingame/Look`/`Rail` (trilho, seleção). Rádios, switches e sliders herdam a cereja do novo tema `Theme.Cherry.Game` do `GameActivity`.
5. **Funções do Peanuts no S1:** veja a tabela abaixo. A ligação que faltava: o host S1 não exporta `displayStatus`, `measureStatus`, `prepareStatus`, `prepareSkip` e `frameGenQuality`, e essas chamadas derrubariam o jogo S1. Agora elas são puladas quando `Native.s1` (`GameActivity`, `GameDisplay`, `Lsfg`, `Overlay`).
6. **`covers.txt`:** `BuildLogShare.make` põe `logs/covers.txt` no zip do log do jogo.

## Item 5: funções do Peanuts no S1

"Ligado agora" = ligação feita nesta build. A verificação foi por código e símbolos JNI (`llvm-nm` no `libnxhost_s1`/`libnxlaunch_s1`), sem aparelho.

| Função | Funcionava | Ligado agora | Falta (arquivo) |
|---|---|---|---|
| Fila de builds, incrementais, "Só carregando", "Durante a noite" | sim no código (`BuildsPage`, `BuildPipeline`, `BuildService`); o build S1 quebrava no `nxpack_worker` | sim: item 1 | — |
| `.nsz`/`.xcz`, NSP/XCI direto, importar pack, "update encontrado" | sim (`nximport_s1` na 297, `DM_NX_KEYS` no NSP direto) | — | — |
| Mods e Cheats (cheats, `.pchtxt`, hooks, mod kits, aba do menu) | sim: natives de cheats no host S1; `ModRuntime` no `GameActivity`; `dm/peanuts/mods` no `tools.zip` S1 | cartão escondido no S2 (item 3) | — |
| Saves por usuário, gravação segura, usuários/Miis, "Quem vai jogar?" | sim (`UserSaves`, `Users`) | — | — |
| Várias pastas numa biblioteca | sim (`FolderList`) | — | — |
| Frontends (ES-DE, Cocoon) | sim (`FrontendFolder`) | — | — |
| Companions e trocar telas | sim (natives `Bridge.frame*` em ambos os hosts) | as chamadas S2-only no processo S1 agora são puladas (item 5) | — |
| Peanuts Local | sim (`localRoom`/`localKick` só no host S1, com `*Safe`) | — | — |
| amiibo ao vivo | sim (`amiibo*` só no host S1, com `*Safe`) | cartão escondido no S2 | — |

Nenhuma função exigiu código novo.

## Teste do usuário (~10 min)

1. Abra o BotW: sem "NO SUPPORT", e a página mostra o botão **Preparar**.
2. Prepare o BotW até terminar, depois jogue 60 s. Abra o menu rápido do Switch 1.
3. Abra o Zelda: a página em grade, com os cartões certos e sem Mods, amiibo e Companion. No menu rápido, em Resolução: Modo, Escala, Upscaler e VRS, em vermelho.
4. Zelda no 12 Pro, sem ambiente extra: 60 s em Fidelity e 60 s em Performance. No log, confirme o piso de GPU diferente de 0 e a sessão `graphics-pipeline` fechada.
