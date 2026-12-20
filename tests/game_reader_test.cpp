#include "../src/core/analysis.h"
#include "../src/game/layout.h"
#include "../src/game/reader.h"
#include "check.h"

#include <cstring>
#include <set>

using namespace esgoto;
using namespace esgoto::layout;

// Memória falsa: blocos soltos; ler fora deles ou atravessando dois falha, como no jogo.
struct Fake : Memory {
    std::map<uintptr_t, std::vector<uint8_t>> blocks;
    std::set<uintptr_t> hidden;
    uintptr_t next = 0x10000000;

    bool read(uintptr_t a, void* out, size_t size) const override
    {
        auto it = blocks.upper_bound(a);
        if (it == blocks.begin()) return false;
        --it;
        if (hidden.count(it->first) || a - it->first > it->second.size() || size > it->second.size() - (a - it->first)) return false;
        std::memcpy(out, it->second.data() + (a - it->first), size);
        return true;
    }
    uintptr_t alloc(size_t size) { const uintptr_t a = next; next += size + 0x1000; blocks[a].resize(size); return a; }
    template <class T> void put(uintptr_t a, T v)
    {
        auto it = --blocks.upper_bound(a);
        std::memcpy(it->second.data() + (a - it->first), &v, sizeof(T));
    }
    template <class T> void vec(uintptr_t at, const std::vector<T>& items)
    {
        if (items.empty()) return;
        const uintptr_t data = alloc(items.size() * sizeof(T));
        for (size_t i = 0; i < items.size(); ++i) put(data + i * sizeof(T), items[i]);
        put(at, data);
        put(at + 8, data + items.size() * sizeof(T));
    }
};

struct Conn { float y; bool in, out; int type = kConnSewage; };
struct FakeBuilding { uintptr_t address, connections; };

struct Game : Fake {
    uintptr_t exe = alloc(0xB00000), world = alloc(0x2000), water = alloc(0x400);
    std::vector<uintptr_t> nodes, pipes, buildings;

    Game() { put(exe + kGame + kWaterPipes, water); }

    uintptr_t model(int type, const char* name, const std::vector<Conn>& conns)
    {
        const uintptr_t m = alloc(0x400);
        for (size_t i = 0; name[i]; ++i) put(m + i, name[i]);
        put(m + kModelType, type);
        connections(m + kModelConnections, conns, 0);
        return m;
    }
    uintptr_t connections(uintptr_t at, const std::vector<Conn>& conns, float ground)
    {
        const uintptr_t data = alloc(conns.size() * kConnStride);
        for (size_t i = 0; i < conns.size(); ++i) {
            const uintptr_t c = data + i * kConnStride;
            put(c, conns[i].type);
            put(c + kConnIn, static_cast<uint8_t>(conns[i].in));
            put(c + kConnOut, static_cast<uint8_t>(conns[i].out));
            put(c + kConnPos + 4, ground + conns[i].y);
        }
        put(at, data);
        put(at + 8, data + conns.size() * kConnStride);
        return data;
    }
    FakeBuilding building(int type, const char* name, float x, float ground, const std::vector<Conn>& conns)
    {
        const uintptr_t b = alloc(0xB00);
        put(b + kBuildingModel, model(type, name, conns));
        put(b + kBuildingPos, Vec3{x, ground, 0});
        put(b + kBuildingDone, 1.0f);
        buildings.push_back(b);
        return {b, connections(b + kBuildingConnections, conns, ground)};
    }
    uintptr_t node(float x, const FakeBuilding& b, int connection)
    {
        const uintptr_t n = alloc(0x100), c = b.connections + connection * kConnStride;
        float y = 0;
        read(c + kConnPos + 4, &y, 4);
        put(n + kNodePos, Vec3{x, y + 0.38f, 0});
        put(c + kConnNode, n);
        vec(n + kNodeBuildings, std::vector<uintptr_t>{b.address});
        vec(n + kNodeConnections, std::vector<int>{connection});
        nodes.push_back(n);
        return n;
    }
    uintptr_t pipe(uintptr_t a, uintptr_t b, int size = 7, std::vector<Vec3> points = {})
    {
        const uintptr_t p = alloc(0x200);
        put(p + kPipeA, a);
        put(p + kPipeB, b);
        put(p + kPipeSize, size);
        put(p + kPipeKind, kWaterKind);
        put(p + kPipeBuilt, uint8_t{1});
        struct Item { Vec3 pos; float rest[3]; };
        std::vector<Item> items;
        for (const Vec3& v : points) items.push_back({v, {}});
        vec(p + kPipePoints, items);
        for (uintptr_t n : {a, b}) vec(n + kNodePipes, std::vector<uintptr_t>{p});
        pipes.push_back(p);
        return p;
    }
    void finish()
    {
        vec(water + kNodes, nodes);
        vec(water + kPipes, pipes);
        vec(exe + kGame + kBuildings, buildings);
    }
};

