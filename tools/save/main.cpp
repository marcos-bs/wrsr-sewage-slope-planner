// Confere as redes de esgoto de uma cópia de save: esgoto_save.exe <pasta-do-save> [pasta-do-jogo]
#include "save_reader.h"
#include "terrain_reader.h"
#include "../../src/core/analysis.h"
#include "../../src/core/pump.h"

#define NOMINMAX
#include <windows.h>

#include <cmath>
#include <cstdio>
#include <set>

using namespace esgoto;

namespace {

constexpr float kPumpClearance = 8.f;   // metros livres entre a bomba e os prédios das pontas

const char* text(Verdict v)
{
    return v == Verdict::Pass ? "PASSA" : v == Verdict::Fail ? "NÃO PASSA" : "NÃO FOI POSSÍVEL VERIFICAR";
}

const char* text(PumpModel m) { return m == PumpModel::M5 ? "-5 m" : m == PumpModel::M10 ? "-10 m" : "-15 m"; }

std::string label(const SaveNetwork& s, int node)
{
    const int id = s.net.nodes[node].building;
    return id < 0 ? "emenda solta" : s.names.at(id) + " (" + std::to_string(id) + ")";
}

int startOf(const Network& n, const Step& s) { return s.reversed ? n.pipes[s.pipe].b : n.pipes[s.pipe].a; }
int endOf(const Network& n, const Step& s) { return s.reversed ? n.pipes[s.pipe].a : n.pipes[s.pipe].b; }

void printPath(const SaveNetwork& s, const Path& path)
{
    std::printf("  Caminho: %s\n", text(path.verdict));
    for (const Section& sec : path.sections) {
        float length = 0;
        for (int i = sec.firstStep; i <= sec.lastStep; ++i) length += path.steps[i].profile.length;
        const float rise = sec.endHeight - sec.startHeight;
        std::printf("    %s %s -> %s: %.2f -> %.2f m, %s %.2f m em %.0f m (%.2f%%)\n", sec.ok ? "ok  " : "RUIM",
                    label(s, startOf(s.net, path.steps[sec.firstStep])).c_str(),
                    label(s, endOf(s.net, path.steps[sec.lastStep])).c_str(), sec.startHeight, sec.endHeight,
                    rise > 0 ? "sobe" : "desce", rise > 0 ? rise : -rise, length,
                    length > 0 ? 100 * rise / length : 0.f);
    }
}

void printProblem(const SaveNetwork& s, const Problem& p)
{
    const std::string at = p.node >= 0 ? " em " + label(s, p.node) : "";
    std::printf("  Problema: ");
    switch (p.kind) {
    case ProblemKind::BadSlope: std::printf("sobe %.2f m, e o jogo aceita menos de 2 m", p.rise); break;
    case ProblemKind::DeadEnd: std::printf("sem saída%s", at.c_str()); break;
    case ProblemKind::Loop: std::printf("o caminho volta ao mesmo ponto%s", at.c_str()); break;
    case ProblemKind::Unverifiable: std::printf("não dá para verificar%s", at.c_str()); break;
    }
    std::printf(" (x %.0f, altura %.2f, z %.0f)\n", p.where.x, p.where.y, p.where.z);
}

// Devolve verdadeiro se sugeriu alguma bomba.
bool printAdvice(const SaveNetwork& s, const Path& path, const Terrain& terrain, std::set<int>& seen)
{
    const auto advice = advisePumps(s.net, path, kGameRule, terrain, {1.f, kPumpClearance});
    bool suggested = false, isNew = false;
    for (const PumpAdvice& a : advice) {
        if (!seen.insert(a.badPipe).second) continue;
        isNew = true;
        const Section& sec = path.sections[a.section];
        const std::string from = label(s, startOf(s.net, path.steps[sec.firstStep]));
        const std::string to = label(s, endOf(s.net, path.steps[sec.lastStep]));
        if (!a.found) {
            std::printf("  Sem bomba para %s -> %s: %s", from.c_str(), to.c_str(), a.reason.c_str());
            if (a.missing > 0) std::printf(", faltam %.2f m", a.missing);
            std::printf("\n");
            continue;
        }
        suggested = true;
        // O local é dito pelos dois prédios vizinhos: "do início do cano" já foi entendido ao contrário.
        const Section& place = path.sections[a.pumpSection];
        const Step &first = path.steps[place.firstStep], &last = path.steps[place.lastStep];
        const auto distance = [&](int node) {
            return std::hypot(s.net.nodes[node].pos.x - a.where.x, s.net.nodes[node].pos.z - a.where.z);
        };
        std::printf("  Sugestão para %s -> %s: bomba %s a %.0f m de %s e a %.0f m de %s (x %.0f, z %.0f)\n",
                    from.c_str(), to.c_str(), text(a.model), distance(endOf(s.net, last)),
                    label(s, endOf(s.net, last)).c_str(), distance(startOf(s.net, first)),
                    label(s, startOf(s.net, first)).c_str(), a.where.x, a.where.z);
        std::printf("    terreno %.2f m, entrada %.2f m, saída %.2f m%s%s\n", a.where.y, a.inletHeight, a.outletHeight,
                    a.bypass ? "; exige cano novo da bomba até o fim do trecho ruim" : "",
                    a.usesTolerance ? "; conta com os 2 m de folga do jogo" : "");
    }
    if (isNew) std::printf("    caminho com as bombas sugeridas: %s\n",
                           passesWithPumps(s.net, path, advice, kGameRule) ? "o esgoto chega ao destino"
                                                                          : "ainda não chega ao destino");
    return suggested;
}

}  // namespace

int wmain(int argc, wchar_t** argv)
{
    SetConsoleOutputCP(CP_UTF8);
    if (argc < 2) {
        std::printf("Uso: esgoto_save.exe <pasta-do-save> [pasta-do-jogo]\n");
        return 1;
    }
    const std::filesystem::path save = argv[1];
    const std::filesystem::path game = argc > 2 ? argv[2] : L"D:/SteamLibrary/steamapps/common/SovietRepublic";
    const SaveNetworkResult read = readSewage(save, game);
    if (!read.value) {
        std::printf("Erro: %s\n", read.error.c_str());
        return 1;
    }
    const TerrainResult ground = readTerrain(save / "heightmap.dds");
    if (!ground.value) {
        std::printf("Erro: %s\n", ground.error.c_str());
        return 1;
    }
    const SaveNetwork& s = *read.value;
    for (const std::string& w : s.warnings) std::printf("Aviso: %s\n", w.c_str());

    std::set<int> done;
    int number = 0;
    bool pumps = false;
    for (int p = 0; p < static_cast<int>(s.net.pipes.size()); ++p) {
        if (done.count(p)) continue;
        const Report r = analyze(s.net, p, kGameRule);
        done.insert(p);
        done.insert(r.pipes.begin(), r.pipes.end());
        std::printf("\nRede %d, %zu canos: %s%s\n", ++number, r.pipes.size(), text(r.verdict),
                    r.hasPlanned ? " (há partes em projeto)" : "");
        for (const Path& path : r.paths) printPath(s, path);
        for (const Problem& problem : r.problems) printProblem(s, problem);
        std::set<int> seen;
        for (const Path& path : r.paths) pumps = printAdvice(s, path, ground.value, seen) || pumps;
    }
    if (number == 0) std::printf("Nenhum cano de esgoto neste save.\n");
    std::printf("\nNão verifica capacidade do cano nem energia das bombas.\n");
    if (pumps) std::printf("Confira no mapa se há espaço para o prédio.\n");
    return 0;
}
