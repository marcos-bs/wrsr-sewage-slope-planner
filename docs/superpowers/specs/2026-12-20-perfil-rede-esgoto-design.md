# Mod de perfil e teste da rede de esgoto

Data: 20/12/2026. Estado: aprovado. Ampliado na mesma data com a altura das construções, a pedido do jogador.

## Intenção

O jogador só descobriu que o encanamento estava errado depois que os cidadãos passaram a usá-lo e o tanque transbordou. O mod deve mostrar, antes disso, se o esgoto vai escoar, quais trechos estão ruins e onde uma bomba resolve.

Público: o próprio jogador, em Workers & Resources: Soviet Republic 1.2.0.9 (64 bits), com Tesmio Loader 0.4.6 e vários outros plugins ativos.

## Objetivos

1. Clicar num cano de esgoto, pronto ou em projeto, e ver um gráfico da altura da entrada à saída.
2. Testar a rede, pronta ou em projeto, e saber se o esgoto chega ao destino.
3. Identificar cada trecho ruim.
4. Recomendar, quando possível, o local da bomba, o modelo e as alturas.
5. Mostrar a altura de cada construção de esgoto e, antes de construir a próxima, dizer se o esgoto vai passar entre as duas.

## Fora do escopo

- Construir, mover ou apagar qualquer coisa, ou alterar o save.
- Avaliar capacidade do cano, vazão, energia da bomba, poluição ou tratamento.
- Analisar redes de água, aquecimento ou outros dutos.
- Pintar os canos no mapa. Fica como possível complemento futuro.

## O que seria um fracasso

- Dizer "passa" para uma rede que transborda por inclinação ou ligação errada. Na dúvida, o mod responde "não foi possível verificar" e diz por quê.
- Recomendar uma bomba que não resolve.
- Travar o jogo, corromper o save ou atrapalhar outros plugins.

## Abordagens

| Caminho | A favor | Contra |
|---|---|---|
| **A. Plugin Tesmio com painel próprio (escolhido)** | Funciona enquanto se projeta, sem salvar e sem depender de outro mod | Exige localizar os canos na memória; atualização do jogo pode quebrar |
| B. Plugin usando o Republic UI | Janelas e gráficos prontos | Troca boa parte da interface, é recente e pode conflitar; a leitura da memória continua necessária |
| C. Programa externo que lê o save | Simples e sem risco para o jogo | Obriga a salvar e trocar de janela; não usa o Tesmio |

O jogador escolheu A para ter a ferramenta dentro do jogo.

## Comportamento

"Em projeto" significa cano já posicionado, à espera de construção. O cano que ainda está sendo arrastado com o mouse não é analisado nesta versão.

### Abrir e selecionar

Um botão ou atalho liga a ferramenta. Com ela ligada, o clique num cano de esgoto abre a janela. Com ela desligada, o mod não interfere nos cliques. O atalho é configurável e o padrão não pode coincidir com teclas do jogo (Q, E, F2 e F3 já são usadas).

### Janela única (escolha do jogador)

- Gráfico do caminho que passa pelo cano clicado, seguindo o fluxo até o destino. Eixo horizontal: distância. Eixo vertical: altura.
- Linha do terreno e linha do cano. O trecho clicado fica em destaque.
- Altura em cada ponto e inclinação em cada trecho. Trecho é a ligação de um prédio ao seguinte, que pode ter emendas soltas no meio. Trecho bom em linha verde contínua; ruim em vermelha tracejada, para não depender só da cor.
- Resultado em texto, recomendação e os botões "Testar rede" e "Ir até o problema".

```
 Perfil da rede de esgoto                               x
   ~~~~terreno~~~~~~~~/\~~~~~~~~~~~~~~
   o----____                /o----____
            ----o  - - - - -          ----o
   Tanque     Conector 1   Conector 2    Emissário
 O esgoto para no trecho 2: sobe 2,8 m (máximo 2 m)
 Sugestão: bomba -5 m junto ao Conector 2
 [Testar rede]  [Ir até o problema]
```

Se vários caminhos passam pelo cano, o gráfico mostra o que contém o primeiro problema, ou o mais longo se não houver problema. O jogador pode alternar entre eles.

### Altura das construções

Com a ferramenta ligada, o clique numa construção de esgoto (tanque, conector, bomba, tratamento, emissário, estação), pronta ou em projeto, abre um quadro com a altura do terreno, da entrada e da saída. Ela vira a **referência**. A janela do jogo para o prédio abre normalmente.

```
 Conector de esgoto
 Terreno: 20,6 m
 Entrada: 17,8 m    Saída: 17,8 m

 Vindo de: Tanque (saída 18,8 m)
 Desce 1,0 m: PASSA
```

