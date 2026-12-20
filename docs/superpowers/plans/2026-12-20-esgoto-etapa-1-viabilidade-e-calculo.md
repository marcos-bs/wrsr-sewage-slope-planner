# Perfil da rede de esgoto, etapa 1: viabilidade e cálculo

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Provar que a janela funciona dentro do jogo e entregar o cálculo de perfil, teste da rede e recomendação de bomba, conferido com saves reais.

**Architecture:** Um plugin descartável testa desenho, clique e câmera pelas funções que o jogo importa de `C3DDLL64.dll`. O cálculo é uma biblioteca C++ sem dependência do jogo, alimentada por um leitor de `waterpipes.bin` usado só no desenvolvimento. A etapa 2 ligará o mesmo cálculo à memória do jogo.

**Tech Stack:** C++17, MSVC Build Tools 2022 x64, PowerShell 7, API 4 do Tesmio. Sem bibliotecas de terceiros.

**Spec:** [2026-12-20-perfil-rede-esgoto-design.md](../specs/2026-12-20-perfil-rede-esgoto-design.md)

## Por que o plano para aqui

Endereços de memória, regra exata de inclinação e forma final da janela dependem do que as tarefas 2 e 4 descobrirem. A etapa 2 (leitura da memória, painel, botões e instalação) recebe um plano próprio ao fim da tarefa 8. Esta etapa não entrega o mod utilizável.

## Correção depois da tarefa 4

A pesquisa ([regras-do-esgoto.md](../../pesquisa/regras-do-esgoto.md)) substituiu partes das tarefas 5, 6 e 7. Onde houver diferença, valem estas regras e o código:

- `SlopeRule` tem só `maxRise` (2,0 m). Saem `minSlope`, `checkEveryPoint` e `Status`.
- O jogo avalia de prédio a prédio, só pelas pontas. `Path` ganhou `sections`; emenda solta não separa trechos, e com três canos é ponta sem saída.
- Subida no meio do cano não é problema. Isso anula o item 1 do Review Focus.
- Origem com ao menos um caminho bom passa; os outros problemas seguem listados.
- Alturas das bombas em relação ao terreno: saída -2,12; entradas -6,12, -9,93 e -15,872.
- Recomendação: primeiro só com canos que descem, depois com a folga de 2 m, indicada em `usesTolerance`.
- `readSewage` recebe também a pasta do jogo, para ler os `.ini` dos prédios.

## Global Constraints

- Jogo 1.2.0.9, 64 bits: carimbo do executável `0x6B05A574`. Em outro carimbo, o plugin não instala nada e registra o motivo.
- Tesmio Loader 0.4.6, `TSM_API_VERSION` 4. Compilar com `/MT`.
- Somente leitura: nunca alterar dados do jogo nem saves. Saves atuais são lidos apenas por cópia.
- Dado inconsistente vira "Não foi possível verificar", nunca "Passa".
- Textos ao jogador em português.
- Nenhum save do jogador entra no git.
- Baixar ou instalar o compilador só com autorização do jogador. Copiar o plugin para a pasta do jogo só com o jogo fechado e com o aval dele.
- Bombas, em metros relativos ao terreno: saída sempre -2,5; entradas -6,5 (modelo -5 m), -10,31 (-10 m), -16,252 (-15 m).

## Review Focus

1. Cano cujas pontas descem, mas que tem uma subida no meio: apontar a subida (tarefa 5).
2. Cano de comprimento horizontal zero: sem divisão por zero; trecho não verificável (tarefa 5).
3. Rede em laço: o teste termina e informa o laço (tarefa 6).
4. Arquivo cortado ou de formato diferente: erro claro, sem rede parcial (tarefa 3).
5. Altura do terreno indisponível: nenhuma bomba recomendada, com o motivo (tarefa 7).

## Estrutura de arquivos

