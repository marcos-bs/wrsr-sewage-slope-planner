# Perfil da rede de esgoto, etapa 2: o mod dentro do jogo

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Entregar o plugin utilizável: perfil e teste da rede ao clicar num cano, recomendação de bomba, e altura das construções de esgoto antes de construir.

**Architecture:** O cálculo da etapa 1 (`src/core`) continua sem conhecer o jogo. `src/game` lê a memória e devolve os mesmos tipos. `src/ui` decide textos, geometria e teclas sem desenhar, e por isso é testável. `src/plugin` só liga os três ao Tesmio e ao motor gráfico.

**Tech Stack:** C++17, MSVC Build Tools 2022 x64, PowerShell 7, API 4 do Tesmio. Sem bibliotecas de terceiros.

**Spec:** [2026-12-20-perfil-rede-esgoto-design.md](../specs/2026-12-20-perfil-rede-esgoto-design.md)

**Pesquisa:** [regras-do-esgoto.md](../../pesquisa/regras-do-esgoto.md), [janela-no-jogo.md](../../pesquisa/janela-no-jogo.md), [decisoes-etapa-1.md](../../pesquisa/decisoes-etapa-1.md)

## Global Constraints

- Jogo 1.2.0.9, 64 bits: carimbo do executável `0x6B05A574`. Em outro carimbo, o plugin não instala nada e registra o motivo.
- Tesmio Loader 0.4.6, `TSM_API_VERSION` 4. Compilar com `/MT`, `/W4 /WX`.
- Somente leitura dos dados do jogo. Exceções: botão esquerdo e Esc enquanto forem do mod, e a câmera em "Ir até o problema".
- Validar cada leitura de memória. Dado inconsistente vira "Não foi possível verificar", nunca "Passa".
- Conferir os bytes originais antes de qualquer gancho; nunca sobrescrever o de outro plugin.
- Textos ao jogador em português. Nenhum save do jogador entra no git.
- Copiar ou trocar o plugin na pasta do jogo só com o jogo fechado e com o aval do jogador.
- Regra: passa quando `saída - entrada + 2,0 > 0` (`kGameRule`). A janela sempre mostra "Não verifica capacidade do cano nem energia das bombas".
- Atalho padrão Ctrl+Shift+E, configurável.

## Review Focus

1. Save carregado, prédio demolido ou cano apagado com a janela aberta: fechar ou atualizar, sem ler memória liberada (tarefas 4 e 6).
2. Cano clicado que não está em nenhum caminho avaliado: dizer que não foi testado, sem herdar "Passa" (tarefa 2).
3. Referência demolida enquanto outra construção está no mouse: a referência some (tarefa 5).
4. Escala da interface diferente de 1 e janela do jogo pequena: quadro inteiro visível e clicável (tarefa 5).
5. Rede grande: o teste não pode travar a tela (tarefa 2).

## Estrutura de arquivos

| Arquivo | Responsabilidade |
|---|---|
| `src/core/heights.{h,cpp}` | Alturas de uma construção e comparação com a referência |
| `src/game/layout.h` | Todos os endereços e deslocamentos do jogo, num só lugar |
| `src/game/reader.{h,cpp}` | Memória → `Network`, prédio clicado, construção no mouse, terreno |
| `src/ui/state.{h,cpp}` | Ferramenta ligada, seleção, referência, Esc, posição das janelas |
| `src/ui/view.{h,cpp}` | Textos e geometria do gráfico e dos quadros |
| `src/plugin/plugin.cpp` | Contrato do Tesmio, ganchos, desenho, configuração |
| `diag/diag.cpp` | Plugin de pesquisa, só leitura, removido no fim |
| `docs/pesquisa/memoria-do-jogo.md` | O que a tarefa 1 descobrir |

---

### Task 1: Achar os dados na memória

**Files:**
- Create: `diag/diag.cpp`, `docs/pesquisa/memoria-do-jogo.md`, `src/game/layout.h`
- Modify: `build.ps1` (alvo `diag`)

**Interfaces:**
- Consumes: deslocamentos já lidos no executável (abaixo)
- Produces: `layout.h` com constantes `constexpr size_t` em `namespace esgoto::layout`, cada uma com a evidência em `memoria-do-jogo.md`

Já conhecido, por leitura do código:

