#pragma once
// Recomenda onde pôr uma bomba para cada trecho ruim. Não confere se há espaço para o prédio.
#include "analysis.h"

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace esgoto {

using Terrain = std::function<std::optional<float>(float x, float z)>;   // altura do terreno

enum class PumpModel { M5, M10, M15 };

// Alturas das conexões em relação ao terreno: valor do .ini (sewage_pump_*.ini) mais os 0,38 m
// que o jogo levanta a base de todo prédio.
constexpr float kBuildingBase = 0.38f;
constexpr float kPumpOutlet = -2.5f + kBuildingBase;
constexpr float pumpInlet(PumpModel m)
{
    return (m == PumpModel::M5 ? -6.5f : m == PumpModel::M10 ? -10.31f : -16.252f) + kBuildingBase;
}

struct PumpAdvice {
    int section = -1;           // trecho ruim que ela resolve (índice em Path::sections)
    int badPipe = -1;
    bool found = false;
    PumpModel model = PumpModel::M5;
    Vec3 where;                 // y = terreno
    float inletHeight = 0, outletHeight = 0;
    float missing = 0;          // metros que faltam quando !found
    std::string reason;         // preenchido quando !found
    int pumpSection = -1;       // trecho em que a bomba fica
    int pipe = -1;              // cano em que a bomba fica
    float dist = 0;             // distância do início desse cano, no sentido do fluxo
    bool bypass = false;        // fica antes do trecho ruim: exige cano novo até o fim dele
    bool usesTolerance = false; // algum cano sobe, dentro dos 2 m que o jogo aceita
};

struct PumpOptions {
    float sampleStep = 1.0f;
    float clearance = 0.0f;     // distância mínima dos conectores
};

// Uma entrada para cada trecho ruim do caminho, na ordem do fluxo.
std::vector<PumpAdvice> advisePumps(const Network& net, const Path& path, const SlopeRule& rule,
                                    const Terrain& terrain, PumpOptions options = {});

// Verdadeiro se, com essas bombas, o esgoto passa por todos os trechos e chega a um destino.
bool passesWithPumps(const Network& net, const Path& path, const std::vector<PumpAdvice>& advice,
                     const SlopeRule& rule);

}  // namespace esgoto
