# Auditoria "too much": o que o Cherry faz a mais que o Banana no Zelda

**Base:** Cherry `fix-293@84fa612`, Banana Native 0.3.54 (`a6c6983c9f18`, a mesma build dos logs do Banana).

**Material:** os 9 logs da Kokiri Forest:
- 12 Pro com o driver 891.14;
- 10 Pro com a 293.

**Método:**
- comparação das chaves `DM_*` lidas no código dos dois (`dm/gfx`, `dm/host`, `android/host`, `android/app`): o Cherry lê **124 chaves que o Banana não tem**;
- comparação do ambiente que cada launcher passa ao Zelda;
- leitura das linhas `[m] frames`, `on-screen`, `adpf`, `busy wait`, `mesh emu cond` e `occlusion` de cada log.

O que não tem prova direta está marcado como **hipótese**, com o teste que confirma.

> **Correção do ponto de partida (pelos logs):** o Banana também perde quadros.
> - No `bananaoficial30fpsmeshshaders`, 45 das 51 janelas têm 0 quadros perdidos, mas há janelas com 3, 4 e **11 perdidos (p99 116 ms)**.
> - O "Cherry sem busy-wait e sem reancoragem" (`busywait12pro`) **não** tem pares perto de 0: são 0 a 18 por janela (4,1,0,0,0,0,2,11,6,12,18,10,11,9,12,6,8,4,14,18,2,17,10,0,0). Só as últimas janelas zeram, e nelas a fila tem `ready frames mean 1.70`.
> - O padrão de pares do Fidelity padrão (`fidelity12pro`) é bem pior: 0 a 41 por janela, com mediana em torno de 20.

---

## 1. Resumo: os 5 maiores suspeitos, em ordem de impacto

1. **O "gate" de pacing da 288/289 (`DM_VK_PACING=1`), que esvazia a fila no 30 FPS.**
   - **Mecanismo:** o início do quadro do jogo espera até o slot do vsync menos o lead p90 e a folga (`vka_pacing.h:65-69`, `pb_gate`).
   - **Objetivo do desenho:** nenhum quadro pronto na fila (`vka_pacing.h:4-6`). O log confirma: `ready frames mean 0.03–0.14, max 1` em todas as janelas do Fidelity.
   - **Por que falha no 12 Pro:** a GPU do Fidelity tem **p90 de 29–43 ms**, acima do período de 33,3 ms (`pace up to …`). Sem nenhum quadro de reserva, cada pico acima de 33 ms vira um quadro de 50 ms na tela.
   - **Origem do par:** o quadro seguinte foi pedido no grid antigo (`want = last_desired + period`, `vka_present.c:1248`) e sai cerca de 17 ms depois do atrasado.
   - **O Banana não tem esse gate:** a chave `DM_VK_PACING` não existe no Banana, então a fila dele absorve os picos.
   - **Prova cruzada:** no `busywait12pro`, quando a fila sobe para 1,70 quadro, os pares vão a 0 e a latência sobe. Isso explica os 98 ms.

2. **A reancoragem do 30 (`DM_VK_PACE30_REANCHOR`, 289 A e 290 item 3) chega tarde.**
   - **Mecanismo:** ela reage ao tempo **mostrado** do quadro atrasado, que pelo próprio comentário do código chega 2 a 3 quadros depois (`vka_pacing.h:55`). O remendo da 290 (`pc30_sub`) só age quando a **entrega** ao present atrasou (`prev_sub > prev_asked`).
   - **Quando não cobre:** se o atraso é da **GPU** depois da entrega (o caso do 12 Pro, com GPU p90 acima de 33 ms), nada reage a tempo e o par acontece mesmo assim.
   - **O que ela faz na prática:** com o gate ligado, só move o grid depois do estrago. Por isso desligá-la sozinha muda pouco; o que zera os pares é a fila encher.

