#pragma once
// Leitor dos saves, usado só no desenvolvimento. Trabalha sobre cópias.
#include "../../src/core/network.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace esgoto {

struct SaveNodes {
    Network net;               // água e esgoto juntos
    size_t pipesOffset = 0;    // onde começam os registros dos canos
};

struct SaveResult {
    std::optional<SaveNodes> value;
    std::string error;         // preenchido quando value está vazio
};

// Pontos e canos de waterpipes.bin.
SaveResult readNodes(const std::vector<uint8_t>& bytes);

struct SaveNetwork {
    Network net;                         // só esgoto; pontos e canos renumerados, prédios com o número do save
    std::map<int, std::string> names;    // número do prédio -> modelo
    std::vector<std::string> warnings;
};

struct SaveNetworkResult {
    std::optional<SaveNetwork> value;
    std::string error;                   // preenchido quando value está vazio
};

// gameFolder é a pasta SovietRepublic: os .ini dos prédios dizem o sentido de cada conexão.
SaveNetworkResult readSewage(const std::filesystem::path& saveFolder, const std::filesystem::path& gameFolder);

}  // namespace esgoto
