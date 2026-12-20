#include "view.h"

#include "language.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>

namespace esgoto {
namespace {

constexpr float kPumpClearance = 8.f;       // metros livres entre a bomba e os prédios das pontas
const char* looseEnd() { return tr("emenda solta", "loose joint"); }

const char* kindName(BuildingKind k)
{
    switch (k) {
    case BuildingKind::Tank: return tr("Tanque", "Tank");
    case BuildingKind::Switch: return tr("Conector", "Switch");
    case BuildingKind::Pump: return tr("Bomba", "Pump");
    case BuildingKind::Treatment: return tr("Tratamento", "Treatment");
    case BuildingKind::Discharge: return tr("Emissário", "Discharge");
    case BuildingKind::VehicleStation: return tr("Estação", "Station");
    default: return tr("Construção", "Building");
    }
}

const char* modelName(PumpModel m) { return m == PumpModel::M5 ? "-5 m" : m == PumpModel::M10 ? "-10 m" : "-15 m"; }

// "do Conector 1", "da Bomba 2"
std::string of(const std::string& label)
{
    if (language() == Language::English) return "from " + label;
    const bool feminine = label.rfind("Bomba", 0) == 0 || label.rfind("Esta", 0) == 0 || label.rfind("Constru", 0) == 0 || label == looseEnd();
    return (feminine ? "da " : "do ") + label;
}
std::string at(const std::string& label) { return language() == Language::English ? "at " + label : "n" + of(label).substr(1); }

std::string number(float v, int decimals)
{
    char text[48];
    std::snprintf(text, sizeof text, "%.*f", decimals, v);
    std::string s = text;
    if (s.find_first_not_of("-0.") == std::string::npos && s[0] == '-') s.erase(0, 1);   // sem "-0,0"
    if (language() == Language::Portuguese) std::replace(s.begin(), s.end(), '.', ',');
    return s;
}
std::string meters(float v) { return number(v, 1) + " m"; }
float ceil1(float v) { return std::ceil(v * 10 - 1e-3f) / 10; }

// O arredondamento não pode contradizer o resultado: perto do limite mostra 1,9 ou 2,1, nunca 2,0.
float shownRise(float rise, bool passes)
{
    const float limit = kGameRule.maxRise, r = std::round(rise * 10) / 10;
    return passes ? std::min(r, limit - .1f) : std::max(r, limit + .1f);
}

std::string change(float rise, bool passes, bool capital)
{
    const float r = shownRise(rise, passes);
    if (std::fabs(r) < .05f) return capital ? tr("Mesma altura", "Same height") : tr("mesma altura", "same height");
    return std::string(r > 0 ? (capital ? tr("Sobe ", "Rises ") : tr("sobe ", "rises ")) : (capital ? tr("Desce ", "Drops ") : tr("desce ", "drops "))) + meters(std::fabs(r));
}

struct Names {
    const Network& net;
    std::map<int, std::string> labels;

