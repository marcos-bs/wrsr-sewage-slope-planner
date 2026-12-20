#pragma once
// Textos e geometria da janela do perfil e do quadro de alturas. Não desenha.
#include "../core/analysis.h"
#include "../core/heights.h"
#include "../core/pump.h"
#include "state.h"

#include <map>
#include <string>
#include <vector>

namespace esgoto {

enum class Tone { Normal, Good, Bad, Note };

struct TextLine {
    std::string text;                        // UTF-8
    Tone tone = Tone::Normal;
    std::optional<Vec3> where;               // lugar no mapa, para "Ir até o problema"
};

// "Conector 2": tipo e número na rede avaliada; sem número se for o único do tipo.
std::map<int, std::string> buildingLabels(const Network& net, const Report& report);

// Bombas para um caminho ou, com path = -1, para todos. Um trecho ruim aparece uma vez só.
std::vector<std::vector<PumpAdvice>> adviseReport(const Network& net, const Report& report, int path,
                                                  const Terrain& terrain);

// wholeNetwork = resultado de "Testar rede"; senão, só o caminho mostrado no gráfico.
std::vector<TextLine> reportLines(const Network& net, const Report& report, int path, int selectedPipe,
                                  const std::vector<std::vector<PumpAdvice>>& advice, bool wholeNetwork);

std::vector<TextLine> heightLines(const GameBuilding& shown, const std::optional<GameBuilding>& reference,
                                  const HeightCheck& check);

// Quebra em linhas de até maxChars letras, entre palavras.
std::vector<std::string> wrap(const std::string& text, int maxChars);

struct GraphLine { float x0, y0, x1, y1; bool bad, selected; };
struct GraphLabel { float x, y; std::string text; };     // canto superior esquerdo
struct GraphPoint { float x, y; };
struct Graph {
    std::vector<GraphLine> pipe, terrain;                // trecho ruim já vem tracejado
    std::vector<GraphPoint> joints;                      // entradas e saídas dos prédios
    std::vector<GraphLabel> labels;
};

struct FontSize { float charWidth = 7, lineHeight = 16; };

Graph makeGraph(const Network& net, const Report& report, int path, int selectedPipe, const Terrain& terrain,
                const Rect& area, const FontSize& font);

}  // namespace esgoto
