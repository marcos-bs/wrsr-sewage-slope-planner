#include "../tools/save/save_reader.h"
#include "check.h"
#include "save_bytes.h"

using namespace esgoto;
namespace fs = std::filesystem;

static const fs::path root = "build/sewage_reader_test";
static const fs::path game = root / "steamapps/common/SovietRepublic";

static void makeGame()
{
    const fs::path types = game / "media_soviet/buildings_types";
    writeFile(types / "sewage_substation.ini", std::string(
        "$TYPE_SEWAGE_ENDSTATION\r\n$CONNECTION_PEDESTRIAN\r\n0 0 0\r\n$CONNECTION_SEWAGE_OUTPUT\r\n3.0 -2.14 0.0\r\n1 -2.14 0\r\n"));
    writeFile(types / "sewage_switch.ini", std::string(
        "$TYPE_SEWAGE_PUMP\n$CONNECTION_PEDESTRIAN\n0 0 0\n$CONNECTION_SEWAGE_INPUT\n1 -3.2 0\n"
        "$CONNECTION_SEWAGE_INPUT\n-1 -3.2 0\n$CONNECTION_SEWAGE_INPUT\n0 -3.2 -1\n$CONNECTION_SEWAGE_OUTPUT\n\n0 -3.2 1\n"));
    writeFile(types / "sewage_discharge.ini", std::string(
        "$TYPE_SEWAGE_DISCHARGE\n$CONNECTIONS_PEDESTRIAN_DEAD_SQUARE\n1 1 2 2\n$CONNECTION_ROAD\n0 0 0\n$CONNECTION_PEDESTRIAN\n0 0 0\n"
        "$CONNECTION_SEWAGE_INPUT\n6 -4.2 0\n"));
    writeFile(types / "road_sewage_station.ini", std::string("$TYPE_CARGO_STATION\n$CONNECTION_SEWAGE_INPUT\n2 -3 0\n"));
    writeFile(types / "fabric.ini", std::string("$TYPE_FACTORY\n$CONNECTION_SEWAGE_OUTPUT\n2 -3 0\n"));
    writeFile(game / "media_soviet/dlc3/buildings/sewage_pump_brick_1/building.ini", std::string(
        "$TYPE_SEWAGE_PUMP\n$CONNECTION_PEDESTRIAN\n0 0 0\n$CONNECTION_SEWAGE_OUTPUT\n0 -2.5 -1.08\n$CONNECTION_SEWAGE_INPUT\n0 -6.5 1.19\n"));
    writeFile(root / "steamapps/workshop/content/784150/33/splitter/building.ini", std::string(
        "$TYPE_SEWAGE_PUMP\n$CONNECTION_SEWAGE_INPUT\n0 -2 1\n$CONNECTION_SEWAGE_OUTPUT\n0 -2 -1\n"));
}

// Tanque 1 -> conector espelhado 2 -> emissário 3 (cano em projeto), mais um cano de água.
static SaveFiles example()
{
    SaveFiles s;
    s.buildings = {{"civ_newoldcity5", 900, 5, 900, 1},
                   {"sewage_substation", 100, 50, 100, 1},
                   {"MIRRORZ_sewage_switch", 200, 48, 100, 1},
                   {"sewage_discharge", 300, 40, 100, 0},
                   {"temp", 250, 44, 100, 0}};
    s.nodes = {{100, 48.24f, 103, 1, 1}, {200, 45.18f, 99, 2, 1}, {200, 45.18f, 101, 2, 4},
               {300, 36.18f, 94, 3, 2}, {10, 5, 10, -1, -1}, {90, 4, 10, -1, -1}};
    s.pipes = {{4, 5, 2, -1}, {0, 1, 7, -1}, {3, 2, 9, 4}};
    return s;
}

static SaveNetworkResult load(const Bytes& pipes, const Bytes& buildings)
{
    const fs::path save = root / "save";
    writeFile(save / "waterpipes.bin", pipes);
    writeFile(save / "buildings_game.bin", buildings);
    return readSewage(save, game);
}
static SaveNetworkResult load(const SaveFiles& s) { return load(s.pipeBytes(), s.buildingBytes()); }

static const Building* find(const Network& n, int id)
{
    for (const Building& b : n.buildings) if (b.id == id) return &b;
    return nullptr;
}

// Sem o traçado, usa a reta e avisa.
static void straightFallback()
{
    SaveFiles s = example();
    s.curves = false;
    const SaveNetworkResult r = load(s);
    CHECK(r.value && r.value->net.pipes[0].points.size() == 2 && r.value->warnings.size() == 2);
}

static BuildingKind kindOf(const std::string& name)
{
    SaveFiles s = example();
    s.buildings[2].name = name;
    const SaveNetworkResult r = load(s);
    CHECK(r.value);
    const Building* b = r.value ? find(r.value->net, 2) : nullptr;
    return b ? b->kind : BuildingKind::Unknown;
}

