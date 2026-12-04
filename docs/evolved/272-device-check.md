# Evolved 272 — roteiro no aparelho (RedMagic, Adreno 830, 12 GB)

1. Instale o APK 272 por cima da 271. Faça **Prepare de novo** do OoT: os overlays `fixed_*` são novos, mas os shaders não mudam.
2. Ligue o overlay **Measurement** (271). As linhas de prova vêm do log do jogo.
3. Em cada configuração: 60 s parado e 60 s de percurso em **Kokiri Forest, casa do Link, Castle Town, Hyrule Field e caverna de Death Mountain**. Anote a mediana e o p95 do frametime e a linha `[vk] pace route` (GPU p50/p95, térmico).

## Linhas que provam cada configuração
| Configuração | Linhas esperadas |
|---|---|
| qualquer | `[nxlaunch] display: mode … resolution …x (scene WxH, overlay fixed_NNN) …, upscaler … (DM_VK_NDSR=n, DM_VK_FSR=0), VRS …` |
| Portátil 0,5x FSR1 | `WindowCrop 0,0 1280x720` e `NDSR upscaler replaced by FSR 1: 640x360 -> 1280x720` |
| Portátil 0,75x SGSR1 | `WindowCrop 0,0 1280x720`, `… SGSR 1: 960x540 -> 1280x720` |
| Dock 0,67x FSR1 (Fidelidade 30) | `WindowCrop 0,0 1920x1080`, `… 1280x720 -> 1920x1080` |
| Dock 1,0x | `WindowCrop 0,0 1920x1080`, cena 1920x1080 (`… 1920x1080 -> 1920x1080`) |
| Nativo (NDSR) | nenhuma linha `NDSR upscaler replaced` |
| 1,5x / 2,0x | `DM_RES_SCALE=1.5` / `=2` na linha display, e a linha de estatística `res scale:` (o que ficou em 1x e por quê). Se o log disser que o substituto do NDSR negou a escala, anote: é o caso "acima de 1,0x indisponível" |
| overlay faltando | `[RED] [nxlaunch] display: the pack has no fixed_NNN overlay: Prepare again` |
| VRS 2x1 / 2x2 (erick) | `VRS (DM_VK_VRS_PATH=erick, DM_VK_OOT_HOTPASS_VRS=1|2): … pipeline rate 2x1|2x2` e até 4 linhas `fragment shader … at 2x1|2x2`; sem suporte: `[RED] … fallback 1x1` |
| VRS via #607 (`DM_VK_VRS_PATH=khr607` no env.txt) | `DM_VK_VRS: the game's pipelines take the fragment shading rate as dynamic state` (precisa de `DM_VK_VRS_PASSES`) |
| Mesh | `mesh policy: … effective=compute|native|disabled` e `[vk] pace route … mesh …` |

## Matriz
- Modo: Portátil e Dock.
- Fator: 0,25 / 0,5 / 0,75 / 1,0 / 1,5 / 2,0x (e 0,67x se veio da migração).
- Upscaler: FSR1, SGSR1, Nativo e Bilinear.
- VRS: Desligado, 2x1 e 2x2.

## 10 minutos em Desempenho 60
Na página do OoT, toque em **Desempenho 60** (Portátil, 0,5x, FSR1, VRS 2x2, mesh desligado, cap 60, Hold 60, RAM Saver desligado). Jogue 10 min em Kokiri Forest e Hyrule Field e colete uma linha `[vk] pace route` a cada 5 s: GPU p50/p95, `hold`, `thermal`. Anote também a temperatura do SoC e a RAM no início, aos 5 e aos 10 minutos. A grama e a névoa somem sem mesh: isso é esperado.

## Buracos no terreno com o RAM Saver (Hokkaido 949a461)
Em Fidelidade 30, ligue **RAM Saver** e atravesse Hyrule Field e Kokiri Forest. Procure buracos ou falhas no terreno. Se aparecerem, o RAM Saver sai do OoT por padrão.
