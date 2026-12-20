#pragma once
// Regra de escoamento do jogo e perfil de altura de um cano.
#include "network.h"

#include <vector>

namespace esgoto {

// O jogo compara só as duas pontas, de prédio a prédio (docs/pesquisa/regras-do-esgoto.md).
struct SlopeRule {
    float maxRise;             // quanto a entrada pode ficar acima da saída, em metros
};

constexpr SlopeRule kGameRule{2.0f};

// Verdadeiro se o esgoto passa de uma conexão de saída para uma de entrada.
bool flows(float outHeight, float inHeight, const SlopeRule& rule);

struct Segment { float startDist, endDist, startHeight, endHeight; };

// Só para o gráfico: não decide se o esgoto passa.
struct Profile {
    std::vector<Segment> segments;
    float length = 0;          // distância horizontal
    float slope = 0;           // entre as pontas; negativa desce
    int steepest = -1;         // segmento que mais sobe; -1 se nenhum sobe
};

Profile makeProfile(const std::vector<Vec3>& pointsInFlowOrder);

}  // namespace esgoto