| Arquivo | Responsabilidade |
|---|---|
| `build.ps1` | Compila e roda os testes; alvos `test`, `tool` e `spike` |
| `src/core/network.h` | Tipos da rede |
| `src/core/profile.{h,cpp}` | Perfil e inclinação de um cano |
| `src/core/analysis.{h,cpp}` | Caminhos, problemas e resultado |
| `src/core/pump.{h,cpp}` | Recomendação de bomba |
| `tools/save/save_reader.{h,cpp}` | Lê `waterpipes.bin` |
| `tools/save/main.cpp` | Programa de conferência |
| `spike/spike.cpp` | Plugin descartável |
| `third_party/tesmio/tesmio_api.h` | Cópia do cabeçalho do Tesmio, com a licença ao lado |
| `tests/check.h`, `tests/*_test.cpp` | Testes |
| `docs/pesquisa/*.md` | Descobertas das tarefas 2 e 4 |

---

### Task 1: Repositório, compilador e tipos da rede

**Files:**
- Create: `.gitignore`, `build.ps1`, `src/core/network.h`, `tests/check.h`, `tests/network_test.cpp`

**Interfaces:**
- Produces: namespace `esgoto`:

```cpp
struct Vec3 { float x, y, z; };                       // y = altura
enum class Flow { Unknown, In, Out };                 // sentido visto do prédio
enum class BuildingKind { Unknown, Tank, Switch, Pump, Treatment, Discharge, VehicleStation, Other };
struct Node { Vec3 pos; int building = -1; int connection = -1; Flow flow = Flow::Unknown; std::vector<int> pipes; };
struct Pipe { int a = -1, b = -1; bool built = true; std::vector<Vec3> points; };  // points vai de a para b
struct Building { int id = -1; BuildingKind kind = BuildingKind::Unknown; };
struct Network { std::vector<Node> nodes; std::vector<Pipe> pipes; std::vector<Building> buildings; };
std::optional<std::string> validate(const Network&);  // inline; nullopt = válida
```

- `tests/check.h`: macros `CHECK(cond)` e `CHECK_NEAR(a, b, eps)`, que imprimem arquivo e linha e contam falhas; `int report()` devolve 1 se houve falha.

- [ ] **Step 1: Pedir autorização e instalar o compilador.** O jogador roda:

```powershell
winget install --id Microsoft.VisualStudio.2022.BuildTools --override "--passive --wait --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"
```

Verificar: `& "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -products * -property installationPath` mostra uma pasta.

- [ ] **Step 2: `git init`** e `.gitignore` com `build/`, `.superpowers/`, `saves-teste/`, `*.bin`.
- [ ] **Step 3: Criar `build.ps1 -Target test|tool|spike`.** Localiza o MSVC com `vswhere`, carrega `vcvars64.bat`, compila com `/std:c++17 /W4 /WX /EHsc /MT /utf-8` em `build/`. Em `test`, cada `tests/*_test.cpp` vira um executável ligado a todos os `.cpp` de `src/core` e a `save_reader.cpp`, quando existirem; todos rodam e qualquer falha devolve código 1.
- [ ] **Step 4: Escrever `tests/network_test.cpp`**

```cpp
Network n; n.nodes.resize(2); n.pipes.push_back({0, 1});
CHECK(!validate(n));
n.pipes[0].b = 7;                       CHECK(validate(n).has_value());   // ponta inexistente
n.pipes[0].b = 1; n.nodes[0].pos.y = NAN; CHECK(validate(n).has_value()); // altura inválida
```

- [ ] **Step 5: Rodar `./build.ps1 -Target test`.** Esperado: falha de compilação, `network.h` não existe.
- [ ] **Step 6: Implementar `network.h` e `check.h`.** `validate` também recusa índice inexistente em `Node::pipes` e coordenada não finita em `Pipe::points`.
- [ ] **Step 7: Rodar `./build.ps1 -Target test`.** Esperado: todos passam, código 0.
- [ ] **Step 8: Commit** de tudo, inclusive `docs/`: `chore: base do projeto e tipos da rede`.

---

### Task 2: Teste descartável dentro do jogo

Código descartável, sem testes automáticos. Ele responde a uma pergunta: a janela, o clique e a câmera funcionam junto com os plugins ativos?