| Objeto | Campos |
|---|---|
| Cano | `+0x20` ponto A, `+0x28` ponto B, `+0x11C` comprimento, `+0x124` tamanho (5–9 esgoto), `+0x12C` espécie (`10h`), `+0x141` construído |
| Ponto | `+0x04` posição, `+0x10` vizinhos, `+0x28` canos, `+0x70` prédios, `+0x88` conexões |
| Prédio | `+0x318` modelo, `+0x320` nó 3D, `+0x604` fração construída, `+0xA10`..`+0xA18` conexões (passo `0x60`) |
| Conexão | `[0]` tipo (`14h` esgoto), `[4]` entrada, `[5]` saída, `+8` posição no mapa, `+0x28` cano, `+0x30` ponto |
| Modelo | `+0x368` tipo (`5Eh` tanque, `5Dh` bomba/conector, `5Fh` emissário) |

- [ ] **Step 1: Pela leitura do executável, achar** e anotar com endereço: lista de canos e de prédios da partida; prédio selecionado; cano sob o mouse ou clicado; construção presa ao mouse e suas conexões; altura do terreno em (x, z); onde o jogo lê o Esc; sinal de partida carregada. Pontos de partida: `0x1523B0` percorre os prédios; `0x3D09E0` usa as conexões para o ímã do cursor; `0x5230E0` constrói canos.
- [ ] **Step 2: Escrever `diag.cpp`,** que só lê, confere cada ponteiro com `readablePtr` e, com Ctrl+Shift+D, grava em `tesmioloader.log` as listas de canos, pontos e prédios de esgoto e, uma vez por segundo enquanto ligado, o prédio selecionado, o cano sob o mouse, a construção no mouse com suas alturas e o terreno.
- [ ] **Step 3: Com aval, instalar** e pedir ao jogador: abrir `teste-esgoto-6`, Ctrl+Shift+D, clicar num tanque, passar o mouse num cano, pegar um conector no menu e movê-lo 10 s sem construir, apertar Esc, recarregar o save e repetir.
- [ ] **Step 4: Comparar** o log com `esgoto_save.exe` no mesmo save. Esperado: mesmos 10 canos, 20 pontos e 13 prédios, com alturas iguais a 0,01 m; terreno igual ao `heightmap.dds` a 0,05 m.
- [ ] **Step 5: Decisão.** Sem lista de canos ou de prédios confiável: parar e conversar com o jogador sobre a abordagem C. Sem a construção no mouse: usar o plano B do documento (terreno sob o mouse) na tarefa 7 e registrar.
- [ ] **Step 6: Remover o plugin de pesquisa** da pasta do jogo e registrar se os erros "skins resolve building" aparecem ao recarregar com e sem ele.
- [ ] **Step 7: Commit:** `docs: dados do esgoto na memoria do jogo`.

---

### Task 2: Endurecer o cálculo para a memória

**Files:**
- Modify: `src/core/network.h`, `src/core/analysis.{h,cpp}`, `src/core/pump.cpp`
- Test: `tests/network_test.cpp`, `tests/analysis_test.cpp`, `tests/pump_test.cpp`

**Interfaces:**
- Produces: `bool wasTested(const Report&, int pipe)`, verdadeiro se o cano está em algum `Path`

- [ ] **Step 1: Testes que falham:**

| Teste | Esperado |
|---|---|
| Ponto cita cano que não termina nele | `validate` devolve motivo; `analyze` dá `Unknown` |
| Cano termina em ponto que não o cita | `validate` devolve motivo |
| Cano de ponta solta até a entrada de um conector, ao lado de uma rede boa | `wasTested` falso; os canos da rede boa, verdadeiro |
| Terreno conhecido só em 20 de 100 m, sem bomba que sirva | `reason == "Terreno conhecido só em parte do trecho"`, `missing == 0` |
| Tratamento com entrada e sem nenhuma saída | `Unknown`, um `Unverifiable` |
| Fábrica (`Other`) recebendo esgoto por uma entrada | `Unknown`, um `Unverifiable` |
| 500 tanques por 500 conectores em série | Termina em menos de 0,5 s |

