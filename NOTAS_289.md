# Cherry Native 1.0.11 (289) — notas

Linha de inicialização (`vka_dev.c`): `289 config: DM_VK_PACE30_REANCHOR=1 (default); DM_VK_PACE30_SLACK_MS=4 (default); DM_VK_THREAD_ADPF=… (preset; policy low30/perf60 + fid30 period mode); DM_VK_FID30_ADPF=1 (default); DM_MEM_FB_SHADOW_GUARD=1 (default)`. `DM_DIAG_LEVEL` continua com padrão 0.

## A. Re-ancoragem do 30 FPS — `DM_VK_PACE30_REANCHOR` (padrão 1, 0 = grade fixa da 286)
- **O que mudou:** depois de uma imagem atrasada (mais de 1,5 refresh), o próximo slot é pedido a partir do tempo real de exibição (display timing ou, sem ele, a previsão), e não mais do último tempo pedido + período (`pc30_want`, `vka_present.c`). Fica desligado com frame generation e com `DM_VK_PACING=0`.
- **Log:** `[m] frames … pairs N`; linha de latência `… DM_VK_PACE30_REANCHOR=1`.
- **Teste:** `t_android_pace30`.

## B. Folga adaptativa — `DM_VK_PACE30_SLACK_MS` (padrão 4; 0 = gate da 286)
- **O que mudou:** o início do frame espera até o slot menos (o p90 do lead + a folga). A folga sobe quando há slot perdido e volta ao valor base com o tempo calmo (`pb_slack_step`).
- **Log:** `30 cap: slack 4.0 ms (DM_VK_PACE30_SLACK_MS=4), lead p90 x ms`.
- **Performance 60:** inalterado. O gate e os pares só atuam com cap ≤ 30.
- **Teste:** `t_android_pace30`.

## C. ADPF por thread no Fidelity — `DM_VK_FID30_ADPF` (padrão 1)
- **O que mudou:** no fid30, o alvo é o período inteiro e o relato é o intervalo início→início do período (`tadpf_period`, que vale 0 se não há início anterior ou se o intervalo passa de 4 períodos).
- **Busy-wait:** inalterado.
- **Guarda de 3 GHz** (`tadpf_fid_guard`): duas janelas de gameplay em clock baixo desligam o modo período até o fim da execução, com uma linha `[RED]`.
- **Log:** `tadpf … src period`.
- **Teste:** `t_android_tadpf`.
- O Fidelity não foi reduzido.

## D. Crash do economizador de RAM — `DM_MEM_FB_SHADOW_GUARD` (padrão 1)
- **Causa (PROVÁVEL):** as trocas de framebuffer usam syscalls cruas (`vkfb_mmap` MAP_SHARED|MAP_FIXED, `vkfb_mremap_to`) que não passam pelos wrappers `mmap`/`mremap`, onde fica o `ps_note`. Com isso a sombra de páginas ficava desatualizada. Uma página compartilhada descartada aparece como ausente no pagemap, e o SKIP_ZERO (`copy_readable_` / `mr_page_needed`) a pulava. A memória colocada recebia zeros e o jogo travava.
- **Correção:**
  - um conjunto `fbever` com as faixas que já foram framebuffer (até 64, mescladas);
  - `prot_runs` não usa a sombra nessas faixas, e `copy_readable_` copia todas as páginas;
  - `ps_note(PS_UNKNOWN)` depois de cada troca.
- **Log:** `[m] maps … fb-ever N hits M (DM_MEM_FB_SHADOW_GUARD=1)`.
- **Teste:** `t_android_fbever`. O teste de lógica passa. O teste com memória real (memfd, pagemap) é pulado neste ambiente WSL, onde memfd e pagemap não estão disponíveis.

## E. Visual Cherry
- **Ícones:** ícone do app (adaptive, monochrome e mipmaps), ícone interno `ic_cherry` e fundo `bg_cherry_tile`, todos tirados do zip. Os vetores de banana e os badges de variante foram removidos.
- **Cores:**

  | Cor | Antes | Depois |
  |---|---|---|
  | `bn_banana` | #FFD43B | #E3132B (`cherry_accent`) |
  | `bn_banana_deep` | #F2B705 | #9E0B1C |
  | `bn_on_banana` | #3B2611 | #FFFFFF |
  | `bn_accent` | #9A6400 | #9E0B1C (claro) / #FF5A6E (noite) |
  | fundo do launcher | #1E5B3A | #121214 |
  | `StatsView` | — | #E3132B |
  | badge (`Ui`/`PUi`) | — | #121214 |

## F. Capas Switch 2 (`dev/peanuts/ui/CoverArt.java`)
Ordem de busca:
1. Capa personalizada (`icons/<TID>.custom.png`).
2. Ícone do NACP no arquivo do jogo, tentando primeiro o idioma do aparelho.
3. Online, no site oficial da Nintendo Europe (busca pública): só resultados com "Switch 2" na plataforma, por https, usando a imagem quadrada `image_url_sq_s`.

Formato encontrado: JPEG do NACP e JPG/PNG da Nintendo. A capa é salva em cache como PNG na pasta de ícones. A capa online pode ser desligada em Configurações ("Baixar capas da internet"). Para trocar ou remover a capa: toque longo no jogo → escolher imagem (recorte central, até 1024 px) ou remover. Não foi usado nenhum serviço não oficial.

## G. Português (Brasil)
- `values-pt-rBR` com 1862 strings, 8 plurais e 18 arrays.
- 652 textos fixos no código passaram a usar `Words.s("jx_…")`.
- `pt-BR` adicionado ao seletor de idioma e ao `locales_config`.
- `i18n_xml check` e os testes de idioma passam.
- Mantidos em inglês: nomes de classe (`jx_dev_peanuts_*`), variáveis de ambiente, nomes de arquivo e linhas de log.

## H. `RELATORIO_SWITCH1_289.md`
Somente leitura. Nenhum código Switch 1 ou Prepare foi alterado.

## Impossibilidades técnicas
- Rodar um jogo Switch 1 exige host e perfil (ver o relatório), fora do escopo "não mexer no Prepare/pipeline".
- Nada foi validado no aparelho (sem adb, sem rodar o jogo).
