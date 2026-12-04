# Relatório Switch 1 — Cherry Native 289 (somente leitura)

Legenda: **CONFIRMADO** (lido no código, arquivo:linha) · **PROVÁVEL** (inferido de código lido) · **SUPOSIÇÃO** (não verificado).

## 22. Caminho de um jogo Switch 1, da importação até a execução

1. Importação: `libnximport` (`dm/.../nximport.c:68 nximport_icon`, `nximport_jni.c`) lê o `.nup`/dump e o título entra na biblioteca. **CONFIRMADO** (existência das funções)
2. Escolha do pipeline: o prefixo do title ID decide. `DumpCheck.pipeline()` devolve 1 para `01…` e 2 para os demais (`android/app/src/ondevice/java/dev/nxnative/android/DumpCheck.java:59`). A primeira linha do log é `pipeline: switch1 (peanuts)` (`DumpCheck.java:62`), e o trabalho vai para `SWITCH1/<id>-work` (`DumpCheck.java:54`). **CONFIRMADO**
3. Prepare: `PackService` define `DM_UE_HOST_LIB` como `libnxhost.so` (host genérico) ou `libnxhost_<id>.so` (`PackService.java:1021`), e `GenericProfile.envLines` injeta `DM_PROFILE_PATH/SEED` (`PackService.java:1022`). **CONFIRMADO**
4. Jogar: `GameActivity` chama `Native.load(id)` (`GameActivity.java:130`). O host vem de `System.loadLibrary("nxhost_"+titleId)` e `nxlaunch_`, ou de `nxhost`/`nxlaunch` com `NX_GENERIC_HOST` (`Native.java:25-26`). **CONFIRMADO**
5. **Onde falha hoje:** antes de carregar a biblioteca, `Profile.missing(titleId)` (`Native.java:20`, `Profile.java:649-660`) não acha um perfil compilado para o `01…`. Lança `IllegalStateException` com a mensagem "This app version does not include %1$s (%2$s). Install a build that includes it." (`err_app_does_not_include`; em PT: "Esta versão do app não inclui …"). `GameActivity.java:131-134` mostra essa frase com `fail()`, sem crash. **CONFIRMADO**
6. Se o perfil existisse, mas sem o `.so`: falharia com "The host of <id> cannot be loaded: …" (`Native.java:28`). **CONFIRMADO** (código)

O APK 289 é compilado sem `nxGenericHost` e só contém `libnxhost_<0400…>.so`. **PROVÁVEL** (por `build.gradle:10-13,59`; o APK não foi listado aqui)

## 23. Como o host de um jogo é gerado

- **No build (PC), a partir de um perfil pré-existente:** `build.gradle:7-13` lê `nxGames` (title IDs) e exige `dm/games/<id>/game.tsv` (`build.gradle:59`). O CMake recebe `-DNX_GAMES=…` (`build.gradle:300`) e compila um `libnxhost_<id>.so` por jogo, com o perfil embutido. **CONFIRMADO**
- **Host genérico:** `-PnxGenericHost=true` gera um único `libnxhost.so`/`libnxlaunch.so`. Os dados do título vêm de `profile.bin` em tempo de execução (`DM_PROFILE_PATH`, `host_preload` em `dm/host/main.c`, citado em `Native.java:23-24`). É esse o caminho que o Peanuts Native usou para títulos Switch 1, com `dev.peanuts.build.GenericProfile` gerando o perfil no aparelho. **PROVÁVEL**
- **No aparelho (Python/`tools.zip`):** o Prepare roda os scripts (split, shaders, UE decode) e produz o pacote, mas **não compila** um `.so`. Não há toolchain C no APK. **PROVÁVEL**
- **Conclusão:** Switch 1 no Cherry exige ou (a) um build com `nxGenericHost=true` mais `GenericProfile` gerando `profile.bin`, ou (b) um perfil `dm/games/01…` pré-montado incluído em `nxGames`. Hoje a 289 não faz nenhum dos dois. **PROVÁVEL**

## 24. Shaders: arquitetura e separação

- `dmsh_build.py:504-508` fixa `extra['arch']='sm86'` (Ampere, a GPU do Switch 2). **CONFIRMADO**
- `dmsh_xlate/Program.cs:9`: `"sm86"` seleciona Ampere; sem esse valor, o padrão é Maxwell (sm5x, Switch 1). **CONFIRMADO** (comentário/arg)
- Para shaders Maxwell chegarem ao tradutor, o job Switch 1 precisa passar `arch` ausente ou `sm53`, em vez de `sm86` fixo. Isso exige ramificar `dmsh_build.py:508` por pipeline (`DumpCheck.pipeline==1`). O formato NVN/Maxwell do control (offsets de `c1`, comentário em `dmsh_build.py:504`) também difere. **PROVÁVEL**
- O que separar entre os pipelines **(SUPOSIÇÃO quanto aos nomes exatos, além do que está citado)**:
  - Pasta de trabalho: já separada (`SWITCH1/`, `DumpCheck.java:54`). **CONFIRMADO**
  - Cache de pipeline Vulkan e shader cache: hoje são por title ID. Como o prefixo `01…` difere, os títulos não colidem. **PROVÁVEL**
  - `vk_view_formats` / layer: ficam por perfil, então um perfil Switch 1 próprio basta.
  - Chaves de ambiente: `DM_UE_HOST_LIB` e `DM_PROFILE_*` já são por título (`PackService.java:1021-1023`). **CONFIRMADO**

## 25. Passos mínimos para rodar um jogo Switch 1 simples (ordem e esforço)

1. Build com `-PnxGenericHost=true`, que reaproveita `Native.java:25` e `PackService.java:1021`. Esforço: baixo. Risco: o host genérico precisa ser validado sem regredir os jogos Switch 2.
2. `Profile.missing` passa a aceitar um `01…` que tenha `profile.bin` gerado (`GenericProfile`). Esforço: médio.
3. Arquitetura por pipeline em `dmsh_build.py:508`, mais o caminho Maxwell em `Program.cs`. Esforço: médio–alto, depende da cobertura Maxwell do tradutor.
4. Servir NVN/GPU Maxwell no runtime: classes 3D Maxwell B e o formato de command buffer, se o runtime só cobrir Ampere. Esforço: alto. **SUPOSIÇÃO**
5. Testar num título 2D simples. Esforço: baixo (adb não foi usado nesta entrega).

Código reaproveitável: `DumpCheck.pipeline`, `GenericProfile`, o caminho `NX_GENERIC_HOST`, o split e o UE decode do `PackService`.
