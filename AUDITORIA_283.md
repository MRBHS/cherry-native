# Auditoria de código — Cherry Native 283 (`283@2213ad3`, branch `evolved-283`)

Somente leitura: nenhum código foi alterado, nenhum APK foi gerado, nada foi compilado nem testado. As linhas citadas valem para o commit `2213ad3f6a`.

**Rótulos usados:**
- **CONFIRMADO:** visto no código.
- **PROVÁVEL:** o código indica, mas só o aparelho confirma.
- **SUPOSIÇÃO:** sem evidência suficiente.

## 1. Resumo executivo

1. **(A) O jogo espera a submissão inteira, não o ponto do fence.** CONFIRMADO. `OP_FENCE_SYNC` grava `s->fence = g_cur_fence` (`vka_exec.c`, `case OP_FENCE_SYNC`): o fence da submissão inteira. `nvnSyncWait` (`hle_nvn.c:1174`) só volta quando a thread de conclusão marca essa submissão como pronta (`vka_dev.c` `vka_wait_done`). Se o jogo põe o `FenceSync` no meio de uma submissão longa, espera o resto dela também. Isso e a espera do próprio jogo pelo quadro anterior (13,8 ms nos quadros longos) põem CPU e GPU em série. Ganho plausível: 3–8 ms nos quadros longos, se o fence puder ser antecipado (seção A).
2. **(B) Cache de views de storage: o histograma da 283 engana.** CONFIRMADO. "none" junta dois casos: entrada nunca gravada e entrada ocupada por outra chave (`vka_tex.c:3302`). A causa provável é a tabela de mapeamento direto de 1.024 posições (`vka_vsmemo.h` `vsm_slot`) com chaves que se sobrescrevem, ou a gravação pulada (`vka_tex.c:3310`). `views made 0` está certo: as views já ficam guardadas por imagem (`vka_view`), então a falha custa o caminho completo de `id_view` (locks e `vka_tex_get`), não a criação de view.
3. **(C) `dstamp hit 2 %` tem três causas.** CONFIRMADO.
   - (1) `s_tex[5]` ganha carimbo novo a cada `OP_BIND_TEX/SAMP/IMG`, mesmo com as mesmas handles (`vka_draw.c` `vka_state_op`).
   - (2) Há uma só entrada por estágio e banco: dispatches alternando programas se sobrescrevem.
   - (3) O memo é zerado a cada submissão (`drv_memo_reset`), e são 6–11 submissões por quadro.

   Ganho: 2–3 ms de gravação por quadro se acertar acima de 70%.
4. **(G) O perfil sai do quadro +2 por construção.** CONFIRMADO. A detecção lê o tempo de GPU que chega 2 quadros atrasado (`vka_perf.c`, laço `i = 2..61`), e o pedido só arma a captura do próximo quadro (`vka_gprof.c:277`). O filtro de cena dispara com qualquer pipeline novo, inclusive os feitos em segundo plano (`vka_pso_made`), então em gameplay quase sempre pula.
5. **(D) "GPU busy" e a soma dos timestamps de passes medem coisas diferentes.** CONFIRMADO. Busy é topo→fundo de cada parte (`vka_exec.c:620-630`), incluindo barreiras, flushes, resolves, cópias e clears entre passes. Os timestamps do perfil cobrem só os passes e dispatches. Os 2–5 ms de diferença são em grande parte trabalho real fora dos passes, não bolha ociosa. PROVÁVEL.
6. **(E) `pool placement`.** PROVÁVEL. Ele pode cair na thread de gravação: a junção de pools colocados em partes (`vka_mem_join_due`, "the replay thread at a submission's start") e `mtl_pool_need` dentro de `vka_gpu_addr_run`. As leituras de arquivo são `pread` síncrono na thread do jogo (`hle_fs.c:1176`). Os page faults vêm provavelmente da memória de destino do guest (ou de pools em arquivo com RAM saver).
7. **(H) A sessão por thread reporta um valor velho.** CONFIRMADO. `tadpf_frame` reporta `vka_rec_ms_now()`, que só muda a cada janela de ritmo (`vka_perf.c:354`, cerca de 5 s). O ADPF recebe o mesmo número por ~300 quadros: funciona como "pedido fixo", não como realimentação. O erro 16 na sessão de pipeline gráfico, mesmo com uma thread, não tem causa visível no código. SUPOSIÇÃO: limite da plataforma. As medições estão na seção H.

