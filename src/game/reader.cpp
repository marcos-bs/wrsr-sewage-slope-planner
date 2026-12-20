#include "reader.h"

#include "layout.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>

namespace esgoto {
namespace {

using namespace layout;

constexpr float kBuildingBase = 0.38f;      // o jogo levanta a base dos prédios em relação ao terreno
constexpr size_t kMaxItems = 500000, kMaxPoints = 20000, kMaxConnections = 256;
constexpr int kMaxType = 0x400;

struct PathPoint { Vec3 pos; float rest[3]; };
static_assert(sizeof(PathPoint) == kPointStride);

struct Connection {
    int type;
    uint8_t in, out, pad[2];
    Vec3 pos;
    uint8_t more[kConnStride - 0x14];

    uintptr_t node() const
    {
        uintptr_t p;
        static_assert(kConnNode >= 0x14);
        std::copy_n(more + (kConnNode - 0x14), sizeof p, reinterpret_cast<uint8_t*>(&p));
        return p;
    }
    bool sewage() const { return type == kConnSewage; }
    Flow flow() const
    {
        if (in > 1 || out > 1 || in == out) return Flow::Unknown;
        return in ? Flow::In : Flow::Out;
    }
};
static_assert(sizeof(Connection) == kConnStride);

struct Reader {
    const Memory& m;
    uintptr_t game;

    Reader(const Memory& memory, uintptr_t exeBase) : m(memory), game(exeBase + kGame) {}

    template <class T> std::optional<T> get(uintptr_t a) const
    {
        T v;
        if (a < 0x10000 || !m.read(a, &v, sizeof v)) return std::nullopt;
        return v;
    }
    uintptr_t pointer(uintptr_t a) const { return get<uintptr_t>(a).value_or(0); }

    // Vetor do jogo: início e fim. Vazio é válido; qualquer incoerência devolve nullopt.
    template <class T> std::optional<std::vector<T>> vec(uintptr_t a, size_t limit) const
    {
        const auto begin = get<uintptr_t>(a), end = get<uintptr_t>(a + sizeof(uintptr_t));
        if (!begin || !end || *end < *begin) return std::nullopt;
        const size_t bytes = *end - *begin;
        if (bytes % sizeof(T) || bytes / sizeof(T) > limit) return std::nullopt;
        std::vector<T> out(bytes / sizeof(T));
        if (bytes && !m.read(*begin, out.data(), bytes)) return std::nullopt;
        return out;
    }

    std::string name(uintptr_t model) const
    {
        std::string out;
        for (int i = 0; i < 64; ++i) {
            const auto c = get<char>(model + i);
            if (!c || *c < 0x20 || *c > 0x7E) break;
            out += *c;
        }
        return out;
    }