**Files:**
- Create: `spike/spike.cpp`, `third_party/tesmio/tesmio_api.h`, `docs/pesquisa/janela-no-jogo.md`

**Interfaces:**
- Produces: só as respostas em `janela-no-jogo.md`. Nenhuma tarefa usa este código.

Origem do cabeçalho: `D:\SteamLibrary\steamapps\workshop\content\784150\3807817118\source\src\tesmio_api.h`. Conferir e registrar a licença (GPL-3.0 segundo terceiros), pois ela pode valer para o mod publicado.

- [ ] **Step 1: Plugin mínimo.** Exporta `TsmPluginApiVersion`, `TsmPluginInit` e `TsmPluginStart`; confere o carimbo `0x6B05A574` em `host->exeBase`; escreve `esgoto_spike  ativo` no log.
- [ ] **Step 2: Ganchos, todos com `host->patchIat` sobre `C3DDLL64.dll`, sempre chamando a função original.**

| Função importada pelo jogo | Uso |
|---|---|
| `?BeginDraw@C3D_PANEL2D@@QEAAXPEBD_N@Z` | Capturar o objeto de painel |
| `?PrintLeftUnicodeNoArg@C3D_FONTMANAGER@@QEAAXPEAVC3D_FONT@@MMKPEB_W@Z` | Capturar o gerenciador e uma fonte |
| `?PrintAllTexts@C3D_FONTMANAGER@@QEAAXPEAD@Z` | Ponto, a cada quadro, para desenhar a janela |
| `?GetMouseLeftPress@C3D_INPUT@@QEAA_NXZ` e `?GetMouseLeftDown@C3D_INPUT@@QEAA_NXZ` | Devolver falso ao jogo quando o cursor está sobre a janela |
| `?RenderingSetCamera@C3D_MIDDLEPOINT@@QEAAXPEAVC3D_CAMERA@@@Z` | Capturar a câmera |

- [ ] **Step 3: Desenhar** uma janela de 480 x 260 com fundo, título "Perfil da rede de esgoto", um gráfico fixo de quatro pontos (44,2; 43,0; 44,8; 42,0) e um "x". Ctrl+Shift+E abre e fecha. Para linhas inclinadas, tentar nesta ordem: painel fino rotacionado com `C3D_PANEL2D::Draw`; sequência de painéis pequenos; `C3D_MIDDLEPOINT::DebugDrawLine`.
- [ ] **Step 4: Câmera.** Ctrl+Shift+G desloca a câmera 100 m com `ViewSetPosition` e `ViewSetLookAt`. Se o jogo desfizer no quadro seguinte, registrar isso: a posição mestre terá de ser achada na etapa 2.
- [ ] **Step 5: Compilar** com `./build.ps1 -Target spike`. Esperado: `build/esgoto_spike.dll` com as três exportações.
- [ ] **Step 6: Com o jogo fechado e o aval do jogador,** copiar a DLL para `tesmioloader\plugins\`. O jogador abre uma cópia de um save e responde:

| Conferência | Passa se |
|---|---|
| O jogo abre com todos os plugins atuais | Mapa carrega; `tesmioloader.log` mostra `esgoto_spike  ativo` e nenhum plugin novo falhando |
| Janela e gráfico | Legíveis, com acentos corretos, sem piscar |
| Clique na janela | Não seleciona nada no mapa |
| Clique fora | Jogo responde normalmente |
| Câmera | Vai ao ponto e permanece |
| 10 minutos de jogo, salvar e carregar | Sem travar |

- [ ] **Step 7: Registrar** as respostas em `janela-no-jogo.md` e remover a DLL da pasta do jogo.
- [ ] **Step 8: Decisão.** Se janela ou clique falharem, tentar uma janela própria sobre o jogo (sem moldura, sempre à frente, jogo em modo janela). Se também falhar, **parar e conversar com o jogador**. Só a câmera falhar não impede seguir.
- [ ] **Step 9: Commit:** `spike: janela, clique e camera dentro do jogo`.

---

### Task 3: Ler os pontos do save

**Files:**
- Create: `tools/save/save_reader.h`, `tools/save/save_reader.cpp`
- Test: `tests/save_reader_test.cpp`

**Interfaces:**
- Consumes: `Network`, `validate` (Task 1)
- Produces:

```cpp
struct SaveNodes { Network net; size_t pipesOffset = 0; };
struct SaveResult { std::optional<SaveNodes> value; std::string error; };
SaveResult readNodes(const std::vector<uint8_t>& bytes);
```

Formato, little-endian, já conferido em três saves do jogador:

- Cabeçalho: `int32` número de pontos, `int32` número de canos, `int32` desconhecido (20 nos três).
- Cada ponto: `float x, y, z`; cinco `int32` de contagem `c0..c4`; cinco `int32` iguais a -1; cinco `int32` iguais a 0; `c4` trios `int32` (prédio, conexão, -1); `c0` vizinhos `int32`; `c1` canos `int32`; `c2` quantidades de segmentos `int32`; `c3` distâncias `float`.
- Ponta em prédio tem contagens `1,1,1,1,1`; junção livre tem `2,2,2,2,0`.
- No save "3828 - brasil": 61 pontos, 33 canos, pontos terminam em `0x17F4`; o cano 0 liga os pontos 0 e 1, alturas 46,05 e 46,72.

- [ ] **Step 1: Escrever os testes** com bytes montados no próprio teste por uma função `bytesOf(...)`.

```cpp
// dois pontos: prédio 430 conexão 1 (altura 46.05) e prédio 433 conexão 2 (altura 46.72), cano 0
auto r = readNodes(two);
CHECK(r.value.has_value());
CHECK(r.value->net.nodes.size() == 2 && r.value->net.pipes.size() == 1);
CHECK(r.value->net.nodes[1].building == 433 && r.value->net.nodes[1].connection == 2);
CHECK_NEAR(r.value->net.nodes[0].pos.y, 46.05f, 1e-4f);
CHECK(r.value->net.pipes[0].a == 0 && r.value->net.pipes[0].b == 1);
CHECK(r.value->pipesOffset == two.size());