3. **ADPF por thread e o modo período do Fidelity (`DM_VK_THREAD_ADPF`, `DM_VK_FID30_ADPF`), que reportam menos trabalho do que o real.**
   - **Mecanismo:** no `fidelity12pro`, a sessão `graphics-pipeline` (2 threads, aceita) reporta `reported 23.80 ms` com `span 32.96` contra o alvo de 33,33. O sistema conclui que há folga e baixa o clock.
   - **Efeito medido:**
     - `replay core MHz p50 2880 min 1267`;
     - CPU MHz 1267/3225 no fim;
     - gravação de 20–21 ms, contra 15–16 ms no `291fidel` com as duas chaves desligadas.
   - **Distinção importante:** a queda do **máximo** (5011, depois 4723 e por fim 3340 MHz, com `thermal 1`) é térmica e aparece também no Banana (`throttle yellow … 2880/5011`). A queda do valor **atual** abaixo do máximo vem do ADPF.

4. **Busy-wait em modo 2 (sempre ligado) no Fidelity (`DM_VK_BUSY_WAIT`, 282/283).**
   - `vk-replay` e `vk-enc` giram em vez de dormir (`vka_perf.c:465-475`). O log registra `spun 4.92 ms a frame, 14.8 % of one core` no início e 1,62 ms (4,7 %) no fim.
   - É CPU queimada a cada quadro, que contribui para o calor e para a queda térmica do teto. O Banana não tem a chave.
   - **Ganho:** nenhum mensurável no 12 Pro. A espera que ele corta é de "slot" (o slot de command buffer). Com a GPU p90 acima de 33 ms, girar não traz o quadro mais cedo.

5. **A grama branca com mesh: o modo condicional da emulação de mesh (`DM_VK_MESH_EMU_COND=1`, 276) junto com a oclusão de latência 1 (`DM_VK_OCC_LATENCY=1`, 282).** Hipótese forte; o teste está na seção 4.
   - **O que só o Cherry faz:** a look-ahead da emulação **atravessa** as condições de render (`vka_exec.c:2224`) e prepara antecipadamente, num lote, o compute dos draws condicionais (`vka_exec.c:2207-2211`).
     - Cherry: `conditional draws prepared 5953, run 5953, skipped by their condition 0`, com lotes de 5,4 draws.
     - Banana: `look-ahead stops … render condition 20.5` por quadro, com lotes de 2,2.
   - **A condição vem de dados velhos:** ela é resolvida na CPU com a contagem **do quadro anterior** (`DM_VK_OCC_LATENCY=1`, `vka_exec.c:355-357`).
   - **Hipótese:** um draw hoisted lê a entrada da arena de mesh preparada para outra ocorrência, ou com dados de oclusão de um quadro atrás, e o resultado é a folhagem piscando.
   - **Por que o VRS e o NaN guard são menos prováveis:**
     - o VRS dos passes quentes está ligado **também sem mesh** (`ue`), e lá não há relato de piscar;
     - o NaN guard (`f6767a426c`) foi criado justamente **contra** folhagem branca e continua ligado.

---

## 2. Inventário: o que o Cherry faz a mais, ativo no Zelda

**Como ler a tabela:**
- **Commit:** o primeiro commit que lê a chave (`git log -S`).
- **Preset:** F = Fidelity 30, P = Performance 60, L = Low End 30. A coluna "chave" é a que desliga o item sem recompilar.
- **Ganho:** o registrado no commit ou nas notas da época. Onde não achei medição registrada, está escrito "sem medição registrada".
- **Efeitos:** (a) estabilidade, (b) calor/clock, (c) latência, (d) imagem.

