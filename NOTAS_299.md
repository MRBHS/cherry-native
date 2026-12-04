# 299 — Cherry Native 1.1.1: hotfix

Branch `hotfix-299` sobre `979aa70b05`. Testes: `assembleRelease` e `check_jni` (OK). Nada rodado em aparelho.

1. **Voltar:** a primeira linha do `MainActivity.onBackPressed` agora é `GamePage.onBack(this) || SettingsPage.onBack(this)`, e o `SettingsPage.onBack` já chamava o `GamePage.onBack`: de uma área se volta para os cartões, e dos cartões para a Home.
2. **Import S1:** o `BuildService` chama `Chains.use(titleId)` e carrega `nximport_s1`/`nximport` antes do import. O import roda no processo principal (`Importer`), não no `:pack`. O watchdog de import encerra o passo após 120 s sem progresso, com "The import step stopped without progress (see the log)". O Parar ainda cancela o import; se o build não terminar em 8 s, ele mata o `:pack`, marca o job como parado (`CANCELLED`) e encerra o processo.
3. **Paisagem:** o `configChanges` do `MainActivity` agora é só `keyboardHidden`, e o `GameActivity` ficou como estava. O jogo aberto (`game_settings`) já era salvo no `onSaveInstanceState`, e a área do `GamePage` é estática, então sobrevive à recriação.
4. **Piso da GPU:** cada aplicação registra `[vk] gpu floor: asked N %, result R`: as 16 primeiras, depois uma a cada 300, e toda mudança. O hint da fila agora é reenviado a cada 30 frames (antes, um valor igual nunca era reenviado). O Performance 60 pede 100 % onde a extensão existe; Fidelity e Low End seguem como antes.