for (size_t n = 0; n < two.size(); ++n) {              // arquivo cortado em qualquer ponto
    auto cut = readNodes({two.begin(), two.begin() + n});
    CHECK(!cut.value && !cut.error.empty());
}
CHECK(!readNodes(huge).value);      // cabeçalho com 0x7FFFFFFF pontos: erro, sem alocar
CHECK(!readNodes(badMarker).value); // um dos cinco -1 trocado por 3
CHECK(!readNodes(badPipe).value);   // índice de cano maior que o cabeçalho
CHECK(readNodes(joint).value->net.nodes[1].pipes.size() == 2); // junção livre entre dois canos
```

- [ ] **Step 2: Rodar `./build.ps1 -Target test`.** Esperado: falha, `save_reader.h` não existe.
- [ ] **Step 3: Implementar `readNodes`.** Conferir limites antes de cada leitura; contagens de 0 a 64; `a` é o menor índice de ponto. Chamar `validate` no fim.
- [ ] **Step 4: Rodar `./build.ps1 -Target test`.** Esperado: todos passam.
- [ ] **Step 5: Commit:** `feat: le os pontos de waterpipes.bin`.

---

### Task 4: Descobrir as regras do jogo e completar o leitor

**Files:**
- Create: `docs/pesquisa/regras-do-esgoto.md`
- Modify: `tools/save/save_reader.h`, `tools/save/save_reader.cpp`
- Test: `tests/save_reader_test.cpp`

**Interfaces:**
- Consumes: `readNodes` (Task 3)
- Produces:

```cpp
struct SaveNetwork { Network net; std::vector<std::string> warnings; };  // só esgoto
struct SaveNetworkResult { std::optional<SaveNetwork> value; std::string error; };
SaveNetworkResult readSewage(const std::filesystem::path& saveFolder);
```

O documento deve terminar com `minSlope` (fração, ex.: 0,001) e `checkEveryPoint` (sim ou não), usados nas tarefas 5 a 8.

- [ ] **Step 1: O jogador cria o save `teste-esgoto`**, num mapa novo com dinheiro ilimitado, com redes afastadas entre si:

| Rede | Montagem |
|---|---|
| R1 | Tanque → emissário, descendo bem |
| R2 | Tanque → conector → emissário, o mais plano que o jogo aceitar |
| R3 | Tanque → conector → emissário com um trecho que não escoa; se o jogo impedir, anotar a mensagem |
| R4 | Igual à R1, mas em projeto, sem construir |
| R5 | Tanque → conector com dois ramos: um até um emissário, outro terminando num conector sem saída |
| R6 | Uma bomba de cada modelo em terreno inclinado |
| R7 | Um cano de água, para comparar |

Ele salva como `teste-esgoto-1`, constrói a R4, liga prédios habitados às redes, deixa rodar até o esgoto circular e salva como `teste-esgoto-2`. Anota quais tanques enchem.

- [ ] **Step 2: Copiar** as duas pastas para `saves-teste/` (ignorada pelo git).
- [ ] **Step 3: Responder em `regras-do-esgoto.md`,** cada item com a evidência (save, deslocamento e valores):
  1. O que distingue esgoto de água. Pista: modelos `sewage_pipe6.nmf` e `water_pipe3.nmf`, com nomes de material 256 bytes depois do modelo.
  2. O que distingue projeto de construído. Comparar a R4 nos dois saves.
  3. Onde estão os pontos intermediários de cada cano.
  4. Onde estão tipo, posição e índice dos prédios em `buildings.bin` ou `buildings_game.bin`, ligando os números (ex.: 430) aos arquivos `buildings_types`.
  5. Como o número da conexão indica entrada ou saída. Comparar com a ordem dos blocos `$CONNECTION_*` no `.ini`.
  6. Altura das conexões da R6 em relação ao terreno original e ao nivelado. Terreno: `heightmap.dds`.
  7. Menor inclinação aceita e se a conferência é por ponto ou pelas pontas (R2, R3 e tentativas do jogador).
  8. Para onde vai o esgoto na R5.
- [ ] **Step 4: Decisão.** Se o item 7 não tiver resposta segura, **parar e conversar com o jogador**. Se o 8 contrariar a regra provisória da tarefa 6, atualizar o documento do projeto e aquela tarefa antes de seguir. Se o 6 desmentir as alturas das bombas, corrigir as constantes deste plano.
- [ ] **Step 5: Acrescentar testes** com bytes no formato descoberto: só canos de esgoto são devolvidos; cano em projeto tem `built == false`; `points` começa em `a` e termina em `b`; conexão de saída vira `Flow::Out`; prédio desconhecido vira `BuildingKind::Unknown` com aviso.
- [ ] **Step 6: Rodar `./build.ps1 -Target test`.** Esperado: os novos falham.
- [ ] **Step 7: Implementar `readSewage`** e rodar de novo. Esperado: todos passam.
- [ ] **Step 8: Commit:** `feat: le a rede de esgoto completa do save`.

---

### Task 5: Perfil e inclinação do cano

**Files:**
- Create: `src/core/profile.h`, `src/core/profile.cpp`
- Test: `tests/profile_test.cpp`

**Interfaces:**
- Consumes: `Vec3` (Task 1); `minSlope` e `checkEveryPoint` (Task 4)
- Produces:

```cpp
struct SlopeRule { float minSlope; bool checkEveryPoint; };   // minSlope positiva = descida
enum class Status { Ok, Bad, Unknown };
struct Segment { float startDist, endDist, startHeight, endHeight; };
struct Profile { std::vector<Segment> segments; float length = 0; float slope = 0; // negativa desce
                 Status status = Status::Unknown; int worstSegment = -1; };