    Names(const Network& n, const Report& r) : net(n), labels(buildingLabels(n, r)) {}
    std::string node(int i) const
    {
        const auto it = i < 0 ? labels.end() : labels.find(net.nodes[static_cast<size_t>(i)].building);
        return it == labels.end() ? looseEnd() : it->second;
    }
    int start(const Step& s) const { const Pipe& p = net.pipes[static_cast<size_t>(s.pipe)]; return s.reversed ? p.b : p.a; }
    int end(const Step& s) const { const Pipe& p = net.pipes[static_cast<size_t>(s.pipe)]; return s.reversed ? p.a : p.b; }
    int from(const Path& p, const Section& s) const { return start(p.steps[static_cast<size_t>(s.firstStep)]); }
    int to(const Path& p, const Section& s) const { return end(p.steps[static_cast<size_t>(s.lastStep)]); }
    std::string section(const Path& p, const Section& s) const { return node(from(p, s)) + tr(" até ", " to ") + node(to(p, s)); }
};

float lengthOf(const Path& path, const Section& s)
{
    float total = 0;
    for (int i = s.firstStep; i <= s.lastStep; ++i) total += path.steps[static_cast<size_t>(i)].profile.length;
    return total;
}

bool validPath(const Report& r, int path) { return path >= 0 && path < static_cast<int>(r.paths.size()); }

const Path* pathWithBadPipe(const Report& r, int pipe, const Section** section)
{
    for (const Path& p : r.paths)
        for (const Section& s : p.sections)
            if (!s.ok && s.badPipe == pipe) { *section = &s; return &p; }
    return nullptr;
}

TextLine problemLine(const Names& n, const Report& r, const Problem& p)
{
    TextLine line{"", Tone::Bad, p.where};
    const std::string where = p.node >= 0 ? " " + at(n.node(p.node)) : "";
    switch (p.kind) {
    case ProblemKind::BadSlope: {
        const Section* s = nullptr;
        const Path* path = pathWithBadPipe(r, p.pipe, &s);
        line.text = (path ? n.section(*path, *s) + ": " : "") + change(p.rise, false, false) + tr(" (máximo 2 m)", " (maximum 2 m)");
        break;
    }
    case ProblemKind::DeadEnd: line.text = tr("Sem saída: o esgoto para", "No outlet: the sewage stops") + where; break;
    case ProblemKind::Loop: line.text = tr("O esgoto volta ao mesmo lugar", "The sewage loops back") + where; break;
    case ProblemKind::Unverifiable: line.text = tr("Não foi possível verificar", "Could not verify") + where; line.tone = Tone::Note; break;
    }
    return line;
}

bool inPath(const Names& n, const Path& path, const Problem& p)
{
    for (const Step& s : path.steps)
        if (s.pipe == p.pipe || (p.node >= 0 && (n.start(s) == p.node || n.end(s) == p.node))) return true;
    return path.startNode == p.node && p.node >= 0;
}

// Os motivos vêm do cálculo, que só conhece o português.
std::string reasonText(const std::string& reason)
{
    static const std::map<std::string, const char*> english = {
        {"Terreno conhecido só em parte do trecho", "Ground height known for only part of the section"},
        {"Nenhuma bomba alcança a altura necessária", "No pump reaches the required height"},
        {"Trecho curto demais para uma bomba", "Section too short for a pump"},
        {"Altura do terreno indisponível", "Ground height unavailable"}};
    const auto it = english.find(reason);
    return language() == Language::Portuguese || it == english.end() ? reason : it->second;
}

// Verdadeiro se sugeriu alguma bomba.
bool addAdvice(std::vector<TextLine>& out, const Names& n, const Path& path, const std::vector<PumpAdvice>& advice, std::set<int>& said)
{
    bool any = false;
    for (const PumpAdvice& a : advice) {
        if (!said.insert(a.badPipe).second) continue;
        const Section& bad = path.sections[static_cast<size_t>(a.section)];
        if (!a.found) {
            std::string text = tr("Nenhuma bomba resolve: ", "No pump solves: ") + n.section(path, bad);
            if (a.missing > 0) text += tr(", faltam ", ", missing ") + meters(ceil1(a.missing));
            else if (!a.reason.empty()) text += std::string(". ") + reasonText(a.reason);
            out.push_back({text, Tone::Note, {}});
            continue;
        }
        any = true;
        const Section& place = path.sections[static_cast<size_t>(a.pumpSection)];
        const auto distance = [&](int node) {
            const Vec3& p = n.net.nodes[static_cast<size_t>(node)].pos;
            return number(std::hypot(p.x - a.where.x, p.z - a.where.z), 0) + " m " + of(n.node(node));
        };
        std::string text = tr("Sugestão: bomba ", "Suggestion: ");
        text += modelName(a.model);
        text += tr(" a ", " pump, ") + distance(n.to(path, place)) + tr(" e a ", " and ") + distance(n.from(path, place)) +
                tr(", com terreno a ", ", ground at ") + meters(a.where.y);
        if (a.bypass) text += tr("; exige cano novo da bomba até ", "; needs a new pipe from the pump to ") + n.node(n.to(path, bad));
        if (a.usesTolerance) text += tr("; conta com os 2 m de folga do jogo", "; relies on the 2 m the game tolerates");
        out.push_back({text, Tone::Normal, a.where});
    }
    if (any && !passesWithPumps(n.net, path, advice, kGameRule))
        out.push_back({tr("Mesmo com as bombas sugeridas, este caminho ainda não chega ao destino", "Even with the suggested pumps, this path does not reach an outlet"), Tone::Note, {}});
    return any;
}

const char* verdictText(Verdict v)
{
    return v == Verdict::Pass ? tr("PASSA", "PASS") : v == Verdict::Fail ? tr("NÃO PASSA", "FAIL") : tr("NÃO FOI POSSÍVEL VERIFICAR", "COULD NOT VERIFY");
}
Tone verdictTone(Verdict v) { return v == Verdict::Pass ? Tone::Good : v == Verdict::Fail ? Tone::Bad : Tone::Note; }

int letters(const std::string& s)
{
    int n = 0;
    for (const char c : s) n += (c & 0xC0) != 0x80;
    return n;
}

}  // namespace

std::map<int, std::string> buildingLabels(const Network& net, const Report& report)
{
    std::set<int> used;
    for (const int p : report.pipes)
        for (const int node : {net.pipes[static_cast<size_t>(p)].a, net.pipes[static_cast<size_t>(p)].b})
            if (net.nodes[static_cast<size_t>(node)].building >= 0) used.insert(net.nodes[static_cast<size_t>(node)].building);
    std::map<std::string, int> total, count;
    for (const Building& b : net.buildings) if (used.count(b.id)) ++total[kindName(b.kind)];
    std::map<int, std::string> out;
    for (const Building& b : net.buildings) {
        if (!used.count(b.id)) continue;
        const std::string name = kindName(b.kind);
        out[b.id] = total[name] > 1 ? name + " " + std::to_string(++count[name]) : name;
    }
    return out;
}

std::vector<std::vector<PumpAdvice>> adviseReport(const Network& net, const Report& report, int path, const Terrain& terrain)
{
    std::vector<std::vector<PumpAdvice>> out(report.paths.size());
    std::set<int> seen;
    for (int i = 0; i < static_cast<int>(out.size()); ++i) {
        if (path >= 0 && i != path) continue;
        const Path& p = report.paths[static_cast<size_t>(i)];
        bool isNew = false;
        for (const Section& s : p.sections) if (!s.ok && p.tested && seen.insert(s.badPipe).second) isNew = true;
        if (isNew) out[static_cast<size_t>(i)] = advisePumps(net, p, kGameRule, terrain, {1.f, kPumpClearance});
    }
    return out;
}

std::vector<TextLine> reportLines(const Network& net, const Report& report, int path, int selectedPipe,
                                  const std::vector<std::vector<PumpAdvice>>& advice, bool wholeNetwork)
{
    const Names n(net, report);
    std::vector<TextLine> out;
    const bool tested = wasTested(report, selectedPipe) && validPath(report, path);
    if (!tested) {
        const bool unclear = std::any_of(report.problems.begin(), report.problems.end(), [](const Problem& p) { return p.kind == ProblemKind::Unverifiable; });
        out.push_back({unclear ? tr("Este cano não foi verificado: não deu para seguir o esgoto até ele", "Not verified: the sewage could not be traced to this pipe")
                               : tr("Este cano não foi testado: nenhum tanque manda esgoto por ele", "Not tested: no tank sends sewage through this pipe"), Tone::Note, {}});
    }

    const std::string count = report.problems.empty() ? "" : ", " + std::to_string(report.problems.size()) + (report.problems.size() == 1 ? tr(" problema", " problem") : tr(" problemas", " problems"));
    if (tested && !wholeNetwork) {
        const Path& p = report.paths[static_cast<size_t>(path)];
        out.push_back({std::string(tr("Este caminho: ", "This path: ")) + verdictText(p.verdict), verdictTone(p.verdict), {}});
    }
    if (tested) out.push_back({std::string(tr("Rede toda: ", "Whole network: ")) + verdictText(report.verdict) + count, verdictTone(report.verdict), {}});

    if (validPath(report, path) && (!tested || !wholeNetwork)) {
        const Path& p = report.paths[static_cast<size_t>(path)];
        for (const Section& s : p.sections) {
            bool mine = false;
            for (int i = s.firstStep; i <= s.lastStep; ++i) mine = mine || p.steps[static_cast<size_t>(i)].pipe == selectedPipe;
            if (!mine) continue;
            const float length = lengthOf(p, s), rise = s.endHeight - s.startHeight;
            out.push_back({tr("Trecho escolhido, ", "Selected section, ") + n.section(p, s) + ": " + change(rise, s.ok, false) + tr(" em ", " over ") + number(length, 0) + " m" +
                               (length > 0 ? " (" + number(100 * rise / length, 1) + "%)" : "") + (s.ok ? "" : tr(", máximo 2 m", ", maximum 2 m")),
                           s.ok ? Tone::Normal : Tone::Bad, {}});
            break;
        }
    }

    size_t others = 0;
    for (const Problem& p : report.problems) {
        if (!wholeNetwork && tested && !inPath(n, report.paths[static_cast<size_t>(path)], p)) ++others;
        else out.push_back(problemLine(n, report, p));
    }
    if (others) out.push_back({std::string(tr("Há mais ", "")) + std::to_string(others) + (others == 1 ? tr(" problema na rede: use Testar rede", " more problem in the network: use Test network") : tr(" problemas na rede: use Testar rede", " more problems in the network: use Test network")), Tone::Note, {}});

    bool pumps = false;
    std::set<int> said;                      // trecho ruim comum a vários caminhos: uma sugestão só
    for (size_t i = 0; i < advice.size() && i < report.paths.size(); ++i)
        if (wholeNetwork || static_cast<int>(i) == path) pumps = addAdvice(out, n, report.paths[i], advice[i], said) || pumps;
    if (pumps) out.push_back({tr("Confira no mapa se há espaço para a bomba", "Check on the map that there is room for the pump"), Tone::Note, {}});
    if (report.hasPlanned) out.push_back({tr("Há partes em projeto: o teste vale para quando estiverem prontas", "Some parts are planned: the test applies once they are built"), Tone::Note, {}});
    out.push_back({tr("Não verifica capacidade do cano nem energia das bombas", "Does not check pipe capacity or pump power"), Tone::Note, {}});
    return out;
}

std::vector<TextLine> heightLines(const GameBuilding& shown, const std::optional<GameBuilding>& reference, const HeightCheck& check)
{
    const SiteHeights& h = shown.heights;
    std::vector<TextLine> out;
    out.push_back({tr("", "Sewage: ") + std::string(kindName(shown.kind)) + tr(" de esgoto", ""), Tone::Normal, {}});
    out.push_back({tr("Terreno: ", "Ground: ") + meters(h.terrain), Tone::Normal, {}});
    std::string ends;
    if (h.in) ends = tr("Entrada: ", "Inlet: ") + meters(*h.in);
    if (h.out) ends += (ends.empty() ? "" : "    ") + std::string(tr("Saída: ", "Outlet: ")) + meters(*h.out);
    if (!ends.empty()) out.push_back({ends, Tone::Normal, {}});

    const bool itself = reference && shown.address && shown.address == reference->address;
    if (!reference || itself || check.direction == Direction::None) return out;
    const bool from = check.direction == Direction::FromReference;
    const SiteHeights& r = reference->heights;
    out.push_back({(from ? tr("Vindo de: ", "From: ") : tr("Indo para: ", "To: ")) + std::string(kindName(reference->kind)) +
                       (from ? tr(" (saída ", " (outlet ") : tr(" (entrada ", " (inlet ")) + meters((from ? r.out : r.in).value_or(0)) + ")", Tone::Note, {}});
    out.push_back({change(check.rise, check.passes, true) + (check.passes ? tr(": PASSA", ": PASS") : tr(": NÃO PASSA", ": FAIL")),
                   check.passes ? Tone::Good : Tone::Bad, {}});
    if (!check.passes) out.push_back({(from ? tr("Baixe o terreno ", "Lower the ground by ") : tr("Suba o terreno ", "Raise the ground by ")) + meters(ceil1(check.lower)), Tone::Normal, {}});
    return out;
}

std::vector<std::string> wrap(const std::string& text, int maxChars)
{
    std::vector<std::string> out(1);
    for (size_t i = 0; i < text.size();) {
        const size_t end = std::min(text.find(' ', i), text.size());
        const std::string word = text.substr(i, end - i);
        if (!out.back().empty() && letters(out.back()) + 1 + letters(word) > maxChars) out.emplace_back();
        out.back() += (out.back().empty() ? "" : " ") + word;
        i = end + 1;
    }
    return out;
}

Graph makeGraph(const Network& net, const Report& report, int path, int selectedPipe, const Terrain& terrain,
                const Rect& area, const FontSize& font)
{
    constexpr float kStep = 4;               // pixels entre amostras
    constexpr int kRows = 3;                 // linhas de nomes sob o desenho
    Graph g;
    if (!validPath(report, path)) return g;
    const Path& p = report.paths[static_cast<size_t>(path)];
    if (p.sections.empty()) return g;
    const Names n(net, report);

    // Traçado de cada trecho: distância desde o início do caminho, altura e terreno.
    struct Sample { float d, y; std::optional<float> ground; int pipe; };
    std::vector<std::vector<Sample>> traces;
    float total = 0, low = 1e9f, high = -1e9f;
    const auto see = [&](float y) { low = std::min(low, y); high = std::max(high, y); };
    float all = 0;
    for (const Section& s : p.sections) all += lengthOf(p, s);
    const float every = std::max(all * kStep / std::max(area.w, 1.f), .01f);
    for (const Section& s : p.sections) {
        std::vector<Sample> trace;
        for (int i = s.firstStep; i <= s.lastStep; ++i) {
            const Step& step = p.steps[static_cast<size_t>(i)];
            const std::vector<Vec3> points = flowPoints(net, step.pipe, step.reversed);
            for (size_t k = 0; k < points.size(); ++k) {
                if (k) total += std::hypot(points[k].x - points[k - 1].x, points[k].z - points[k - 1].z);
                const bool edge = k == 0 || k + 1 == points.size();
                if (!edge && total - trace.back().d < every) continue;       // menos que uma amostra na tela
                trace.push_back({total, points[k].y, terrain(points[k].x, points[k].z), step.pipe});
                see(points[k].y);
                if (trace.back().ground) see(*trace.back().ground);
                // Cano reto tem só as pontas: amostra também o terreno no meio.
                if (k + 1 < points.size()) {
                    const Vec3 &a = points[k], &b = points[k + 1];
                    const float length = std::hypot(b.x - a.x, b.z - a.z);
                    const int parts = static_cast<int>(std::min(length / every, area.w / kStep));
                    for (int m = 1; m < parts; ++m) {
                        const float t = static_cast<float>(m) / static_cast<float>(parts);
                        trace.push_back({total + length * t, a.y + (b.y - a.y) * t, terrain(a.x + (b.x - a.x) * t, a.z + (b.z - a.z) * t), step.pipe});
                        if (trace.back().ground) see(*trace.back().ground);
                    }
                }
            }
        }
        traces.push_back(std::move(trace));
    }

    const float left = area.x + 8 * font.charWidth, right = area.x + area.w - 4;
    const float top = area.y + font.lineHeight + 4, bottom = area.y + area.h - kRows * font.lineHeight - 8;
    const float range = std::max(high - low, 1.f), middle = (high + low) / 2;
    const auto X = [&](float d) { return total > 0 ? left + (right - left) * std::clamp(d / total, 0.f, 1.f) : left; };
    const auto Y = [&](float y) { return std::clamp((top + bottom) / 2 - (y - middle) / range * (bottom - top), top, bottom); };

    for (size_t i = 0; i < traces.size(); ++i) {
        const bool bad = !p.sections[i].ok;
        bool selected = false;
        for (const Sample& s : traces[i]) selected = selected || s.pipe == selectedPipe;
        for (size_t k = 1; k < traces[i].size(); ++k) {
            const Sample &a = traces[i][k - 1], &b = traces[i][k];
            const float x0 = X(a.d), x1 = X(b.d);
            if (a.ground && b.ground) g.terrain.push_back({x0, Y(*a.ground), x1, Y(*b.ground), false, false});
            if (bad && static_cast<int>((x0 + x1) / 2 / (2 * kStep)) % 2) continue;      // tracejado
            g.pipe.push_back({x0, Y(a.y), x1, Y(b.y), bad, selected});
        }
        for (const Sample& s : {traces[i].front(), traces[i].back()}) g.joints.push_back({X(s.d), Y(s.y)});
    }

    // Rótulos: escala à esquerda, inclinação sobre os trechos e prédios embaixo. O que não cabe fica de fora.
    const auto place = [&](float center, float y, const std::string& text) {
        const float w = static_cast<float>(letters(text)) * font.charWidth;
        const float x = std::clamp(center - w / 2, area.x, std::max(area.x, area.x + area.w - w));
        for (const GraphLabel& l : g.labels)
            if (std::fabs(l.y - y) < font.lineHeight && x < l.x + static_cast<float>(letters(l.text) + 1) * font.charWidth && l.x < x + w + font.charWidth) return false;
        g.labels.push_back({x, y, text});
        return true;
    };
    place(area.x, Y(high) - font.lineHeight / 2, meters(high));
    place(area.x, Y(low) - font.lineHeight / 2, meters(low));
    const auto building = [&](float x, int node, float height) {
        for (int row = 0; row < kRows; ++row)
            if (place(x, bottom + 6 + static_cast<float>(row) * font.lineHeight, n.node(node) + " " + meters(height))) return;
    };
    std::set<int> named;
    for (size_t i = 0; i < traces.size(); ++i) {         // primeiro as pontas dos trechos ruins
        if (p.sections[i].ok) continue;
        const Section& s = p.sections[i];
        if (named.insert(n.net.nodes[static_cast<size_t>(n.from(p, s))].building).second) building(X(traces[i].front().d), n.from(p, s), s.startHeight);
        if (named.insert(n.net.nodes[static_cast<size_t>(n.to(p, s))].building).second) building(X(traces[i].back().d), n.to(p, s), s.endHeight);
    }
    const int last = n.to(p, p.sections.back());
    if (!named.count(n.net.nodes[static_cast<size_t>(last)].building)) building(X(traces.back().back().d), n.to(p, p.sections.back()), p.sections.back().endHeight);
    for (size_t i = 0; i < traces.size(); ++i)
        if (!named.count(n.net.nodes[static_cast<size_t>(n.from(p, p.sections[i]))].building)) building(X(traces[i].front().d), n.from(p, p.sections[i]), p.sections[i].startHeight);
    for (size_t i = 0; i < traces.size(); ++i) {
        const float length = lengthOf(p, p.sections[i]), x0 = X(traces[i].front().d), x1 = X(traces[i].back().d);
        const std::string text = length > 0 ? number(100 * (p.sections[i].endHeight - p.sections[i].startHeight) / length, 1) + "%" : "";
        if (!text.empty() && x1 - x0 > static_cast<float>(letters(text) + 1) * font.charWidth) place((x0 + x1) / 2, area.y, text);
    }
    return g;
}

}  // namespace esgoto