## 2. Seções

### A. Entrega de quadros e espera do jogo pela GPU

**A1. Caminho de um quadro.** CONFIRMADO (pelos pontos de entrada lidos):
- O jogo grava comandos NVN (guest), que o host traduz em registros. A thread do jogo entrega o trabalho ao worker (`vka_worker.c`, jobs `J_SUB` e `J_PRESENT`).
- `vk-replay` (o worker) executa os registros (`vka_rp_exec`) e grava Vulkan. `vk-enc` codifica partes em paralelo (`vka_enc.c`).
- `vka_rp_sub_commit` faz o `vkQueueSubmit` com valor de timeline.
- A thread de conclusão (`vka_dev.c` `completion_main`) espera o timeline, roda `post_run`, avança `g_done` e acorda quem espera em `vka_wait_done`.
- O present é `J_PRESENT` no worker, que chama `vka_present_fill` (`vka_present.c:1132`, só enfileira). A thread `vk-present` (`vka_present.c:1008`) espera o fence do quadro com `vka_tl_wait` **antes** de submeter a cópia e o present.

**A2. Esperas do jogo pela GPU.**

| Espera | Quem sinaliza | Quando | Rótulo |
|---|---|---|---|
| `nvnSyncWait` (`hle_nvn.c:1174`) | thread de conclusão (`g_done`) | no fim da **submissão inteira** em que o `FenceSync` foi gravado (`OP_FENCE_SYNC`: `s->fence = g_cur_fence`) | CONFIRMADO |
| `nvnQueueFinish` (`hle_nvn.c:1232`, `mtl_finish`) | idem | tudo o que foi enfileirado | CONFIRMADO |
| `AcquireTexture` (`hle_nvn.c:1968-1993`) | `vk-present` (`g_pq_done`) | `mtl_present_wait(ticket anterior da textura)` só volta depois que o present dessa textura foi entregue à fila, e esse present espera a GPU terminar o quadro (`vka_present.c:1008`) | CONFIRMADO |
| sync de acquire (`fenced=2`) | `mtl_acquire_fence(pfence)` | fence do último present dessa textura | CONFIRMADO |
| Waits de memória do guest ("guest waits … address") | — | não auditado (ver seção 5) | — |

- **Atraso extra no sinal.** PROVÁVEL. `g_done` só avança quando a thread de conclusão acorda (`vkWaitSemaphores`) e termina o `post_run` da submissão, que escreve relatórios e eventos. Isso soma o tempo de acordar a thread e o `post_run` ao fim real da GPU.
- **Fence da submissão inteira.** CONFIRMADO, com efeito PROVÁVEL. O fence de um `FenceSync` é o da submissão, então a espera inclui as partes gravadas **depois** do `FenceSync`. É uma escolha conservadora e correta, mas atrasa o sinal o quanto durar o resto da submissão.

**A3. "2 quadros em voo".** CONFIRMADO. `DM_VK_FRAMES_IN_FLIGHT` limita só os presents na fila do worker (`vka_worker.c:403`, `push`: `g_pres_in - g_pres_out >= frames`). Ele **não** muda o que o jogo espera. Se o próprio jogo espera o fence do quadro N antes de gravar o N+1 (o `[longframe]` mostra 13,8 ms em "GPU fences"), o host não pode adiantar o N+1. A serialização é do jogo, e o host só pode **sinalizar mais cedo** (A2).

**A4. Ritmo.** CONFIRMADO.
- Na aquisição: `sleep_until_ns(at)` (`hle_nvn.c:1980`), o relógio do host, mais `mtl_present_wait`.
- No present: espera do fence (`vka_present.c:1008`), depois FIFO.
- O passo de quadro (`fstep`, 278) segura 2 vsyncs num quadro que não cabe.

Num quadro de 19,9 ms, do início da gravação ao fim da GPU, o FIFO sobe para 33,3 ms quando o passo de quadro segura 2 vsyncs. PROVÁVEL que seja a origem do FPS médio de 56 com quadros de 13+13 ms.

**A5. Por que 13 ms de CPU + 13 ms de GPU não dão 60.** CONFIRMADO no código; a parte de tempo é PROVÁVEL.
- (i) O jogo espera a GPU do quadro anterior (fence da submissão inteira), então gravação e GPU se somam: cerca de 13,8 + 6–13 ms.
- (ii) O sinal chega depois do `post_run` da thread de conclusão.
- (iii) O present só entra na fila depois que a GPU acaba (`vka_present.c:1008`), e o FIFO arredonda para o vsync.
- (iv) Um quadro que passa de 16,7 ms do início da gravação ao fim da GPU (p90 de 24,1) cai para 2 vsyncs.

