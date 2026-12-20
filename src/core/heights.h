#pragma once
// Altura das construções de esgoto e comparação com a construção de referência.
#include "profile.h"

#include <optional>

namespace esgoto {

struct SiteHeights {
    float terrain = 0;
    std::optional<float> in, out;   // entrada mais alta e saída mais baixa: o pior caso
};

enum class Direction { FromReference, ToReference, None };

struct HeightCheck {
    Direction direction = Direction::None;
    bool passes = false;
    float rise = 0;                 // da saída até a entrada; positiva sobe
    float lower = 0;                // metros que o terreno da nova precisa mudar: baixar em FromReference, subir em ToReference
};

// Da referência para a nova; ao contrário se esse sentido não existir.
HeightCheck compare(const SiteHeights& reference, const SiteHeights& candidate, const SlopeRule& rule);

// Terreno mais alto em que uma construção com a entrada a inletOffset do terreno ainda recebe da referência.
std::optional<float> highestTerrain(const SiteHeights& reference, float inletOffset, const SlopeRule& rule);

}  // namespace esgoto
