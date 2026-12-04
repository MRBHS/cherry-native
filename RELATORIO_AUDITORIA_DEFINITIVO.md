# Auditoria do APK definitivo — Cherry Native (somente leitura)

Base: `evolved-290` @ `d5b6548edd`. Ponto de partida: `RELATORIO_AUDITORIA_291.md` (citado como "291 §n").
Marcas: **[F]** fato verificado (com fonte) · **[H]** hipótese (com o que falta para confirmar).
Nenhum código foi alterado, nenhum APK foi gerado e não houve adb. Tudo foi extraído em `/tmp/def` (WSL), fora da árvore.

---

## 0. Inventário

Pasta `C:\Users\Administrator\Downloads\CHERRY DEFINITIVO`:

| Arquivo | Tamanho | O que é / versão |
|---|---|---|
| `peanuts-native-main.zip` | 154,1 MB | source do Peanuts Native; `README.md:8` diz release **0.1.10**; licença **MIT** (`LICENSE`, "Copyright (c) 2026 seedds") |
| `BananaNative-android (1).zip` | 197,7 MB | source do Banana Native (`banananative/`); **MIT**; sem `.git` nem versão gravada (`nxVersion` vem de `-P`, `android/app/build.gradle:34`). Pelo conteúdo é **mais nova que a 0.3.54** (ver §1.e) |
| `eden-master.zip` | 14,6 MB | source do Eden (`eden/`); **GPL-3.0** (`LICENSE.txt`) |
| `PeanutsNative-0.1.10.apk` | 36,0 MB | APK |
| `banana-native-v0.3.54.apk` | 100,1 MB | o "Banana oficial mais novo" em APK |
| `BananaNative-Evolved-0.2.23.16-272-arm64.apk` | 120,8 MB | Evolved antigo (272) |
| `Eden-Android-v0.2.1-standard (1).apk` | 25,0 MB | Eden 0.2.1 |
| `logs.zip` | 24 KB | AYN Thor: `0400486024DEC000-20261203-001028.log` |
| `SWITCH2.zip` | 27 KB | Poco F5: log + digest `…001130` |
| `MKW.zip` | 10 KB | job do Prepare do MKW + `summary.txt` + logcat |
| `pokopia.zip` | 15 KB | job do Prepare do Pokopia (criado na 280) |
| `world.zip` | 48 KB | log de execução do MKW no RedMagic (`…20261202-200530`) |
| `banana.zip`, `peanutsa.zip`, `cherrybug.zip`, `edensetup.zip` | 1,5 / 8,2 / 1,5 / 1,1 MB | prints (Banana, Cherry × Peanuts, bugs do Cherry 290, assistente do Eden) |

