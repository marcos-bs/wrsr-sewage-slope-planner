#include "terrain_reader.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <memory>
#include <vector>

namespace esgoto {
namespace {

constexpr float kMapWidth = 20000.f;   // metros
constexpr float kHeightScale = 500.f;
constexpr float kHeightOffset = -15.f;
constexpr int32_t kFloat32 = 0x72;     // um número de 32 bits por ponto
constexpr int32_t kMaxSide = 16384;

}  // namespace

TerrainResult readTerrain(const std::filesystem::path& heightmap)
{
    std::ifstream in(heightmap, std::ios::binary);
    char head[128];
    if (!in.read(head, sizeof head)) return {{}, "não foi possível ler heightmap.dds"};
    int32_t height, width, format;
    std::memcpy(&height, head + 12, 4);
    std::memcpy(&width, head + 16, 4);
    std::memcpy(&format, head + 84, 4);
    if (std::memcmp(head, "DDS ", 4) != 0 || format != kFloat32 || width != height || width < 2 || width > kMaxSide)
        return {{}, "heightmap.dds em formato inesperado"};

    const size_t side = static_cast<size_t>(width);
    auto data = std::make_shared<std::vector<float>>(side * side);
    if (!in.read(reinterpret_cast<char*>(data->data()), static_cast<std::streamsize>(side * side * 4)))
        return {{}, "heightmap.dds cortado"};

    const Terrain terrain = [data, side](float x, float z) -> std::optional<float> {
        const float u = (x / kMapWidth + 0.5f) * static_cast<float>(side);
        const float v = (z / kMapWidth + 0.5f) * static_cast<float>(side);
        const float last = static_cast<float>(side - 1);
        if (!(u >= 0 && v >= 0 && u < last && v < last)) return std::nullopt;
        const size_t col = static_cast<size_t>(u), row = static_cast<size_t>(v);
        const float fu = u - static_cast<float>(col), fv = v - static_cast<float>(row);
        const auto at = [&](size_t c, size_t r) { return (*data)[r * side + c]; };
        const float value = (at(col, row) * (1 - fu) + at(col + 1, row) * fu) * (1 - fv) +
                            (at(col, row + 1) * (1 - fu) + at(col + 1, row + 1) * fu) * fv;
        return value * kHeightScale + kHeightOffset;
    };
    return {terrain, {}};
}

}  // namespace esgoto
