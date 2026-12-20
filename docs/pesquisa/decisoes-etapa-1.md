# Decisões tomadas na etapa 1

Feitas durante a execução, na ordem. Cada linha traz o motivo e o custo se estiver errada.

- branch esgoto-etapa-1 na própria pasta, sem worktree — repositório recém-criado, sem outro trabalho nele — custo se errado: nenhum relevante
- Tarefa 2: painel capturado por BeginDraw, fonte lida do endereço global 0x9DF330 e fim de quadro por RefreshData, em vez de PrintLeftUnicodeNoArg — esta só tem 3 usos no jogo e poderia nunca ser chamada — se errado: texto ou janela não aparecem no teste descartável
- Tarefa 2: tarefas 3, 5, 6 e 7 feitas antes do teste no jogo — o cálculo serve para qualquer abordagem de janela e junta os pedidos ao jogador numa sessão só — se errado: nenhum retrabalho previsto no cálculo
- Tarefa 6: estação de veículos e fábricas com saída de esgoto também são ponto de partida — o projeto diz "tanques e demais saídas de esgoto", o plano citava só tanques — se errado: caminhos extras na lista
- Tarefa 6: cano que chega numa saída (sentido contrário) conta como ponta sem destino — o esgoto não entra por ali — se errado: mensagem menos precisa
- Tarefa 7: primeiro procura a bomba dentro do trecho ruim; só se não houver, nos anteriores, marcando bypass=true — conectores têm altura fixa, então bomba antes deles exige cano novo até o fim do trecho ruim — se errado: sugestão mais conservadora que o necessário
- Tarefa 7: posições exatamente sobre um conector não são candidatas — não há como construir dois prédios no mesmo lugar — se errado: perde no máximo 1 m de margem
- Tarefa 7: se as pontas já descem e só o meio sobe, recomenda refazer o cano, sem bomba — bomba seria gasto inútil — se errado: jogador refaz um cano
- Tarefa 7: PumpAdvice ganhou pipe, dist e bypass — necessários para testar de novo e para a etapa 2 explicar o local — se errado: campos a mais
- Tarefa 7: 'quanto falta' é medido só no próprio trecho ruim — é onde o jogador vai mexer — se errado: número maior que o de um ponto alternativo
- Tarefa 2: v0.2 zera os dois bytes do botao esquerdo em C3D_INPUT enquanto o clique e da janela — interceptar as funcoes nao cobre as leituras diretas — se errado: clique perdido ou preso ate soltar o botao
- Tarefa 2: v0.2 desenha no PrintAllTexts que retorna em 0xC7FD4, logo antes do cursor — substitui a contagem por quadro — se errado: janela nao aparece (o log avisa)
- Tarefa 2: v0.3 procura 0xC7FD4 na pilha (RtlCaptureStackBackTrace, 8 niveis) — funciona com outros plugins no meio — se errado: janela nao aparece, o log avisa
- Tarefa 2: v0.4 desenha apos 0x34B1EB, redesenha o cursor por cima e so retem clique se a janela foi desenhada nos ultimos 3 quadros — se errado: cursor duplicado ou clique atravessa
- Tarefa 2: contorno amarelo e sobreposicao com o menu ficam para a etapa 2 — nao impedem a abordagem — se errado: retrabalho na janela
- Tarefa 2: aceitar 6 min na v0.4 (14 min na v0.1) em vez de 10 min na versao final do spike — codigo descartavel — se errado: instabilidade tardia aparece so na etapa 2
- Tarefa 4: SlopeRule vira so maxRise=2,0 m (sem minSlope/checkEveryPoint), conta de predio a predio — e o que o executavel faz (0x1A7128, 0x1A76F4, 0x1EC519) — se errado, o mod aprova rede que nao escoa; conferir no jogo na tarefa 8
- Tarefa 4: no limite exato de 2 m (margem 1 mm) responde "nao passa" — jogo usa > estrito — se errado, recusa uma rede no limite
- Tarefa 4: emenda solta com 3+ canos = ponta sem saida — o jogo so atravessa emendas de 2 canos — se errado, acusa problema inexistente
- Tarefa 4: origem com ao menos um caminho bom passa, demais problemas listados (substitui a regra provisoria "Unknown") — saidas sao independentes no jogo — se errado, aprova tanque que escoa so em parte
- Tarefa 4: bomba recomendada primeiro so com canos que descem, depois com a folga de 2 m (usesTolerance) — a obra pode recusar cano contra o sentido — se errado, sugere bomba mais funda que o necessario
- Tarefa 4: alturas da bomba somam 0,38 m ao .ini; canal, conector, tanque, emissario e divisor conferidos, bombas nao — se errado, recomendacao desviada em 0,38 m
- Tarefa 4: regra comprovada por leitura do codigo, sem observacao de escoamento nos saves — conferencia fica na tarefa 8
- Tarefa 4: readSewage recebe tambem a pasta do jogo (.ini dos predios) — o sentido das conexoes so existe la — se errado, so a assinatura muda
- Tarefa 4: o leitor guarda so as pontas de cada cano (points = a, b), sem o tracado do meio — o jogo so compara as pontas — se errado, o grafico do save mostra reta; o mod lera o tracado da memoria na etapa 2
- Tarefa 4: sentido da conexao so e aceito se altura e distancia baterem com o .ini (0,15 m), senao Unknown — numeracao em tratamento/estacoes nao foi vista em saves — se errado, "nao foi possivel verificar" nesses predios
- Tarefa 8: Report ganhou `pipes`; redes que so se encontram no emissario sao independentes — o programa as juntava e escondia uma — se errado, duas redes aparecem separadas
- Tarefa 8: origem com ramo ruim e ramo nao verificavel vira Unknown, nao Fail — na duvida o projeto manda dizer que nao deu para verificar — se errado, aviso menos direto
- Tarefa 8: programa afasta a bomba 8 m dos predios das pontas — a 1 m o predio nao cabe; 8 m e estimativa — se errado, local sugerido nao cabe ou fica longe demais
- Tarefa 8: revisao final roda antes da conferencia no jogo, que depende do jogador — se o jogo divergir, a correcao tera teste proprio mas nao passara pelo revisor
- Revisão: itens "Declined to judge" do revisor mantidos como estao — todos sao decisoes ja registradas, cosmeticos ou a conferencia no jogo — se errado, ver cada ruling correspondente
- Revisão: empate entre bombas usa a saida mais alta, nao o ponto mais proximo como diz o projeto — da mais folga — se errado, bomba um pouco mais longe

Conferidas depois no jogo: regra de escoamento, alturas da bomba e ramificação (ver [conferencia-redes.md](conferencia-redes.md)).

# Pontos menores adiados

- validate nao confere se o cano citado pelo ponto termina nele — OBRIGATORIO antes do leitor de memoria da etapa 2
- cano clicado fora de qualquer caminho herda o resultado da rede — etapa 2 deve dizer que nao foi testado
- terreno conhecido so em parte da motivo enganoso para falta de bomba
- tratamento sem saida e fabrica com entrada de esgoto viram "sem saida"; Unknown seria mais seguro
- analise lenta com centenas de tanques (500 = 3,9 s)
- tamanhos de cano 0 e 1 tratados como agua sem aviso
