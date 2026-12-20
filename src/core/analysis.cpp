#include "analysis.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <utility>

namespace esgoto {
namespace {

constexpr size_t kMaxPaths = 10000;

bool passesThrough(BuildingKind k)
{
    return k == BuildingKind::Switch || k == BuildingKind::Pump || k == BuildingKind::Treatment;
}

bool isSource(BuildingKind k)
{
    return k == BuildingKind::Tank || k == BuildingKind::VehicleStation || k == BuildingKind::Other;
}

struct Walker {
    const Network& net;
    const SlopeRule& rule;
    Report& report;
    std::map<int, BuildingKind> kinds;
    std::map<int, std::vector<int>> nodesOf;   // prédio -> pontos

    Walker(const Network& n, const SlopeRule& r, Report& out) : net(n), rule(r), report(out)
    {
        for (const Building& b : net.buildings) kinds[b.id] = b.kind;
        for (int i = 0; i < static_cast<int>(net.nodes.size()); ++i)
            if (net.nodes[i].building >= 0) nodesOf[net.nodes[i].building].push_back(i);
    }

    BuildingKind kindAt(int node) const
    {
        const auto it = kinds.find(net.nodes[node].building);
        return it == kinds.end() ? BuildingKind::Unknown : it->second;
    }

    void addProblem(ProblemKind kind, int pipe, int node, Vec3 where, float rise = 0)
    {
        for (const Problem& p : report.problems)
            if (p.kind == kind && p.pipe == pipe && p.node == node) return;
        report.problems.push_back({kind, pipe, node, where, rise});
    }

    // Pontos alcançáveis por canos e prédios de passagem, em qualquer sentido.
    std::vector<bool> connected(int anyPipe) const
    {
        std::vector<bool> seen(net.nodes.size(), false);
        std::vector<int> todo{net.pipes[anyPipe].a, net.pipes[anyPipe].b};
        while (!todo.empty()) {
            const int n = todo.back();
            todo.pop_back();
            if (seen[n]) continue;
            seen[n] = true;
            for (int p : net.nodes[n].pipes) {
                todo.push_back(net.pipes[p].a);
                todo.push_back(net.pipes[p].b);
            }
            if (net.nodes[n].building < 0) continue;
            const BuildingKind k = kindAt(n);
            if (passesThrough(k) || k == BuildingKind::Unknown)
                for (int other : nodesOf.at(net.nodes[n].building)) todo.push_back(other);
        }
        return seen;
    }

    // Pode pôr esgoto na rede sem que dê para confirmar: modelo desconhecido, ou tratamento sem entrada ligada.
    bool unclearSource(int node) const
    {
        const Node& n = net.nodes[node];
        const BuildingKind kind = kindAt(node);
        if (n.pipes.empty() || n.building < 0) return false;
        if (kind == BuildingKind::Unknown) return true;
        if (kind != BuildingKind::Treatment || n.flow == Flow::In) return false;
        for (int other : nodesOf.at(n.building))
            if (net.nodes[other].flow == Flow::In && !net.nodes[other].pipes.empty()) return false;
        return true;
    }

    struct State {
        Path path;
        std::vector<bool> visited;
        int node;          // ponto de onde o esgoto sai
        int pipe;          // próximo cano
        bool bad, unknown;
        int sectionNode;   // conexão de saída do trecho atual
        int sectionStep;   // primeiro cano do trecho atual
    };

    void finish(State& s)
    {
        s.path.verdict = s.bad ? Verdict::Fail : s.unknown ? Verdict::Unknown : Verdict::Pass;
        report.paths.push_back(std::move(s.path));
    }

    void deadEnd(State& s, int node)
    {
        s.bad = true;
        addProblem(ProblemKind::DeadEnd, -1, node, net.nodes[node].pos);
        finish(s);
    }

    void unverifiable(State& s, int node)
    {
        s.unknown = true;
        addProblem(ProblemKind::Unverifiable, -1, node, net.nodes[node].pos);
        finish(s);
    }

    void walkFrom(int start)
    {
        std::vector<State> stack;
        for (int p : net.nodes[start].pipes) {
            State s{{start, {}, {}, Verdict::Unknown, false}, std::vector<bool>(net.nodes.size(), false),
                    start, p, false, false, start, 0};
            s.visited[start] = true;
            stack.push_back(std::move(s));
        }
        while (!stack.empty()) {
            if (report.paths.size() >= kMaxPaths) {
                addProblem(ProblemKind::Unverifiable, -1, start, net.nodes[start].pos);
                truncated = true;
                return;
            }
            State s = std::move(stack.back());
            stack.pop_back();

            const Pipe& pipe = net.pipes[s.pipe];
            const bool reversed = pipe.a != s.node;
            const int end = reversed ? pipe.a : pipe.b;
            s.path.steps.push_back({s.pipe, reversed, makeProfile(flowPoints(net, s.pipe, reversed))});
            arrive(std::move(s), end, stack);
        }
    }