// Tanque, conector e emissário; um cano de água no meio da lista.
struct Simple : Game {
    FakeBuilding tank, sw, sea, house;
    uintptr_t first, second, waterPipe;
    Simple()
    {
        house = building(7, "casa", 0, 10, {{-1, true, false, 0x13}, {-1, false, true, 0x13}});
        tank = building(kTypeTank, "sewage_substation", 0, 20.92f, {{0, true, true, 0}, {-2.14f, false, true}});
        sw = building(kTypePump, "sewage_switch", 100, 20.6f, {{-3.2f, true, false}, {-3.2f, true, false}, {-3.2f, false, true}});
        sea = building(kTypeDischarge, "sewage_discharge", 300, 0.35f, {{-4.2f, true, false}});
        first = pipe(node(0, tank, 1), node(100, sw, 1), 7, {{30, 18, 40}, {60, 18, 40}});
        waterPipe = pipe(node(0, house, 0), node(5, house, 1), 2);
        second = pipe(node(100, sw, 2), node(300, sea, 0));
        finish();
    }
    std::optional<GameNetwork> run() const { std::string e; return readNetwork(*this, exe, e); }
    Verdict verdict() const { const auto n = run(); return n ? analyze(n->net, 0, kGameRule).verdict : Verdict::Unknown; }
};

