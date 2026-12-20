#include "../src/core/analysis.h"
#include "check.h"
#include "net_builder.h"

#include <chrono>

using namespace esgoto;

static const SlopeRule rule = kGameRule;

static int count(const Report& r, ProblemKind k)
{
    int n = 0;
    for (const Problem& p : r.problems) n += p.kind == k;
    return n;
}

static void looseSections()
{
    NetBuilder b;                                        // conector -> emenda -> emissário, sem tanque
    const auto [in, out] = b.through(BuildingKind::Switch, 0, 10, 10);
    (void)in;
    const int joint = b.node(50, 15);
    const int first = b.pipe(joint, out), second = b.pipe(joint, b.discharge(100, 20));
    for (const int pipe : {first, second}) {
        Report r = analyze(b.net, pipe, kGameRule);
        CHECK(r.paths.empty());
        addLooseSection(r, b.net, pipe, kGameRule);
        CHECK(r.paths.size() == 1 && r.problems.empty() && r.verdict == Verdict::Unknown);
        if (r.paths.size() != 1) continue;
        const Path& p = r.paths[0];
        CHECK(!p.tested && p.verdict == Verdict::Unknown && p.startNode == out && p.steps.size() == 2 && p.steps[0].reversed && !p.steps[1].reversed);
        CHECK(p.sections.size() == 1 && !p.sections[0].ok && p.sections[0].startHeight == 10 && p.sections[0].endHeight == 20);
        CHECK(!wasTested(r, pipe) && pathToShow(r, pipe) == 0);
    }
    NetBuilder tested = chain({{0, 20}, {100, 18}});     // já avaliado: nada muda
    Report r = analyze(tested.net, 0, kGameRule);
    addLooseSection(r, tested.net, 0, kGameRule);
    CHECK(r.paths.size() == 1 && r.paths[0].tested);
    b.net.nodes[out].flow = Flow::In;                    // sentido desconhecido
    Report none = analyze(b.net, first, kGameRule);
    addLooseSection(none, b.net, first, kGameRule);
    CHECK(none.paths.empty());
    NetBuilder ring;                                     // emendas em círculo não travam
    const int x = ring.node(0, 1), y = ring.node(1, 1), z = ring.node(2, 1);
    ring.pipe(x, y); ring.pipe(y, z); ring.pipe(z, x);
    Report round = analyze(ring.net, 0, kGameRule);
    addLooseSection(round, ring.net, 0, kGameRule);
    CHECK(round.paths.empty());
}

