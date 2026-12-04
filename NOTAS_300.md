# 300 — Cherry Native 1.1.1 (versionCode 300): hotfix

Branch `hotfix-299`. Testes: `assembleRelease` e `check_jni` (OK). Nada rodado em aparelho.

1. **Build kit:**
   - `BuildPipeline.java:518`: sem permissão, abre o diálogo "Baixar o build kit deste jogo?". "Sim" salva a permissão (`Kits.allow`) e inicia o build; "Não" encerra com "Build kit não permitido".
   - `BuildService.java:1226`: o `stepKit` falha (job e card) com o motivo quando falta permissão ou o `Kits.fetch` falha.
   - O watchdog de 120 s da 299 foi mantido (`BuildService.java:68`).
   - O `Kits.java` já estava completo; a URL é `igawa6/peanuts-native/releases/download/kits/` (`Kits.java:50`).
   - **Esta APK é `NX_KITS="bundled"` (`build.gradle:266`):** os kits vêm dentro dela, então `Kits.remote()` é falso e nem o diálogo nem o download acontecem.
2. **Parar:**
   - Os diálogos já chamavam `cancel` (`BuildsPage.java:448`, `GameSheet.java:514`, `Library.java:3250`).
   - O `BuildPipeline.cancel` (`BuildPipeline.java:631`) agora mata o `:pack` (`BuildService.killPack`, via `ActivityManager`) e avisa o serviço. Sem serviço vivo, ele mesmo marca o job como parado e libera a fila.
   - O corte de 8 s da 299 continua (`BuildService.java:167`).
3. **Tirar da fila:**
   - O `remove` (`BuildPipeline.java:418`) aceita o job ativo depois de 120 s sem progresso: mata o `:pack`, marca o job como parado e o remove. O tempo do último progresso fica em `BuildPipeline.java:661`.
   - Novo "…" no cartão em execução, com "Tirar da fila" e "Página do jogo" (`BuildsPage.java:359`, `BuildsPage.java:590`).
4. **Abrir Builds:** o botão do cartão da Home (`BottomPanel.java:546`) abre a página Builds mesmo quando o cartão não traz ação própria.