- [ ] **Step 2: Rodar `./build.ps1 -Target test`.** Esperado: os novos falham.
- [ ] **Step 3: Implementar.** Na busca, mover `State` quando há uma só continuação, em vez de copiar.
- [ ] **Step 4: Rodar de novo.** Esperado: todos passam; `esgoto_save.exe` dá os mesmos resultados nos oito saves de teste.
- [ ] **Step 5: Commit:** `fix: calculo recusa ligacoes incoerentes`.

---

### Task 3: Altura das construções

**Files:**
- Create: `src/core/heights.h`, `src/core/heights.cpp`
- Test: `tests/heights_test.cpp`

**Interfaces:**
- Consumes: `flows`, `SlopeRule`, `kGameRule`
- Produces:

```cpp
struct SiteHeights { float terrain = 0; std::optional<float> in, out; };   // in = entrada mais alta; out = saída mais baixa
enum class Direction { FromReference, ToReference, None };
struct HeightCheck { Direction direction = Direction::None; bool passes = false;
                     float rise = 0;      // positiva sobe
                     float lower = 0; };  // metros que o terreno da nova precisa baixar; em ToReference, subir
HeightCheck compare(const SiteHeights& reference, const SiteHeights& candidate, const SlopeRule&);
// Terreno mais alto em que uma construção com a entrada a inletOffset do terreno ainda recebe da referência.
std::optional<float> highestTerrain(const SiteHeights& reference, float inletOffset, const SlopeRule&);
```

- [ ] **Step 1: Escrever os testes:**

```cpp
const SiteHeights tank{20.92f, {}, 19.16f}, sw{20.6f, 17.78f, 17.78f}, high{24.9f, 22.08f, 22.08f}, sea{0.35f, -3.47f, {}};
auto a = compare(tank, sw, kGameRule);
CHECK(a.direction == Direction::FromReference && a.passes && a.lower == 0); CHECK_NEAR(a.rise, -1.38f, 1e-3f);
auto b = compare(tank, high, kGameRule);
CHECK(!b.passes); CHECK_NEAR(b.rise, 2.92f, 1e-3f); CHECK(b.lower > 0.92f && b.lower < 0.93f);
auto c = compare(sw, tank, kGameRule);                                   // a nova é um tanque: vem dela
CHECK(c.direction == Direction::ToReference && c.passes);
CHECK(compare(sea, sea, kGameRule).direction == Direction::None);
CHECK(!compare(SiteHeights{0, {}, NAN}, sw, kGameRule).passes);
auto t = highestTerrain(tank, -2.82f, kGameRule);                        // conector
CHECK(t && *t > 23.97f && *t < 23.98f);
CHECK(!highestTerrain(sea, -2.82f, kGameRule));
```

Mais um: terreno baixado em `lower` sempre faz `compare` passar, para 100 alturas entre 22,1 e 40.

- [ ] **Step 2: Rodar `./build.ps1 -Target test`.** Esperado: falha, `heights.h` não existe.
- [ ] **Step 3: Implementar.** `lower` inclui 2 mm além do limite, para não cair no empate.
- [ ] **Step 4: Rodar de novo.** Esperado: todos passam.
- [ ] **Step 5: Commit:** `feat: compara a altura de duas construcoes`.

---

### Task 4: Ler o jogo

**Files:**
- Create: `src/game/reader.h`, `src/game/reader.cpp`
- Test: `tests/game_reader_test.cpp`

**Interfaces:**
- Consumes: `layout.h` (Task 1), `Network`, `SiteHeights`
- Produces:

```cpp
struct Memory { virtual bool read(uintptr_t address, void* out, size_t size) const = 0; virtual ~Memory() = default; };
struct GameNetwork { Network net; std::map<int, std::string> names; std::vector<uintptr_t> pipeAddress; };
struct GameBuilding { uintptr_t address = 0; std::string name; BuildingKind kind = BuildingKind::Unknown; SiteHeights heights; };
std::optional<GameNetwork> readNetwork(const Memory&, uintptr_t exeBase, std::string& error);  // só esgoto
std::optional<GameBuilding> selectedBuilding(const Memory&, uintptr_t exeBase);     // nullopt se não for de esgoto
std::optional<GameBuilding> placingBuilding(const Memory&, uintptr_t exeBase);      // construção presa ao mouse
bool stillExists(const Memory&, uintptr_t exeBase, uintptr_t building);
```

