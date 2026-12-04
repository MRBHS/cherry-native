# 296: a interface do Peanuts Native 0.1.11-1 no Cherry Native

Base: `75faf25`. Branch: `ui-296`. versionCode: 296. Cada etapa foi compilada com `assembleRelease`, que roda `zeldaEnvCheck`, `settingsSplitTest`, `stringsPtTest`, `uiStringsCheck` e `peanutsJvmTest` (64 testes JVM do Peanuts, incluindo o `SetupStepsJvmTest`). Cada etapa tem um commit próprio.

| Etapa | Commit | O que entrou |
|---|---|---|
| E0 | `71852a921c` | Todo o `dev/peanuts` do 0.1.11 copiado, com os cabeçalhos MIT. As 44 customizações do Cherry foram reaplicadas por merge de 3 vias (base `523daf1d6c`). Recursos do 0.1.11 e cores da cereja em `pn_classic_*`. `CUSTOMIZACOES_CHERRY.md` foi gerado. |
| E1 | `82d10c7b08` | Assistente do 0.1.11:<br>• a cereja abre no lugar do amendoim (`PeanutArt`);<br>• passo de Switch 2 antes dos passos de S1;<br>• "Depois" em todos os passos;<br>• não volta a aparecer depois de configurado (`setup_done_v2`).<br>`SetupStepsJvmTest` foi reescrito e o runner de testes JVM do Peanuts foi criado. |
| E2 | `0e2501a1c5` | Home do 0.1.11 com S1 e S2 misturados.<br>• O "+" oferece: pasta de S2, `.nup` de S2, arquivo de S1 (`.nsp`/`.nsz`/`.xci`/`.xcz`/`.nup`) e pasta de S1.<br>• O S1 entra pela biblioteca do Peanuts (`LibraryFolders`), e o importador `dev.peanuts.importer` monta o jogo. NSP criptografado não é recusado.<br>• Sem keys ou firmware, aparece o aviso com "Instalar keys/firmware" (`AddSwitch1`).<br>• Margem de 96 dp no fim da grade. |
| E3 | `06aa85d692` | Página do jogo no modelo do 0.1.11: Gráficos, Mods e Cheats, Saves, Opções do jogo, Controles, amiibo, Companion, Build, Arquivos, Ajuda e Avançado, todas em PT-BR. As linhas traduzidas do Cherry caem na área certa porque o texto em PT é mapeado de volta para a chave em inglês (`GamePage.localize`). Avançado tem o ambiente extra, as opções do Zelda e `DM_OPT_*`/`DM_OOT_*`, com "Desempenho ao vivo" (distância de desenho e névoa no corte). |
| E4 | `0f79bfe31d` | Menu de jogo do 0.1.11:<br>• `InGamePanel` e `GameMenu` à esquerda;<br>• trilho à direita com Desempenho, Tela, Controles e Geral;<br>• `SidePanel` do 0.1.11 adaptado à API do Cherry.<br>O painel antigo do Cherry não existe mais. O Zelda e o "Desempenho ao vivo" ficam só em Avançado. O "Fazer backup do save" em jogo (`SaveStore.backupRunning`) foi portado. |
| E5 | `73561cbaa2` | Página de drivers do 0.1.11, com PanVK para Mali. Está ligada ao importador por jogo (Frente A: `importForGame`, `openPlain`). As descrições das fontes estão em PT-BR. O aviso de Vulkan 1.3 continua no `Readiness`. |
| E6 | `a994b56e16` | As 45 linhas novas das configurações do 0.1.11 foram para os painéis 1, 2 e App, cada uma com o seu `Console`:<br>• biblioteca e builds de S1;<br>• gráficos de S1;<br>• seção Usuários;<br>• pop-ups, avisos, companion e atualizações.<br>Pop-ups e tipos de pasta em PT-BR. O Sobre é o nosso, sem "Peanuts cracked". |

## Limites, com prova

- **Grupos de opções do `SidePanel` (`optionGroupRows`):** dependem de `Profile.optionGroups`, um campo do `game.tsv` do motor do Peanuts. Ele não existe no `Profile` do Cherry (erro de compilação em `SidePanel.java:784`, "cannot find symbol optionGroups"). Adicionar esse campo seria mexer no motor, o que o pedido proíbe. Por isso as linhas foram retiradas.
- **`Prefs.fpsVariant` e `FPS_VARIANT_NOTE`:** a mesma situação (`SidePanel.java:468`). O motor do Cherry não troca de versão do jogo pelo limite de FPS.

## check_jni

O `check_jni` acusa 10 métodos nativos sem implementação. A interface do 0.1.11 declara esses métodos, mas o motor da 295 não os tem, e a 296 não mexe no motor:
- `Bridge.amiiboPlace`, `amiiboRemove`, `amiiboStatus`, `amiiboWaitLib`, `shaderWatch`, `shaderWatchLearn` e `localRoom`: só são chamados pelos wrappers `*Safe` / `localRoomState` do próprio `Bridge`, que capturam `UnsatisfiedLinkError` e devolvem "sem host".
- `Bridge.localKick`: a chamada em `PlayersTab.java:185` também captura `UnsatisfiedLinkError`.
- `importer.Native.extractExefs` e `readRomfsFile`: nenhum código chama esses métodos.

Nenhum dos 10 faz o app fechar. Os recursos que dependem deles (amiibo ao vivo, sala local, aprender shaders) aparecem como indisponíveis até o motor ganhar esses pontos de entrada.

## Tradução final

- `SettingsHelp`: os 104 textos de ajuda e padrões estão em PT-BR à mão (`ui296_h_<hash>`). Os títulos das linhas traduzidas voltam para a chave em inglês em `SettingsPage.helpLocalize`.
- 216 literais de UI em 38 telas do `dev.peanuts` (assistente, `GameSheet`, atualização, biblioteca, estatísticas, amiibo, cheats, kits, builds e outras) passaram para recursos `ui296_*` com PT-BR à mão. `BuildLogShare` e `BuildLogBundle` ficam em inglês, porque são o texto do relatório de bug.
- Continua igual: o `GameSettings` do Cherry usa `Words.s` nas linhas do Zelda que já existiam.