Dumps (`Downloads\MKW\`): `DKB ROM` (base + `updates/458752` + `dlc/`), `MKW [ROM]` (só `base/`), `PPP ROM` (só `base/`).

**Faltou:** nada da lista. Observação: não há log do RedMagic para o caso da capa vermelha (§1.f), e o "Banana última release" só existe como source sem número de versão.

---

## 1. Resumo de uma página

| Jogo / aparelho | O que impede hoje | Fonte | Correção | Frente |
|---|---|---|---|---|
| **Zelda no Thor** (A740, driver de fábrica, sem placed maps) | `join_alias` não grava no shadow de proteções que o novo mapa é RW. A junção seguinte lê "só leitura" e reaplica `r--` em 48 MiB de pool que o jogo escreve | [F] `vka_mem.c:1476-1485` contra `:1413` e `:712` | 1 linha: `ps_note(lo, n, PROT_READ|PROT_WRITE)` depois do `mmap` em `join_alias` | A1 |
| **Zelda no Poco F5** (A725, driver 615, Vulkan 1.1) | o replay exige 1.3 e recusa o device; a execução segue com o Vulkan nulo → `pc=0` | [F] log L182, L343; `vka_dev.c:182` | readiness bloqueia (não só avisa) e oferece "Importar driver" (Turnip, Vulkan 1.3) | A2 + B |
| **Mario Kart World** | (1) o dump é a **1.0.0** (main `9e244438…`), não registrada; o perfil é 1.8.0. (2) O Prepare para em `shader_reuse.py`. (3) No RedMagic, SIGSEGV dentro de `vkQueueBindSparse` numa imagem de residência rebaseada no nível 3 | [F] §1.c | dump 1.8.0 (update 917504) pelo usuário; `tools.zip` com `dm/peanuts/**`; nada de imagem de residência rebaseada com só a mip tail | A3, A4, A5 |
| **Pokopia** | só o `shader_reuse.py` ausente; o dump casa com o perfil v655360 | [F] §1.d | `tools.zip` + invalidar o job da 280 | A3 |
| **DK Bananza** | dump base + update 458752 casa com o perfil; nenhum bloqueio conhecido além do `tools.zip` (mesmo passo) | [F] §1.d | idem | A3 |
| **Interface** | linhas encaixadas por título em inglês; as duplicatas de Graphics são os painéis S2 e S1 colados em `MainActivity.java:869-872` | [F] §2.a | dois painéis com chave de console + teste | B |

| Frente | Itens, em ordem |
|---|---|
| **A** (motor e jogos) | A1 Thor · A2 Vulkan 1.1 · A3 `tools.zip` + pasta de build + invalidação de jobs · A4 sparse · A5 `build log`/`SWITCH1` no relatório · A6 perfis novos do Banana · A7 ganhos do Zelda como opcionais |
| **B** (interface) | B1 prefs separadas S1/S2 + migração · B2 dois painéis + teste · B3 tela inicial e engrenagens 1/2 · B4 assistente · B5 Importar driver · B6 PT-BR · B7 capas · B8 Sobre/NOTICE |
| **C** (Switch 1) | host do Peanuts com outro nome, 153 perfis, depois de A3 e B1/B2 |

---

## 2. Seção 1 — Fechar as hipóteses

### 1.a Thor: crash depois de ~13 s

**[F] O que aconteceu, linha a linha do log** (`logs.zip`):
- L212: `placed maps no (range no, alignment 4096)` → o driver não tem `VK_EXT_map_memory_placed`, e o host usa o "exported alias" (`vka_fd_alias.h`, mapeia o fd da memória no endereço do guest).
- Pool `0x429fc58000+0x9596000` colocada em partes: parte 1 (16 MiB), parte 2 (32 MiB) e parte 3 (102 MiB).
- Junção 1: `2 parts joined into one, 0x429fc58000+0x3000000` (48 MiB). Junção 2: `2 parts joined into one, 0x429fc58000+0x9596000`.
- Crash: `addr=0x42a1d18680` (dentro dos primeiros 48 MiB), escrita, `SEGV_ACCERR`. Mapa: `429fc58000-42a2c58000 r--s /dmabuf` e `42a2c58000-42a91ee000 rw-s`, ou seja, **exatamente o segmento da junção 1 ficou só leitura**. `fault dirty: page state 0 … ever protected 0`: o rastreador de sujeira nunca protegeu essa página, por isso nenhum dos 2 tratadores a reconhece.
- As "swaps" sobre o endereço (`run from libnxhost+0x416acc` e `+0x41edb8`) são as duas junções (o `.so` não tem símbolos: `addr2line` devolve `??`; pelo log, são as chamadas registradas por `swap_begin` dentro de `join_alias`). **[H]** que `+0x41edb8` seja `join_alias` e não `place`: confirmar com o `.so` não-stripped da build (`android/host/build/…`).

**[F] Causa no código** (`dm/gfx/vk_android/vka_mem.c`):
1. `join_alias` (`:1458`) chama `prot_readonly(pr, npr)` (`:1476`), que vai por `sw_mprotect` (`:263`) e grava `PROT_READ` no shadow (`ps_note`).
2. Em seguida, faz o `mmap(... PROT_READ|PROT_WRITE, MAP_SHARED|MAP_FIXED, ex.fd)` por `syscall` direta (`:1479`), **sem `ps_note`**.
3. `prot_apply` (`:498`) só reaplica runs **diferentes** de RW, então nada corrige o shadow, que fica com `PROT_READ` sobre um mapa que na verdade é RW.
4. Na junção 2, `prot_runs` (`:413-416`) lê do shadow (`DM_VK_PROT_SHADOW=1`, linha 184 do log), recebe `PROT_READ` para os 48 MiB, `prot_apply` aplica `r--` de verdade, e o jogo escreve ali → crash.
5. Comparação: `join` (com placed maps) chama `ps_note(lo, n, RW)` (`:1413`), e `place` no caminho alias também chama (`:712`). Só `join_alias` não chama. O shadow é nosso (comentário `EVOLVED: 287 item 2`, `:248`), então o Banana não tem esse bug.
6. O SKIP_ZERO **não** participa: ele só pula cópia de páginas nunca tocadas (L362). O guarda de file-back da 289 (`DM_MEM_FB_SHADOW_GUARD`, `:254-261`) não cobre esse caso porque a região é dmabuf, não file-backed.

**Correção:** em `join_alias`, depois da linha 1481, adicionar `ps_note(lo, n, PROT_READ | PROT_WRITE);`. Isso não afeta o RedMagic: com placed maps (891.14, `world` L164 `placed maps yes`) o caminho é `join`, que já grava. O Zelda continua igual nos aparelhos que já funcionam.
- Teste unitário: `t_android_protshadow.c` ganha o caso "join alias → join alias" (shadow RW depois da primeira).
- Teste no Thor: Zelda por 30 s, depois 3 min de pausa; repetir 2 vezes. Log: duas linhas `2 parts joined into one` para a mesma pool e **nenhum** `CRASH`; a linha `DM_VK_PROT_SHADOW on: … 0 differences` continua.

### 1.b Poco F5: Vulkan 1.1

- **[F]** Readiness: `FAIL; Adreno (TM) 725, Vulkan 1.1.128 … missing (required): Driver de GPU Vulkan 1.3 …; the player chose Try anyway` (log L66).
- **[F]** O host recusa: `vka_dev.c:182` `[RED] device … is Vulkan 1.1: the replay needs 1.3` (L182). Depois disso as pools não são colocadas (`is not in placed memory`, L183-233) e há um `CRASH … pc=0` (L343), uma chamada por ponteiro nulo de função Vulkan. Ou seja, "Tentar mesmo assim" com Vulkan < 1.3 **sempre** termina em crash.
- **[F] Peanuts:** o host dele é o mesmo `vka_*` (Switch 1 pelo mesmo replay). A busca por `apiVersion` em `android/host/*.c` do Peanuts não acha outro piso. **[H]** que o Peanuts também exija 1.3: confirmar com `grep -n "needs 1.3" dm/gfx/vk_android/vka_dev.c` na source do Peanuts (o arquivo existe na árvore `dm/`).
- **[F] Drivers importados:** o Cherry já carrega driver customizado (`GpuDriver.java`, `DriverLaunch.java`, `nxlaunch.c`, `DM_VK_DRIVER`; `adreno_binder_compat.c:1` cita libadrenotools). O Turnip expõe Vulkan 1.3 no A7xx. **[H]** que funcione no A725: o readiness roda "with the game's environment lines … set before the GPU driver's first device" (L72), então o readiness de um Turnip importado já diria PASS/FAIL. Falta um teste no Poco com `Turnip-v27…` (há zips em `Downloads\MKW`; são **A8xx**, servem para o RedMagic, não para o A725, então é preciso um build A7xx).
- **Proposta:**
  1. Readiness com `Driver de GPU Vulkan 1.3` ausente → o botão "Tentar mesmo assim" **some** (é crash certo, prova acima) e entra "Importar driver" (o mesmo seletor de `DriverActivity`), seguido de "Verificar de novo".
  2. No host, se `vka_dev.c:182` falhar, encerrar com mensagem em vez de seguir até `pc=0`.

### 1.c Mario Kart World

- **[F] Dump:** `MKW [ROM]` tem só `base/` (main, sdk, subsdk0, rtld). Build IDs: main `9e244438c3d8ef1c703a6a85ef99c4f0`, sdk `90ebba18…`, subsdk0 `d39a7a3d…`. O perfil registra **só** `build v0 1.8.0 main=d00e4f39…` (`dm/games/0400C3F00006E000/game.tsv`, igual no Banana). O README do perfil (Banana, `Builds`) diz textualmente que esse dump é a **1.0.0, SDK 19.3.3, "no longer registered … players are told to dump 1.8.0"**. O split deu **11.564** shaders (`MKW/split.log`), e não os 11.602 do perfil, o que é consistente com a 1.0.0.
- **[F] DumpLayout:** sem linha de build que case, o job segue pela regra de build não registrado (o README do perfil liga a `packing.md#a-game-with-several-registered-builds`); o job mostra `version 0, Try anyway` (`summary.txt`).
- **[F] Prepare:** parou só no `shader_reuse.py` (`shaders.log`). Os passos seguintes chamados pelo `PackService`, já tabelados na 291 §3.2, são `rewrite_reuse.py`/`split_reuse.py` (importados pelo `shader_reuse.py`, também ausentes) e, sob condições, `vk_android_upgrade.py` e `ue_ondevice.py` (ausentes, mas não usados pelo MKW). Na source do Peanuts o arquivo existe: `dm/peanuts/reuse/shader_reuse.py`.
- **[F] Esparso no RedMagic** (`world.zip`, A830, 891.14, sparse completo L140):
  - L735: `driver's tile (16384x16384, flags 0x4) is not NVN's 512x512: dense images instead`.
  - L741: `vkCreateImage -2` para a 31571.
  - L859: a última linha antes do crash é **`sparse residency image: serial 31568 1024x1024 layers 68 levels 3+9 format 0x50 … 1 levels by tile`**, uma imagem de residência **rebaseada no nível 3** (`base`=3, `vka_tex.c:635`) com só 1 nível em tiles e 8 na mip tail.
  - L860: `CRASH … vulkan.adr891.so … qglinternal::vkQueueBindSparse`, leitura em `0x8`.
  - Isso fecha a 291 §4.3: é a opção (a), mip tail ou bind de imagem rebaseada, e não a textura escrita pela GPU (as `sparse GPU-written` 33892/33894 já tinham feito bind sem problema, L824-843).
- **[F] Banana:** `vka_sparse.c` do Banana é idêntico ao nosso, salvo 1 linha nossa (`vka_submit_flush_locked`, 277). Como o `vka_tex.c` difere, o rebase precisaria ser comparado, mas o README do Banana para o MKW só documenta runs da **1.8.0** no Adreno 840 (Honor). **Nada no Banana trata o MKW de forma diferente no Adreno**: mesma residência e mesmo `dense_floor`.
- **Correção proposta [H até testar]:** em `vka_tex.c:599`, recusar residência quando `base > 0` e `ntl - base <= 1`, isto é, a imagem rebaseada que seria quase só mip tail. Ela vai para o denso limitado, que já existe (`:525-527`). Custo: 94 MiB por array (o mesmo número de espaço que a residência reservava), sem reduzir a qualidade (a imagem densa começa no mesmo nível). Para confirmar sem código novo: MKW 1.8.0 com `DM_VK_SPARSE_RES=0` no env.txt; se não crashar, a hipótese do bind está confirmada.
- **[F] Memória e tempo dos shaders:** o split levou 11 min 41 s e a reescrita 3 min 22 s (`job.json`). O Banana dá 3 min para a tradução no Mac com `J=10` (README do perfil, `Android shader library`). Plano de workers no RedMagic: 4 workers, 4 chamadas do tradutor (`summary.txt`). **[H]** No celular, 11.602 shaders a ~64 por chamada × 4 em paralelo: na ordem de 15–30 min, e a biblioteca final tem ~167,5 MB (`dmsh_vk.lib`, README). Medir no próximo Prepare pelo `shaders.log` (`progress … translate`).
- **[F] Textos do relatório:**
  - `"Peanuts Native build log of …"` está fixo em `BuildLogShare.java:276`.
  - `"the game folder and its folders: " + gd` vem de `BuildLogShare.java:168-174`, com `gd = PeanutsPrefs.gameDir(c)`, a pasta de jogos **do painel Peanuts** (no RedMagic, `/storage/emulated/0/SWITCH1`). O job do MKW está em `SWITCH2/…-work`, por isso o relatório diz "looked in … SWITCH1" e mesmo assim acha o job pela lista do launcher.
  - Correção: título "Cherry Native — log do Prepare"; a busca usa a pasta do console do TID (S2 para `0400…`).
- **[F] A execução no RedMagic não tinha biblioteca de shaders:** L401 `no shader library at <sdcard>/SWITCH2/0400486024DEC000-work/0400C3F00006E000/pack/shaders/...` → é o bug da pasta de build (291 §2.1) em ação.

### 1.d Pokopia e Donkey Kong Bananza

| Dump | Formato | Build ID main | Perfil (`game.tsv`) | Casa? | Falta para o Prepare |
|---|---|---|---|---|---|
| `PPP ROM` | pasta, só `base/` (update mesclado) | `76a489f3bd3642fa5e18bd83d32c98ba`, sdk `cc7da00d…`, subsdk0 `9646a69c…` | `build v655360 main=76a489f3… subsdk0=9646a69c… sdk=cc7da00d…` | **sim, os 3** [F] | `shader_reuse.py` (job criado pela **280**, "Banana Native test evolved-v0.2.12": `pokopia/split.log`); invalidar o job |
| `DKB ROM` | pasta: `base/` (main `a1dd7480…`) + `updates/458752/` (main `e25c90c1…`) + `dlc/` | update `e25c90c1c136638885659fd55bf8a03b` | `build v458752 main=e25c90c1… sdk=18265dae…` | **sim** pelo update [F]; **[H]** sdk do update: só o main do update foi lido | o mesmo `tools.zip` (§2) |
| `MKW [ROM]` | pasta, só `base/` | `9e244438…` (1.0.0) | só 1.8.0 | **não** [F] | dump 1.8.0 |

**Invalidação de jobs:** o `job.json` guarda `apk.version_code` (MKW: 290; Pokopia: 280, `summary.txt`). Regra proposta: um job com `version_code` menor que a build atual e passo `failed` recomeça do passo `shaders` (não de `split`, que vale para o mesmo `dmsh_chain`). Se o `dmsh_chain` mudou, recomeça do zero.

### 1.e Banana (source mais nova) contra Cherry 290

- **[F] Jogos de Switch 2:** o Banana tem os mesmos 21 perfis `04…` do Cherry **mais `0400D1D02399A000`** (*The Duskbloods Network Test*), marcado como "Provisional … not checked by hand" no próprio `game.tsv`.
- **[F] Jogos de Switch 1 na source do Banana:** 203 perfis `01…` (Cherry: 135; Peanuts: 218 pastas em `dm/games`, 153 no catálogo da release).
- **[F] Diferenças por perfil `04…`** (arquivos diferentes, `diff -rq`): Zelda 4, DKB 6, `04007EF01F8AE000` 6, MKW 3 (README, mais `vk_delta.tsv` e `__pycache__` nossos), Pokopia 3, os outros 0–3. `game.tsv` do MKW, do DKB e do Pokopia: as linhas `build` são **iguais**.
- **[F] Motor:** arquivos diferentes: `dm/host` 185, `dm/gfx/vk_android` 128, `dm/gfx/tools` 34, `dm/tools` 185, `scripts` 13, `android/host` 2. Só no Banana, por exemplo:
  - `vka_guest.c`, `vka_guest_vin.c`, `vka_fg_pace.h`, `vka_pworder.h`, `quad_indirect.comp`;
  - `hle_album.c`, `hle_irs.c`, `hle_jit.c`, `hle_online.c`, `hle_web.c`, `hle_fontll.c`, `hle_audren_svc.c`;
  - `nx_nca.h`, `nx_image.h`, `online/`, `dbfz_aspect.c`.
- **[F] Só no Cherry:** os nossos, como `detail.h`, os testes `t_android_pace30/pacing/protshadow/busywait/gpuclock/memres/poolfast/c0memo/…` e o `vka_protshadow.h`.

| Jogo `04…` | Banana | Cherry | Falta |
|---|---|---|---|
| Zelda OoT `0400486024DEC000` | sim | sim (nossos presets) | — |
| MKW `0400C3F00006E000` | sim (1.8.0) | sim (1.8.0) | dump 1.8.0; `tools.zip`; correção do esparso |
| DKB `040074A01BF12000` | sim | sim | `tools.zip`; 6 arquivos de perfil diferentes a trazer |
| Pokopia `0400A3A01EE4C000` | sim | sim | `tools.zip` |
| Duskbloods NT `0400D1D02399A000` | provisório | **não** | copiar o perfil (sem teste) |
| os outros 16 | sim | sim | trazer os diffs de perfil (0–6 arquivos cada) |

**O que trazer, separado por conflito:**
- *Sem conflito com o Zelda:* perfis (`dm/games/04*`, exceto `0400486024DEC000`), `hle_*` novos, `nx_nca.h`/`nx_image.h`, `vka_guest*.c`, `quad_indirect.comp`, `scripts/` e `dm/tools/` (Prepare).
- *Conflita (revisar à mão; o nosso fica):* `vka_perf.c`/`vka_present*` × `vka_fg_pace.h` (**pacing**); `vka_dev.c` (presets, ADPF, piso de GPU); `vka_mem.c` (**RAM saver**, shadow, SKIP_ZERO); `vka_exec.c` (`vka_pworder.h`); `vka_worker.c`; `dm/games/0400486024DEC000/*` (não importar).
- **[H]** A lista de commits do Banana não existe (zip sem `.git`); a granularidade possível é por arquivo, com `diff` de 3 vias contra o ancestral comum. O ancestral é o `tools.zip`/source da 0.3.54 (APK disponível; o source da 0.3.54 não foi entregue).

### 1.f Capas

- **[F] Ordem atual** (`CoverArt.java:29-33`): personalizada → ícone do NACP do arquivo (`LibraryScanner.icon`) → Nintendo Europe → tile com letra. O cache é `files/icons/<TID>` (`PeanutsPrefs.iconsDir`).
- **[F] A busca online só aceita resultado com "switch 2" em `system_names_txt`** (`CoverArt.java:78-81`), então todo título de Switch 1 fica sem capa online.
- **[F] Dumps em pasta não têm `control.nacp`** (MKW, DKB e PPP só têm `exefs/` e `romfs/`), então só resta a busca online, que depende do **nome**. O nome vem do perfil (`game.tsv name`).
- **RedMagic, cartão vermelho sem capa e sem nome — [H]:** o cartão vermelho sem texto é o tile de reserva desenhado antes da resolução do nome e da capa. Candidatos no código:
  - (1) `online` desligado em `cherry_covers` (`:45`);
  - (2) `fetchOnline` devolveu false porque o nome estava vazio (`:69`);
  - (3) o arquivo em `icons/` existe com 0 bytes ou corrompido de uma versão antiga, e o cache impede nova busca ("each is fetched once", `:33`).

  Sem log do RedMagic não dá para separar. Para confirmar: o logcat filtrado por `peanuts` com `cover online:` e a listagem de `Android/data/<pkg>/files/icons/`.
- **Correção:**
  1. Cache com validação: decodificar; se falhar ou tiver 0 bytes, apagar e buscar de novo.
  2. O filtro de console vem do TID: `0100…` → `"nintendo switch"` sem "2"; `0400…` → "switch 2".
  3. O nome usado na busca vem do perfil (sempre existe para títulos suportados), e não do arquivo.
  4. O tile de reserva mostra o nome do perfil.

  Assim todo jogo com perfil tem capa (oficial) ou, no mínimo, nome. Isso respeita a regra das três fontes (nunca tinfoil).

---

## 3. Seção 2 — Interface

### 2.a Peanuts 0.1.10 contra Cherry 290

**[F] A tabela de páginas do Peanuts** (`peanuts/android/app/src/main/java/dev/peanuts/ui/SettingsSections.java:55-97`):

| Página | Grupos e linhas |
|---|---|
| Library | Folders (Game folder, Update and DLC folder, Build folder, Frontend pictures, Frontend folder, Add folder, Folders, Rescan); Builds (Only while charging, Overnight); Space (Load NSP / XCI directly, Free up space, Storage); Play time (Played) |
| Console | Keys and firmware (Keys, Firmware); Clock (Time of day) |
| Graphics | Driver (GPU driver); Picture (Console mode, Resolution, Resolution scale, Upscaler, FSR sharpness, CRT filter, Dynamic resolution); Speed (Frame rate cap, Frame generation, Use fast cores, Overlay) |
| Controls | Buttons (Button mapping); Touch (On-screen controls, Show / hide button); Controller (Controller: in-game panel, Quick menu button, Rumble) |
| Screens | Second screen (Bottom screen, Games without a companion, Swap screens); Companion (3 linhas); TV; Display (Screen rotation, Keep the screen on while preparing) |
| Users | Users, Miis, amiibo, amiibo pictures |
| App | Look (Home view, Theme); Feel (Haptics, Motion, Sounds); Pop-ups (6); In-game panel (Mods tab); Updates (App update, Check for updates, Changelog, Build kits, Mod kits); Extras (Smooth Experience, Start screen, Preparing graphics notice, Graphics driver notice, Play with other apps' sound) |
| Help | Readiness check, Graphics self-test, Questions and answers, Share log |
| Developer | Advanced, Tester settings, ADB control (debug), Developer view |
| About | — |

**[F] Configurações por jogo do Peanuts** (`dev/nxnative/android/GameSettings.java`): 3D scene, Advanced switches, Aspect ratio, Background pipelines, Button mapping, CRT filter, Classic render passes, Display, Dynamic resolution, Extra environment, FSR sharpness, Frame rate cap, Full game speed, Full vegetation, GPU driver, GPU timing, Game language, Hidden layers off, Hold 60 fps, Instanced draws, Link Play, Motion clarity, Motion sensitivity, Pause on return, RAM saver, Resolution, Rumble, Switch 2 Edition, Time of day, Upscaler, Use fast cores, Window, amiibo.

**[F] O Cherry 290 vem do Peanuts** (mesmo pacote `dev.peanuts.ui`): `diff -rq` dá 98 diferenças entre os dois diretórios `ui`.
- Só no Peanuts: `AmiiboShow`, `Backdrop`, `BuildSteps`, `BuildsPage`, `CardRooms`, `CoverMarks`, `CustomTheme`, `DeviceScreens`, `FlipCovers`, `GameArt`, `GamePictures`, …
- Só no Cherry: `AutoCover`, `BuildPort`, `CoverArt`, …

**[F] Causa das linhas fora do lugar ou que somem:** o encaixe é feito pelo título em inglês (291 §5.2; `SettingsSections.java:155`). No PT-BR o título vem de `Tx.s(R.string…)` traduzido e não casa, então a linha cai em "More" ou na página App.

**[F] Causa das duplicatas de Graphics** (corrige a 291 §5.2, que apontou linhas mortas): `GameSettings.java:389/397/417` estão dentro de `if (true) {} else …` (`:386`, `:403`) e nunca rodam. As duplicatas reais (print `cherrybug/…001413`) são:
- `MainActivity.java:869-870`: `Ui.section("Switch 2")` + `GameDisplay.globalRows(this, false, …)` → **Resolution/Upscaler do Switch 2** (chaves `res_factor`, `upscaler`, `op_mode`, `vrs_rate`, sem prefixo; `GameDisplay.java:369-389`);
- `MainActivity.java:871-872`: `Ui.section("Switch 1")` + `GameDisplay.globalRows(this, true, …)` → **as do Switch 1** (as mesmas chaves com prefixo `s1_`).

Os cabeçalhos "Switch 2" e "Switch 1" não estão na tabela de páginas, então as linhas perdem o grupo e aparecem lado a lado em "Picture". "Mode" e "VRS" não casam com nenhum título e caem fora da página.

**O que trazer e adaptar:**
- **Trazer como está:** a estrutura de `SettingsSections`/`SettingsPage`/`SettingsSearch`, `DeviceScreens`, `BuildsPage`, `CustomTheme` e as páginas Users e Screens.
- **Adaptar:**
  - o tema (fundo de cerejas, `BackgroundFlow`) e o ícone `peanut` → cereja;
  - o botão amarelo (o primeiro botão do topo no print `…234457`) → ícone de cereja ou removido;
  - o Sobre fica o nosso (`AboutPage`/`AboutData`).

### 2.a2 Dois painéis separados

1. **Painel Switch 1 (motor Peanuts, só `0100…`):** as páginas Library, Console e Graphics da tabela acima, e Advanced/Tester do Developer. Por jogo: a lista do Peanuts, menos as linhas de Switch 2 (Switch 2 Edition).
2. **Painel Switch 2 (motor Cherry, só `0400…`):**
   - **[F] Banana global** (`MainActivity` do Banana): GPU driver, Resolution, Upscaler, FSR sharpness, Dynamic resolution, Frame rate cap, Frame generation, Use fast cores, Display, Picture size, Overlay, Time of day, Folders, Preparing, Prepare again, Import/Export pack, Update shaders automatically, Building shaders label, Readiness check, Graphics self-test.
   - **[F] Banana por jogo:** GPU driver, Resolution, Window, 3D scene, Upscaler, Game upscaler (DLSS), Screen scaling, Screen sharpness, FSR sharpness, Dynamic resolution, Frame rate cap, Hold 60 fps, Full game speed, Full vegetation, Keep GPU clock up, RAM saver, RAM saver: Strong, Fast FP16 shader math, Classic render passes, Instanced draws, Background pipelines, GPU timing, Hidden layers off, Shaders, Shaders while playing, Advanced switches, Extra environment, Switch 2 Edition, Aspect ratio, Game language, Motion clarity, Link Play.
   - **Nossas:**
     - Mode, Resolution factor, Upscaler e VRS (`GameDisplay`);
     - presets Fidelity/Performance/Low End (`Prefs.zelda()`, `Prefs.java:343`);
     - 30/60 e Manter 60 (`DM_FPS_LIMIT`, `DM_FPS_HOLD60`), piso de GPU automático, RAM saver, `DM_DIAG_LEVEL`;
     - Zelda Advanced (`DM_DETAIL`, `DM_OOT_*`: `GameSettings.java:467`) e experimentais (`ExperimentalOpts.java:18`).
3. **Cada linha de hoje:**

| Linha | Arquivo:linha | Chave | Liga no motor | Painel |
|---|---|---|---|---|
| Mode / Resolution / Upscaler / VRS (1º bloco) | `MainActivity.java:870` → `GameDisplay.java:380-385` | `op_mode`, `res_factor`, `upscaler`, `vrs_rate` | `DM_OPMODE`, `DM_GRAPHICS_SCALE`, `DM_RES_SCALE`, `DM_VK_NDSR`/`FSR`, VRS (`GameDisplay.java:177-196`) | **S2** |
| idem (2º bloco) | `MainActivity.java:872` | `s1_op_mode`, `s1_res_factor`, `s1_upscaler`, `s1_vrs_rate` | `s1Env` | **S1** |
| Frame rate cap | `MainActivity.java:873` | `fps_cap` global | `DM_FPS_LIMIT` | hoje **os dois** → separar |
| FSR sharpness / Dynamic resolution / Frame gen / Display / Picture size | `:891-904` | globais | `DM_VK_FSR_SHARP`, DRS, `DM_LSFG*`, stretch | hoje **os dois** → separar |
| Use fast cores | `:877` | `pin_threads` | afinidade | hoje **os dois** → separar |
| Rumble / Xbox labels / Button mapping / On-screen controls / Rotation / Show-hide | `:845-888` | globais | entrada | **App** (nenhum env de motor) |
| Upscaler antigo (oculto) | `MainActivity.java:889-890` (`GONE`) | `GameUpscaler` | — | remover |
| Resolution antiga (oculta) | `:867-868` (`GONE`) | — | — | remover |

4. **Armazenamento separado:**
   - Hoje existe um só `SharedPreferences` ("launcher", `Prefs.of`) para S1 e S2, separados apenas pelo prefixo `s1_` em quatro chaves.
   - Proposta: três arquivos, `settings_s2`, `settings_s1` e `settings_app`, cada um com uma classe de acesso (`S2Prefs`, `S1Prefs`, `AppPrefs`). O `Prefs` antigo passa a ser só uma ponte de leitura durante a migração.
   - **Migração** (uma vez, flag `prefs_split_v1`):
     - cada chave global de motor sem prefixo é copiada para `settings_s2`;
     - cada `s1_*` é copiada para `settings_s1` sem o prefixo;
     - as chaves por jogo `…@<TID>` vão para o arquivo do console do TID;
     - as de App vão para `settings_app`.
   - O "launcher" original **não é apagado** (rollback). O teste JVM compara antes e depois chave a chave.
5. **Tornar a mistura impossível:**
   - Cada `Row` ganha `Console console` (`S1`, `S2` ou `APP`) no construtor, obrigatório e sem default.
   - `SettingsPage` é construída com o seu `Console` e lança `IllegalStateException` ao receber linha de outro.
   - `APP` não pode tocar em nenhuma chave dos arquivos `settings_s1`/`settings_s2`: a escrita passa por `S1Prefs`/`S2Prefs`, que exigem um `Console` igual.
   - O encaixe usa o `@StringRes id`, não o texto (291 §5.3).
   - **Teste que pega antes do APK:** `SettingsSplitJvmTest`, rodando no `check` do Gradle:
     - (a) instancia os três painéis e falha se um título/`StringRes` aparecer em mais de um;
     - (b) falha se uma linha `APP` produzir uma linha `DM_*`/`PN_*` no env;
     - (c) falha se o painel S2 tiver linha cuja chave exista em `settings_s1`.

### 2.a3 Otimizações do Zelda para outros jogos

Gates pelo TID do Zelda (291 §2.2, [F]). A classificação:

| Otimização | Onde | Específica do OoT? | Proposta | Risco / teste (MKW, DKB, Pokopia) |
|---|---|---|---|---|
| Presets fid30/perf60/low30 + busy-wait | `vka_dev.c:157` | os valores são do OoT (resolução, VRS) | **só Zelda**; o busy-wait vira opção por jogo | busy-wait aquece; 30 s por jogo com e sem, olhar `[longframe]` e a temperatura |
| VRS de passes quentes | `vka_dev.c:254`, `DM_VK_OOT_HOTPASS_VRS`, `DM_VK_VRS_EXCLUDE_FS` | **sim** (lista de shaders do OoT) | só Zelda | — |
| Piso de GPU (`DM_VK_GPU_FLOOR_MODE`) | `vka_dev.c:1642` | não (KGSL genérico) | já é genérico (os outros usam 1) | — |
| push delta, CS retile, GSR2 | `vka_draw.c:1914/3914/3973` | push delta e retile: genéricos **[H]**; GSR2: genérico | opcional por jogo, desligado | imagem errada; screenshot comparado |
| consulta de oclusão, chunk pass | `vka_exec.c:258/1099` | chunk pass: passes do OoT **[H]** | só Zelda até ler o código | — |
| ADPF span/por thread, fid30 | `vka_perf.c:265/291/474/663/828` | não (Android ADPF) | **opcional por jogo, ligado no preset 30** | o pacing do Zelda não muda porque o gate fica `||`; testar `[pace]` no DKB a 30 |
| Pacing 30 com reancoragem (290) | `DM_VK_PACE30_*` (log L183) | não | já vale para todos (`(default)`) | — |
| NaN guard | `vka_shader.c:527` | shader do OoT | só Zelda | — |
| 2 workers a 30 FPS | `vka_worker.c:63` | não | opcional por jogo | travadas; 30 s por jogo |
| Shadow de proteções, SKIP_ZERO, fb guard | `vka_mem.c:248-262` | não (já global) | já global; **corrigir o bug do Thor (§1.a)** | — |

**[H]** As linhas marcadas [H] precisam da leitura das funções gateadas (o critério é "lê endereço ou hash de shader do OoT?"). Isso fica para o primeiro item da A7 e não muda o Zelda, porque o gate vira `zelda || opt_in(TID)`.

### 2.b Assistente do Eden

- **[F]** `SetupFragment.kt` (569 linhas), `SetupAdapter.kt`, `model/SetupPage.kt`, `SetupWarningDialogFragment.kt`, `layout/fragment_setup.xml` e `page_setup.xml` (com variante `w600dp`).
- Páginas: permissões (`:108`), dados do emulador com Keys, Firmware, Lossless e Games (`:152`) e Done (`:264`). Cada botão tem `buttonState`, `hasWarning`/`isUnskippable` e os textos de aviso.
- No Próximo, os avisos não vistos são juntados num `SetupWarningDialogFragment` (`:330-372`); `isUnskippable` bloqueia.
- **[F] Licença:** o Eden é **GPL-3.0**; Cherry, Banana e Peanuts são **MIT** (corrige a 291 §6.5, que tinha dito GPL). Copiar os `.kt` tornaria o APK GPL-3.0.
- **Proposta:** reimplementar em Java no estilo do app (um `SetupActivity` com `ViewPager2`), copiando **o fluxo**, não o código:
  1. boas-vindas;
  2. permissões (armazenamento e notificações);
  3. **Switch 2:** importar `.nup` ou escolher a pasta (sem keys);
  4. **Switch 1:** Keys, Firmware, pasta e Updates/DLC, com **Pular** e aviso agregado ("Sem keys e firmware os jogos de Switch 1 não abrem; dá para configurar depois em Configurações › Switch 1 › Console");
  5. pronto.

  A flag `setup_done_v2` fica em `settings_app`. Quem já tem a flag antiga `setupDone` (`PeanutsPrefs`) pula o assistente.

### 2.c Navegação nova

- **Topo da tela inicial:** cereja (logo) | engrenagem "1" | engrenagem "2" | hambúrguer. O botão banana (print `…234457`) sai.
- Cada engrenagem abre `SettingsActivity` com `console=S1|S2`. O hambúrguer mostra os três grupos, e "App" abre `console=APP`.
- **Importar driver:** em S2 › Graphics › Driver (o `DriverActivity` atual) e no diálogo "Driver da GPU" do jogo. Hoje ele lista só "Recomendado (System)" e "Sistema"; a correção acrescenta os drivers importados e o item "Importar driver…".
- **Página App sem nada de motor:** Controls, Screens, Users, App, Help e Developer (só adb e visão de desenvolvedor). "Advanced" e "Tester settings" geram env, então vão para o painel do console.

### 2.d Strings

- **[F]** Em inglês no código:
  - "Set up your games", "Show my games", "Keys/Game folder/Updates & DLC/Firmware" (print `…234457`);
  - "Graphics"/"Settings", "For every game. A game's own settings come first." (`SettingsSections.java`, `DEFAULTS`);
  - `TITLE_MODE/RES/UPSCALER/VRS` (`GameDisplay.java:58`);
  - `"Finishing graphics setup…"`/"Cancel" (`ShaderCapture.java:67,75`);
  - "Peanuts Native build log" (`BuildLogShare.java:276`).
- **Como garantir PT-BR sem a conversão automática da 289:**
  - à mão, por arquivo, com `R.string` em `values/` (inglês) e `values-pt-rBR/`, só em classes que já importam `R`/`Tx`, nunca o `Words.s` (que quebrou `ShaderCapture`, que não enxerga a classe);
  - **teste de lint:** um script em `scripts/` que falha se `new Ui.Setting(...,"<literal>"` ou `setText("<literal>")` aparecer em `dev/peanuts/ui` ou `dev/nxnative/android`, e um teste JVM que falha se uma chave de `values/strings.xml` faltar em `values-pt-rBR`.

### 2.e Licenças

- **[F]** Peanuts (MIT), Banana (MIT), nxnative (MIT, a base), Eden (GPL-3.0; não copiar código).
- **No Sobre:** os créditos e o texto MIT de cada projeto (seedds/nxnative, Banana Native, Peanuts Native), as versões incorporadas (Peanuts 0.1.10, Banana source de 02/12/2026), e, se algum asset do Eden for usado, a GPL-3.0 com o link do código.
- **No `NOTICE`:** a mesma lista.
- **Nos arquivos copiados:** manter o cabeçalho de copyright.

---

## 4. Seção 3 — Plano dividido

### Frente A (branch `def-a` a partir de `d5b6548edd`)

| # | Item | Arquivos | Risco | Teste no celular (com pausa de 3 min entre execuções) | Log a conferir |
|---|---|---|---|---|---|
| A1 | `ps_note` em `join_alias` | `vka_mem.c`, `tests/t_android_protshadow.c` | baixo | Thor: Zelda 30 s × 2 | 2 junções na mesma pool, sem `CRASH` |
| A2 | Vulkan < 1.3: o host encerra com mensagem | `vka_dev.c:124,182`, `nxlaunch.c` | baixo | Poco: abrir o Zelda com o driver do sistema | saída limpa, sem `pc=0` |
| A3 | `tools.zip` com `dm/peanuts/**` + teste que roda os scripts referenciados; pasta de build por console (291 §2.3); invalidação por `version_code` | `build.gradle:462-477`, `PackService.java`, `EvolvedMigration.java`, `PeanutsPrefs.java` | médio | RedMagic: Prepare do Pokopia (retomar), depois do DKB | `shaders.log`: `progress … translate`, sem `FileNotFoundError`; pasta `SWITCH2/<TID>/…` |
| A4 | Esparso: sem residência para imagem rebaseada só com mip tail | `vka_tex.c:599` | médio | RedMagic: MKW 1.8.0 por 60 s | sem crash em `vkQueueBindSparse`; `dense from level 3` |
| A5 | Relatório do Prepare: título e pasta do console | `BuildLogShare.java:168-176,276` | baixo | gerar o zip de log | "Cherry Native"; "SWITCH2" |
| A6 | Perfis e motor novos do Banana sem conflito (§1.e) | `dm/games/04*` (exceto o Zelda), `dm/host/hle_*`, `dm/tools`, `scripts` | médio | RedMagic: DKB e Pokopia 30 s cada | sem `[RED]` novo |
| A7 | Ganhos do Zelda como opcionais por jogo | `vka_perf.c`, `vka_worker.c`, `vka_draw.c`, `game.tsv` (chaves novas) | médio | DKB 30 s com e sem | `[pace]`, `[longframe]` |

### Frente B (branch `def-b` a partir de `d5b6548edd`)

| # | Item | Arquivos | Risco | Teste | Print |
|---|---|---|---|---|---|
| B1 | Prefs em 3 arquivos + migração + JVM test | `Prefs.java`, `GameDisplay.java`, novos `S1Prefs`/`S2Prefs`/`AppPrefs`, `jvmtest/…` | médio | atualizar por cima da 290 e abrir o Zelda | preset e resolução preservados |
| B2 | Painéis com `Console` + `SettingsSplitJvmTest` + encaixe por `StringRes` | `SettingsSections.java`, `SettingsPage.java`, `MainActivity.java:845-904` | médio | as três páginas | sem "Resolution" duplicado |
| B3 | Tela inicial só com jogos (sem "Set up your games"); engrenagens 1/2; hambúrguer | `StartView.java`, `Library.java`, `AppScreens.java`, layout | baixo | rolar a biblioteca | o jogo importado aparece |
| B4 | Assistente (fluxo do Eden, código próprio) | novo `SetupActivity.java`, `res/layout` | baixo | limpar dados, abrir | 5 telas, aviso ao pular |
| B5 | Importar driver no jogo e em Graphics | `DriverActivity.java`, `GameSettings.java` (diálogo do driver) | baixo | importar o zip do Turnip | o driver aparece na lista do jogo |
| B6 | PT-BR à mão + lint | `values*/strings.xml`, `dev/peanuts/ui/*` | baixo | trocar o idioma | sem inglês |
| B7 | Capas (§1.f) | `CoverArt.java`, `LibraryScanner.java` | baixo | MKW/DKB/PPP em pasta | capa ou nome em todos |
| B8 | Sobre/NOTICE | `AboutData.java`, `NOTICE` | baixo | abrir o Sobre | créditos MIT |

### Posse de arquivos

| Frente A só | Frente B só |
|---|---|
| `dm/**`, `scripts/**`, `android/host/**`, `android/app/src/main/cpp/**`, `android/app/build.gradle` (só o bloco `nxPackTools`), `PackService.java`, `Ondevice.java`, `BuildLogShare.java`, `EvolvedMigration.java`, `PeanutsPrefs.java` | `dev/peanuts/ui/**`, `MainActivity.java`, `GameSettings.java`, `GameDisplay.java`, `Prefs.java`, `SidePanel.java`, `DriverActivity.java`, `res/**`, `jvmtest/**` de UI, `AboutData.java`, `NOTICE` |

Conflitos inevitáveis:
- `PeanutsPrefs.java`: A edita a pasta de build; B lê `gameDir` pelo novo `S1Prefs`. **A edita; B espera** e acessa só pela API `PeanutsPrefs.buildDir(console)`, criada por A.
- `GameActivity.java`: B não toca nele. As novas chaves de env são lidas por A através da ponte `Prefs` (B mantém a assinatura antiga).

### Etapa C (Switch 1), depois de A3 + B1/B2

1. Host do Peanuts com outro nome (`libnxhost_s1.so`, `libnxlaunch_s1.so`) e as libs `_s1` que diferirem (291 §6.2).
2. `Native.load` decide pelo TID.
3. `tools.zip` com os 153 perfis do catálogo.
4. Tradutor Maxwell para `0100…` (`dmsh_build.py:504-508`).
5. O painel S1 liga o env do motor S1.

Teste: Thor, Super Mario Odyssey 30 s (o Peanuts 0.1.10 foi testado nesse aparelho com Turnip, README `:199`).

### Junção

1. Fazer merge de `def-a` em `def-int` e depois de `def-b`.
2. Conferir:
   - `check_jni.py`;
   - JVM tests (`SettingsSplitJvmTest`, migração);
   - `t_android_protshadow`;
   - grep de que nenhum `DM_*` sai de linha `APP`.
3. Um APK.
4. Rodada curta nos três aparelhos:
   - RedMagic: Zelda, MKW e DKB;
   - Thor: Zelda;
   - Poco: readiness com Turnip importado.

---

## 5. O que ficou sem confirmação

| Item | Falta |
|---|---|
| `libnxhost+0x41edb8` = `join_alias` | o `.so` não-stripped da 290 (`addr2line`) |
| O Peanuts também exige Vulkan 1.3 | `grep "needs 1.3"` em `dm/gfx/vk_android/vka_dev.c` da source do Peanuts |
| Turnip no A725 | um driver Turnip A7xx (os zips em mãos são A8xx) + readiness no Poco |
| A correção do esparso evita o crash | execução do MKW **1.8.0** no RedMagic com `DM_VK_SPARSE_RES=0` (e depois com A4) |
| Tempo e memória do passo de shaders do MKW no celular | um Prepare do MKW 1.8.0 com A3 |
| Capa vermelha sem nome no RedMagic | logcat (`cover online:`) e a listagem de `files/icons/` |
| sdk do update do DKB | ler o build ID de `updates/458752/exefs/sdk` |
| Commits do Banana desde a 0.3.54 | source da 0.3.54 ou o repositório com histórico |
| Itens [H] da tabela §2.a3 (genéricos ou do OoT) | ler cada função gateada no início da A7 |
