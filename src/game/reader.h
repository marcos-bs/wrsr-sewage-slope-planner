#pragma once
// Lê a rede de esgoto e as construções da memória do jogo. Não escreve nada e não guarda ponteiros:
// cada chamada parte do objeto da partida e confere tudo o que lê.
#include "../core/heights.h"
#include "../core/network.h"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace esgoto {

struct Memory {
    virtual ~Memory() = default;
    virtual bool read(uintptr_t address, void* out, size_t size) const = 0;   // falso se ilegível
};

struct GameNetwork {
    Network net;                             // só esgoto; prédio = índice na lista do jogo
    std::map<int, std::string> names;        // prédio -> modelo
    std::vector<uintptr_t> pipeAddress;
};

// Mesmos canos, pontas, prédios e estado de construção: o resultado do teste continua valendo.
bool sameNetwork(const GameNetwork& a, const GameNetwork& b);

struct GameBuilding {
    uintptr_t address = 0;                   // 0 = construção presa ao mouse
    std::string name;
    BuildingKind kind = BuildingKind::Unknown;
    Vec3 pos;                                // y = terreno
    SiteHeights heights;
};

std::optional<GameNetwork> readNetwork(const Memory& m, uintptr_t exeBase, std::string& error);

// Prédio da janela da frente; nullopt se não houver ou não for de esgoto.
std::optional<GameBuilding> selectedBuilding(const Memory& m, uintptr_t exeBase);

// Construção de esgoto presa ao mouse, com as alturas que teria ali.
std::optional<GameBuilding> placingBuilding(const Memory& m, uintptr_t exeBase);

bool pipeExists(const Memory& m, uintptr_t exeBase, uintptr_t pipe);
bool mouseOnMap(const Memory& m, uintptr_t exeBase);   // falso com o mouse sobre a interface do jogo
bool stillExists(const Memory& m, uintptr_t exeBase, uintptr_t building);

bool hasTool(const Memory& m, uintptr_t exeBase);      // ferramenta de construção em uso
struct GameWindow { uintptr_t window, object; };
std::vector<GameWindow> openWindows(const Memory& m, uintptr_t exeBase);   // a da frente primeiro
bool hasWindow(const Memory& m, uintptr_t exeBase);    // janela do jogo aberta
std::optional<Vec3> mouseGround(const Memory& m, uintptr_t exeBase);

// Cano que passa mais perto do ponto, em planta; -1 se nenhum estiver a até maxDistance.
int pipeNear(const Network& net, const Vec3& point, float maxDistance);

}  // namespace esgoto