O trecho serial é (i). Os pontos (ii) e (iii) somam latência.

**Ganho estimado:**
- Antecipar o fence: dar ao `FenceSync` um valor de timeline próprio, no fim da parte em que foi gravado. Precisa de um corte de parte nesse ponto. Ganho de 2–8 ms nos quadros em que o `FenceSync` não é o último registro. PROVÁVEL.
- Risco: médio. O fence tem que cobrir tudo o que veio antes na mesma fila, inclusive uploads e barreiras do host.
- Como confirmar: logar, por `FenceSync`, quantas partes ou registros vêm depois dele na mesma submissão.

### B. Cache de views de storage (`DM_VK_STORAGE_VIEW_MEMO`)

**B1. O que o código faz.** CONFIRMADO, `vka_tex.c:3287-3313`:
- Busca na tabela `g_vsm[1024]`, de mapeamento direto, pelo índice `(id*13 + dim*3 + storage) & 1023` (`vka_vsmemo.h` `vsm_slot`).
- Acerta se `id`, `st`, `dim`, `ver`, `serial`, objeto de imagem e `VkImage` coincidem.
- Na falha, chama `id_view` e grava a entrada com `vsm_put`, só se `v && im && g_tver && ser` (linha 3310). Senão chama `vsm_drop`.

**B2. Por que falha com "nenhum campo mudou".**
- CONFIRMADO: o rótulo "none" (`VSMW_EMPTY`, linha 3302) é `m->id != id || !m->v`. Isso junta três casos:
  - (a) a entrada nunca foi gravada;
  - (b) a posição está ocupada por **outra** chave, que a sobrescreveu;
  - (c) a última passagem fez `vsm_drop`.

  Ou seja, "none" não quer dizer "nenhum campo mudou". O histograma da 283 é ambíguo (erro meu, da 283).
- PROVÁVEL (b): com mapeamento direto e uma entrada por posição, dois `(id, dim, flags)` que caem na mesma posição se apagam um ao outro a cada uso. A alternância típica de um dispatch com 7–16 imagens, em vários programas por quadro, basta. A fórmula `id*13` colide para IDs que diferem em múltiplos de 1024 com o mesmo `dim` e `flags`.
- PROVÁVEL (c): `vsm_put` é pulado quando `id_view` devolve `im == NULL` ou `ser == 0`.
- Como confirmar: separar o contador em "nunca gravada", "ocupada por outro id" e "drop", e logar o id que ocupava a posição. É uma linha.

**B3. Por que `views made 0`.** CONFIRMADO. `vka_view` (`vka_tex.c`, a função que procura e cria view) mantém uma lista de views por imagem e devolve a existente. `g_view_made` só conta criações. A falha do cache custa então o caminho completo de `id_view` (`vka_tex.c` `id_view`):
- 2–3 locks de `g_tmu`;
- `vka_tex_get`, com a busca no mapa, a checagem de páginas sujas e de upload;
- `view_fmt` e `img_view_learn_fmt`;
- a checagem de upgrade de storage;
- `view_of`, que percorre a lista;
- a escrita do slot da tabela de pool.

São ~14.000 por janela, cerca de 47 por quadro. Ao custo médido de imagens nos dispatches lentos da 282, isso dá algo como 1–4 ms por quadro. PROVÁVEL.

**B4. O que mudar.** Cabe:
- Uma tabela associativa: 2–4 vias, ou hash aberto com 4 sondagens, com 4.096 entradas.
- Gravar sempre que houver `v && im`.
- Corrigir o histograma.

Risco baixo, porque a validação por serial, objeto e `VkImage` continua. Ganho plausível: 1–3 ms de gravação no Performance.

### C. Carimbo dos dispatches (`DM_VK_DRV_STAMP_DISPATCH`)

**C1. O que entra na comparação.** CONFIRMADO, `vka_draw.c` `drv_key` / `drv_seg`:
- c2 (`bi_ == 1`): `k = {d->s_tex[5], pool ? tex_base|samp_base : 0, pool != 0}`.
- Banco de push constants (`bi_ == 2`): `k = {d->s_push, 0, 0}`.
- Se o carimbo não bate, o código preenche (`vka_drv_fill`, 2,5 KB para c2) e compara byte a byte com a **última** entrada da mesma posição `g_dm[5][bi_]`.