| Item | Onde | Commit | Preset | Ganho na entrada | Efeito provável | Chave |
|---|---|---|---|---|---|---|
| Pacing de entrada (gate B1) | `vka_pacing.h:33-37,65-69`; `vka_present.c:916` | `ad7d52cd68` (287/288) | F, P, L | 288: o Performance saiu de 29,8 FPS com 150/151 quadros segurando 2 vsyncs (`vka_pacing.h:2-3`) | (a) **piora no 30**: fila vazia, pares (`ready mean 0.03–0.14`); (c) melhora (~59–69 ms contra 98 ms sem ele); (d) nenhum | `DM_VK_PACING=0` |
| Reancoragem do 30 | `vka_pacing.h:46-61`; `vka_present.c:1249-1252` | `5f9519a60a` (289), 290 item 3 | F, L | 289/290: atacar os pares 17+50 do 10 Pro | (a) não resolve atraso de GPU (dado 2–3 quadros atrasado); (c) mantém a latência baixa | `DM_VK_PACE30_REANCHOR=0` |
| Folga do 30 (slack 4, até 8 ms) | `vka_pacing.h:62-76`; `vka_present.c:922,937` | `5f9519a60a` | F, L | — | (a) reage um quadro depois; (c) a folga sobe para 8 ms e fica lá (`slack 8.0 ms` em todas as janelas) | `DM_VK_PACE30_SLACK_MS=0` (volta à regra 288) |
| Busy-wait | `vka_perf.c:465-475` | `4e6937d33c` (282) | F=2 (sempre), P/L=1 (automático) | 282: substituir o uclamp recusado (EPERM) | (b) **piora**: 4,9 ms/quadro, 14,8 % de um núcleo; (a) nenhum ganho medido no 12 Pro | `DM_VK_BUSY_WAIT=0` |
| ADPF por thread | `vka_perf.c` (`tadpf_*`); `vka_dev.c:174` | `2213ad3f6a` (283) | P/L (política low30/perf60) | 283: dar dono a cada thread | (b) **piora** quando reporta menos que o real | `DM_VK_THREAD_ADPF=0` |
| fid30 em modo período | `vka_perf.c:492` | `57cbb192ea` (289 C) | F | 289 C | (b) **piora**: `reported 23.80` contra span 32.96, o prime cai para 1267–2880 MHz | `DM_VK_FID30_ADPF=0` |
| ADPF na thread do jogo | `vka_perf.c:226` | `d0a38a7ff0` (284) | todos | sem medição registrada | (b) mais uma thread na sessão | `DM_VK_ADPF_GAME_THREAD=0` |
| ADPF da thread de apresentação | `hle_nvn.c:2250` | — | todos | **existe também no Banana** (mesma linha no log dele) | — | não é diferença |
| Piso de clock da GPU (modo) | `vka_dev.c:1657` | `aee4fb0274` (280) | todos | 280 | (b) o log registra `queue hint 100 %` no F; no P o padrão é 0 % (Banana: 100 %) | `DM_VK_GPU_FLOOR_MODE`, `DM_VK_GPU_FLOOR` |
| "Manter clock da GPU alto" | launcher (`Recommend.KEEP_GPU`) | DEF-B | opção do usuário | — | (b) mais calor; ligada nos testes `291fidel`, `busywait*` e `perf12pro` | a própria opção |
| Shadow de proteções | `vka_mem.c:253` | `ea48d10fd1` (287) | todos | 287 | (a) neutro; (b) neutro | `DM_VK_PROT_SHADOW=0` |
| `POOL_SKIP_ZERO` | `vka_mem.c:547` | `9899cc79da` (287) | todos | log: 37–160 MB de páginas não copiadas, `pagemap 0–2 ms` | (a) melhora o carregamento; (d) risco teórico de lixo se a suposição "memória nova lê zero" falhar | `DM_VK_POOL_SKIP_ZERO=0` |
| Encoder em thread própria | `DM_VK_ENC` | **existe no Banana** | todos | — | não é diferença | `DM_VK_ENC=0` |
| Memo de storage views | `vka_draw.c`, `vka_tex.c` | `2213ad3f6a` (283) | todos | log: ~20.000 acertos e 1.800 erros por janela | (a) melhora; nada ruim medido | `DM_VK_STORAGE_VIEW_MEMO=0` |
| Stamps (on change, dispatch, memo ways) | `vka_draw.c` | `d0a38a7ff0` (284) | todos | 284 | (a) melhora a gravação | `DM_VK_STAMP_ON_CHANGE=0`, `DM_VK_DRV_STAMP_DISPATCH=0` |
| Oclusão: escrita pela CPU da constante 1 | `vka_exec.c:321-336` | `083111f8ae` (281) | quando `DM_VK_OCCLUSION=0` | 281: "counters 0.53 ms" a menos | no F não age (`DM_VK_OCCLUSION=1`: "CPU writes 0") | `DM_VK_OQ_CPU_WRITE=0` |
| Oclusão com latência de 1 quadro | `vka_exec.c:337-358` | `4e6937d33c` (282 item 5) | F (oclusão contada) | 282: o jogo não espera a fence | (d) **suspeito**: condições de render com contagem velha; (a) melhora | `DM_VK_OCC_LATENCY=0` |
| Oclusão "luzes apenas" / modo 0 no P | `DM_VK_OCCLUSION` | `128dbf6dc5` (277) | P: modo 0 (constante 1); F: contada | 277 | (d) no P tudo conta como visível (mais GPU, sem flicker) | `DM_VK_OCCLUSION` |
| Mesh emu: modo condicional | `vka_exec.c:2207-2224` | `f17215545f` (276) | qualquer preset com mesh ligado | 276: lotes maiores (Cherry 5,4 contra Banana 2,2 por lote; 1.501 passes divididos contra 6.970) | (d) **suspeito da grama**; (a) melhora a GPU | `DM_VK_MESH_EMU_COND=0` |
| VRS dos passes quentes | `vka_dev.c:269`; `vka_pso.c` | `601ea5109e` | F, P, L (env do launcher) | 89 pipelines a 2x2 | (d) qualidade levemente menor nos shaders listados; suspeita baixa para a grama | `DM_VK_OOT_HOTPASS_VRS=0` |
| NaN guard | `vka_shader.c:527` | `f6767a426c` | Zelda (padrão) | foi criado **contra** a folhagem branca | (d) melhora | `DM_VK_NAN_GUARD=0` (não recomendado) |
| Chunk pass, push delta | `DM_VK_CHUNK_PASS`, `DM_VK_PUSH_DELTA` | **existem no Banana** | — | — | não é diferença do motor; só o padrão pode diferir | as chaves |
| Retile do compute `9e6b` | `vka_draw.c:3914` | `4101668a0e` (273) | **desligado** (padrão 0, só ExperimentalOpts) | — | log: o pipeline `9e6b` leva 1,2 s para compilar (prewarm), não o retile | `DM_VK_OOT_CS_RETILE` |
| GSR2 | `vka_draw.c:3973` | `2336cf77fd` (273) | **desligado** (padrão 0) | — | — | `DM_VK_OOT_GSR2` |
| Workers / frames in flight | `vka_worker.c:61` | `a9eb1dfc3e` (275) | F, P, L = 2 (env) | 275 | (a) com 2 quadros em voo e o gate ligado, a fila real fica em 0–1 | `DM_VK_FRAMES_IN_FLIGHT=1` |
| Imagens do swapchain | `vka_present.c:741` | `3b6004728a` (286) | F/L: 3 (pediu 4, obteve 4) | 286 | igual na prática (o aparelho exige no mínimo 4) | `DM_VK_SWAP_IMAGES` |
| Submit merge, flow reorder, dispatch stamps, draw cache | `vka_dev.c:667,1629` | `128dbf6dc5` (277), `aee4fb0274` (280) | todos | 277/280 | (a) melhoram a gravação; nada ruim medido | `DM_VK_SUBMIT_MERGE=0`, `DM_VK_FLOW_REORDER=0`, `DM_VK_DISP_STAMP=0`, `DM_VK_DRAW_CACHE=0` |
| RAM saver + FB shadow guard | `vka_mem.c:256` | `3dd316c66e` (289 D) | L | 289 D: crash do RAM saver | (b) neutro | `DM_VK_RAM_SAVER`, `DM_MEM_FB_SHADOW_GUARD=0` |
| `DM_OOT_*` (distâncias, LOD, folhagem) | launcher | `af1ed5967c` (Banana 0.3.43) | F: folhagem 35, distância 120; P: 25/100 | **o Banana tem as chaves, mas não as passa** | (d) a folhagem do F vai até 35: mais grama desenhada, mais GPU | as próprias chaves |
| Resolução | launcher | — | F: Dock 0,67x (`fixed_067_dock`) | — | o Banana roda `scene_res/performance` (cena de 960×540): **parte da diferença de GPU vem daí, não de "otimização"** | não mexer (qualidade do Fidelity) |