Profile makeProfile(const std::vector<Vec3>& pointsInFlowOrder, const SlopeRule&);
```

Distâncias são horizontais (x e z).

- [ ] **Step 1: Escrever os testes**, com `rule{0.001f, true}`:

```cpp
auto down = makeProfile({{0,44.2f,0},{80,43.0f,0}}, rule);
CHECK(down.status == Status::Ok);  CHECK_NEAR(down.slope, -0.015f, 1e-5f); CHECK_NEAR(down.length, 80, 1e-4f);
auto up = makeProfile({{80,43.0f,0},{140,44.8f,0}}, rule);
CHECK(up.status == Status::Bad);   CHECK_NEAR(up.slope, 0.03f, 1e-5f);
CHECK(makeProfile({{0,43,0},{50,43,0}}, rule).status == Status::Bad);              // plano
auto hump = makeProfile({{0,44,0},{10,44.5f,0},{100,40,0}}, rule);                 // sobe no meio
CHECK(hump.status == Status::Bad && hump.worstSegment == 0);
CHECK(makeProfile({{0,44,0},{10,44.5f,0},{100,40,0}}, {0.001f, false}).status == Status::Ok);
CHECK(makeProfile({{5,44,5},{5,40,5}}, rule).status == Status::Unknown);           // comprimento zero
CHECK(makeProfile({{0,44,0}}, rule).status == Status::Unknown);
CHECK(makeProfile({{0,NAN,0},{9,1,0}}, rule).status == Status::Unknown);
```

- [ ] **Step 2: Rodar `./build.ps1 -Target test`.** Esperado: falha, `profile.h` não existe.
- [ ] **Step 3: Implementar `makeProfile`.** Juntar pontos seguidos idênticos antes de calcular. `worstSegment` é o de maior subida relativa.
- [ ] **Step 4: Rodar `./build.ps1 -Target test`.** Esperado: todos passam.
- [ ] **Step 5: Commit:** `feat: perfil e inclinacao do cano`.

---

### Task 6: Testar a rede

**Files:**
- Create: `src/core/analysis.h`, `src/core/analysis.cpp`
- Test: `tests/analysis_test.cpp`

**Interfaces:**
- Consumes: `Network` (Task 1), `makeProfile` e `SlopeRule` (Task 5)
- Produces:

```cpp
enum class Verdict { Pass, Fail, Unknown };
enum class ProblemKind { BadSlope, DeadEnd, Loop, Unverifiable };
struct Step { int pipe; bool reversed; Profile profile; };
struct Path { int startNode; std::vector<Step> steps; Verdict verdict; };
struct Problem { ProblemKind kind; int pipe; int node; Vec3 where; };   // pipe ou node = -1 se não se aplica
struct Report { Verdict verdict; std::vector<Path> paths; std::vector<Problem> problems; bool hasPlanned = false; };
Report analyze(const Network&, int anyPipe, const SlopeRule&);
int pathToShow(const Report&, int clickedPipe);                        // índice em paths, -1 se nenhum
```

Regras:
- Parte de toda conexão de saída de `Tank` na rede ligada a `anyPipe`. Chegando à entrada de `Switch`, `Pump` ou `Treatment`, continua por todas as saídas do mesmo prédio. Junção livre continua pelo outro cano.
- Destinos: `Discharge`, ou `VehicleStation` por uma entrada.
- Caminho ruim: trecho `Bad`, ponta solta ou laço. Trecho `Unknown`, prédio `Unknown` ou sentido `Unknown`: caminho `Unknown`.
- Depois de um trecho ruim, continuar até o fim para listar todos os problemas. Cada problema aparece uma vez, mesmo com vários tanques no mesmo cano.
- Tanque com todos os caminhos bons: `Pass`. Com todos ruins: `Fail`. Com mistura: `Unknown` (provisório, ver tarefa 4, item 8).
- Rede: `Fail` se algum tanque falha; senão `Unknown` se algum é `Unknown`; senão `Pass`. Sem tanque: `Unknown`.
- `pathToShow`: entre os caminhos com `clickedPipe`, o primeiro com problema; senão, o mais longo.
- Limite de 10.000 caminhos. Acima disso, `Unknown` com problema `Unverifiable`.

- [ ] **Step 1: Escrever os testes**, usando uma função `chain(alturas...)` que monta tanque, conectores e emissário:

| Teste | Esperado |
|---|---|
| `chain` 44,2 → 43,0 → 42,5 → 42,0 | `Pass`, sem problemas, 1 caminho de 3 trechos |
| 44,2 → 43,0 → 44,8 → 42,0 | `Fail`, um `BadSlope` no cano 1 |
| 44,2 → 45,0 → 46,0 → 42,0 | `Fail`, `BadSlope` nos canos 0 e 1 |
| Último cano sem prédio na ponta | `Fail`, um `DeadEnd` nesse ponto |
| Dois conectores ligados em círculo | Termina; `Fail`, um `Loop` |
| Conector com um ramo bom e outro sem saída | `Unknown`, um `DeadEnd` |
| Dois tanques no mesmo cano ruim | `Fail`, 2 caminhos, um só `BadSlope` |
| Bomba com entrada a 40,9 e saída a 44,9 | `Pass` |
| Tratamento no meio, depois emissário | `Pass`, o caminho passa pelo tratamento |
| Estação de veículos como destino | `Pass` |
| Cano com `a` e `b` invertidos em relação ao fluxo | Mesmo resultado, `reversed == true` |
| Cano com `built == false` | Resultado igual ao construído, `hasPlanned == true` |
| Prédio `Unknown` no caminho; rede sem tanque | `Unknown` nos dois |

Para `pathToShow`: com um caminho bom e um ruim pelo mesmo cano, devolve o ruim; cano fora da rede devolve -1.

- [ ] **Step 2: Rodar `./build.ps1 -Target test`.** Esperado: falha, `analysis.h` não existe.
- [ ] **Step 3: Implementar `analyze` e `pathToShow`.** Busca em profundidade com pilha própria e conjunto de conexões visitadas por caminho.
- [ ] **Step 4: Rodar `./build.ps1 -Target test`.** Esperado: todos passam.
- [ ] **Step 5: Commit:** `feat: teste da rede de esgoto`.

---

### Task 7: Recomendar a bomba

**Files:**
- Create: `src/core/pump.h`, `src/core/pump.cpp`
- Test: `tests/pump_test.cpp`

**Interfaces:**
- Consumes: `Report`, `Path`, `Step`, `analyze` (Task 6)
- Produces:

```cpp
using Terrain = std::function<std::optional<float>(float x, float z)>;
enum class PumpModel { M5, M10, M15 };
struct PumpAdvice { int badPipe; bool found; PumpModel model; Vec3 where;   // where.y = terreno
                    float inletHeight, outletHeight; float missing;         // metros que faltam se !found
                    std::string reason; };