**C2. O que muda a cada execução.** CONFIRMADO, `vka_state_op`:
- `OP_BIND_TEX`, `OP_BIND_SAMP` e `OP_BIND_IMG` fazem `d->s_tex[st] = vka_stamp()` incondicionalmente, mesmo com as mesmas handles.
- `OP_PUSH_CONST` faz `d->s_push = vka_stamp()` a cada push.

Se o jogo rebinda as imagens ou empurra constantes antes de cada dispatch (comum), o carimbo nunca bate. A comparação de bytes só acerta se o dispatch anterior **daquele estágio** tinha o mesmo conteúdo, e com programas alternando, não tem.

Além disso, `drv_memo_reset` zera as posições a cada submissão (`vka_draw_sub_begin`). Isso é obrigatório, porque os spans são do scratch da submissão. Com 6–11 submissões por quadro, mesmo um acerto ideal cobriria só o que se repete dentro de uma submissão.

**C3. O que mudaria o acerto sem risco.**
- (1) Carimbar só quando o conteúdo muda. Em `OP_BIND_TEX/SAMP/IMG` e `OP_PUSH_CONST`, comparar as handles e os bytes novos com os atuais e manter o carimbo se forem iguais. É seguro, porque o carimbo continua sendo função do conteúdo.
- (2) Várias entradas por estágio (4–8), indexadas pelo hash dos bytes preenchidos ou do conjunto de handles, ainda dentro da submissão.

Ganho: 1,5–3 ms por quadro (a 283 gasta 2,2–3,6 ms). Risco baixo com (1); (2) precisa comparar o conteúdo inteiro antes de reaproveitar. Para confirmar, o `dstamp hit` deve subir acima de 70%, sem diferença visual.

### D. Bolhas de GPU e envios por quadro

**D1. Envios por quadro.** PROVÁVEL, com mecanismos CONFIRMADOS.
- Cada `QueueSubmitCommands` ou flush do jogo vira um `J_SUB` e um `vkQueueSubmit`. O OoT usa várias filas.
- Somam-se:
  - (a) os cortes do agendador entre filas em esperas de GPU: continuação da submissão (`vka_qsched.h`, `vka_rp_sub_cont`);
  - (b) os lotes de upload enviados à parte (`vka_up_flush`, "before every part or submission");
  - (c) as partes por contagem de draws (`DM_VK_CHUNK`; `CHUNK_PASS` é 0 no OoT);
  - (d) a cópia e o present na `vk-present`;
  - (e) gates com espera de CPU.
- 6–11 por quadro é compatível com 2–4 envios do jogo mais os cortes de flow.

**D2. "GPU ocupada" contra a soma dos timestamps.** CONFIRMADO.
- Busy (`vka_exec.c:628-630`) soma, por **parte**, do timestamp de topo (ou do fundo da parte anterior) ao de fundo. Inclui barreiras e flushes completos, resolves e loads/stores de GMEM, cópias, clears, uploads gravados na parte e esperas de evento dentro dela.
- A soma por pass e dispatch do perfil (`vka_gprof.c`) cobre só os intervalos marcados.
- A diferença (13–15 contra 6–11 ms) é, portanto, trabalho fora dos passes medidos. PROVÁVEL: barreiras completas (`vka_barrier` antes e depois de dispatches, cópias e clears), resolves e uploads.
- As bolhas entre submissões não entram no busy: o "span" (`vka_gpu_span_ms`) mede do primeiro topo ao último fundo e mostra o atraso da gravação.
- Para separar, `DM_VK_PARTLOG=1` (`vka_exec.c:634`) já loga as lacunas entre partes. O perfil precisaria de um timestamp em cada barreira completa.

### E. Travadas: pool placement, uploads e leitura de arquivos

**E1. Pool placement.** CONFIRMADO no código e nos comentários; o peso é PROVÁVEL.
- A linha do `[longframe]` mede "the time memory pools took to become placed Vulkan memory on any thread" (`vka_perf.c:681`). Não é necessariamente a gravação.
- Há dois pontos que **podem** rodar na `vk-replay`:
  - `vka_mem_join_due()`, "the replay thread at a submission's start: joins the parts of pools placed by parts that a range given to the GPU lies across" (`vka.h:284`);
  - `mtl_pool_need(...)` chamado de `vka_gpu_addr_run` para pools virtuais (`vka_mem.c:840`).
