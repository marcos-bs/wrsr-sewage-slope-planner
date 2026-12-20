# Dados do esgoto na memória do jogo

Jogo 1.2.0.9 (carimbo `0x6B05A574`). Deslocamentos em [layout.h](../../src/game/layout.h). Lidos no código do executável.

Conferido no jogo com `esgoto_diag.dll`, save `teste-esgoto-6`, 20/12/2026: 10 canos de esgoto, 20 pontos e 23 prédios de esgoto com as alturas do save; terreno igual ao `heightmap.dds` (até 0,006 m); base do prédio igual ao terreno (até 0,067 m). A posição da conexão no prédio vem sem os 0,38 m; a do ponto já os inclui. O nome do modelo está no início dele. No segundo teste: ferramenta `sewage_switch` com as quatro conexões do modelo a −3,2; janela aberta com o prédio clicado; mouse no terreno; Esc; e tudo de novo após recarregar o save. Nenhum erro "skins resolve building".

| Dado | Onde | Evidência no executável |
|---|---|---|
| Objeto da partida | `exe+0xA1EF20` | `0x456B9B` carrega `waterpipes.bin` usando `0xA2EAB0`, e `0x45250E` salva usando `partida+0xFB90` |
| Pontos e canos | `partida+0xFB90` → `+0x298` e `+0x2B0` | `0x594F40` grava os dois vetores no save |
| Traçado do cano | `cano+0x08` (no save, depois dos blocos do registro), itens de 24 bytes: posição e, em `+0x14`, distância acumulada; não inclui as pontas | `0x578BC0` soma as distâncias da ponta A até a B. Conferido em 150 canos de 8 saves |
| Prédios | `partida+0x11BB8` | `0x1524FF`, laço que atualiza todos os prédios |
| Ferramenta em uso | `partida+0xD4C8`; nome no início do item | `0x30F69C` compara com `sewagepipe_0`, `conveyor` etc. |
| Construção presa ao mouse | item `+0x48` → modelo; tipo em `modelo+0x368` | `0x32D4F0`; `0x3008B7` desenha o modelo no mouse |
| Conexões do modelo | `modelo+0x300`, passo `0x60`, altura em `+0x0C` | `0x12D57C` lê `$CONNECTION_SEWAGE_*` do `.ini`; `0x2D7F50` aplica a posição do prédio |
| Mouse no terreno | `partida+0xF9C` | `0x231B13` posiciona a construção ali |
| Altura do terreno | `C3D_TERRAIN::CollisionTerrainHeightOverPoint`; objeto em `[exe+0x9DDC88]+0xF78` | `0x31096B` |
| Posição do prédio | `C3D_NODE` embutido em `prédio+0x320` | 318 chamadas a `GetPosition` |
| Janelas abertas | `partida+0xCB60`; objeto mostrado em `janela+0x240` | `0x7244B7`, que procura a janela já aberta para o mesmo objeto |
| Esc | `C3D_INPUT+0x101`, um por aperto | `0x32C6F4` solta a ferramenta e zera o byte; `0x32C92A` abre o menu quando não há ferramenta nem janela |

**Os canos fazem curva.** Na R1 o traçado se afasta 88 m da linha reta; por isso o perfil, a posição da bomba e o cano sob o mouse precisam do traçado real.

**Esc.** Com referência, sem ferramenta e sem janela aberta, basta zerar o byte antes de o jogo lê-lo. Com a janela do prédio aberta, o jogo usa o Esc para fechá-la (visto no teste); nesse caso a tecla fica com o jogo e a referência continua.
