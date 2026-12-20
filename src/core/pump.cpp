#include "pump.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace esgoto {
namespace {

constexpr PumpModel kModels[] = {PumpModel::M5, PumpModel::M10, PumpModel::M15};
constexpr SlopeRule kDescending{0};   // sem contar com a folga do jogo

struct Spot { Vec3 pos; int pipe; float dist; };

// Ponto a essa distância do início do trecho; a altura é a do cano.
Spot spotAt(const Network& net, const Path& path, const Section& sec, float dist)
{
    Spot spot{};
    for (int i = sec.firstStep; i <= sec.lastStep; ++i) {
        const Step& step = path.steps[i];
        const std::vector<Vec3> points = flowPoints(net, step.pipe, step.reversed);
        if (dist > step.profile.length && i < sec.lastStep) { dist -= step.profile.length; continue; }
        spot = {points.back(), step.pipe, dist};
        float done = 0;
        for (size_t k = 1; k < points.size(); ++k) {
            const Vec3 &a = points[k - 1], &b = points[k];
            const float d = std::hypot(b.x - a.x, b.z - a.z);
            if (d > 0 && done + d >= dist) {
                const float t = (dist - done) / d;
                spot.pos = {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t};
                break;
            }
            done += d;
        }
        break;
    }
    return spot;
}

float lengthOf(const Path& path, const Section& sec)
{
    float length = 0;
    for (int i = sec.firstStep; i <= sec.lastStep; ++i) length += path.steps[i].profile.length;
    return length;
}

// Posições no interior do trecho, respeitando a distância dos conectores.
std::vector<float> positions(float length, const PumpOptions& o)
{
    std::vector<float> out;
    const float step = o.sampleStep > 0 ? o.sampleStep : 1.0f;
    for (int i = 1; i * step < length; ++i) {
        const float d = i * step;
        if (d >= o.clearance && length - d >= o.clearance) out.push_back(d);
    }
    if (out.empty() && length / 2 >= o.clearance && length > 0) out.push_back(length / 2);
    return out;
}

// Só um conector pode ser contornado, e só se não receber outro cano: o esgoto dele continuaria sem escoar.
bool canBypassStart(const Network& net, const Path& path, const Section& sec)
{
    const Step& s = path.steps[sec.firstStep];
    const int id = net.nodes[s.reversed ? net.pipes[s.pipe].b : net.pipes[s.pipe].a].building;
    const bool isSwitch = std::any_of(net.buildings.begin(), net.buildings.end(), [&](const Building& b) {
        return b.id == id && b.kind == BuildingKind::Switch;
    });
    size_t arriving = 0;
    for (const Node& n : net.nodes)
        if (n.building == id && n.flow != Flow::Out) arriving += n.pipes.size();
    return isSwitch && arriving == 1;
}

struct Search {
    const Network& net;
    const Path& path;
    const Terrain& terrain;
    const PumpOptions& options;
    float missing = std::numeric_limits<float>::max();
    bool sawTerrain = false, sawGap = false;   // posições com e sem terreno conhecido

    // Melhor bomba no trecho at para resolver o trecho bad; vazio se nenhuma serve.
    std::optional<PumpAdvice> find(int at, int bad, const SlopeRule& rule)
    {
        const Section &place = path.sections[at], &target = path.sections[bad];
        std::optional<PumpAdvice> best;
        float bestDist = 0;
        for (float d : positions(lengthOf(path, place), options)) {
            Spot spot = spotAt(net, path, place, d);
            const std::optional<float> ground = terrain(spot.pos.x, spot.pos.z);
            if (!ground || !std::isfinite(*ground)) { sawGap = true; continue; }
            sawTerrain = true;
            spot.pos.y = *ground;

            const float outlet = *ground + kPumpOutlet;
            const PumpModel* model = nullptr;
            for (const PumpModel& m : kModels)
                if (!model && flows(place.startHeight, *ground + pumpInlet(m), rule)) model = &m;
            const float outGap = std::max(0.f, target.endHeight - outlet - rule.maxRise);
            const float inGap = std::max(0.f, *ground + pumpInlet(PumpModel::M15) - place.startHeight - rule.maxRise);
            missing = std::min(missing, outGap + inGap);
            if (!model || !flows(outlet, target.endHeight, rule)) continue;

            // Mais raso primeiro. No trecho ruim vale a sobra de altura; antes dele, a proximidade.
            const bool better = !best || *model < best->model ||
                                (*model == best->model && (at < bad ? d > bestDist : outlet > best->outletHeight));
            if (!better) continue;
            PumpAdvice a;
            a.section = bad;
            a.badPipe = target.badPipe;
            a.found = true;
            a.model = *model;
            a.where = spot.pos;
            a.inletHeight = *ground + pumpInlet(*model);
            a.outletHeight = outlet;
            a.pumpSection = at;
            a.pipe = spot.pipe;
            a.dist = spot.dist;
            a.bypass = at < bad;
            a.usesTolerance = rule.maxRise > 0;
            best = a;
            bestDist = d;
        }
        return best;
    }
};

}  // namespace

std::vector<PumpAdvice> advisePumps(const Network& net, const Path& path, const SlopeRule& rule,
                                    const Terrain& terrain, PumpOptions options)
{
    std::vector<PumpAdvice> out;
    int lastUsed = -1;              // trecho da última bomba escolhida: não recebe outra
    for (int bad = 0; bad < static_cast<int>(path.sections.size()); ++bad) {
        const Section& target = path.sections[bad];
        if (target.ok) continue;

        std::optional<PumpAdvice> found;
        Search own{net, path, terrain, options}, before{net, path, terrain, options};
        for (int at = bad; at > lastUsed && !found; --at) {
            if (at < bad && !canBypassStart(net, path, path.sections[at + 1])) break;
            Search& search = at == bad ? own : before;
            found = search.find(at, bad, kDescending);
            // A falta informada é a do próprio trecho ruim, já contando com a folga do jogo.
            search.missing = std::numeric_limits<float>::max();
            if (!found) found = search.find(at, bad, rule);
        }
        if (found) {
            lastUsed = bad;
            out.push_back(*found);
            continue;
        }
        PumpAdvice none;
        none.section = bad;
        none.badPipe = target.badPipe;
        if (own.sawTerrain && own.sawGap) {
            none.reason = "Terreno conhecido só em parte do trecho";
        } else if (own.sawTerrain) {
            none.missing = own.missing;
            none.reason = "Nenhuma bomba alcança a altura necessária";
        } else if (positions(lengthOf(path, target), options).empty()) {
            none.reason = "Trecho curto demais para uma bomba";
        } else {
            none.reason = "Altura do terreno indisponível";
        }
        out.push_back(none);
    }
    return out;
}

bool passesWithPumps(const Network&, const Path& path, const std::vector<PumpAdvice>& advice,
                     const SlopeRule& rule)
{
    if (!path.reachesEnd) return false;
    for (int i = 0; i < static_cast<int>(path.sections.size()); ++i) {
        const Section& sec = path.sections[i];
        if (sec.ok) continue;
        const auto a = std::find_if(advice.begin(), advice.end(),
                                    [&](const PumpAdvice& p) { return p.found && p.section == i; });
        if (a == advice.end() || a->pumpSection < 0 || a->pumpSection > i) return false;
        if (!flows(path.sections[a->pumpSection].startHeight, a->inletHeight, rule)) return false;
        if (!flows(a->outletHeight, sec.endHeight, rule)) return false;
    }
    return true;
}

}  // namespace esgoto