- O resto acontece no `MemoryPoolInitialize` do jogo, na thread dele.
- Importar 300 MB de memória do host prende páginas no kernel e leva centenas de ms.
- Os sintomas e o histórico estão em `docs/reference/rendering.md`, "Lookups waiting for a pool placement on the Vulkan replay": esperas pelo lock de colocação.
- **Oportunidade:** colocar o pool de forma antecipada e assíncrona, numa thread própria, logo no `MemoryPoolInitialize`, e juntar as partes fora da gravação. Ganho: remove as travadas de 46–209 ms. Risco médio: as buscas precisam esperar só a parte necessária. Esforço grande.

**E2. Leitura de arquivos.** CONFIRMADO.
- `nn::fs::ReadFile` vira `pread(2)` síncrono na thread que chamou, ou seja, a do jogo (`hle_fs.c:1155-1176`). Não existe cache em memória nem leitura antecipada (não há `posix_fadvise`/`madvise` em `hle_fs.c`).
- O pacote `.nup` comprimido com zstd é descomprimido na leitura (`hle_fs.c:1056`, checagem `zstd_head_bad`).
- PROVÁVEL: os 17–20 mil page faults vêm do buffer de destino do guest, na primeira escrita em páginas novas. Com RAM saver (`DM_MEM_FILEBACK`, `GameActivity.java:907`), os pools de textura e shader ficam em arquivo, e os faults viram leitura de disco.
- **Oportunidade:** `posix_fadvise(WILLNEED)` nos arquivos da romfs ao abrir, mais um cache de leitura antecipada por arquivo. Ganho: 10–28 ms em quadros de carregamento por streaming. Risco baixo. Esforço médio.

**E3. Uploads grandes.** CONFIRMADO.
- O caminho é `vka_tex_get`, depois o wrapper do upload (`vka_tex.c:2329-2331`, `upload_`, `upload_mt` com threads auxiliares), na thread que grava. Ele escreve no `cb` da gravação, ou num lote próprio (`vka_up_begin`), com barreiras de imagem.
- A 283 só mede (`uploads in recording`).
- Já existe o lote de upload separado (`vka_up_on`, `vka_up_flush`). Falta usá-lo para os **re**-uploads grandes (CPU escreveu na textura) e decodificar e desembaralhar em outra thread antes do quadro.

### F. Esperas entre filas ("flow")

CONFIRMADO (`vka_qsched.h`, `vka_worker.c:254-292`):
- Uma espera de flow é uma submissão com `WaitEvent` ou `WaitSync` cuja condição outra fila ainda não produziu.
- O worker estaciona a submissão (`qs_wait_event` / `qs_fence_wait`) e grava as outras primeiro (`DM_VK_FLOW_REORDER`). Se nada mais tiver para gravar, espera 1 ms por volta (`vka_worker.c:340`), ou gira com a espera ativa.
- Os pares de filas e os motivos estão no rastro `DM_VK_QS_TRACE` (`vka_qtrace`), que já existe.
- Correção: no OoT, as filas 1 e 5 trocam eventos dentro do quadro. Soltá-las fora de ordem já tirou a iluminação na issue #98 (comentário em `vka_worker.c:264-267`). Então essas esperas são **necessárias**.
- Ganho possível: reduzir só o tempo morto do worker quando a espera é por uma **fence de GPU** (wkind 2), dando a ela um gate de GPU em vez de estacionar. PROVÁVEL: 1–4 ms. Risco alto. Medir antes com `DM_VK_QS_TRACE=1`.

### G. Captura de pico e métricas

- **G1. O quadro +2.** CONFIRMADO.
  - `busy_frame` (`vka_perf.c`, bloco `283 phase 2.2`) acha o quadro mais novo com tempo de GPU pronto, a partir de `f - 2`, porque os timestamps chegam 2 quadros atrasados.
  - `vka_gpuprof_request` só liga `g_spike_req`. `vka_gprof.c:277` arma a captura no **próximo** quadro que começa.
  - O quadro perfilado é sempre posterior ao pico: ~2–3 quadros depois.
  - Corrigir exige perfil contínuo e barato, com os timestamps de cada quadro num anel, guardando o anel do quadro do pico. **Cabe com mudanças grandes**: `vka_gprof.c` hoje liga timestamps só no quadro capturado (`vka_gp_active`).
