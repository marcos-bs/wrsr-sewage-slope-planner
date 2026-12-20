#pragma once
// Altura do terreno a partir do heightmap.dds de um save. Formato em docs/pesquisa/regras-do-esgoto.md.
#include "../../src/core/pump.h"

#include <filesystem>
#include <string>

namespace esgoto {

struct TerrainResult {
    Terrain value;             // vazio quando há erro
    std::string error;
};

TerrainResult readTerrain(const std::filesystem::path& heightmap);

}  // namespace esgoto