    // O esgoto chegou à entrada de um prédio: aplica a regra do jogo ao trecho inteiro.
    void closeSection(State& s, int node)
    {
        Section sec{s.sectionStep, static_cast<int>(s.path.steps.size()) - 1,
                    net.nodes[s.sectionNode].pos.y, net.nodes[node].pos.y, true, -1};
        sec.ok = flows(sec.startHeight, sec.endHeight, rule);
        if (!sec.ok) {
            s.bad = true;
            int worst = sec.firstStep;
            for (int i = sec.firstStep; i <= sec.lastStep; ++i)
                if (climb(s.path.steps[i].profile) > climb(s.path.steps[worst].profile)) worst = i;
            const Step& step = s.path.steps[worst];
            sec.badPipe = step.pipe;
            addProblem(ProblemKind::BadSlope, step.pipe, -1, climbStart(step), sec.endHeight - sec.startHeight);
        }
        s.path.sections.push_back(sec);
    }

    static float climb(const Profile& p)
    {
        if (p.steepest < 0) return 0;
        const Segment& seg = p.segments[p.steepest];
        return (seg.endHeight - seg.startHeight) / (seg.endDist - seg.startDist);
    }

    // Onde começa o segmento que mais sobe.
    Vec3 climbStart(const Step& step) const
    {
        const std::vector<Vec3> points = flowPoints(net, step.pipe, step.reversed);
        if (step.profile.steepest < 0) return points.front();
        const float target = step.profile.segments[step.profile.steepest].startDist;
        float dist = 0;
        for (size_t i = 0; i < points.size(); ++i) {
            if (i > 0) dist += std::hypot(points[i].x - points[i - 1].x, points[i].z - points[i - 1].z);
            if (dist >= target - 1e-3f) return points[i];
        }
        return points.front();
    }

    bool hasOutlet(int node) const
    {
        for (int other : nodesOf.at(net.nodes[node].building))
            if (net.nodes[other].flow != Flow::In) return true;
        return false;
    }

    void arrive(State s, int node, std::vector<State>& stack)
    {
        if (s.visited[node]) return loop(s, node);
        s.visited[node] = true;

        std::vector<std::pair<int, int>> next;   // ponto de saída, cano
        if (net.nodes[node].building < 0) {
            for (int p : net.nodes[node].pipes)
                if (p != s.path.steps.back().pipe) next.push_back({node, p});
            if (next.size() != 1) return deadEnd(s, node);   // o jogo só atravessa emendas de dois canos
        } else {
            const BuildingKind kind = kindAt(node);
            if (kind == BuildingKind::Unknown || net.nodes[node].flow == Flow::Unknown) return unverifiable(s, node);
            if (net.nodes[node].flow == Flow::Out) return deadEnd(s, node);
            closeSection(s, node);
            if (kind == BuildingKind::Discharge || kind == BuildingKind::VehicleStation) {
                s.path.reachesEnd = true;
                return finish(s);
            }
            if (kind == BuildingKind::Other || (kind == BuildingKind::Treatment && !hasOutlet(node)))
                return unverifiable(s, node);
            if (!passesThrough(kind)) return deadEnd(s, node);
            for (int out : nodesOf.at(net.nodes[node].building)) {
                const Node& o = net.nodes[out];
                if (o.pipes.empty() || o.flow == Flow::In) continue;
                if (o.flow == Flow::Unknown) return unverifiable(s, out);
                if (s.visited[out]) { State copy = s; loop(copy, out); continue; }
                for (int p : o.pipes) next.push_back({out, p});
            }
            if (next.empty()) {
                for (int out : nodesOf.at(net.nodes[node].building))
                    if (s.visited[out] && net.nodes[out].flow == Flow::Out) return;   // já contado como laço
            }
        }
        if (next.empty()) return deadEnd(s, node);
        for (size_t i = 0; i < next.size(); ++i) {
            const auto [from, p] = next[i];
            State branch = i + 1 == next.size() ? std::move(s) : s;   // copia só quando ramifica
            branch.node = from;
            branch.pipe = p;
            branch.visited[from] = true;
            if (net.nodes[from].building >= 0) {
                branch.sectionNode = from;
                branch.sectionStep = static_cast<int>(branch.path.steps.size());
            }
            stack.push_back(std::move(branch));
        }
    }

    void loop(State& s, int node)
    {
        s.bad = true;
        addProblem(ProblemKind::Loop, -1, node, net.nodes[node].pos);
        finish(s);
    }

