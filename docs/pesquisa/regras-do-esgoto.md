# Regras do esgoto no jogo

Jogo 1.2.0.9, executável `0x6B05A574`. Endereços são relativos ao início do executável. Fontes: leitura do código e os saves `teste-esgoto-1`, `teste-esgoto-2`, `3828 - brasil` e `27039 - brasil 1`, sempre por cópia.

## Resumo

O esgoto passa de um prédio para o próximo quando:

```
altura da conexão de saída - altura da conexão de entrada + 2,0 m > 0
```

- Só contam as **duas pontas**, de prédio a prédio. Emendas soltas e subidas no meio do cano são ignoradas.
- O cano pode subir **até 2 m**, seja qual for o comprimento. Não existe inclinação mínima.
- A inclinação não muda a vazão. Ela depende do tamanho do cano e, nas bombas, da energia.
- Regra usada no cálculo: `maxRise = 2,0`, `checkEveryPoint = não`, sem `minSlope`.

## Evidência da regra de fluxo

A atualização geral (`0x1523B0`) chama uma função por tipo de prédio:

| Tipo interno | Prédio | Função | Comparação |
|---|---|---|---|
| `5Eh` | Tanque | `0x1A6D40` | `0x1A7128` |
| `5Dh` | Bomba, conector, divisor | `0x1A73A0` | `0x1A76F4` |
| estação de tratamento | Tratamento | `0x1E9EC0` | `0x1EC519` |

As três fazem a mesma conta para cada conexão de saída do tipo `14h` (esgoto):

1. Seguem os canos construídos enquanto o ponto tiver exatamente um ou dois canos, até achar um ponto com prédio. Um ponto solto com três canos interrompe o caminho.
2. Exigem o prédio de destino pronto.
3. Calculam `saída.y - entrada.y + 2,0`. O 2,0 é a constante em `0x951838`. Só transferem se o resultado for maior que zero.

A posição usada é a do mapa: o mesmo campo alimenta o ímã do cursor em `0x3D09E0`.

A função de transferência (`0x1A3F40`) só move algo quando a origem tem pelo menos **5% da capacidade**: 0,6 m³ num tanque de 12 m³. Um tanque com menos que isso parece parado, mas está normal. É o caso do tanque 470 do save "brasil", com 0,04 m³ num save e 0,06 m³ no outro.

As funções de **água** (`0x1D90C0`, `0x19F260`) usam outra conta, com nível do reservatório e pressão. Não servem para esgoto.

**Observado no jogo** (saves `teste-esgoto-3` a `5`): as redes que descem esvaziam até pouco menos de 0,6 m³; trechos que sobem 8,45 m e 8,88 m ficam cheios. Trechos que sobem 0,15 m e 0,48 m escoam (`teste-esgoto-6`). O limite de 2 m em si ainda vem só do código. Ver [conferencia-redes.md](conferencia-redes.md).

## Ramificações (R5)

Cada saída é tratada em separado, então um prédio com várias saídas manda esgoto por todas que aceitarem. Um ramo sem saída enche e para de receber; os outros continuam. Consequência: a origem escoa se **pelo menos um** caminho for bom. O ramo ruim continua listado como problema.

O conector comum tem uma única saída. Ramificam: o divisor da oficina (`3305964835/splitter`), as estações de tratamento, as estações de veículos e os canais da oficina.

## Construção

O trecho `0x53A8C0`–`0x53AFD4` compara o sentido da conexão com a diferença de altura entre as pontas, usa o aviso 1134 ("Exige uma inclinação") e abaixa os pontos intermediários que subiriam contra o sentido.

O jogo deixou construir a R3, que sobe 8,45 m, e há canos que sobem 3,62 m e 2,71 m no save "brasil". Portanto, **ter conseguido construir não garante que escoa**. Não foi determinado em que casos o aviso impede a obra. Por isso a recomendação de bomba prefere canos que descem, sem contar com a folga de 2 m.

## Formato dos saves

**Água ou esgoto.** O campo em `+0x44` do registro do cano é o tamanho: 5 a 9 é esgoto (7 nos saves de teste, 9 em "brasil"), 2 é água (R7).