int main()
{
    std::error_code ec;
    fs::remove_all(root, ec);
    makeGame();
    straightFallback();
    {
        const SaveNetworkResult r = load(example());
        CHECK(r.value && r.error.empty());
        if (r.value) {
            const Network& n = r.value->net;
            CHECK(r.value->warnings.empty());
            CHECK(n.pipes.size() == 2 && n.nodes.size() == 4 && n.buildings.size() == 3);   // sem a água
            CHECK(!validate(n));
            CHECK(n.pipes[0].built && !n.pipes[1].built);
            for (const Pipe& p : n.pipes) {
                CHECK(p.points.size() == 6);             // pontas e os 4 pontos do traçado
                CHECK(p.points.size() > 2 && std::fabs(p.points[1].z - p.points[0].z) > 5);
                CHECK_NEAR(p.points.front().y, n.nodes[p.a].pos.y, 1e-4f);
                CHECK_NEAR(p.points.back().x, n.nodes[p.b].pos.x, 1e-4f);
            }
            for (const Node& node : n.nodes)
                CHECK(node.flow == (node.building == 1 || node.connection == 4 ? Flow::Out : Flow::In));
            CHECK(find(n, 1) && find(n, 1)->kind == BuildingKind::Tank);
            CHECK(find(n, 2) && find(n, 2)->kind == BuildingKind::Switch);
            CHECK(find(n, 3) && find(n, 3)->kind == BuildingKind::Discharge);
            CHECK(find(n, 1)->built && find(n, 2)->built && !find(n, 3)->built);
            CHECK(r.value->names.at(2) == "MIRRORZ_sewage_switch");
        }
    }
    CHECK(kindOf("DLC3_sewage_pump_brick_1") == BuildingKind::Pump);
    CHECK(kindOf("MIRRORZ_DLC3_sewage_pump_brick_1") == BuildingKind::Pump);
    CHECK(kindOf("33/splitter") == BuildingKind::Switch);
    CHECK(kindOf("road_sewage_station") == BuildingKind::VehicleStation);
    CHECK(kindOf("fabric") == BuildingKind::Other);
    CHECK(kindOf("nao_existe") == BuildingKind::Unknown);
    CHECK(kindOf("99/../../fora") == BuildingKind::Unknown);
    {   // prédio desconhecido: aviso, e o sentido não é inventado
        SaveFiles s = example();
        s.buildings[3].name = "nao_existe";
        const SaveNetworkResult r = load(s);
        CHECK(r.value && r.value->warnings.size() == 1);
        if (r.value)
            for (const Node& n : r.value->net.nodes) CHECK((n.building == 3) == (n.flow == Flow::Unknown));
    }
    {   // conexão que não bate com o .ini em altura, distância ou número: sentido desconhecido
        for (int wrong = 0; wrong < 3; ++wrong) {
            SaveFiles s = example();
            if (wrong == 0) s.nodes[3].y += 1;
            if (wrong == 1) s.nodes[3].z -= 3;
            if (wrong == 2) s.nodes[3].connection = 50;
            const SaveNetworkResult r = load(s);
            CHECK(r.value && r.value->warnings.size() == 1);
            if (r.value)
                for (const Node& n : r.value->net.nodes) CHECK((n.building == 3) == (n.flow == Flow::Unknown));
        }
    }
    {   // tamanho de cano nunca visto: não some em silêncio
        SaveFiles s = example();
        s.pipes[0].size = 12;
        const SaveNetworkResult r = load(s);
        CHECK(r.value && r.value->net.pipes.size() == 2 && r.value->warnings.size() == 1);
    }
    {   // item de estoque parecido com prédio não desloca a numeração
        SaveFiles s = example();
        s.buildings.insert(s.buildings.begin() + 1, {"workers", 5, 5, 5, 1});
        Bytes b = s.buildingBytes();
        put<int32_t>(b, 0, static_cast<int32_t>(s.buildings.size()) - 1);
        const SaveNetworkResult r = load(example().pipeBytes(), b);
        CHECK(r.value && find(r.value->net, 1)->kind == BuildingKind::Tank);
    }
    {   // erros claros, sem rede parcial
        const SaveFiles s = example();
        const Bytes pipes = s.pipeBytes(), buildings = s.buildingBytes();
        Bytes count = buildings;
        put<int32_t>(count, 0, 6);
        CHECK(!load(pipes, count).value && !load(pipes, count).error.empty());

        const size_t nodesEnd = readNodes(pipes).value->pipesOffset;
        CHECK(!load(Bytes(pipes.begin(), pipes.begin() + static_cast<long long>(nodesEnd)), buildings).value);
        CHECK(!load(Bytes(pipes.begin(), pipes.end() - 704 * 5 - 20), buildings).value);
        Bytes ends = pipes;
        put<int32_t>(ends, nodesEnd + 4, 3);                // cano 0 diz sair de outro ponto
        CHECK(!load(ends, buildings).value);
        CHECK(!load(pipes, {}).value);

        SaveFiles far = s;
        far.nodes[0].building = 77;
        CHECK(!load(far).value);

        const SaveNetworkResult none = readSewage(root / "nao-existe", game);
        CHECK(!none.value && !none.error.empty());
    }
    fs::remove_all(root, ec);
    return report();
}