int main()
{
    {   // rede lida inteira
        Simple g;
        const auto r = g.run();
        CHECK(r && r->net.pipes.size() == 2 && r->net.nodes.size() == 4 && r->net.buildings.size() == 3);
        if (r) {
            CHECK((r->pipeAddress == std::vector<uintptr_t>{g.first, g.second}));
            CHECK_NEAR(r->net.nodes[0].pos.y, 19.16f, 1e-3f);
            CHECK(r->net.nodes[0].building == 1 && r->net.nodes[0].connection == 1 && r->net.nodes[0].flow == Flow::Out);
            CHECK(r->net.nodes[1].flow == Flow::In && r->names.at(2) == "sewage_switch");
            CHECK(r->net.buildings[0].kind == BuildingKind::Tank && r->net.buildings[1].kind == BuildingKind::Switch &&
                  r->net.buildings[2].kind == BuildingKind::Discharge && r->net.buildings[0].built);
            const auto& p = r->net.pipes[0].points;      // ponta, traçado, ponta
            CHECK(p.size() == 4 && p[0].x == 0 && p[1].z == 40 && p[2].x == 60 && p[3].x == 100);
            CHECK(r->net.pipes[1].points.size() == 2 && r->net.pipes[0].built);
        }
        CHECK(g.verdict() == Verdict::Pass);
    }
    {   // em projeto
        Simple g;
        g.put(g.second + kPipeBuilt, uint8_t{0});
        g.put(g.sw.address + kBuildingDone, 0.5f);
        const auto r = g.run();
        CHECK(r && r->net.pipes[0].built && !r->net.pipes[1].built && !r->net.buildings[1].built);
    }
    {   // tipos de prédio
        const auto kind = [](int type, std::vector<Conn> conns) {
            Game g;
            const auto t = g.building(kTypeTank, "t", 0, 20, {{-2, false, true}}), b = g.building(type, "b", 50, 20, conns);
            g.pipe(g.node(0, t, 0), g.node(50, b, 0));
            g.finish();
            std::string e;
            const auto r = readNetwork(g, g.exe, e);
            return r ? r->net.buildings[1].kind : BuildingKind::Unknown;
        };
        CHECK(kind(kTypePump, {{-6.5f, true, false}, {-2.5f, false, true}}) == BuildingKind::Pump);
        CHECK(kind(kTypePump, {{-2.4f, true, false}, {-2.4f, false, true}}) == BuildingKind::Switch);
        CHECK(kind(kTypeTreatment, {{-3, true, false}}) == BuildingKind::Treatment);
        CHECK(kind(kTypeVehicleStation, {{-3, true, false}}) == BuildingKind::VehicleStation);
        CHECK(kind(7, {{-3, true, false}}) == BuildingKind::Other);
        CHECK(kind(0x7FFFFFFF, {{-3, true, false}}) == BuildingKind::Unknown);
    }
    {   // conexão incoerente: sentido desconhecido, nunca "passa"
        for (int change = 0; change < 4; ++change) {
            Simple g;
            const uintptr_t c = g.sw.connections + kConnStride;
            if (change == 0) g.put(c + kConnOut, uint8_t{1});
            if (change == 1) g.put(c + kConnIn, uint8_t{0});
            if (change == 2) g.put(c + kConnNode, uintptr_t{0x1234});
            if (change == 3) g.put(c, 0x13);
            const auto r = g.run();
            CHECK(r && r->net.nodes[1].flow == Flow::Unknown && g.verdict() == Verdict::Unknown);
        }
    }
    {   // cada bloco ilegível, um por vez: nunca "passa"
        const Simple whole;
        const auto tankModel = [&](const Simple& g) { uintptr_t m = 0; g.read(g.tank.address + kBuildingModel, &m, 8); return m; }(whole);
        uintptr_t unused[3] = {whole.world, whole.house.address, whole.house.connections};
        std::set<uintptr_t> skip(unused, unused + 3);
        uintptr_t houseModel = 0, modelConns = 0;
        whole.read(whole.house.address + kBuildingModel, &houseModel, 8);
        skip.insert(houseModel);
        for (uintptr_t b : whole.buildings) {            // conexões do modelo só servem para construção no mouse
            uintptr_t m = 0;
            whole.read(b + kBuildingModel, &m, 8);
            whole.read(m + kModelConnections, &modelConns, 8);
            skip.insert(modelConns);
        }
        whole.read(whole.water + kNodes, &modelConns, 8);   // chega-se aos pontos pelos canos
        skip.insert(modelConns);
        for (int i : {2, 3}) {                           // pontos da água
            uintptr_t p = 0;
            skip.insert(whole.nodes[i]);
            for (size_t at : {kNodePipes, kNodeBuildings, kNodeConnections}) { whole.read(whole.nodes[i] + at, &p, 8); skip.insert(p); }
        }
        CHECK(!skip.count(tankModel));
        int hidden = 0;
        for (const auto& block : whole.blocks) {
            if (skip.count(block.first)) continue;
            Simple g;
            g.hidden.insert(block.first);
            ++hidden;
            if (g.verdict() == Verdict::Pass) std::printf("bloco %llx\n", static_cast<unsigned long long>(block.first));
            CHECK(g.verdict() != Verdict::Pass);
        }
        CHECK(hidden > 20);
    }
    {   // contagens absurdas e ponteiros soltos
        Simple g;
        g.put(g.water + kPipes + 8, uintptr_t{0x7FFFFFFFFFF8});
        CHECK(!g.run());
        Simple back;                                     // fim antes do início
        back.put(back.water + kPipes + 8, uintptr_t{8});
        CHECK(!back.run());
        Simple odd;
        uintptr_t end = 0;
        odd.read(odd.water + kPipes + 8, &end, 8);
        odd.put(odd.water + kPipes + 8, end - 3);
        CHECK(!odd.run());
        Simple nan;
        nan.put(nan.first + kPipeA, uintptr_t{0});
        CHECK(!nan.run());
        Simple foreign;                                  // ponto cita cano que não está na lista
        uintptr_t list = 0;
        foreign.read(foreign.nodes[0] + kNodePipes, &list, 8);
        foreign.put(list, uintptr_t{0x99});
        CHECK(!foreign.run());
        Simple lost;                                     // prédio fora da lista do jogo
        lost.read(lost.nodes[1] + kNodeBuildings, &list, 8);
        lost.put(list, lost.sw.address + 8);
        CHECK(lost.verdict() != Verdict::Pass);
        std::string error;
        readNetwork(g, g.exe, error);
        CHECK(!error.empty());
    }
    {   // sem partida carregada
        Game g;
        g.finish();
        std::string e;
        const auto r = readNetwork(g, g.exe, e);
        CHECK(r && r->net.pipes.empty());
        CHECK(!selectedBuilding(g, g.exe) && !placingBuilding(g, g.exe) && !hasTool(g, g.exe) && !hasWindow(g, g.exe));
    }
    {   // prédio clicado
        Simple g;
        const auto open = [&](uintptr_t object) {
            const uintptr_t w = g.alloc(0x300);
            g.put(w + kWindowObject, object);
            g.vec(g.exe + kGame + kWindows, std::vector<uintptr_t>{w});
        };
        open(g.sw.address);
        const auto s = selectedBuilding(g, g.exe);
        CHECK(s && s->address == g.sw.address && s->kind == BuildingKind::Switch && s->name == "sewage_switch" && hasWindow(g, g.exe));
        if (s) {
            CHECK_NEAR(s->heights.terrain, 20.6f, 1e-3f);
            CHECK(s->heights.in && s->heights.out);
            CHECK_NEAR(*s->heights.in, 17.78f, 1e-3f);
            CHECK_NEAR(*s->heights.out, 17.78f, 1e-3f);
        }
        open(g.tank.address);
        const auto t = selectedBuilding(g, g.exe);
        CHECK(t && !t->heights.in && t->heights.out);
        open(g.house.address);
        CHECK(!selectedBuilding(g, g.exe));              // não é de esgoto
        open(0x5555);
        CHECK(!selectedBuilding(g, g.exe));              // janela de outra coisa
        CHECK(stillExists(g, g.exe, g.sw.address) && !stillExists(g, g.exe, 0x5555) && !stillExists(g, g.exe, 0));
    }
    {   // pior caso: entrada mais alta e saída mais baixa
        Game g;
        const auto b = g.building(kTypePump, "x", 0, 30, {{-5, true, false}, {-3, true, false}, {-1, false, true}, {-4, false, true}});
        g.finish();
        const uintptr_t w = g.alloc(0x300);
        g.put(w + kWindowObject, b.address);
        g.vec(g.exe + kGame + kWindows, std::vector<uintptr_t>{w});
        const auto s = selectedBuilding(g, g.exe);
        CHECK(s && s->heights.in && s->heights.out);
        if (s) { CHECK_NEAR(*s->heights.in, 27.38f, 1e-3f); CHECK_NEAR(*s->heights.out, 26.38f, 1e-3f); }
    }
    {   // construção presa ao mouse
        Simple g;
        const uintptr_t item = g.alloc(0x100);
        g.put(g.exe + kGame + kTool, item);
        g.put(g.exe + kGame + kMouseGround, Vec3{3600, 9.35f, -4000});
        CHECK(hasTool(g, g.exe) && !placingBuilding(g, g.exe));     // ferramenta sem modelo (cano, estrada)
        g.put(item + kItemModel, g.model(kTypePump, "sewage_switch", {{-3.2f, true, false}, {-3.2f, false, true}}));
        const auto p = placingBuilding(g, g.exe);
        CHECK(p && p->address == 0 && p->kind == BuildingKind::Switch && p->pos.x == 3600);
        if (p) { CHECK(p->heights.in); CHECK_NEAR(*p->heights.in, 6.53f, 1e-3f); CHECK_NEAR(p->heights.terrain, 9.35f, 1e-4f); }
        g.put(g.exe + kGame + kMouseGround, Vec3{3600, NAN, -4000});
        CHECK(!placingBuilding(g, g.exe));
        g.put(g.exe + kGame + kMouseGround, Vec3{3600, 9, -4000});
        g.put(item + kItemModel, g.model(7, "casa", {{-1, true, false, 0x13}}));
        CHECK(!placingBuilding(g, g.exe));
        g.put(item + kItemModel, uintptr_t{0x77});
        CHECK(!placingBuilding(g, g.exe));
    }
    {   // cano ainda existe; mouse sobre a interface
        Simple g;
        CHECK(pipeExists(g, g.exe, g.first) && !pipeExists(g, g.exe, 0x5555) && !pipeExists(g, g.exe, 0));
        CHECK(mouseOnMap(g, g.exe));
        for (const size_t flag : kMouseOverUi) {
            g.put(g.exe + kGame + flag, uint8_t{1});
            CHECK(!mouseOnMap(g, g.exe));
            g.put(g.exe + kGame + flag, uint8_t{0});
        }
        g.hidden.insert(g.exe);
        CHECK(!mouseOnMap(g, g.exe));
    }
    {   // a rede mudou?
        Simple g;
        const auto changed = [&](auto change) {
            Simple other;
            change(other);
            return !sameNetwork(*g.run(), *other.run());
        };
        CHECK(!changed([](Simple&) {}));
        CHECK(changed([](Simple& o) { o.put(o.second + kPipeBuilt, uint8_t{0}); }));
        CHECK(changed([](Simple& o) { o.put(o.sw.address + kBuildingDone, 0.5f); }));
        CHECK(changed([](Simple& o) { o.put(o.nodes[0] + kNodePos, Vec3{0, 5, 0}); }));
        CHECK(changed([](Simple& o) { o.put(o.sw.connections + kConnStride + kConnIn, uint8_t{0}); }));
        CHECK(changed([](Simple& o) { o.put(o.second + kPipeSize, 2); for (int n : {4, 5}) o.vec(o.nodes[n] + kNodePipes, std::vector<uintptr_t>{}); }));
    }
    {   // janelas
        Simple g;
        CHECK(openWindows(g, g.exe).empty());
        const uintptr_t w = g.alloc(0x300), v = g.alloc(0x300);
        g.put(w + kWindowObject, g.sw.address);
        g.vec(g.exe + kGame + kWindows, std::vector<uintptr_t>{w, v});
        const auto all = openWindows(g, g.exe);
        CHECK(all.size() == 2 && all[0].window == w && all[0].object == g.sw.address && all[1].object == 0);
    }
    {   // cano sob o mouse segue a curva
        Simple g;
        const auto r = g.run();
        CHECK(r);
        if (r) {
            CHECK(pipeNear(r->net, {45, 0, 42}, 5) == 0);
            CHECK(pipeNear(r->net, {45, 0, 0}, 5) == -1);            // na reta entre as pontas não há cano
            CHECK(pipeNear(r->net, {200, 0, 1}, 5) == 1);
            CHECK(pipeNear(r->net, {NAN, 0, 1}, 5) == -1);
        }
    }
    return report();
}