struct PumpOptions { float sampleStep = 1.0f; float clearance = 0.0f; };    // distância mínima dos conectores
std::vector<PumpAdvice> advisePumps(const Network&, const Path&, const SlopeRule&, const Terrain&, PumpOptions = {});
bool passesWithPumps(const Network&, const Path&, const std::vector<PumpAdvice>&, const SlopeRule&);
```

Algoritmo, para cada trecho `Bad` do caminho, do início ao fim:
1. Candidatos: posições a cada `sampleStep` ao longo do trecho ruim e dos anteriores, parando na bomba ou tratamento anterior.
2. `saída = terreno - 2,5`. Serve se descer até o fim do trecho ruim com `minSlope`.
3. A chegada é a altura do último ponto fixo antes do candidato, descontada a descida `minSlope` pela distância. Serve o modelo mais raso com `entrada <= chegada`.
4. Ordem: modelo mais raso; menor distância ao trecho ruim (zero dentro dele); maior sobra de altura na saída.
5. Sem candidato: `found = false` e `missing` é a menor diferença de altura encontrada.
6. A bomba escolhida vira ponto fixo para os trechos ruins seguintes.

- [ ] **Step 1: Escrever os testes.** Rede de exemplo: 44,2 → 43,0 → 44,8 → 42,0 nas distâncias 0, 80, 140 e 260; terreno linear entre 47,0; 46,2; 47,4 e 45,5 nas mesmas distâncias; `minSlope` 0,001.

```cpp
auto a = advisePumps(net, path, rule, terrain);
CHECK(a.size() == 1 && a[0].found && a[0].badPipe == 1);
CHECK(a[0].model == PumpModel::M5);
CHECK(a[0].where.x >= 135.f && a[0].where.x <= 140.f);          // junto ao Conector 2
CHECK_NEAR(a[0].outletHeight, a[0].where.y - 2.5f, 1e-4f);
CHECK_NEAR(a[0].inletHeight,  a[0].where.y - 6.5f, 1e-4f);
CHECK(passesWithPumps(net, path, a, rule));
```

Outros casos: cano chegando a 38,0 m no Conector 1 escolhe `M10` (entrada perto de 37,1); chegando a 32,0 escolhe `M15`; a 30,0 nenhum serve, `found == false` e `missing` positivo; terreno devolvendo `nullopt` dá `found == false` e `reason` "Altura do terreno indisponível"; dois trechos ruins separados dão duas recomendações e `passesWithPumps` verdadeiro; caminho sem trecho ruim dá lista vazia.

- [ ] **Step 2: Rodar `./build.ps1 -Target test`.** Esperado: falha, `pump.h` não existe.
- [ ] **Step 3: Implementar `advisePumps` e `passesWithPumps`.**
- [ ] **Step 4: Rodar `./build.ps1 -Target test`.** Esperado: todos passam.
- [ ] **Step 5: Commit:** `feat: recomendacao de bomba`.

---

### Task 8: Conferir com as redes reais e planejar a etapa 2

**Files:**
- Create: `tools/save/main.cpp`, `docs/pesquisa/conferencia-redes.md`

**Interfaces:**
- Consumes: `readSewage` (Task 4), `analyze` (Task 6), `advisePumps` (Task 7)
- Produces: `build/esgoto_save.exe <pasta-do-save>`

- [ ] **Step 1: Criar o programa.** Para cada rede, imprime resultado, caminhos com altura e inclinação por trecho, problemas com coordenadas e recomendação com local, modelo e alturas. Sempre termina com "Não verifica capacidade do cano nem energia das bombas" e, se houver bomba sugerida, "Confira no mapa se há espaço para o prédio". O terreno vem de `heightmap.dds`, conforme a tarefa 4. Erro de leitura: mensagem e código 1.
- [ ] **Step 2: Rodar** `./build.ps1 -Target tool` e depois o programa nas cópias de `teste-esgoto-1`, `teste-esgoto-2` e "3828 - brasil".

| Rede | Esperado |
|---|---|
| R1, R2 | Passa |
| R3 | Não passa, no trecho certo |
| R4 | Mesmo resultado nos dois saves, com aviso de projeto só no primeiro |
| R5 | Conforme a regra descoberta |
| "3828 - brasil" | Igual ao que o jogador vê no jogo |

- [ ] **Step 3: O jogador instala no jogo a bomba recomendada para a R3** e confirma se o esgoto passa. Se a R3 não pôde ser construída, usar uma subida equivalente com a bomba no local sugerido.
- [ ] **Step 4: Registrar** tudo em `conferencia-redes.md`. Divergência entre programa e jogo é defeito: corrigir com um teste novo antes de seguir.
- [ ] **Step 5: Commit:** `feat: conferencia com saves reais`.
- [ ] **Step 6: Escrever o plano da etapa 2** com superpowers:writing-plans: leitura da memória, seleção do cano, janela, botões, configuração, verificação de versão e instalação, com base nos três documentos de pesquisa.

## Cobertura do projeto aprovado

| Parte do documento | Onde |
|---|---|
| Convivência com plugins, janela, clique e câmera | Tarefa 2; versão final na etapa 2 |
| Regras do jogo a confirmar (itens 2 a 6) | Tarefa 4 |
| Canos na memória (item 7) | Etapa 2 |
| Perfil, teste da rede, ramificações, projeto | Tarefas 5 e 6 |
| Recomendação de bomba | Tarefa 7 |
| Redes de teste e bomba conferida no jogo | Tarefas 4 e 8 |
| Janela única, botões, atalho e aviso de versão | Etapa 2 |
