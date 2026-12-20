#include "../tools/save/terrain_reader.h"
#include "check.h"
#include "save_bytes.h"

using namespace esgoto;

static const std::filesystem::path file = "build/terrain_reader_test/heightmap.dds";

// Mapa de lado n: valor = coluna * 0,01 + linha * 0,1.
static Bytes map(int n)
{
    Bytes b(128, 0);
    std::memcpy(b.data(), "DDS ", 4);
    put<int32_t>(b, 12, n);
    put<int32_t>(b, 16, n);
    put<int32_t>(b, 84, 0x72);
    for (int row = 0; row < n; ++row)
        for (int col = 0; col < n; ++col) add(b, static_cast<float>(col) * 0.01f + static_cast<float>(row) * 0.1f);
    return b;
}

static TerrainResult load(const Bytes& b)
{
    writeFile(file, b);
    return readTerrain(file);
}

int main()
{
    const TerrainResult r = load(map(4));      // 20 km em 4 colunas: 5 km cada; x = -10000 é a coluna 0
    CHECK(r.value && r.error.empty());
    if (r.value) {
        const Terrain& t = r.value;
        CHECK_NEAR(t(-10000, -10000).value_or(NAN), -15, 1e-3);
        CHECK_NEAR(t(-5000, -10000).value_or(NAN), 500 * 0.01 - 15, 1e-3);
        CHECK_NEAR(t(-10000, -5000).value_or(NAN), 500 * 0.1 - 15, 1e-3);
        CHECK_NEAR(t(-7500, -7500).value_or(NAN), 500 * 0.055 - 15, 1e-3);   // entre quatro pontos
        CHECK(!t(-10001, 0) && !t(0, 9000) && !t(NAN, 0));                     // fora do mapa
    }
    Bytes cut = map(4);
    cut.pop_back();
    CHECK(!load(cut).value && !load(cut).error.empty());
    Bytes format = map(4);
    put<int32_t>(format, 84, 0x15);
    CHECK(!load(format).value);
    Bytes size = map(4);
    put<int32_t>(size, 12, 0x7FFFFFFF);
    CHECK(!load(size).value);
    CHECK(!load({}).value);
    CHECK(!readTerrain("build/nao-existe.dds").value);
    std::error_code ec;
    std::filesystem::remove_all(file.parent_path(), ec);
    return report();
}
