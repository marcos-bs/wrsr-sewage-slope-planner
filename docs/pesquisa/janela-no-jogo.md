# Janela dentro do jogo

Testado em 20/12/2026 com o jogo 1.2.0.9 (carimbo `0x6B05A574`), Tesmio 0.4.6 e 18 plugins carregados,
contando este. Código do teste: `spike/spike.cpp`, removido do projeto (último em `0f3a876`); a técnica está em `src/plugin/plugin.cpp`.

**Decisão: a abordagem é viável.** A janela, o clique e a câmera funcionam junto com os plugins ativos.

## Resultado

| Pergunta | Resposta |
|---|---|
| Abre com os plugins ativos? | Sim |
| Texto e acentos legíveis, sem piscar? | Sim |
| Clique na janela fica retido? | Sim: o prédio atrás não é selecionado |
| Passar o mouse sobre a janela | O prédio atrás ainda ganha o contorno amarelo |
| Clique fora da janela | Normal, inclusive no painel do Residence Selector |
| Cursor | Um só, por cima da janela; o "x" fecha |
| Menu lateral do jogo | Os botões cobertos pela janela não respondem |
| Câmera | Anda 100 m e fica no lugar |
| Salvar e carregar | A janela volta a abrir |
| Estabilidade | Nenhum travamento. Sessão mais longa: 14 min, com a versão 0.1; com a 0.4, 6 min |

## Como fazer (RVAs no executável)

- **Desenho:** gancho no início de `PrintAllTexts`, dentro do motor (desde a 1.0.1), e desenhar depois da chamada que retorna em
  `0x34B1F1`, o fim da interface da partida. `0xC7FD4` parece equivalente, mas é de outra tela.
- **Reconhecer essa chamada:** procurar o endereço na pilha. O Residence Selector troca a mesma entrada e fica
  entre o jogo e o gancho, então o endereço de retorno direto não serve.
- **Cursor:** redesenhar `editor/cursor.png` por cima: 40 x escala da interface (`0x9DC08C`), canto na posição do mouse.
- **Texturas:** pedir `CreateManagedTexture(nome)` a cada desenho. O jogo as descarta ao carregar um save, e um
  ponteiro guardado causou falha de memória.
- **Clique:** depois de `RefreshData`, zerar os bytes `0x300` (segurando) e `0x301` (apertou) de `C3D_INPUT`
  (`0xA9EC50`) enquanto o clique for da janela. O jogo os lê direto em centenas de pontos; trocar as funções não
  basta. Só reter se a janela foi desenhada nos últimos 3 quadros.
- **Câmera:** mover `0xA33D50`. Em órbita (`0xA1EF20 + 0xFCD`), mover também o alvo (`+0xFD0`); este caso não foi testado.

## Para a etapa 2

- Evitar o contorno amarelo nos prédios atrás da janela.
- ~~Janela arrastável~~ (feito).
- O Residence Selector confere o endereço de retorno em `PrintAllTexts`. Se o nosso gancho entrar depois do dele,
  a interface dele deixa de desenhar nesse ponto. Aconteceu na 1.0, quando o
  mod passou a carregar pela Oficina (depois dele, na ordem alfabética). Na 1.0.1 o gancho foi para dentro do motor,
  onde a ordem não importa. Confirmado no jogo em 2026-12-21, com os dois abertos.
- Escala da interface diferente da usada no teste: não verificada.

## Em aberto

Depois de recarregar um save na mesma sessão, o `tesmioloader.dll` registra falhas contidas
"skins resolve building" (2.244 na sessão da versão 0.1, 378 na da 0.4). Começam antes de a janela ser reaberta.
Na etapa 2 o save foi recarregado com o mod ligado e nenhuma apareceu.

## Licença

`tesmio_api.h` é GPL-3.0. Publicar o mod com esse cabeçalho pode exigir a mesma licença; decidir antes de publicar.