---

## 3. Classificação

**Fica** (ganho provado e nada ruim medido):
- memo de storage views e stamps;
- submit merge, flow reorder e dispatch stamps;
- `POOL_SKIP_ZERO`;
- shadow de proteções;
- NaN guard;
- frames in flight = 2;
- o modo condicional do mesh **no desempenho** (fora a grama).

**Suspeito:**
- **Gate de pacing no 30 (`DM_VK_PACING`):** é a causa principal dos pares.
  - **Mecanismo:** a fila fica em 0 por desenho (`vka_pacing.h:4-6`) e a GPU p90 do Fidelity passa de 33 ms no 12 Pro.
  - **Por que o Banana não tem pares:** a fila dele tem reserva.
  - **O que mantém a latência alta sem a reancoragem:** a fila enche (`ready mean 1.70, max 2`) e cada quadro em espera soma 33 ms. Com o gate ativo e a reancoragem desligada, o grid antigo deixa o jogo começar adiantado.
- **Reancoragem e folga do 30:** a correção chega 2–3 quadros tarde e não cobre atraso de GPU. A folga fica presa em 8 ms (`slack 8.0` em todas as janelas do F).
- **fid30 em modo período e ADPF por thread:** reportam menos que o span (23,8 contra 33,0), o governor baixa o prime e a gravação vai de cerca de 15 ms para 20–21 ms.
  - **Por que o teto cai ao longo da partida, em duas partes:**
    1. o máximo cai por calor, o que acontece também no Banana;
    2. o valor atual cai por ADPF (Cherry), e o busy-wait soma calor.
