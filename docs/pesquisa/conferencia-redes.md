# Conferência com redes reais

Programa: `./build.ps1 -Target tool` e depois `build/esgoto_save.exe <pasta-do-save> [pasta-do-jogo]`. Trabalha só sobre cópias.

## Resultado do programa

| Rede | Esperado | Programa |
|---|---|---|
| R1, Salvador | Passa | Passa |
| R2, Salvador | Passa | Passa |
| R3, Rio | Não passa no trecho tanque → conector | Não passa: sobe 8,45 m nesse trecho |
| R4, Belém | Mesmo resultado em projeto e pronta | Passa, com aviso de projeto. Só existe no segundo save, então falta comparar com ela pronta |
| R5, Rio | O esgoto sai pelo ramo bom | Caminho até o emissário passa; ramo sem saída listado |
| "brasil" e "brasil 1" | Igual ao jogo | Não passa: 432 → 429 sobe 3,62 m; 429 → 428 sobe 2,70 m |

R3 e R5 desembocam no mesmo conector, então o programa as mostra como uma rede só.

## Bombas sugeridas

| Trecho | Modelo | Local (x, z) | Terreno | Entrada | Saída |
|---|---|---|---|---|---|
| R3 | -15 m | 3428, -3895, a 8 m do conector | 20,59 | 4,71 | 18,47 |
| "brasil" 432 → 429 | -5 m | -1718, -8008, a 8 m do conector 429 | 50,88 | 44,76 | 48,76 |
| "brasil" 429 → 428 | -5 m | -1444, -7909, a 49 m do canal 428 | 54,51 | 48,39 | 52,39 |

A sugestão da R3 tem só 2 cm de folga na saída sem contar com a tolerância de 2 m do jogo.

## Conferido no jogo

Saves `teste-esgoto-3`, `4` e `5`. Volumes somando "water" e "usagewater".

| Prédio | Save 4 | Save 5 | Leitura |
|---|---|---|---|
| Tanque R1 (388) | 0,47 m³ | 0,54 m³ | Escoa; para abaixo de 0,6 m³, como previsto |
| Tanque R2 (389) | 0,57 m³ | 0,56 m³ | Escoa |
| Tanque R4 (408), já construído | 11,75 m³ | 0,58 m³ | Escoa; mesmo resultado que em projeto |
| Tanque R3 (393) | 12,00 m³ | 12,00 m³ | Cheio: não escoa, como previsto |
| Bomba -15 m na R3 (421) | não existia | 1,00 m³ | Cheia: recebe do tanque e não consegue mandar ao conector |

A bomba foi instalada a 22 m do **tanque**, porque a orientação dada ao jogador era ambígua. Ali a saída fica a 9,56 m e o conector a 18,45 m: sobe 8,88 m. Lendo o save 5, o programa aponta exatamente esse trecho como ruim.

As alturas da bomba instalada batem com o modelo usado no cálculo (`.ini` + 0,38 m, margem de 0,15 m).

### Bomba perto do conector (save `teste-esgoto-6`)

O jogador trocou a bomba por uma de -10 m, a 14 m do conector. O programa responde "Passa" e o jogo escoa: o emissário da R3 (391), sempre vazio até o save 5, tem 0,05 m³; a bomba, que estava cheia, caiu para 0,07 m³.

| Trecho | Pontas | Desnível |
|---|---|---|
| Tanque 393 → bomba 421 | 10,00 → 10,15 | sobe 0,15 m |
| Bomba 421 → conector 392 | 17,96 → 18,45 | sobe 0,48 m |

Os dois canos sobem e o esgoto passa: a folga existe no jogo, e a bomba eleva como calculado.

## Mod dentro do jogo (20/12/2026)

Versão 1.0, 12 min de jogo com a ferramenta ligada por 11, tela 3440 x 1440, escala da interface 0,93. O jogador seguiu o roteiro (perfil, teste da rede, câmera, arrastar, menus, alturas, Esc, apagar, demolir, salvar e recarregar) e disse que tudo funcionou. O registro não tem falha do mod.

No `teste-esgoto-7` a rede construída com a ajuda do quadro é tanque 422 → conector 423 → emissário 391: sobe 1,79 m e depois desce 14,92 m. O programa responde "Passa".

Depois das correções da revisão (`6865366`), o jogador conferiu no jogo: o resultado muda ao demolir o emissário com a janela aberta; a referência continua no segundo conector depois do Esc; e o cano sem tanque mostra o aviso certo.

| Item do projeto | Situação |
|---|---|
| "Passa" e "Não passa" iguais ao jogo | Conferido nas redes R1 a R6, fora do jogo, com a mesma conta que o mod usa |
| Mesmo resultado em projeto e construída | Conferido (R4) |
| Bomba recomendada faz o trecho escoar | Conferido (R3) |
| Memória e save com as mesmas alturas e ligações | Conferido (`memoria-do-jogo.md`) |
| Quadro ao posicionar igual ao teste depois | Dito pelo jogador; as alturas do quadro não foram anotadas para comparar |
| Jogo abre, carrega e salva com os outros plugins | Conferido, 18 plugins |
| Versão diferente do jogo: mod inativo | Só pelo código; não há outra versão para testar |

## Não conferido

O valor exato do limite de 2 m vem só do código. Observado: subida de 0,48 m passa, de 8,45 m não passa.

Divergência entre programa e jogo é defeito: corrigir com um teste novo antes de seguir.