    bool truncated = false;
};

}  // namespace

std::vector<Vec3> flowPoints(const Network& net, int pipe, bool reversed)
{
    const Pipe& p = net.pipes[pipe];
    std::vector<Vec3> points = p.points;
    if (points.size() < 2) points = {net.nodes[p.a].pos, net.nodes[p.b].pos};
    if (reversed) std::reverse(points.begin(), points.end());
    return points;
}

Report analyze(const Network& net, int anyPipe, const SlopeRule& rule)
{
    Report report;
    if (anyPipe < 0 || anyPipe >= static_cast<int>(net.pipes.size()) || validate(net)) return report;

    Walker walker(net, rule, report);
    const std::vector<bool> inNetwork = walker.connected(anyPipe);
    for (int i = 0; i < static_cast<int>(net.pipes.size()); ++i) {
        if (!inNetwork[net.pipes[i].a]) continue;
        report.pipes.push_back(i);
        if (!net.pipes[i].built) report.hasPlanned = true;
    }
    for (const Building& b : net.buildings) {
        const auto nodes = walker.nodesOf.find(b.id);
        if (b.built || nodes == walker.nodesOf.end()) continue;
        for (int n : nodes->second) report.hasPlanned = report.hasPlanned || inNetwork[n];
    }

    // Cada saída é independente no jogo: basta um caminho bom para a origem escoar.
    struct Outcome { bool fail = false, pass = false, unknown = false; };
    std::map<int, Outcome> sources;                 // prédio -> o que aconteceu nos caminhos dele
    bool unknown = false, fail = false;
    for (int n = 0; n < static_cast<int>(net.nodes.size()); ++n) {
        const Node& node = net.nodes[n];
        if (inNetwork[n] && walker.unclearSource(n)) {
            unknown = true;
            walker.addProblem(ProblemKind::Unverifiable, -1, n, node.pos);
        }
        if (!inNetwork[n] || node.building < 0 || node.pipes.empty() || !isSource(walker.kindAt(n))) continue;
        if (node.flow == Flow::Unknown) {
            unknown = true;
            walker.addProblem(ProblemKind::Unverifiable, -1, n, node.pos);
        }
        if (node.flow != Flow::Out) continue;
        const size_t first = report.paths.size();
        walker.walkFrom(n);
        auto& result = sources[node.building];
        for (size_t i = first; i < report.paths.size(); ++i) {
            if (report.paths[i].verdict == Verdict::Fail) result.fail = true;
            else if (report.paths[i].verdict == Verdict::Pass) result.pass = true;
            else result.unknown = true;
        }
        if (walker.truncated) break;
    }
    for (const auto& [building, result] : sources) {
        if (result.unknown) unknown = true;
        else if (result.fail && !result.pass) fail = true;
    }

    if (walker.truncated || sources.empty()) report.verdict = Verdict::Unknown;
    else if (fail) report.verdict = Verdict::Fail;
    else report.verdict = unknown ? Verdict::Unknown : Verdict::Pass;
    return report;
}

bool wasTested(const Report& report, int pipe)
{
    for (const Path& path : report.paths)
        for (const Step& s : path.steps)
            if (path.tested && s.pipe == pipe) return true;
    return false;
}

void addLooseSection(Report& report, const Network& net, int pipe, const SlopeRule& rule)
{
    if (pipe < 0 || pipe >= static_cast<int>(net.pipes.size()) || wasTested(report, pipe) || validate(net)) return;
    // Segue as emendas a partir de uma ponta, até um prédio; -1 se não chegar a nenhum.
    const auto follow = [&](int node, std::vector<int>& pipes) {
        int last = pipe;
        while (net.nodes[node].building < 0) {
            const std::vector<int>& here = net.nodes[node].pipes;
            if (here.size() != 2 || pipes.size() > net.pipes.size()) return -1;
            last = here[0] == last ? here[1] : here[0];
            pipes.push_back(last);
            node = net.pipes[last].a == node ? net.pipes[last].b : net.pipes[last].a;
        }
        return node;
    };
    std::vector<int> back, ahead;
    int start = follow(net.pipes[pipe].a, back), end = follow(net.pipes[pipe].b, ahead);
    if (start < 0 || end < 0) return;
    if (net.nodes[start].flow == Flow::In && net.nodes[end].flow == Flow::Out) {
        std::swap(start, end);
        std::swap(back, ahead);
    }
    if (net.nodes[start].flow != Flow::Out || net.nodes[end].flow != Flow::In) return;
    std::vector<int> order(back.rbegin(), back.rend());
    order.push_back(pipe);
    order.insert(order.end(), ahead.begin(), ahead.end());

    Report scratch;                              // os problemas deste trecho não são da rede avaliada
    Walker walker(net, rule, scratch);
    Walker::State s{{start, {}, {}, Verdict::Unknown, false}, {}, start, order.front(), false, false, start, 0};
    int node = start;
    for (const int p : order) {
        const bool reversed = net.pipes[p].a != node;
        s.path.steps.push_back({p, reversed, makeProfile(flowPoints(net, p, reversed))});
        node = reversed ? net.pipes[p].a : net.pipes[p].b;
    }
    walker.closeSection(s, end);
    s.path.tested = false;
    report.paths.push_back(std::move(s.path));
}

int pathToShow(const Report& report, int clickedPipe)
{
    int best = -1;
    float bestLength = -1;
    for (int i = 0; i < static_cast<int>(report.paths.size()); ++i) {
        const Path& path = report.paths[i];
        float length = 0;
        bool contains = false;
        for (const Step& s : path.steps) {
            contains = contains || s.pipe == clickedPipe;
            length += s.profile.length;
        }
        if (!contains) continue;
        if (path.verdict != Verdict::Pass) return i;
        if (length > bestLength) { best = i; bestLength = length; }
    }
    return best;
}

}  // namespace esgoto