**Projeto ou pronto.** Cano: `+0x50` é o índice do prédio-canteiro, ou -1 se construído (409 na R4). Prédio: fração construída em `+0x3E8` a partir do nome, 1,0 pronto e 0,0 na R4. Cano ou prédio por terminar faz a rede aparecer como "em projeto". A R4 só existe no segundo save, como canteiro. Falta comparar a mesma rede antes e depois da obra.

**Registro do cano** em `waterpipes.bin`, depois dos pontos, em inteiros de 32 bits: `n`, ponto A, ponto B, 0, 0, `2(n+2)`, `2(n+2)`, 0, 0, `n+1`; comprimento em `+0x38`. O tamanho total não foi decifrado; os registros são achados por esse padrão. A ordem A→B não indica o sentido do fluxo. Os blocos seguintes, de 704 bytes, trazem o centro de cada pedaço do modelo; como só as pontas contam, o leitor não os usa.

**Prédios** em `buildings_game.bin`: quantidade no início e registros em ordem, que é o número do prédio. Cada registro é achado por padrão: 1 em `+0xD8`, 1,0 em `+0x358` e `+0x398`. O item de estoque `workers` imita esse padrão e é descartado; a contagem tem de bater com a do início. O nome fica no começo do registro, com a posição em `+0x39C` (e cópia em `+0x34C`). Prefixos: `MIRRORZ_` para espelhado e `DLC3_` para os modelos de tijolo. Nomes com número e barra são da oficina Steam.

**Número da conexão.** É a ordem dos blocos `$CONNECTION_*` do `.ini`, começando em 0 e contando pedestres e ruas. `INPUT` e `OUTPUT` dão o sentido.

| Prédio | Entradas | Saídas |
|---|---|---|
| Tanque | não tem | 1 |
| Conector | 1, 2, 3 | 4 |
| Bomba | 2 | 1 |
| Emissário | 2, 3, 4 | não tem |
| Divisor `3305964835/splitter` | 1 | 2, 3, 4 |
| Canal `2796035012/canal` | 1, 2, 3 | 4, 5, 6 |

Onde ficam os `.ini`, depois de tirar `MIRRORZ_`: modelos comuns em `media_soviet/buildings_types/<nome>.ini`; `DLC3_<nome>` em `media_soviet/dlc3/buildings/<nome>/building.ini`; oficina em `workshop/content/784150/<nome>/building.ini`. Linhas `$CONNECTIONS_*` (plural) não entram na numeração.

Todas as conexões de esgoto dos quatro saves batem com o `.ini` em altura e distância do centro (margem de 0,15 m). Estações de tratamento, estações de veículos e fábricas não aparecem nesses saves; se a numeração delas for outra, o leitor responde "sentido desconhecido".

## Alturas (R6)

A posição gravada do prédio é a altura do **terreno** no local, já nivelado. A conexão fica em `terreno + 0,38 + valor do .ini`, igual em todos os tipos conferidos: tanque -1,76 (= -2,14 + 0,38), conector -2,82, emissário -3,82, divisor -1,62 e canal (51,11 e 54,31 com terreno em 55,23).

Bombas em relação ao terreno: saída -2,12; entradas -6,12, -9,93 e -15,872.

**Terreno.** `heightmap.dds` traz 2048 × 2048 números de 32 bits depois de 128 bytes de cabeçalho. `altura = 500 × valor - 15,0`. Coluna = `(x / 20000 + 0,5) × 2048`, linha = o mesmo com `z`. Conferido com 401 e 466 prédios: diferença mediana de 2 a 3 mm.

As bombas da R6 não estão ligadas a canos, então suas conexões não foram conferidas uma a uma.

## Previsão para os saves

| Rede | Pontas | Previsão |
|---|---|---|
| R1 | 19,16 → -3,47 | Passa |
| R2 | 8,84 → 7,77 → -3,47 | Passa |
| R3 | 10,00 → 18,45 | Não passa, sobe 8,45 m |
| R4 | 13,27 → -3,20 | Passa, em projeto |
| R5 | um ramo até o emissário, outro sem saída | Passa, com ponta sem saída listada |
| "brasil", 432 → 429 | 44,78 → 48,40 | Não passa, sobe 3,62 m |
| "brasil", 429 → 428 | 48,40 → 51,11 | Não passa, sobe 2,71 m |