- **Oclusão com latência 1 e modo condicional do mesh:** suspeitos da grama (seção 1, item 5).

**Desnecessário:**
- **Busy-wait modo 2 no Fidelity:** custa 5–15 % de um núcleo e não tem ganho medido no 12 Pro. Na 30, o gargalo é a GPU acima do período.
- **Folga de 8 ms:** só existe para compensar o gate.

---

## 4. Combinações de teste (8 execuções de 60 s, Kokiri Forest)

Cole em **Configurações do jogo › Avançado › Ambiente extra**. Deixe "Manter clock da GPU alto" **desligado** em todas, para não misturar calor.

**O que olhar em cada log:**
- `[m] frames`: os pares e `ready frames mean`;
- `[m] latency` p50;
- `on-screen … dropped` e o p99;
- `adpf: … CPU caps prime`;
- `pace up to`: GPU p50/p90 e gravação.

### Fidelity 30, no 12 Pro

**1. Base Banana** (mesh desligado, padrão da 293):
```
DM_VK_PACING=0 DM_VK_PACE30_REANCHOR=0 DM_VK_PACE30_SLACK_MS=0 DM_VK_BUSY_WAIT=0 DM_VK_THREAD_ADPF=0 DM_VK_FID30_ADPF=0 DM_VK_ADPF_GAME_THREAD=0
```
- **Esperado, se a hipótese estiver certa:** pares 0–2 por janela, `ready frames mean` de 1 a 2, perdidos 0–2 por 300 com p99 perto de 50 ms (como o Banana), latência p50 de 80 a 100 ms, `CPU caps prime` estável perto do máximo.

**2. Base + gate:**
```
DM_VK_PACING=1 DM_VK_PACE30_REANCHOR=0 DM_VK_PACE30_SLACK_MS=0 DM_VK_BUSY_WAIT=0 DM_VK_THREAD_ADPF=0 DM_VK_FID30_ADPF=0 DM_VK_ADPF_GAME_THREAD=0
```
- **Esperado:** os pares voltam (10 ou mais por janela) e `ready mean` cai para perto de 0. Isso prova que o gate é a causa.

**3. Base + ADPF do Fidelity:**
```
DM_VK_PACING=0 DM_VK_PACE30_REANCHOR=0 DM_VK_PACE30_SLACK_MS=0 DM_VK_BUSY_WAIT=0
```
- **Esperado:** `reported` abaixo do span, `CPU caps prime` atual bem abaixo do máximo e gravação acima de 18 ms. Isso prova o efeito do ADPF.