Ao posicionar outra construção de esgoto, antes de confirmar, as alturas dela aparecem perto do mouse e acompanham o movimento, com "Passa" ou "Não passa" em relação à referência. Se não passar, o quadro diz quantos metros o terreno precisa baixar.

Sentido da conta: da referência para a nova. Se a nova não tem entrada ou a referência não tem saída, a conta é da nova para a referência, e o quadro diz qual das duas usou. Se nenhuma das duas for possível, mostra só as alturas. Havendo várias entradas ou saídas em alturas diferentes, vale o pior caso: saída mais baixa e entrada mais alta.

A referência troca com o clique em outra construção de esgoto e termina no "x" do quadro ou com Esc:

| Situação | Esc |
|---|---|
| Construção presa ao mouse | O jogo solta a construção; a referência continua |
| Janela do jogo aberta, como a do prédio clicado | O jogo fecha a janela; a referência continua |
| Nada no mouse nem janela aberta, com referência | Limpa a referência e fecha o quadro; o menu do jogo não abre |
| Sem referência | Funciona como no jogo |

Se não for possível identificar a construção presa ao mouse, o mod mostra a altura do terreno sob o mouse, o terreno mais alto que ainda passa para cada tipo de prédio seguinte, e Esc limpa a referência junto.

### Testar rede

O teste parte de todos os tanques e demais saídas de esgoto ligados à rede do cano clicado e segue cada caminho por conectores, bombas, tratamento e estações até um destino. Destinos: emissário, ou estação de veículos que receba esgoto. A estação de tratamento recebe e devolve esgoto, portanto o caminho continua depois dela.

Um caminho falha quando:
- num trecho, a entrada do próximo prédio fica 2 m ou mais acima da saída do anterior (regra do jogo, confirmada em `docs/pesquisa/regras-do-esgoto.md`; subidas no meio do cano não contam);
- termina numa ponta solta ou não alcança destino;
- volta para um ponto por onde já passou.

Todos os problemas são listados, não só o primeiro. "Ir até o problema" leva a câmera ao item selecionado.

O resultado é um destes: **Passa**, **Não passa** ou **Não foi possível verificar**. "Passa" vale só para inclinação e ligação. A janela sempre mostra: "Não verifica capacidade do cano nem energia das bombas".

Ramificações: cada saída é independente no jogo, e um ramo travado não impede os outros. Se um tanque tem ao menos um caminho bom, ele escoa; os problemas dos outros ramos continuam listados.

Uma rede ainda não construída é avaliada como se já estivesse pronta, e a janela informa que há partes em projeto.

### Recomendar bomba

Alturas em relação ao terreno no ponto de instalação: valores dos arquivos do jogo mais os 0,38 m que ele levanta a base de todo prédio:

| Modelo | Entrada | Saída | Elevação |
|---|---|---|---|
| -5 m | -6,12 m | -2,12 m | 4,0 m |
| -10 m | -9,93 m | -2,12 m | 7,81 m |
| -15 m | -15,872 m | -2,12 m | 13,752 m |

A saída não depende do modelo, só do terreno. Por isso o local vem primeiro:

1. Percorrer o trecho ruim e os anteriores a ele no caminho, em qualquer posição ao longo do cano e não só nos conectores, procurando pontos onde a saída da bomba (terreno - 2,12 m) desça até a entrada do próximo prédio.
2. Em cada ponto, escolher o modelo mais raso cuja entrada fique abaixo da saída do prédio anterior. Se nada servir só descendo, aceitar os 2 m de folga do jogo e avisar isso.
3. Preferir o modelo mais raso; em empate, o ponto mais próximo do trecho ruim.
4. Testar de novo o caminho com a bomba simulada. Só recomendar se o trecho passar.

A recomendação informa local, modelo e alturas de entrada e saída. Se nenhuma bomba servir, o mod diz isso e quantos metros faltam. Trechos ruins diferentes podem receber uma bomba cada, e o caminho é testado de novo com todas elas; se ainda falhar, a janela diz qual trecho continua ruim. Não propõe bombas em sequência para vencer um mesmo trecho.

O mod não confere se há espaço livre para o prédio da bomba. A janela avisa isso, e "Ir até o problema" também leva ao local sugerido.

Exemplo de conferência: cano sai do Conector 1 a 42,0 m (terreno 46,2 m) e precisa alcançar 44,8 m no Conector 2 (terreno 47,4 m): sobe 2,8 m e não passa. No Conector 1 a saída da bomba seria 44,08 m e exigiria subir. Junto ao Conector 2 a saída seria 45,28 m e a entrada do modelo -5 m, 41,28 m: os dois canos descem.