- **G2. O filtro de cena.** CONFIRMADO. `load_f = f` quando `vka_pso_made()` muda: qualquer pipeline novo, inclusive os feitos pelas threads de prewarm e compilação assíncrona em segundo plano (`g_made` conta todos). Também quando passa de 4 MB de upload num quadro, e `mtl_upload_bytes` inclui o streaming normal de texturas. Em gameplay, um dos dois acontece quase sempre a cada 60 quadros. Melhor: considerar só pipelines **esperados pela gravação** (`vka_pso_wait`) e uploads acima de 16 MB.
- **G3. Métricas ambíguas.** CONFIRMADO.
  - (a) "GPU busy" inclui barreiras, resolves e cópias, não só passes (D2).
  - (b) "recording start to GPU end" (`vka_floor_span_of`) inclui o tempo de fila e a espera da GPU atrás de quadros anteriores. Com 2 quadros em voo, ele cresce sem que nada fique mais lento.
  - (c) `vka_rec_ms_now()` é a média da janela de ~5 s, não do quadro (`vka_perf.c:354`). A linha `adpf` e a sessão por thread usam esse valor como se fosse do quadro.
  - (d) "replay core MHz" lê a CPU onde a thread rodou **por último** e a frequência atual dessa CPU, amostrada a cada 15 quadros. Se a thread estava dormindo, a frequência é a do núcleo naquele momento, não a da gravação.
  - (e) Os p50 e p95 de quadro (`ft_window`) medem os intervalos de present, não o trabalho.

### H. ADPF e clocks

- **H1. Valor fixo na sessão por thread.** CONFIRMADO. `tadpf_frame` (`vka_perf.c`) reporta `vka_rec_ms_now()` a cada present, e esse valor só muda a cada ~5 s. O sistema recebe ~300 relatórios iguais. Funciona para segurar o clock: o Low End fica em 4.320 porque o valor é próximo de 2× a meta. Mas o sistema não vê a variação quadro a quadro.
  - Melhor: reportar o tempo de gravação **daquele** quadro. O worker já mede (`g_sub_ns`, `vka_worker.c:377`).
  - Ganho: estabilidade de clock. Risco baixo.
- **H2. O erro 16 (EBUSY) com uma thread só.** SUPOSIÇÃO.
  - Na 282 e na 283, a tentativa "uma por vez" cria e fecha sessões uma após a outra (`vka_perf.c`, `session_update`, laço de `cfg_create`).
  - Não há nada no código que deixe uma thread em duas sessões no momento da tentativa: a principal é fechada antes (`H.close(g_s)`).
  - Hipóteses:
    - (a) a plataforma limita as sessões de pipeline gráfico por processo ou por UID, e uma sessão fechada há pouco ainda conta;
    - (b) a thread de outro processo (o `RenderThread` da UI do app) já ocupa a vaga;
    - (c) o requisito de API 36 de associar a sessão a uma surface (`ASessionCreationConfig_setNativeSurfaces`) não é atendido.
  - Confirmar com `dumpsys performance_hint` durante a execução: mostra as sessões e as threads.
- **H3. Clock solto sem querer.** PROVÁVEL.
  - A thread principal do **jogo** espera em `nvnSyncWait` (`cond_wait`, dorme) os 13,8 ms dos quadros longos.
  - Essa thread não está em nenhuma sessão ADPF. `vka_perf_thread` é chamado só por `vk-tlsig`, `vk-complete`, `vk-enc`, `vk-present` e `vk-replay`.
  - A espera ativa cobre só `vk-replay` e `vk-enc`.
  - O núcleo do jogo pode baixar o clock entre quadros, e o jogo grava os comandos NVN, a parte "guest" da CPU.
  - Oportunidade: pôr a thread que chama `QueueSubmit` na sessão principal. Risco baixo.

### I. Erros e suposições gerais