**4. Base + busy-wait:**
```
DM_VK_PACING=0 DM_VK_PACE30_REANCHOR=0 DM_VK_PACE30_SLACK_MS=0 DM_VK_BUSY_WAIT=2 DM_VK_THREAD_ADPF=0 DM_VK_FID30_ADPF=0 DM_VK_ADPF_GAME_THREAD=0
```
- **Esperado:** FPS e pares iguais aos da execução 1, mais `spun` em ms por quadro e um teto térmico menor no fim (máximo do prime abaixo do da execução 1). Isso prova que o busy-wait é só custo.

### Isolamento da grama, no 12 Pro

Use o Fidelity padrão **com o mesh ligado** em Configurações do jogo. Em cada execução, olhe a floresta em movimento por 60 s.

**5.** `DM_VK_MESH_EMU_COND=0`
- **Esperado:** se a grama para de piscar, a culpa é do modo condicional. Confirme no log: `mesh emu cond: mode 0` e lotes menores.

**6.** `DM_VK_OCC_LATENCY=0`
- **Esperado:** se para de piscar, a culpa é da contagem velha. O custo provável é a gravação subir um pouco.

**7.** `DM_VK_OOT_HOTPASS_VRS=0`
- **Esperado:** se para de piscar, a culpa é do VRS. O log deve dizer `VRS: 0 pipelines at 2x2`.

### Performance 60, no 12 Pro

**8. Base enxuta:**
```
DM_VK_PACING=0 DM_VK_BUSY_WAIT=0 DM_VK_THREAD_ADPF=0 DM_VK_ADPF_GAME_THREAD=0 DM_VK_ADPF_SPAN_ANY=0 DM_VK_GPU_FLOOR_MODE=1
```
- **Hoje:** 51–59 FPS, até 83 quadros perdidos por janela, GPU p90 de 21–26 ms e piso de GPU `queue hint 0 %`.
- **Esperado:** quadros perdidos com p99 de 33 ms caem para menos de 10 por janela, porque o piso de clock vai a 100 % (`queue hint 100 %` no `pace up to`) e o ADPF deixa de baixar o prime. A latência sobe de 5 a 10 ms.
- **Se o FPS não melhorar:** o gargalo é a GPU acima de 16,7 ms no p90, e não o pacing.

**10 Pro:** se sobrar uma execução, repita a 1 no 10 Pro. Lá o ADPF é recusado (`error 16`), então qualquer diferença em relação ao padrão vem só do gate e do busy-wait.

---

## 5. O que mudar na próxima build, depois dos testes

1. **Se a execução 1 confirmar:** no 30, o gate deve deixar **um** quadro pronto de reserva quando a GPU p90 passar do período (`pb_gate` com `slot - lead_p90 - slack - period`), em vez de fila 0.
   - **Chave nova proposta:** `DM_VK_PACE30_RESERVE=1` (não implementada).
   - **Objetivo:** a estabilidade do Banana com latência de 70–80 ms, e não de 98.
2. **Se a execução 3 confirmar:** o modo período do Fidelity deve reportar o `span` real (`reported = span`) e nunca menos.
   - **Alternativa:** desligar `DM_VK_FID30_ADPF` por padrão.
3. **Busy-wait:** no Fidelity, passar do modo 2 para o 1 (automático), ou desligá-lo onde a sessão ADPF foi aceita. É uma linha em `bw_mode` (`vka_perf.c:475`).
4. **Grama:** desligar por padrão o candidato que as execuções 5 a 7 apontarem.
   - **Se for o `MESH_EMU_COND`:** a correção de raiz é parar a look-ahead na condição quando ela depende de oclusão contada com latência 1.
5. **Performance 60:** se a execução 8 confirmar, o piso de clock no modo 1 vira o padrão do perf60 no Adreno 8xx, ou seja, onde `VK_QCOM_queue_perf_hint` existe.
6. **Não mexer:** a resolução, a qualidade do Fidelity e os itens marcados como **Fica**.
