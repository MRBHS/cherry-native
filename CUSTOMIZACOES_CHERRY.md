# Customizações do Cherry sobre a interface do Peanuts

Esta é a lista do passo 2. Ela foi gerada com `git diff 523daf1d6c 75faf25 -- android/app/src/main/java/dev/peanuts`. O `523daf1d6c` ("273 §14 — the Peanuts Native interface") é o commit em que a interface do Peanuts entrou no Cherry. O resultado são 44 arquivos, com 1821 linhas a mais e 836 a menos.

Para cada arquivo, a lista diz o que o Cherry mudou e onde isso foi reaplicado na 296. A 296 copiou o 0.1.11-1 por cima. Depois, a lista foi reaplicada com `git merge-file`, tendo como base o `523daf1d6c`.
- **Conflitos de estrutura:** venceu o 0.1.11.
- **Conflitos de texto:** o `Tx.s(R.string.*)` do Cherry foi substituído pela extração para recursos da 296 (`strings_ui296.xml`, com o PT-BR feito à mão).

| Arquivo | Customização do Cherry | Onde foi reaplicada na 296 |
|---|---|---|
| ui/AboutPage.java, ui/AboutData.java | O nosso Sobre: créditos e licenças MIT do nxnative, do Banana e do Peanuts, e as versões. Sem "Peanuts cracked". | O arquivo inteiro é o do Cherry (E6). |
| ui/SettingsSections.java | Os painéis "1", "2" e App, com `Console` em cada linha, `forConsole` e `check`. | O arquivo do Cherry com a API do 0.1.11 (`summary`/`icon` por `DeviceScreens.Kind`). Na E6 entram as seções novas do 0.1.11. |
| ui/SettingsPage.java | Filtro por console (`otherConsole`), recursos por linha (`resOf`) e Sobre sem "cracked". | Merge de 3 vias, com o `watch(row)` do 0.1.11. |
| ui/Library.java | Mistura de S1 e S2, filtros sem corte (`chip`), margem de 96 dp para o "+" e capa (`coverChanged`). | Estrutura do 0.1.11. O `coverChanged` do Cherry saiu (o do 0.1.11 faz o mesmo na thread principal). Filtros e margem: E2. |
| ui/LibraryScanner.java | Regras de capa da 295 (`fetchOnline`, `nacpIcon` na língua do aparelho). | Merge: o ícone direto de NSP do 0.1.11 e, depois, as regras do Cherry. |
| ui/CoverArt.java | Capas: busca da Nintendo Europe com filtro de console, cache validado, capa personalizada e log `covers.txt`. | Arquivo só do Cherry, mantido. |
| ui/DeviceScreens.java | O do Peanuts 0.1.10 (DEF-B B6). | Mantido. |
| ui/SetupActivity.java | O assistente da DEF-B. | Removido: no lugar entra o `SetupPage` do 0.1.11 (E1). |
| ui/DriverActivity.java | Importador de drivers por jogo (Frente A, `// DEF-A: driver`) e o aviso de Vulkan 1.3. | Merge sem conflito (E5). |
| ui/ImportActivity.java | Importador de Switch 1 (.nsp/.nsz/.xci/.xcz → .nup). | Merge sem conflito. A chamada `writeNup` foi ajustada à assinatura do 0.1.11 (update -1, sem DLC de fora) (E2). |
| ui/BottomPanel.java, users/WhoPlaysActivity.java | Nome "Cherry Native" e insígnia. | O texto passou para recurso (`ui_peanuts_native` = "Cherry Native"). A insígnia vem do tema (`Themes.badge`). |
| ui/PUi.java, ui/FontGate.java, ui/PrepareCover.java, ui/ScreensOff.java, ui/Cracked.java, ui/StatsView.java, ui/GameSheet.java, ui/GamePage.java, ui/BuildLogUi.java, ui/CompanionVersions.java, ui/LibrarySettings.java, ui/PackImportUi.java | Textos em `Tx.s` (PT-BR) e pequenos ajustes. | Merge de 3 vias. Nos conflitos, a estrutura do 0.1.11 venceu e o texto foi para recursos. |
| build/BuildLogShare.java | O nome do app no resumo e a pasta `SWITCH1/<id>-work` (DEF-A A6). | Reaplicado à mão sobre o `gameDirs` do 0.1.11. |
| PeanutsPrefs.java | Pastas de build `SWITCH1`/`SWITCH2` (DEF-A A4). | Reaplicado sobre o `FolderList` do 0.1.11. |
| CatalogActivity, CompanionPage, ctl/Up, launch/GameShortcuts, mii/*, mods/*, overlay/*, settings/*, users/* | Textos em `Tx.s` (PT-BR). | Merge de 3 vias. O texto foi para recursos. |

## Reaplicações por etapa (296)

| Etapa | Onde |
|---|---|
| E1 | `setup/SetupSteps`, `ui/SetupPage`, `ui/PeanutArt` (cereja) e `PeanutsPrefs.setupClear` |
| E2 | `MainActivity.addGame` (4 opções) e `ui/AddSwitch1` (S1 pela biblioteca do Peanuts, aviso "Instalar keys/firmware"). A margem de 96 dp continua no `MainActivity`. Os filtros do 0.1.11 ficam numa linha própria com rolagem, sem corte. |
| E3 | `ui/GameAreas` (aliases PT→EN, rótulos por recurso), `ui/GamePage.localize` e `GameSettings.zeldaRows` (Desempenho ao vivo em Avançado) |
| E4 | `InGamePanel` e `SidePanel` do 0.1.11, ligados no `GameActivity`, com `SaveStore.backupRunning` e `GameActivity.runSave`. Rótulos do trilho em `ingame/Rail.labelOf`. |
| E5 | `ui/DriverActivity` (já unido na E0: `importForGame`, `openPlain`, PanVK). Descrições em `ui296_drv_*`. |
| E6 | `ui/SettingsSections`: as linhas do 0.1.11 nos painéis 1, 2 e App. `ui/Popups` e `folders/FolderKinds` em PT-BR. |

## Fora do `dev.peanuts`

| Item | Onde |
|---|---|
| Identidade cereja | O tema do 0.1.11 (`PeanutsColors`). As cores do Cherry (`#E3132B`, `#9E0B1C`, `#FF5A6E` e o fundo `#121214`) foram para `pn_classic_*` em `src/peanuts/res/values*/peanuts_classic_colors.xml`. Saíram os `bn_*` de `main/res/values*/colors.xml`, que o 0.1.11 lê do tema. O ícone da cereja ficou: os `mipmap*` do Peanuts não entraram. |
| Engrenagens "1" e "2" e os dois painéis | `MainActivity`, `SettingsSections`, `PrefsSplit` e `settingsSplitTest`, mantidos. |
| Presets do Zelda e `DM_OPT_*` | `GameDisplay`, `ZeldaOptions`, `DmOptions` e `GameSettings`. Não foram tocados. |
| Importador de Switch 2 | `MainActivity.addGame` e `Pack`. Não foram tocados. |
| `Switch1Soon` | Mantido. |
| Motor (`dev.nxnative.android`) | Os arquivos do Cherry ficam como estão. Entraram só os novos do 0.1.11 (`CrtBridge`, `Errors`, `GameFilesBridge`, `RunVersions`). `CrtFilter`, `Streams` e `GamePagePort` vieram do 0.1.11, porque o Cherry não os tinha mudado. `PrepareText` ganhou só o `CAUSE_DAMAGED`. |
| Biblioteca Mistel (`.mncf`, MIT) | `dm/third_party/mistel`, sem mudança, como no 0.1.11. |