- **I1.** CONFIRMADO. `vka_draw.c` `drv_memo_reset` lê `DM_VK_DRV_STAMP_DISPATCH` por submissão, e a linha de config mostra o padrão 1 mesmo sem visual validado (`NOTAS_283.md` diz isso). É risco de imagem se o carimbo um dia bater errado. Hoje, com 2% de acerto, o risco prático é baixo.
- **I2.** CONFIRMADO. Os padrões do Zelda por preset chegam ao host como linhas de env geradas pelo launcher: Advanced values de `ZeldaDefaults.extras` e `DM_VK_PRESET` (`GameActivity.java`). O código é que as gera, mas uma linha igual no Extra environment ou no `env.txt` ganha (ordem em `GameActivity`). É a convenção do projeto, mas significa que o preset depende de env no transporte.
- **I3.** CONFIRMADO. `mtl_gpu_span` devolve 0 sempre (`vka_exec.c:662`, "GPU ticks are not on the host clock"). Qualquer consumidor que espera um valor real recebe 0.
- **I4.** CONFIRMADO. A espera ativa no worker estacionado (`vka_worker.c`, bloco 282) lê `g_qin`, `g_qout` e `g_kick` fora do lock com `__atomic_load_n` sobre variáveis não atômicas. Funciona em arm64 para palavras alinhadas, mas é uma corrida formal. Baixo risco.
- **I5.** PROVÁVEL. A espera ativa da 282, em `vka_wait_done` e na timeline, gira até 50 ms por espera em modo 2 (o Fidelity, por padrão na 283). Isso ocupa um núcleo grande inteiro enquanto a GPU trabalha: mais calor no Fidelity. Era o pedido, mas vale medir a térmica.
- **I6.** Memória. PROVÁVEL.
  - O limite do cache de imagens é calculado pela RAM, e o log da 281 mostra 7.575 MiB num aparelho de 15 GB, cerca de metade.
  - O RSS de 8–9 GB é compatível com imagens mais guest mais driver.
  - Em celular de 8 GB, o mesmo cálculo daria cerca de 4 GB, e com o guest o LMK pode matar o app.
  - Pressão de memória causa travadas pelo caminho PSI (`vktl_pressure_limit` encolhe o cache e regrava texturas).
  - Ver `vka_tex.c` `img_limit` (`vktl_limit`) e a linha `memory:` da 282.

### J. As sugestões que já temos: cabem no código ou não?

| # | Sugestão | Veredito | Arquivos | Ganho | Risco |
|---|---|---|---|---|---|
| 1 | Jogo parar de esperar a GPU inteira | **Cabe com mudanças grandes.** Valor de timeline por `FenceSync` (corte de parte no ponto do sync) e sinal antes do `post_run` completo. O jogo continuar esperando o próprio fence do quadro anterior **não** se muda sem ferir a semântica | `vka_exec.c` (`OP_FENCE_SYNC`, commit de partes), `vka_dev.c` (`completion`) | 2–8 ms nos quadros longos | médio |
| 2 | Corrigir o cache de views | **Cabe.** Tabela associativa, gravação sempre, histograma separado | `vka_vsmemo.h`, `vka_tex.c:3287` | 1–3 ms | baixo |
| 3 | Fazer o carimbo dos dispatches acertar | **Cabe.** Carimbar só quando o conteúdo muda, mais 4–8 entradas por estágio dentro da submissão | `vka_draw.c` (`vka_state_op`, `drv_seg`) | 1,5–3 ms | baixo |
| 4 | Tirar pool placement e uploads da gravação | **Cabe com mudanças grandes.** Colocação assíncrona no `MemoryPoolInitialize` e uploads em lote prévio | `vka_mem.c`, `vka_tex.c`, `vka_dev.c` (`vka_up_*`) | elimina travadas de 23–209 ms | médio |
| 5 | Pré-carregar arquivos | **Cabe.** `fadvise(WILLNEED)` e leitura antecipada por arquivo em `hle_fs.c` | `hle_fs.c` | 10–28 ms em quadros de streaming | baixo |
| 6 | Corrigir a captura de pico | **Cabe com mudanças grandes** para perfilar o próprio quadro (anel de timestamps sempre ligado). **Cabe fácil** afrouxar o filtro (G2) | `vka_gprof.c`, `vka_perf.c` | diagnóstico | baixo |
| 7 | Sessão por thread com o valor do quadro (H1) | **Cabe** | `vka_perf.c`, `vka_worker.c` | estabilidade de clock | baixo |
| 8 | Thread do jogo na sessão ADPF (H3) | **Cabe** | `vka_perf.c`, `hle_nvn.c` | clock no "guest" | baixo |
| 9 | `s_tex` / `s_push` carimbados só com mudança real (C3.1). Ajuda também o carimbo dos draws (75%) e o cache da chave | **Cabe** | `vka_draw.c` | +draw path | baixo |