Nenhum ponteiro do jogo é guardado entre quadros sem passar por `stillExists`.

- [ ] **Step 1: Escrever os testes** com uma memória falsa (mapa de endereço para bytes) montada pelos deslocamentos de `layout.h`: rede de tanque, conector e emissário lida com as alturas certas; cano de água ignorado; cano com `+0x141 == 0` dá `built == false`; prédio com fração 0,5 dá `built == false`; conexão com entrada e saída marcadas ao mesmo tempo dá `Flow::Unknown`; endereço ilegível em cada um dos ponteiros, um por vez, dá `nullopt` ou `Unknown`, nunca travamento; contagem de canos de 2³¹ recusada; ponteiro em círculo termina; prédio que não é de esgoto dá `nullopt`.
- [ ] **Step 2: Rodar `./build.ps1 -Target test`.** Esperado: falha, `reader.h` não existe.
- [ ] **Step 3: Implementar.** `BuildingKind` sai do tipo do modelo; conector e bomba se separam pela saída mais de 0,5 m acima da entrada, como em `sewage_reader.cpp`.
- [ ] **Step 4: Rodar de novo.** Esperado: todos passam.
- [ ] **Step 5: Commit:** `feat: le a rede de esgoto da memoria do jogo`.

---

### Task 5: Estado, teclas, textos e gráfico

**Files:**
- Create: `src/ui/state.{h,cpp}`, `src/ui/view.{h,cpp}`
- Test: `tests/state_test.cpp`, `tests/view_test.cpp`

**Interfaces:**
- Consumes: `Report`, `PumpAdvice`, `HeightCheck`, `GameBuilding`
- Produces:

```cpp
enum class EscAction { LeaveToGame, ClearReference };
struct UiState { bool toolOn = false; std::optional<GameBuilding> reference; int selectedPipe = -1; /* posições */ };
EscAction onEscape(const UiState&, bool placing);      // ClearReference só com referência e nada no mouse
void onGameLoaded(UiState&);                           // limpa tudo, menos toolOn
struct Rect { float x, y, w, h; };
Rect fitOnScreen(Rect wanted, float screenW, float screenH);
std::vector<std::string> heightLines(const GameBuilding& shown, const std::optional<GameBuilding>& reference, const HeightCheck&);
struct GraphLine { float x0, y0, x1, y1; bool bad, selected; };
struct Graph { std::vector<GraphLine> pipe, terrain; std::vector<std::string> labels; };
Graph makeGraph(const Network&, const Path&, int selectedPipe, const Terrain&, Rect area);
std::vector<std::string> reportLines(const Report&, int selectedPipe, const std::vector<PumpAdvice>&, const std::map<int, std::string>& names);
```

- [ ] **Step 1: Escrever os testes:**

| Teste | Esperado |
|---|---|
| Esc com referência e nada no mouse | `ClearReference` |
| Esc com referência e construção no mouse | `LeaveToGame`, referência continua |
| Esc sem referência | `LeaveToGame` |
| Carregar save; referência demolida | Sem referência e sem seleção |
| `heightLines` do conector depois do tanque | As linhas do quadro do documento, com vírgula decimal: `Terreno: 20,6 m`, `Entrada: 17,8 m    Saída: 17,8 m`, `Desce 1,4 m: PASSA` |
| Não passa | `Sobe 2,9 m: NÃO PASSA` e `Baixe o terreno 1,0 m` (arredondado para cima) |
| `reportLines` com a R3 original | Contém `sobe 8,5 m (máximo 2 m)`, o modelo da bomba e a distância aos **dois** prédios vizinhos |
| Cano não testado | `Este cano não está em nenhum caminho até um destino`, sem `Passa` |
| Qualquer resultado | Termina com `Não verifica capacidade do cano nem energia das bombas` |
| `makeGraph` | Tudo dentro de `area`; trecho ruim marcado; alturas iguais não dividem por zero |
| `fitOnScreen` com janela maior que a tela ou fora dela | Canto superior direito, onde fica o "x", visível |

- [ ] **Step 2: Rodar `./build.ps1 -Target test`.** Esperado: falha, arquivos não existem.
- [ ] **Step 3: Implementar.**
- [ ] **Step 4: Rodar de novo.** Esperado: todos passam.
- [ ] **Step 5: Commit:** `feat: textos, grafico e teclas da janela`.

