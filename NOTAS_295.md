# Cherry Native 295 (Build A)

Base `293@84fa612`, branch `build-a`, versionCode 295.

## Parte 1: motor do Zelda (feita)
1. **Quadro de reserva no 30:** `pb_hold_reserve` em `vka_pacing.h`. O gate em `vka_present.c` deixa um quadro pronto quando o p90 da GPU passa do período. A chave é `DM_VK_PACE30_RESERVE`, que vem ligada (1).
2. **Reancoragem e folga:** `DM_VK_PACE30_REANCHOR` e `DM_VK_PACE30_SLACK_MS` agora vêm em 0. As chaves continuam existindo.
3. **ADPF:**
   - o trabalho reportado nunca é menor que o span (`vka_perf.c`: work, `wd_total`, `H.report` e tadpf);
   - `DM_VK_FID30_ADPF` vem em 0;
   - a sessão da thread de apresentação também reporta o span. O `comp_ns` não é usado no Android (`vka_perf.c:914`), e a linha "computation asked" saiu do log.
4. **Busy-wait:**
   - no Fidelity 30, o padrão passa a ser o modo 1;
   - com a sessão `graphics-pipeline` aceita e sem a chave definida, fica desligado (`bw_mode`).
5. **Performance 60:** o piso de GPU fica no modo 1 onde existe `VK_QCOM_queue_perf_hint` (`vka_floor_mode_set`).
6. **Mesh:** ligado no Fidelity (`GameDisplay.FIDELITY_30`, `meshOff=false`) e desligado no Performance e no Low End. A escolha do usuário por jogo é mantida.
7. **Grama:** `DM_VK_MESH_EMU_COND` vem em 0 (`vka_exec.c`).
8. **Verificação de ambiente:**
   - `zelda_env_ref.tsv` lista os presets e as linhas `@engine` (cada padrão do motor, conferido no fonte);
   - `zeldaEnvCheck` roda no `preBuild`, e o build falha se algo divergir.
9. **Log:** a linha `[nxlaunch] resolution …` foi removida (`GameActivity`, `resNote`).

## Parte 2: interface (parcial)
**Feito:**
- **12:**
  - a grade ganhou 96 dp de margem embaixo, então o "+" não cobre a última capa;
  - os filtros ficam numa linha só, sem corte nem reticências;
  - S1 e S2 continuam misturados.
- **13:** o hambúrguer mostra só as seções de Aplicativo (Controles, Telas, Aplicativo, Ajuda, Desenvolvedor, Sobre), mais Usuários e Wiki, sem grupos e sem título.
- **16:**
  - os painéis "1" e "2" continuam separados;
  - o `settingsSplitTest` roda no `preBuild` e o build falha se uma linha aparecer nos dois.
- **17 (parcial):**
  - o texto sobre "DM_CTL" saiu de todas as línguas (pt: "Vale na próxima abertura.");
  - a linha "CPU cap ?" saiu da sobreposição.
- **19:**
  - cada tentativa de capa grava uma linha em `<files>/logs/covers.txt` (TID, nome, filtro de console, consulta, HTTP, resultados, motivo e arquivo de cache);
  - o "Compartilhar log" envia esse arquivo junto;
  - a busca agora manda um User-Agent de navegador.
  - O filtro pelo Title ID, o nome do perfil e o cache validado já existiam (DEF-B B8).
- **20:** `stringsPtTest` e `uiStringsCheck` rodam no `preBuild` e passaram.
- **21:** o Sobre não mostra mais a contagem "Peanuts cracked" (`SettingsPage`).
- **22:** o aviso de jogo de Switch 1 (`Switch1Soon`, da DEF-B) foi mantido.

**Ficou de fora, com motivo:**
- **Itens 10, 11, 14, 15, 17 (menu completo) e 18:** são o porte da interface do Peanuts 0.1.11-1.
  - Comparado com o `dev.peanuts` da Cherry, o 0.1.11-1 tem 148 arquivos novos e 119 diferentes, cerca de 79 mil linhas.
  - Os 119 diferentes carregam as customizações da Cherry (cereja, Zelda, `DM_OPT_*`, importadores), então é um merge arquivo por arquivo, e não cabe nesta build.
  - Não troquei as telas pela metade, para não quebrar o app.
- **Item 19, causa no RedMagic:** não está provada; não há log do aparelho.
  - Esta build grava `covers.txt` para mostrar a causa no próximo log.
  - O User-Agent é a hipótese mais barata e já está aplicado.

## Testes
- Rodados: o build (`assembleRelease`, que inclui `zeldaEnvCheck`, `settingsSplitTest`, `stringsPtTest` e `uiStringsCheck` no `preBuild`) e o `check_jni`.
- Nenhum outro.