    std::optional<std::vector<Connection>> connections(uintptr_t a) const { return vec<Connection>(a, kMaxConnections); }
    auto buildings() const { return vec<uintptr_t>(game + kBuildings, kMaxItems); }
};

BuildingKind kindOf(int type, const std::vector<Connection>& connections)
{
    if (type < 0 || type > kMaxType) return BuildingKind::Unknown;
    switch (type) {
    case kTypeTank: return BuildingKind::Tank;
    case kTypeDischarge: return BuildingKind::Discharge;
    case kTypeTreatment: return BuildingKind::Treatment;
    case kTypeVehicleStation: return BuildingKind::VehicleStation;
    case kTypePump: break;
    default: return BuildingKind::Other;
    }
    // Conector e bomba têm o mesmo tipo; só a bomba tem a saída acima da entrada.
    for (const Connection& in : connections)
        for (const Connection& out : connections)
            if (in.sewage() && out.sewage() && in.flow() == Flow::In && out.flow() == Flow::Out && out.pos.y > in.pos.y + 0.5f)
                return BuildingKind::Pump;
    return BuildingKind::Switch;
}

// ground = 0 quando as conexões já estão em posição de mundo.
std::optional<GameBuilding> describe(const Reader& r, uintptr_t model, const std::vector<Connection>& connections,
                                     const Vec3& pos, float ground)
{
    const auto type = r.get<int>(model + kModelType);
    if (!type || !isFinite(pos)) return std::nullopt;
    GameBuilding b;
    b.name = r.name(model);
    b.kind = kindOf(*type, connections);
    b.pos = pos;
    b.heights.terrain = pos.y;
    bool any = false;
    for (const Connection& c : connections) {
        if (!c.sewage()) continue;
        any = true;
        const float y = ground + c.pos.y + kBuildingBase;
        if (!std::isfinite(y)) return std::nullopt;
        if (c.flow() == Flow::In) b.heights.in = std::max(b.heights.in.value_or(y), y);
        if (c.flow() == Flow::Out) b.heights.out = std::min(b.heights.out.value_or(y), y);
    }
    if (!any) return std::nullopt;
    return b;
}

}  // namespace

std::optional<GameNetwork> readNetwork(const Memory& m, uintptr_t exeBase, std::string& error)
{
    const Reader r(m, exeBase);
    const auto fail = [&](const std::string& why) { error = why; return std::nullopt; };

    const auto pipes = r.vec<uintptr_t>(r.pointer(r.game + kWaterPipes) + kPipes, kMaxItems);
    if (!pipes) return fail("lista de canos ilegível");
    const auto buildings = r.buildings();
    if (!buildings) return fail("lista de prédios ilegível");
    std::unordered_map<uintptr_t, int> buildingIndex;
    for (size_t i = 0; i < buildings->size(); ++i) buildingIndex.emplace((*buildings)[i], static_cast<int>(i));

    GameNetwork out;
    std::unordered_map<uintptr_t, int> pipeIndex, nodeIndex;
    std::vector<uintptr_t> nodeAddress;
    const auto addNode = [&](uintptr_t a) {
        const auto [it, isNew] = nodeIndex.emplace(a, static_cast<int>(nodeAddress.size()));
        if (isNew) nodeAddress.push_back(a);
        return it->second;
    };
    for (size_t i = 0; i < pipes->size(); ++i) {
        const uintptr_t a = (*pipes)[i];
        const std::string label = "cano " + std::to_string(i);
        const auto kind = r.get<int>(a + kPipeKind), size = r.get<int>(a + kPipeSize);
        if (!kind || !size) return fail(label + " ilegível");
        if (*kind != kWaterKind || *size < kSewageMin || *size > kSewageMax) continue;
        const auto built = r.get<uint8_t>(a + kPipeBuilt);
        const auto points = r.vec<PathPoint>(a + kPipePoints, kMaxPoints);
        const uintptr_t from = r.pointer(a + kPipeA), to = r.pointer(a + kPipeB);
        if (!built || !points || !from || !to) return fail(label + " ilegível");
        Pipe pipe;
        pipe.a = addNode(from);
        pipe.b = addNode(to);
        pipe.built = *built != 0;
        for (const PathPoint& p : *points) pipe.points.push_back(p.pos);
        pipeIndex.emplace(a, static_cast<int>(out.net.pipes.size()));
        out.net.pipes.push_back(std::move(pipe));
        out.pipeAddress.push_back(a);
    }

    std::unordered_map<int, std::vector<Connection>> connectionsOf;
    for (const uintptr_t a : nodeAddress) {
        const std::string label = "ponto " + std::to_string(out.net.nodes.size());
        const auto pos = r.get<Vec3>(a + kNodePos);
        const auto cited = r.vec<uintptr_t>(a + kNodePipes, 1000), owners = r.vec<uintptr_t>(a + kNodeBuildings, 1000);
        const auto indexes = r.vec<int>(a + kNodeConnections, 1000);
        if (!pos || !cited || !owners || !indexes) return fail(label + " ilegível");
        Node node;
        node.pos = *pos;
        for (const uintptr_t p : *cited) {
            const auto it = pipeIndex.find(p);
            if (it == pipeIndex.end()) return fail(label + " cita cano desconhecido");
            node.pipes.push_back(it->second);
        }
        if (!owners->empty()) {
            const auto it = buildingIndex.find(owners->front());
            if (it == buildingIndex.end()) return fail(label + " cita prédio desconhecido");
            const int id = it->second;
            node.building = id;
            if (!connectionsOf.count(id)) {
                const uintptr_t b = owners->front(), model = r.pointer(b + kBuildingModel);
                const auto done = r.get<float>(b + kBuildingDone);
                const auto type = r.get<int>(model + kModelType);
                auto connections = r.connections(b + kBuildingConnections);
                if (!done || !type || !connections) return fail("prédio " + std::to_string(id) + " ilegível");
                out.net.buildings.push_back({id, kindOf(*type, *connections), *done >= 1.f});
                out.names[id] = r.name(model);
                connectionsOf[id] = std::move(*connections);
            }
            if (owners->size() == 1 && indexes->size() == 1) {
                const std::vector<Connection>& all = connectionsOf[id];
                node.connection = indexes->front();
                if (node.connection >= 0 && node.connection < static_cast<int>(all.size())) {
                    const Connection& c = all[static_cast<size_t>(node.connection)];
                    if (c.sewage() && c.node() == a) node.flow = c.flow();
                }
            }
        }
        out.net.nodes.push_back(std::move(node));
    }
    for (Pipe& p : out.net.pipes) {
        p.points.insert(p.points.begin(), out.net.nodes[static_cast<size_t>(p.a)].pos);
        p.points.push_back(out.net.nodes[static_cast<size_t>(p.b)].pos);
    }
    if (const auto problem = validate(out.net)) return fail(*problem);
    return out;
}

bool pipeExists(const Memory& m, uintptr_t exeBase, uintptr_t pipe)
{
    const Reader r(m, exeBase);
    const auto all = r.vec<uintptr_t>(r.pointer(r.game + kWaterPipes) + kPipes, kMaxItems);
    return pipe && all && std::find(all->begin(), all->end(), pipe) != all->end();
}

bool mouseOnMap(const Memory& m, uintptr_t exeBase)
{
    const Reader r(m, exeBase);
    for (const size_t flag : kMouseOverUi)
        if (r.get<uint8_t>(r.game + flag).value_or(1)) return false;
    return true;
}

bool stillExists(const Memory& m, uintptr_t exeBase, uintptr_t building)
{
    const auto all = Reader(m, exeBase).buildings();
    return building && all && std::find(all->begin(), all->end(), building) != all->end();
}

std::optional<GameBuilding> selectedBuilding(const Memory& m, uintptr_t exeBase)
{
    const Reader r(m, exeBase);
    const auto windows = r.vec<uintptr_t>(r.game + kWindows, 1000);
    if (!windows || windows->empty()) return std::nullopt;
    const uintptr_t b = r.pointer(windows->front() + kWindowObject);
    if (!stillExists(m, exeBase, b)) return std::nullopt;
    const auto connections = r.connections(b + kBuildingConnections);
    const auto pos = r.get<Vec3>(b + kBuildingPos);
    if (!connections || !pos) return std::nullopt;
    auto out = describe(r, r.pointer(b + kBuildingModel), *connections, *pos, 0);
    if (out) out->address = b;
    return out;
}

std::optional<GameBuilding> placingBuilding(const Memory& m, uintptr_t exeBase)
{
    const Reader r(m, exeBase);
    const uintptr_t tool = r.pointer(r.game + kTool), model = tool ? r.pointer(tool + kItemModel) : 0;
    const auto ground = mouseGround(m, exeBase);
    if (!model || !ground) return std::nullopt;
    const auto connections = r.connections(model + kModelConnections);
    if (!connections) return std::nullopt;
    return describe(r, model, *connections, *ground, ground->y);
}

bool hasTool(const Memory& m, uintptr_t exeBase)
{
    const Reader r(m, exeBase);
    return r.pointer(r.game + kTool) != 0;
}

bool sameNetwork(const GameNetwork& a, const GameNetwork& b)
{
    const auto samePos = [](const Vec3& p, const Vec3& q) { return p.x == q.x && p.y == q.y && p.z == q.z; };
    if (a.pipeAddress != b.pipeAddress || a.net.nodes.size() != b.net.nodes.size() || a.net.buildings.size() != b.net.buildings.size()) return false;
    for (size_t i = 0; i < a.net.pipes.size(); ++i) {
        const Pipe &p = a.net.pipes[i], &q = b.net.pipes[i];
        if (p.a != q.a || p.b != q.b || p.built != q.built || p.points.size() != q.points.size()) return false;
    }
    for (size_t i = 0; i < a.net.nodes.size(); ++i) {
        const Node &p = a.net.nodes[i], &q = b.net.nodes[i];
        if (!samePos(p.pos, q.pos) || p.building != q.building || p.connection != q.connection || p.flow != q.flow || p.pipes != q.pipes) return false;
    }
    for (size_t i = 0; i < a.net.buildings.size(); ++i) {
        const Building &p = a.net.buildings[i], &q = b.net.buildings[i];
        if (p.id != q.id || p.kind != q.kind || p.built != q.built) return false;
    }
    return true;
}

std::vector<GameWindow> openWindows(const Memory& m, uintptr_t exeBase)
{
    const Reader r(m, exeBase);
    std::vector<GameWindow> out;
    const auto all = r.vec<uintptr_t>(r.game + kWindows, 1000);
    if (all) for (const uintptr_t w : *all) out.push_back({w, r.pointer(w + kWindowObject)});
    return out;
}

bool hasWindow(const Memory& m, uintptr_t exeBase)
{
    const Reader r(m, exeBase);
    return r.pointer(r.game + kWindows) != r.pointer(r.game + kWindows + sizeof(uintptr_t));
}

std::optional<Vec3> mouseGround(const Memory& m, uintptr_t exeBase)
{
    const Reader r(m, exeBase);
    const auto p = r.get<Vec3>(r.game + kMouseGround);
    return p && isFinite(*p) ? p : std::nullopt;
}

int pipeNear(const Network& net, const Vec3& point, float maxDistance)
{
    int best = -1;
    float bestDistance = maxDistance;
    for (int i = 0; i < static_cast<int>(net.pipes.size()); ++i) {
        const std::vector<Vec3>& points = net.pipes[static_cast<size_t>(i)].points;
        for (size_t k = 1; k < points.size(); ++k) {
            const Vec3 &a = points[k - 1], &b = points[k];
            const float dx = b.x - a.x, dz = b.z - a.z, length = dx * dx + dz * dz;
            const float t = length > 0 ? std::clamp(((point.x - a.x) * dx + (point.z - a.z) * dz) / length, 0.f, 1.f) : 0.f;
            const float d = std::hypot(a.x + t * dx - point.x, a.z + t * dz - point.z);
            if (d <= bestDistance) { best = i; bestDistance = d; }
        }
    }
    return best;
}

}  // namespace esgoto