---

### Task 6: Plugin com a janela do perfil

**Files:**
- Create: `src/plugin/plugin.cpp`, `src/plugin/esgoto.ini`
- Modify: `build.ps1` (alvo `plugin`, saída `build/esgoto.dll`)

**Interfaces:**
- Consumes: tudo acima; técnica de desenho, clique e cursor de `spike/spike.cpp`, conforme `janela-no-jogo.md`

- [ ] **Step 1: Implementar.** Ctrl+Shift+E liga a ferramenta; clique num cano de esgoto abre a janela; botões "Testar rede", "Ir até o problema" e troca de caminho; janela arrastável pela barra; terreno no gráfico. Trecho bom em linha contínua verde, ruim em tracejada vermelha. Com a ferramenta desligada, nenhum clique é retido. `esgoto.ini`: atalho e posição inicial.
- [ ] **Step 2: Rodar** `./build.ps1 -Target test` e `-Target plugin`. Esperado: testes passam e a DLL compila sem avisos.
- [ ] **Step 3: Com aval, instalar** e pedir ao jogador, no `teste-esgoto-6`: clicar nos canos da R1, R3 e R5; testar a rede; ir até o problema; arrastar e fechar; recarregar o save com a janela aberta; apagar um cano selecionado; usar o menu lateral; jogar 15 min.
- [ ] **Step 4: Conferir** os resultados com `esgoto_save.exe` no mesmo save. Divergência: corrigir com teste novo.
- [ ] **Step 5: Commit:** `feat: janela do perfil dentro do jogo`.

---

### Task 7: Altura das construções no jogo

**Files:**
- Modify: `src/plugin/plugin.cpp`

**Interfaces:**
- Consumes: `selectedBuilding`, `placingBuilding`, `compare`, `heightLines`, `onEscape`

- [ ] **Step 1: Implementar** o quadro ao clicar numa construção de esgoto, a referência, o quadro junto ao mouse ao posicionar e o Esc conforme o documento. Se a tarefa 1 decidiu pelo plano B, mostrar o terreno sob o mouse e `highestTerrain` para conector, bomba e emissário, e Esc limpa a referência em qualquer caso.
- [ ] **Step 2: Rodar** os testes e compilar. Esperado: passam, sem avisos.
- [ ] **Step 3: Com aval, instalar** e pedir ao jogador: clicar num tanque e posicionar um conector num ponto que "Passa" e em outro que "Não passa"; construir e ligar os dois; apertar Esc com e sem construção no mouse; demolir a referência; salvar como `teste-esgoto-7`.
- [ ] **Step 4: Conferir** que as alturas do quadro são as do save e que o resultado é o mesmo do teste da rede.
- [ ] **Step 5: Commit:** `feat: altura das construcoes antes de construir`.

---

### Task 8: Conferência final

**Files:**
- Create: `LEIA-ME.md`
- Delete: `spike/`, `diag/`

- [ ] **Step 1: Escrever `LEIA-ME.md`:** como instalar, usar, configurar e remover, e o que o mod não verifica.
- [ ] **Step 2: O jogador usa o mod no save "brasil"** (cópia) e confere os dois trechos ruins, 432 → 429 e 429 → 428, com as bombas sugeridas.
- [ ] **Step 3: Conferir** a lista "Como saber que está pronto" do documento, item por item, e registrar em `conferencia-redes.md`.
- [ ] **Step 4: Decidir com o jogador** se o mod será publicado. `tesmio_api.h` é GPL-3.0, e isso pode exigir a mesma licença.
- [ ] **Step 5: Commit:** `docs: guia do mod`.

## Cobertura do projeto aprovado

| Parte do documento | Onde |
|---|---|
| Canos, prédio clicado, construção no mouse e Esc na memória (itens 7 e 8) | Tarefa 1 |
| Janela única, gráfico, testar rede, bomba, câmera | Tarefas 5 e 6 |
| Altura das construções, referência e Esc | Tarefas 3, 5 e 7 |
| Dado inconsistente nunca vira "Passa" | Tarefas 2 e 4 |
| Versão do jogo, ganchos e convivência com plugins | Tarefas 1 e 6 |
| Atalho e configuração | Tarefa 6 |
| Como saber que está pronto | Tarefa 8 |