### K. Achados livres

- **K1.** CONFIRMADO. O histograma do cache de views da 283 junta "entrada vazia", "ocupada por outro id" e "drop" no mesmo "none" (`vka_tex.c:3302`). O diagnóstico do usuário ficou enganado por isso.
- **K2.** CONFIRMADO. `tadpf_frame` fecha a sessão principal e a recria (`H.close(g_s)` e `session_update`) na primeira vez que liga. Se `H.create` da sessão por thread falhar, a principal é refeita de novo sem as TIDs já liberadas. Funciona, mas cria e destrói sessões de pipeline gráfico, o que pode alimentar o EBUSY (H2). SUPOSIÇÃO.
- **K3.** CONFIRMADO. `gpu_mhz_sample` e a amostra do núcleo de replay abrem arquivos do sysfs no thread de present a cada 15 quadros. Custa pouco, mas é I/O síncrono no thread de present.
- **K4.** CONFIRMADO. `vka_perf.c` `busy_frame` ordena até 60 valores com insertion sort a cada quadro, para o p50, e repete na janela. É desperdício pequeno: cerca de 2 µs por quadro.
- **K5.** CONFIRMADO. A oclusão com latência 1 (282) escreve o relatório com `memcpy` no endereço do guest na thread de gravação, mas o registro de fim de `post_run` também não escreve nada para esse endereço (OQ_HIST). É correto. Só não é atômico com leituras concorrentes do guest, o mesmo risco de antes.

## 3. Tabela de prioridades

| Item | Ganho | Risco | Esforço | Preset |
|---|---|---|---|---|
| C3 Carimbo por conteúdo (`s_tex` / `s_push`) e várias entradas | 1,5–3 ms de gravação | baixo | pequeno | Performance, Low End, Fidelity |
| B4 Cache de views associativo e histograma | 1–3 ms | baixo | pequeno | todos |
| H1 ADPF por thread com o valor do quadro | estabilidade de clock | baixo | pequeno | Low End, Performance |
| H3 Thread do jogo na sessão | clock do guest | baixo | pequeno | todos |
| G2 Filtro de cena mais estreito | diagnóstico | baixo | pequeno | — |
| E2 `fadvise` / leitura antecipada | 10–28 ms em travadas | baixo | médio | todos |
| A Fence por `FenceSync` (corte de parte) | 2–8 ms nos quadros longos | médio | grande | todos |
| E1 / E3 Colocação de pool e uploads fora da gravação | travadas de 23–209 ms | médio | grande | todos |
| G1 Anel de timestamps sempre ligado | diagnóstico | baixo | grande | — |
| F Flow: gate de GPU para esperas de fence | 1–4 ms | alto | grande | todos |

## 4. Medições que só o aparelho pode dar

| O que medir | Linha ou trace | Já existe? |
|---|---|---|
| Quantas partes vêm depois de cada `FenceSync` na submissão | — | não |
| Fim real da GPU até `g_done` (latência da conclusão) | — | não |
| Ocupação da posição do cache de views (id anterior) e a causa real de "none" | — | não (histograma ambíguo) |
| Quais handles e push constants mudam entre dispatches (a causa do `dstamp` 2%) | — | não |
| Lacunas entre partes | `DM_VK_PARTLOG=1` | sim |
| Pares de filas e motivos das esperas de flow | `DM_VK_QS_TRACE=1` | sim |
| Sessões ADPF e threads no sistema | `adb shell dumpsys performance_hint` | sim (sistema) |
| Onde acontece o pool placement (thread) | `[longframe]` mais `DM_VK_POOL_*`? | em parte |
| Page faults por arquivo lido | `DM_FS=1` | em parte |

## 5. O que não foi auditado

- As esperas de memória do guest ("guest waits … address") e o código que as implementa.
- `vka_enc.c` por dentro, e corridas entre `vk-enc` e `vk-replay` além do que aparece em `vka_worker.c`.
- `vka_mem.c` por dentro: onde a colocação de pool roda de fato e como acontece a junção.
- O passo de quadro (`fstep_tick`, `hle_nvn.c`) e a política "hold N vsyncs".
- Retornos `vk*` não verificados em todo o replay: não varri o repositório, por regra.
- Corrida entre `vk-enc` e o cache de views ou o memo de segmentos: não verifiquei se `bind_sets` roda em mais de uma thread.
