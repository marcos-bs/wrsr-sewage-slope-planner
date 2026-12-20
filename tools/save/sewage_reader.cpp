// Monta a rede de esgoto a partir do save e dos .ini dos prédios.
// Formato e evidências em docs/pesquisa/regras-do-esgoto.md.
#include "save_reader.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>
#include <sstream>

namespace esgoto {
namespace {

namespace fs = std::filesystem;
using Bytes = std::vector<uint8_t>;

constexpr float kBuildingBase = 0.38f;       // o jogo levanta a base dos prédios em relação ao terreno
constexpr float kConnectionMargin = 0.15f;   // metros

std::optional<Bytes> readFile(const fs::path& path)
{
    std::ifstream in(path, std::ios::binary);
    if (!in) return std::nullopt;
    return Bytes(std::istreambuf_iterator<char>(in), {});
}

// Quem chama garante que offset + 4 cabe nos bytes.
template <class T> T at(const Bytes& b, size_t offset)
{
    T v;
    std::memcpy(&v, b.data() + offset, sizeof(T));
    return v;
}

// --- canos -----------------------------------------------------------------

struct PipeRecord { int32_t a, b, size, site; size_t offset; };

constexpr size_t kPipeHead = 0x54;
constexpr size_t kPipeBlock = 704;
constexpr int32_t kMaxSections = 5000;

// Traçado entre as pontas: n itens de 24 bytes com posição e, em +20, a distância acumulada desde a ponta A.
// O lugar dele no registro varia; a própria distância acumulada confirma que é ele.
std::vector<Vec3> findCurve(const Bytes& b, size_t record, size_t end)
{
    const int32_t n = at<int32_t>(b, record);
    const float length = at<float>(b, record + 0x38);
    const size_t begin = record + kPipeHead + kPipeBlock * (static_cast<size_t>(n) + 1);   // depois dos blocos
    constexpr size_t kItem = 24;
    const size_t bytes = kItem * static_cast<size_t>(n);
    const auto point = [&](size_t o) { return Vec3{at<float>(b, o), at<float>(b, o + 4), at<float>(b, o + 8)}; };
    const auto follows = [&](size_t o) {         // o item seguinte está à distância gravada
        const float d0 = at<float>(b, o + 20), d1 = at<float>(b, o + kItem + 20);
        if (!(d0 > 0 && d0 < d1 && d1 < length)) return false;
        const Vec3 p = point(o), q = point(o + kItem);
        return std::fabs(std::hypot(q.x - p.x, q.y - p.y, q.z - p.z) - (d1 - d0)) < 0.05f;
    };
    for (size_t o = begin; o + bytes <= end; o += 4) {
        int32_t i = 0;
        while (i + 1 < n && follows(o + kItem * static_cast<size_t>(i))) ++i;
        if (i + 1 < n) continue;
        std::vector<Vec3> out;
        for (int32_t k = 0; k < n; ++k) out.push_back(point(o + kItem * static_cast<size_t>(k)));
        return out;
    }
    return {};
}

// O tamanho do registro não é conhecido: cada um é achado pelo padrão do cabeçalho.
std::vector<PipeRecord> findPipes(const Bytes& b, size_t offset)
{
    std::vector<PipeRecord> out;
    while (offset + kPipeHead <= b.size()) {
        const int32_t n = at<int32_t>(b, offset);
        const bool match = n > 1 && n < kMaxSections && at<int32_t>(b, offset + 20) == 2 * (n + 2) &&
                           at<int32_t>(b, offset + 24) == 2 * (n + 2) && at<int32_t>(b, offset + 36) == n + 1;
        const size_t size = match ? kPipeHead + kPipeBlock * (static_cast<size_t>(n) + 1) : 0;
        if (!match || size > b.size() - offset) { ++offset; continue; }
        out.push_back({at<int32_t>(b, offset + 4), at<int32_t>(b, offset + 8),
                       at<int32_t>(b, offset + 0x44), at<int32_t>(b, offset + 0x50), offset});
        offset += size;
    }
    return out;
}

// --- prédios ---------------------------------------------------------------

struct BuildingRecord { std::string name; Vec3 pos; bool built; };

constexpr size_t kMaxName = 0x80;
constexpr size_t kBuildingHead = 0x3EC;

std::string nameAt(const Bytes& b, size_t offset)
{
    std::string name;
    for (size_t i = offset; i < offset + kMaxName; ++i) {
        if (b[i] == 0) return name.size() >= 3 ? name : std::string();
        if (b[i] < 0x20 || b[i] > 0x7E) return {};
        name += static_cast<char>(b[i]);
    }
    return {};
}

// Também por padrão: duas matrizes de posição (última coluna 0, 0, 0, 1) depois do nome.
std::vector<BuildingRecord> findBuildings(const Bytes& b)
{
    std::vector<BuildingRecord> out;
    const uint8_t one[4] = {0, 0, 0x80, 0x3F};
    for (size_t o = 4; o + kBuildingHead <= b.size();) {
        const auto hit = std::search(b.begin() + static_cast<std::ptrdiff_t>(o + 0x358), b.end(), one, one + 4);
        if (hit == b.end()) break;
        o = static_cast<size_t>(hit - b.begin()) - 0x358;
        if (o + kBuildingHead > b.size()) break;
        bool match = at<float>(b, o + 0x398) == 1.f && at<int32_t>(b, o + 0xD8) == 1;
        for (size_t zero : {0x328, 0x338, 0x348, 0x368}) match = match && at<int32_t>(b, o + zero) == 0;
        const std::string name = match ? nameAt(b, o) : std::string();
        // "workers" é um item de estoque cujos bytes seguintes imitam um prédio.
        if (name.empty() || name == "workers") { ++o; continue; }
        out.push_back({name, {at<float>(b, o + 0x39C), at<float>(b, o + 0x3A0), at<float>(b, o + 0x3A4)},
                       at<float>(b, o + 0x3E8) >= 1.f});
        o += kBuildingHead;
    }
    return out;
}

// --- modelos (.ini) ----------------------------------------------------------

struct Connection { bool sewage; Flow flow; Vec3 pos; };
struct Model { BuildingKind kind = BuildingKind::Unknown; std::vector<Connection> connections; };

bool takePrefix(std::string& s, const std::string& prefix)
{
    if (s.compare(0, prefix.size(), prefix) != 0) return false;
    s.erase(0, prefix.size());
    return true;
}

fs::path modelPath(std::string name, const fs::path& game)
{
    takePrefix(name, "MIRRORZ_");
    if (name.find("..") != std::string::npos || name.find('\\') != std::string::npos ||
        name.find(':') != std::string::npos) return {};
    const fs::path media = game / "media_soviet";
    for (char n = '1'; n <= '9'; ++n)
        if (takePrefix(name, std::string("DLC") + n + "_"))
            return media / (std::string("dlc") + n) / "buildings" / name / "building.ini";
    if (name.find('/') != std::string::npos)
        return game / "../../workshop/content/784150" / name / "building.ini";
    return media / "buildings_types" / (name + ".ini");
}

BuildingKind kindFromType(const std::string& type, const std::vector<Connection>& connections)
{
    if (type == "$TYPE_SEWAGE_ENDSTATION") return BuildingKind::Tank;
    if (type == "$TYPE_SEWAGE_DISCHARGE") return BuildingKind::Discharge;
    if (type == "$TYPE_SEWAGE_TREATMENT") return BuildingKind::Treatment;
    if (type == "$TYPE_CARGO_STATION") return BuildingKind::VehicleStation;
    if (type.empty()) return BuildingKind::Unknown;
    if (type != "$TYPE_SEWAGE_PUMP") return BuildingKind::Other;
    // Conector e bomba têm o mesmo tipo; só a bomba tem a saída acima da entrada.
    for (const Connection& in : connections)
        for (const Connection& out : connections)
            if (in.sewage && out.sewage && in.flow == Flow::In && out.flow == Flow::Out &&
                out.pos.y > in.pos.y + 0.5f) return BuildingKind::Pump;
    return BuildingKind::Switch;
}

std::optional<Model> readModel(const std::string& name, const fs::path& game)
{
    const fs::path path = modelPath(name, game);
    if (path.empty()) return std::nullopt;
    std::ifstream in(path);
    if (!in) return std::nullopt;
    Model model;
    std::string type, word;
    while (in >> word) {
        if (type.empty() && word.rfind("$TYPE_", 0) == 0) type = word;
        if (word.rfind("$CONNECTION_", 0) != 0) continue;      // $CONNECTIONS_* não entra na numeração
        Connection c{};
        c.sewage = word == "$CONNECTION_SEWAGE_INPUT" || word == "$CONNECTION_SEWAGE_OUTPUT";
        c.flow = word == "$CONNECTION_SEWAGE_OUTPUT" ? Flow::Out : Flow::In;
        if (c.sewage && !(in >> c.pos.x >> c.pos.y >> c.pos.z)) return std::nullopt;
        model.connections.push_back(c);
    }
    model.kind = kindFromType(type, model.connections);
    return model;
}

// Sentido da conexão, só se a altura e a distância gravadas confirmarem o número dela.
Flow flowOf(const Node& node, const BuildingRecord& building, const Model& model)
{
    if (node.connection < 0 || node.connection >= static_cast<int>(model.connections.size())) return Flow::Unknown;
    const Connection& c = model.connections[static_cast<size_t>(node.connection)];
    const float height = building.pos.y + kBuildingBase + c.pos.y;
    const float radius = std::hypot(node.pos.x - building.pos.x, node.pos.z - building.pos.z);
    const bool ok = c.sewage && std::fabs(node.pos.y - height) <= kConnectionMargin &&
                    std::fabs(radius - std::hypot(c.pos.x, c.pos.z)) <= kConnectionMargin;
    return ok ? c.flow : Flow::Unknown;
}

SaveNetworkResult fail(const std::string& why) { return {std::nullopt, why}; }

}  // namespace

SaveNetworkResult readSewage(const fs::path& saveFolder, const fs::path& gameFolder)
{
    const auto pipeBytes = readFile(saveFolder / "waterpipes.bin");
    if (!pipeBytes) return fail("não foi possível ler waterpipes.bin");
    const auto buildingBytes = readFile(saveFolder / "buildings_game.bin");
    if (!buildingBytes || buildingBytes->size() < 4) return fail("não foi possível ler buildings_game.bin");

    SaveResult nodes = readNodes(*pipeBytes);
    if (!nodes.value) return fail(nodes.error);
    const Network& all = nodes.value->net;

    const std::vector<PipeRecord> records = findPipes(*pipeBytes, nodes.value->pipesOffset);
    if (records.size() != all.pipes.size())
        return fail("achados " + std::to_string(records.size()) + " canos de " + std::to_string(all.pipes.size()));
    const std::vector<BuildingRecord> buildings = findBuildings(*buildingBytes);
    const int32_t expected = at<int32_t>(*buildingBytes, 0);
    if (expected < 0 || buildings.size() != static_cast<size_t>(expected))
        return fail("achados " + std::to_string(buildings.size()) + " prédios de " + std::to_string(expected));

    SaveNetwork out;
    std::map<int, int> nodeIds;             // ponto do save -> ponto da rede
    std::map<int, Model> models;
    const auto addNode = [&](int id) {
        const auto [it, isNew] = nodeIds.emplace(id, static_cast<int>(out.net.nodes.size()));
        if (isNew) {
            out.net.nodes.push_back(all.nodes[static_cast<size_t>(id)]);
            out.net.nodes.back().pipes.clear();
        }
        return it->second;
    };

    for (size_t i = 0; i < records.size(); ++i) {
        const PipeRecord& rec = records[i];
        const Pipe& ends = all.pipes[i];
        if (std::minmax(rec.a, rec.b) != std::minmax(ends.a, ends.b))
            return fail("cano " + std::to_string(i) + " com pontas diferentes das gravadas nos pontos");
        if (rec.size >= 0 && rec.size <= 2) continue;                      // água
        if (rec.size < 5 || rec.size > 9) {
            out.warnings.push_back("cano " + std::to_string(i) + " de tamanho desconhecido (" +
                                   std::to_string(rec.size) + "), fora do teste");
            continue;
        }
        Pipe pipe;
        pipe.a = addNode(rec.a);
        pipe.b = addNode(rec.b);
        pipe.built = rec.site < 0;
        pipe.points = findCurve(*pipeBytes, rec.offset, i + 1 < records.size() ? records[i + 1].offset : pipeBytes->size());
        if (pipe.points.empty()) out.warnings.push_back("cano " + std::to_string(i) + " sem traçado: distâncias em linha reta");
        pipe.points.insert(pipe.points.begin(), out.net.nodes[static_cast<size_t>(pipe.a)].pos);
        pipe.points.push_back(out.net.nodes[static_cast<size_t>(pipe.b)].pos);
        const int id = static_cast<int>(out.net.pipes.size());
        out.net.nodes[static_cast<size_t>(pipe.a)].pipes.push_back(id);
        out.net.nodes[static_cast<size_t>(pipe.b)].pipes.push_back(id);
        out.net.pipes.push_back(std::move(pipe));
    }

    for (Node& node : out.net.nodes) {
        if (node.building < 0) continue;
        if (static_cast<size_t>(node.building) >= buildings.size())
            return fail("conexão cita o prédio inexistente " + std::to_string(node.building));
        const BuildingRecord& record = buildings[static_cast<size_t>(node.building)];
        const std::string label = "prédio " + std::to_string(node.building) + " (" + record.name + ")";
        if (out.names.emplace(node.building, record.name).second) {
            const std::optional<Model> model = readModel(record.name, gameFolder);
            models[node.building] = model.value_or(Model{});
            out.net.buildings.push_back({node.building, models[node.building].kind, record.built});
            if (models[node.building].kind == BuildingKind::Unknown)
                out.warnings.push_back(label + " de modelo desconhecido");
        }
        const Model& model = models[node.building];
        if (model.kind == BuildingKind::Unknown) continue;
        node.flow = flowOf(node, record, model);
        if (node.flow == Flow::Unknown)
            out.warnings.push_back(label + ": conexão " + std::to_string(node.connection) + " não confere com o modelo");
    }
    if (auto problem = validate(out.net)) return fail(*problem);
    return {std::move(out), {}};
}

}  // namespace esgoto