int main()
{
    looseSections();
    {   // rede boa
        const Report r = analyze(chain({{0, 44.2f}, {80, 43}, {140, 42.5f}, {260, 42}}).net, 1, rule);
        CHECK(r.verdict == Verdict::Pass && r.problems.empty() && !r.hasPlanned);
        CHECK(r.paths.size() == 1 && r.paths[0].steps.size() == 3);
        CHECK(r.paths[0].verdict == Verdict::Pass);
    }
    {   // um trecho sobe; os outros continuam sendo avaliados
        const Report r = analyze(chain({{0, 44.2f}, {80, 43}, {140, 45.5f}, {260, 42}}).net, 0, rule);
        CHECK(r.verdict == Verdict::Fail && r.problems.size() == 1);
        CHECK(count(r, ProblemKind::BadSlope) == 1 && r.problems[0].pipe == 1);
        CHECK(r.paths[0].steps.size() == 3 && r.paths[0].sections.size() == 3);
        CHECK(r.paths[0].sections[0].ok && !r.paths[0].sections[1].ok && r.paths[0].sections[2].ok);
        CHECK(r.paths[0].sections[1].badPipe == 1);
        CHECK_NEAR(r.problems[0].rise, 2.5f, 1e-4f);
        CHECK_NEAR(r.problems[0].where.x, 80, 1e-4f);
    }
    {   // dois trechos ruins
        const Report r = analyze(chain({{0, 44.2f}, {80, 47}, {140, 50}, {260, 42}}).net, 0, rule);
        CHECK(r.verdict == Verdict::Fail && count(r, ProblemKind::BadSlope) == 2 && r.problems.size() == 2);
    }
    {   // ponta solta
        NetBuilder b;
        const int end = b.node(50, 43);
        b.pipe(b.tank(0, 44), end);
        const Report r = analyze(b.net, 0, rule);
        CHECK(r.verdict == Verdict::Fail && r.problems.size() == 1);
        CHECK(count(r, ProblemKind::DeadEnd) == 1 && r.problems[0].node == end);
    }
    {   // conector sem cano na saída
        NetBuilder b;
        b.pipe(b.tank(0, 44), b.through(BuildingKind::Switch, 50, 43, 43).first);
        CHECK(analyze(b.net, 0, rule).verdict == Verdict::Fail);
    }
    {   // cano ligado a outro tanque: não é destino
        NetBuilder b;
        b.pipe(b.tank(0, 44), b.tank(50, 43));
        const Report r = analyze(b.net, 0, rule);
        CHECK(r.verdict == Verdict::Fail && count(r, ProblemKind::DeadEnd) == 2);
    }
    {   // laço entre dois conectores
        NetBuilder b;
        const auto one = b.through(BuildingKind::Switch, 50, 43, 43);
        const int back = b.node(50, 43, b.net.nodes[one.first].building, Flow::In);
        const auto two = b.through(BuildingKind::Switch, 90, 42, 42);
        b.pipe(b.tank(0, 44), one.first);
        b.pipe(one.second, two.first);
        b.pipe(two.second, back);
        const Report r = analyze(b.net, 0, rule);
        CHECK(r.verdict == Verdict::Fail && count(r, ProblemKind::Loop) == 1);
    }
    {   // ramificação: o esgoto sai pelo lado bom, e o ramo sem saída é listado
        NetBuilder b;
        const auto sw = b.through(BuildingKind::Switch, 50, 43, 43);
        const int out2 = b.node(50, 43, b.net.nodes[sw.first].building, Flow::Out);
        b.pipe(b.tank(0, 44), sw.first);
        b.pipe(sw.second, b.discharge(100, 42));
        b.pipe(out2, b.node(90, 42));
        const Report r = analyze(b.net, 0, rule);
        CHECK(r.verdict == Verdict::Pass && r.paths.size() == 2 && count(r, ProblemKind::DeadEnd) == 1);
        CHECK(r.problems.size() == 1);
        CHECK(r.paths[pathToShow(r, 0)].verdict == Verdict::Fail);      // prefere o caminho com problema
        CHECK(r.paths[pathToShow(r, 1)].verdict == Verdict::Pass);
        CHECK(pathToShow(r, 99) == -1);
    }
    {   // dois tanques no mesmo cano ruim
        NetBuilder b;
        const auto sw = b.through(BuildingKind::Switch, 50, 43, 43);
        const int in2 = b.node(50, 43, b.net.nodes[sw.first].building, Flow::In);
        b.pipe(b.tank(0, 44), sw.first);
        b.pipe(b.tank(0, 44), in2);
        b.pipe(sw.second, b.discharge(100, 46));
        const Report r = analyze(b.net, 1, rule);
        CHECK(r.verdict == Verdict::Fail && r.paths.size() == 2 && r.problems.size() == 1);
    }
    for (BuildingKind kind : {BuildingKind::Pump, BuildingKind::Treatment}) {
        NetBuilder b;
        const auto mid = b.through(kind, 130, 40.9f, 44.9f);
        b.pipe(b.tank(0, 44), mid.first);
        b.pipe(mid.second, b.discharge(200, 42));
        const Report r = analyze(b.net, 0, rule);
        CHECK(r.verdict == Verdict::Pass && r.paths.size() == 1 && r.paths[0].steps.size() == 2);
    }
    {   // estação de veículos como destino
        NetBuilder b;
        b.pipe(b.tank(0, 44), b.node(90, 42, b.building(BuildingKind::VehicleStation), Flow::In));
        CHECK(analyze(b.net, 0, rule).verdict == Verdict::Pass);
    }
    {   // estação de veículos e fábrica como origem
        for (BuildingKind kind : {BuildingKind::VehicleStation, BuildingKind::Other}) {
            NetBuilder b;
            b.pipe(b.node(0, 44, b.building(kind), Flow::Out), b.discharge(90, 47));
            CHECK(analyze(b.net, 0, rule).verdict == Verdict::Fail);
        }
    }
    {   // cano gravado ao contrário do fluxo
        NetBuilder b;
        const int from = b.tank(0, 44);
        b.pipe(b.discharge(90, 42), from);
        const Report r = analyze(b.net, 0, rule);
        CHECK(r.verdict == Verdict::Pass && r.paths[0].steps[0].reversed);
        CHECK(r.paths[0].steps[0].profile.slope < 0);
    }
    {   // cano que chega na saída de um conector
        NetBuilder b;
        b.pipe(b.tank(0, 44), b.through(BuildingKind::Switch, 50, 43, 43).second);
        CHECK(analyze(b.net, 0, rule).verdict == Verdict::Fail);
    }
    {   // em projeto: mesmo resultado, com aviso
        NetBuilder b = chain({{0, 44.2f}, {80, 43}, {140, 45.5f}, {260, 42}});
        b.net.pipes[2].built = false;
        const Report r = analyze(b.net, 0, rule);
        CHECK(r.verdict == Verdict::Fail && r.problems.size() == 1 && r.hasPlanned);
    }
    {   // junção livre entre dois canos
        NetBuilder b;
        const int joint = b.node(50, 43);
        b.pipe(b.tank(0, 44), joint);
        b.pipe(joint, b.discharge(90, 42));
        const Report r = analyze(b.net, 1, rule);
        CHECK(r.verdict == Verdict::Pass && r.paths[0].steps.size() == 2);
    }
    {   // emenda solta: só contam as pontas, de prédio a prédio (rede real do jogador)
        NetBuilder b;
        const int top = b.node(500, 58.92f);
        b.pipe(b.tank(0, 55.33f), top);
        b.pipe(top, b.discharge(900, 39));
        CHECK(analyze(b.net, 0, rule).verdict == Verdict::Pass);

        NetBuilder up;                                              // cada cano sobe 1,5; juntos, 3
        const int mid = up.node(500, 45.5f);
        up.pipe(up.tank(0, 44), mid);
        up.pipe(mid, up.discharge(900, 47));
        const Report r = analyze(up.net, 0, rule);
        CHECK(r.verdict == Verdict::Fail && count(r, ProblemKind::BadSlope) == 1);
        CHECK(r.paths[0].sections.size() == 1 && r.paths[0].sections[0].lastStep == 1);
    }
    {   // emenda com três canos: o jogo não segue adiante
        NetBuilder b;
        const int tee = b.node(50, 43);
        b.pipe(b.tank(0, 44), tee);
        b.pipe(tee, b.discharge(90, 42));
        b.pipe(tee, b.discharge(90, 41));
        const Report r = analyze(b.net, 0, rule);
        CHECK(r.verdict == Verdict::Fail && count(r, ProblemKind::DeadEnd) == 1);
    }
    {   // limite de 2 m e subida no meio do cano
        CHECK(analyze(chain({{0, 44}, {90, 45.9f}}).net, 0, rule).verdict == Verdict::Pass);
        CHECK(analyze(chain({{0, 44}, {90, 46.1f}}).net, 0, rule).verdict == Verdict::Fail);
        NetBuilder hump = chain({{0, 44}, {90, 42}});
        hump.net.pipes[0].points = {{0, 44, 0}, {40, 49, 0}, {90, 42, 0}};
        CHECK(analyze(hump.net, 0, rule).verdict == Verdict::Pass);
    }
    {   // cano vertical: a conta usa só alturas
        NetBuilder b;
        b.pipe(b.tank(0, 44), b.discharge(0, 40));
        CHECK(analyze(b.net, 0, rule).verdict == Verdict::Pass);
    }
    {   // cano sem pontos intermediários gravados usa as pontas
        NetBuilder b = chain({{0, 44}, {90, 42}});
        b.net.pipes[0].points.clear();
        CHECK(analyze(b.net, 0, rule).verdict == Verdict::Pass);
    }
    {   // nunca "passa" quando não dá para saber
        NetBuilder unknownBuilding;
        unknownBuilding.pipe(unknownBuilding.tank(0, 44),
                             unknownBuilding.through(BuildingKind::Unknown, 50, 43, 43).first);
        const Report r = analyze(unknownBuilding.net, 0, rule);
        CHECK(r.verdict == Verdict::Unknown && count(r, ProblemKind::Unverifiable) == 1);

        NetBuilder unknownFlow;
        unknownFlow.pipe(unknownFlow.tank(0, 44),
                         unknownFlow.node(50, 43, unknownFlow.building(BuildingKind::Discharge)));
        CHECK(analyze(unknownFlow.net, 0, rule).verdict == Verdict::Unknown);

        NetBuilder noTank;
        noTank.pipe(noTank.node(0, 44), noTank.discharge(50, 43));
        CHECK(analyze(noTank.net, 0, rule).verdict == Verdict::Unknown);

        // saída de tanque com sentido desconhecido não pode sumir do teste
        NetBuilder hidden = chain({{0, 44}, {90, 42}});
        hidden.pipe(hidden.node(0, 40, hidden.building(BuildingKind::Tank)), hidden.node(90, 41));
        hidden.net.nodes.back().building = hidden.net.buildings[1].id;
        CHECK(analyze(hidden.net, 1, rule).verdict == Verdict::Unknown);

        CHECK(analyze(noTank.net, -1, rule).verdict == Verdict::Unknown);
        CHECK(analyze(noTank.net, 5, rule).verdict == Verdict::Unknown);
    }
    {   // redes separadas não se misturam
        NetBuilder b = chain({{0, 44}, {90, 42}});
        b.pipe(b.tank(500, 44), b.discharge(600, 48));
        CHECK(analyze(b.net, 0, rule).verdict == Verdict::Pass);
        CHECK(analyze(b.net, 1, rule).verdict == Verdict::Fail);
    }
    {   // redes que só se encontram no emissário são independentes; o resultado diz quais canos cobre
        NetBuilder b = chain({{0, 44}, {50, 43}, {90, 42}});
        const int sea = b.net.nodes.back().building;
        b.pipe(b.tank(0, 30), b.node(95, 42, sea, Flow::In));
        const Report good = analyze(b.net, 1, rule), bad = analyze(b.net, 2, rule);
        CHECK(good.verdict == Verdict::Pass && good.pipes == std::vector<int>({0, 1}));
        CHECK(bad.verdict == Verdict::Fail && bad.pipes == std::vector<int>({2}));
    }
    {   // um ramo ruim e outro que não dá para verificar: não afirma que falha
        NetBuilder b;
        const auto sw = b.through(BuildingKind::Switch, 50, 43, 43);
        const int out2 = b.node(50, 43, b.net.nodes[sw.first].building, Flow::Out);
        b.pipe(b.tank(0, 44), sw.first);
        b.pipe(sw.second, b.discharge(100, 60));
        b.pipe(out2, b.through(BuildingKind::Unknown, 90, 42, 42).first);
        const Report r = analyze(b.net, 0, rule);
        CHECK(r.verdict == Verdict::Unknown && r.problems.size() == 2);
    }
    {   // prédio desconhecido que alimenta a rede não pode sumir do teste
        NetBuilder b;
        const auto sw = b.through(BuildingKind::Switch, 50, 43, 43);
        const int in2 = b.node(50, 43, b.net.nodes[sw.first].building, Flow::In);
        b.pipe(b.tank(0, 44), sw.first);
        b.pipe(sw.second, b.discharge(100, 42));
        b.pipe(b.node(0, 20, b.building(BuildingKind::Unknown)), in2);
        for (int clicked : {0, 2}) {
            const Report r = analyze(b.net, clicked, rule);
            CHECK(r.verdict == Verdict::Unknown && count(r, ProblemKind::Unverifiable) == 1);
        }
    }
    {   // tratamento que devolve esgoto sem receber por cano: também é origem, e não dá para saber
        NetBuilder b;
        const auto sw = b.through(BuildingKind::Switch, 50, 43, 43);
        const int in2 = b.node(50, 43, b.net.nodes[sw.first].building, Flow::In);
        b.pipe(b.tank(0, 44), sw.first);
        b.pipe(sw.second, b.discharge(100, 42));
        b.pipe(b.node(0, 30, b.building(BuildingKind::Treatment), Flow::Out), in2);
        const Report r = analyze(b.net, 0, rule);
        CHECK(r.verdict == Verdict::Unknown && count(r, ProblemKind::Unverifiable) == 1);
    }
    {   // prédio em obra também é "em projeto", mas só o da rede avaliada
        NetBuilder b = chain({{0, 44}, {90, 42}});
        b.pipe(b.tank(500, 44), b.discharge(600, 42));
        b.net.buildings[1].built = false;
        const Report r = analyze(b.net, 0, rule);
        CHECK(r.verdict == Verdict::Pass && r.hasPlanned);
        CHECK(!analyze(b.net, 1, rule).hasPlanned);
    }
    {   // ponto que cita cano de outro lugar: nunca "passa"
        NetBuilder b = chain({{0, 44}, {50, 43}, {90, 42}});
        b.net.nodes[b.node(500, 40)].pipes = {1};
        CHECK(analyze(b.net, 0, rule).verdict == Verdict::Unknown);
    }
    {   // cano fora de qualquer caminho não herda o resultado da rede
        NetBuilder b;
        const auto sw = b.through(BuildingKind::Switch, 50, 43, 43);
        const int in2 = b.node(50, 43, b.net.nodes[sw.first].building, Flow::In);
        b.pipe(b.tank(0, 44), sw.first);
        b.pipe(sw.second, b.discharge(100, 42));
        b.pipe(b.node(50, 60), in2);
        const Report r = analyze(b.net, 2, rule);
        CHECK(wasTested(r, 0) && wasTested(r, 1) && !wasTested(r, 2) && !wasTested(r, -1));
    }
    {   // tratamento sem saída conhecida, ou fábrica que recebe esgoto: não dá para saber
        for (BuildingKind kind : {BuildingKind::Treatment, BuildingKind::Other}) {
            NetBuilder b;
            b.pipe(b.tank(0, 44), b.node(90, 42, b.building(kind), Flow::In));
            const Report r = analyze(b.net, 0, rule);
            CHECK(r.verdict == Verdict::Unknown && count(r, ProblemKind::Unverifiable) == 1 && r.problems.size() == 1);
        }
        NetBuilder open;                                            // saída existe, mas sem cano
        open.pipe(open.tank(0, 44), open.through(BuildingKind::Treatment, 90, 42, 42).first);
        CHECK(analyze(open.net, 0, rule).verdict == Verdict::Fail);
    }
    {   // cidade grande: 500 tanques em 500 conectores em série
        NetBuilder b;
        int from = -1;
        for (int i = 0; i < 500; ++i) {
            const float x = 20.f * i, y = 600.f - i;
            const auto sw = b.through(BuildingKind::Switch, x, y, y);
            if (from >= 0) b.pipe(from, sw.first);
            b.pipe(b.tank(x, y + 5), b.node(x, y, b.net.nodes[sw.first].building, Flow::In));
            from = sw.second;
        }
        b.pipe(from, b.discharge(10100, 10));
        const auto start = std::chrono::steady_clock::now();
        const Report r = analyze(b.net, 0, rule);
        const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        std::printf("500 tanques: %.3f s\n", seconds);
        CHECK(r.verdict == Verdict::Pass && r.paths.size() == 500 && seconds < 0.5);
    }
    {   // explosão de caminhos: 2^20 combinações terminam rápido e sem "passa"
        NetBuilder b;
        int from = b.tank(0, 100);
        for (int i = 0; i < 20; ++i) {
            const float x = 10.f + 20.f * i, y = 99.f - 2.f * i;
            const auto a = b.through(BuildingKind::Switch, x, y, y);
            const int out2 = b.node(x, y, b.net.nodes[a.first].building, Flow::Out);
            const auto c = b.through(BuildingKind::Switch, x + 10, y - 1, y - 1);
            const int in2 = b.node(x + 10, y - 1, b.net.nodes[c.first].building, Flow::In);
            b.pipe(from, a.first);
            b.pipe(a.second, c.first);
            b.pipe(out2, in2);
            from = c.second;
        }
        b.pipe(from, b.discharge(500, 10));
        const Report r = analyze(b.net, 0, rule);
        CHECK(r.verdict == Verdict::Unknown && count(r, ProblemKind::Unverifiable) == 1);
        CHECK(r.paths.size() <= 10000);
    }
    return report();
}