## Partes

1. **Cálculo:** recebe pontos, trechos, prédios e terreno; devolve perfis, problemas e recomendações. Não conhece o jogo nem a memória, e é testável sozinho.
2. **Leitor de save:** ferramenta de desenvolvimento que lê cópias de `waterpipes.bin` e alimenta o cálculo. Não vai no mod.
3. **Leitor do jogo:** converte os dados da memória para o mesmo formato. É o único lugar com endereços do jogo.
4. **Painel:** seleção, janela, gráfico e câmera.
5. **Plugin:** contrato do Tesmio (API 4), configuração, registro e verificação de versão.

## Segurança

- Somente leitura dos dados do jogo.
- Conferir a versão do executável na partida. Se não for a testada, não instalar nenhum gancho e registrar o motivo no log, com aviso na tela se for possível sem ganchos.
- Validar cada leitura de memória. Dado inconsistente vira "não foi possível verificar".
- Conferir os bytes originais antes de qualquer gancho. Se outro plugin já alterou o ponto, usar outro ponto ou encadear de forma segura; nunca sobrescrever.
- Conviver com os plugins habilitados no `tesmioloader.ini` do jogador.

## O que já sabemos e o que falta confirmar

Confirmado nos arquivos do jogador:
- `waterpipes.bin` guarda posição, altura e ligações dos pontos, e cita modelos de cano de esgoto e de água.
- As alturas das conexões de cada prédio estão em `media_soviet/buildings_types/*sewage*.ini`.
- O jogo tem os avisos "Exige uma inclinação" e de tanque que não escoa por inclinação errada no caminho.
- O Tesmio não oferece dados de canos, e nenhum compilador C++ foi encontrado nesta máquina.

Falta confirmar, nesta ordem, antes de construir o painel:
1. Se a janela, o clique e a câmera funcionam junto com os plugins ativos. Vem primeiro porque pode mudar a abordagem.
2. Como o save separa esgoto de água e marca canos em projeto.
3. Qual inclinação o jogo exige, e se confere cada ponto do cano ou só as extremidades.
4. De onde vêm o terreno e a posição, o tipo e as ligações dos prédios, no save e na memória.
5. Se as alturas da bomba são mesmo relativas ao terreno do local, inclusive após nivelamento.
6. Como o jogo divide o esgoto numa ramificação.
7. Onde os canos ficam na memória.
8. Como reconhecer a construção presa ao mouse, o prédio clicado e a tecla Esc.

Situação em 20/12/2026: itens 1 a 6 respondidos em `docs/pesquisa/`. O 7 e o 8 foram respondidos em `docs/pesquisa/memoria-do-jogo.md`.

Se o item 1 falhar, a alternativa é uma janela própria do mod sobre o jogo; se nem isso servir, parar e conversar com o jogador. Se o 3 não puder ser determinado com segurança, parar e conversar. Se o 7 falhar, parar e reavaliar a abordagem C.

## Ordem de construção

1. Teste descartável de janela, clique e câmera dentro do jogo, com os plugins ativos.
2. Leitor de save e cálculo, conferidos contra redes reais do jogador.
3. Leitura da memória, comparada com o save do mesmo momento.
4. Painel e seleção.
5. Teste da rede, recomendação e câmera na janela.
6. Altura das construções e comparação ao posicionar.

Instalar o compilador da Microsoft exige autorização do jogador antes do download.

## Como saber que está pronto

- Numa rede que escoa no jogo, o mod diz "Passa"; numa que transborda por inclinação, aponta o trecho certo.
- Os mesmos resultados valem para uma rede em projeto e depois de construída.
- Ao instalar uma bomba recomendada, o trecho passa a escoar no jogo.
- Memória e save dão as mesmas alturas e ligações.
- O resultado mostrado ao posicionar uma construção é o mesmo do teste da rede depois de construída.
- O jogo abre, carrega e salva normalmente com os plugins que o jogador usa.
- Numa versão diferente do jogo, o mod fica inativo.

### Redes de teste

O jogador monta, num save separado e com orientação passo a passo, uma rede que escoa, uma que não escoa por inclinação, uma com ramificação e uma em projeto. As conferências dentro do jogo são feitas por ele ao fim de cada etapa. Os saves atuais são lidos apenas por cópia.

## Decisões a cargo de quem constrói

Estrutura do código, técnica de desenho da janela, aparência final dentro do que o jogo permite, tecla padrão e formato da configuração. Textos em português.
