#include "../src/core/pump.h"
#include "check.h"
#include "net_builder.h"

#include <cmath>
#include <utility>

using namespace esgoto;

static const SlopeRule rule = kGameRule;

// Terreno linear entre os pontos do exemplo do projeto.
static std::optional<float> exampleTerrain(float x, float)
{
    const float d[4] = {0, 80, 140, 260}, h[4] = {47.0f, 46.2f, 47.4f, 45.5f};
    for (int i = 0; i < 3; ++i)
        if (x <= d[i + 1]) return h[i] + (h[i + 1] - h[i]) * (x - d[i]) / (d[i + 1] - d[i]);
    return h[3];
}

static Terrain flat(float h)
{
    return [h](float, float) { return std::optional<float>(h); };
}

static std::vector<PumpAdvice> advise(const Network& net, const Terrain& t, bool* passes = nullptr)
{
    const Report r = analyze(net, 0, rule);
    CHECK(r.paths.size() == 1);
    const auto a = advisePumps(net, r.paths[0], rule, t);
    if (passes) *passes = passesWithPumps(net, r.paths[0], a, rule);
    return a;
}

static Network arriving(float height)   // cano chega a essa altura no Conector 1
{
    return chain({{0, 44.2f}, {80, height}, {140, 44.8f}, {260, 42}}).net;
}

int main()
{
    bool passes = false;
    {   // exemplo do projeto: junto ao Conector 2, não no Conector 1
        const auto a = advise(arriving(42), exampleTerrain, &passes);
        CHECK(a.size() == 1 && a[0].found && a[0].badPipe == 1 && a[0].pipe == 1 && !a[0].bypass);
        CHECK(a[0].model == PumpModel::M5);
        CHECK(a[0].where.x >= 135.f && a[0].where.x < 140.f && !a[0].usesTolerance);
        CHECK_NEAR(a[0].outletHeight, a[0].where.y - 2.12f, 1e-4f);
        CHECK_NEAR(a[0].inletHeight, a[0].where.y - 6.12f, 1e-4f);
        CHECK(passes);
    }
    {
        const auto a = advise(arriving(38), exampleTerrain, &passes);
        CHECK(a[0].found && a[0].model == PumpModel::M10 && passes);
        CHECK_NEAR(a[0].inletHeight, a[0].where.y - 9.93f, 1e-4f);
    }
    {
        const auto a = advise(arriving(32), exampleTerrain, &passes);
        CHECK(a[0].found && a[0].model == PumpModel::M15 && passes);
        CHECK_NEAR(a[0].inletHeight, a[0].where.y - 15.872f, 1e-4f);
    }
    {   // só serve contando com os 2 m de folga do jogo: avisa
        const auto a = advise(arriving(30), exampleTerrain, &passes);
        CHECK(a[0].found && a[0].usesTolerance && a[0].model == PumpModel::M15 && passes);
        const auto low = advise(arriving(42), flat(46), &passes);
        CHECK(low[0].found && low[0].usesTolerance && low[0].model == PumpModel::M5 && passes);
    }
    {   // fundo demais para qualquer bomba
        const auto a = advise(chain({{0, 28}, {60, 44.8f}}).net, flat(46.6f), &passes);
        CHECK(a.size() == 1 && !a[0].found && !passes);
        CHECK_NEAR(a[0].missing, 0.728f, 0.01f);    // 46,6 - 15,872 - 28 - 2
        CHECK(!a[0].reason.empty());

        const auto early = advise(arriving(28), exampleTerrain, &passes);   // dá para resolver antes do conector
        CHECK(early[0].found && early[0].bypass && early[0].pipe == 0 && passes);
    }
    {   // terreno baixo demais: a saída nunca alcança o fim do trecho
        const auto a = advise(arriving(42), flat(44), &passes);
        CHECK(!a[0].found && !passes);
        CHECK_NEAR(a[0].missing, 0.92f, 0.01f);     // 44,8 - (44 - 2,12) - 2
    }
    {   // sem altura do terreno não há recomendação
        const auto none = advise(arriving(42), [](float, float) { return std::optional<float>(); }, &passes);
        CHECK(none.size() == 1 && !none[0].found && none[0].reason == "Altura do terreno indisponível" && !passes);
        const auto nan = advise(arriving(42), flat(NAN));
        const auto partial = advise(chain({{0, 44}, {100, 90}}).net, [](float x, float) {
            return x <= 20 ? std::optional<float>(46.f) : std::nullopt;
        });
        CHECK(!partial[0].found && partial[0].missing == 0);
        CHECK(partial[0].reason == "Terreno conhecido só em parte do trecho");
        CHECK(!nan[0].found && nan[0].reason == "Altura do terreno indisponível");
    }
    {   // dois trechos ruins separados
        const Network net = chain({{0, 44.2f}, {80, 47.2f}, {140, 43}, {200, 46}, {260, 42}}).net;
        const auto a = advise(net, flat(52), &passes);
        CHECK(a.size() == 2 && a[0].found && a[1].found && passes);
        CHECK(a[0].badPipe == 0 && a[1].badPipe == 2);

        const Report r = analyze(net, 0, rule);
        CHECK(!passesWithPumps(net, r.paths[0], {a[0]}, rule));   // uma só não basta
    }
    {   // caminho bom
        const auto a = advise(chain({{0, 44}, {90, 42}}).net, flat(48), &passes);
        CHECK(a.empty() && passes);
    }
    {   // só um ponto alto antes do conector: exige cano novo, e isso é dito
        const Terrain hill = [](float x, float) { return std::optional<float>(x < 70 ? 50.f : 44.f); };
        const auto a = advise(arriving(42), hill, &passes);
        CHECK(a[0].found && a[0].bypass && a[0].pipe == 0 && a[0].badPipe == 1 && a[0].where.x < 70 && passes);
    }
    {   // não contorna um conector que recebe outro tanque: esse continuaria sem escoar
        NetBuilder b;
        const auto sw = b.through(BuildingKind::Switch, 80, 42, 42);
        const int in2 = b.node(80, 42, b.net.nodes[sw.first].building, Flow::In);
        b.pipe(b.tank(0, 44.2f), sw.first);
        b.pipe(b.tank(0, 44.2f), in2);
        b.pipe(sw.second, b.discharge(140, 44.8f));
        const Terrain hill = [](float x, float) { return std::optional<float>(x < 70 ? 50.f : 44.f); };
        const Report r = analyze(b.net, 0, rule);
        CHECK(r.paths.size() == 2);
        for (const Path& p : r.paths) CHECK(!advisePumps(b.net, p, rule, hill)[0].found);
    }
    {   // a bomba resolve a subida, mas o caminho continua sem saída
        NetBuilder b;
        b.pipe(b.tank(0, 42), b.through(BuildingKind::Switch, 80, 45, 45).first);
        const auto a = advise(b.net, flat(48), &passes);
        CHECK(a.size() == 1 && a[0].found && !passes);
    }
    {   // não atravessa o tratamento nem uma bomba existente
        for (BuildingKind kind : {BuildingKind::Treatment, BuildingKind::Pump}) {
            NetBuilder b;
            const auto mid = b.through(kind, 80, 42, 42);
            b.pipe(b.tank(0, 44.2f), mid.first);
            b.pipe(mid.second, b.discharge(140, 44.8f));
            const Terrain hill = [](float x, float) { return std::optional<float>(x < 70 ? 50.f : 44.f); };
            CHECK(!advise(b.net, hill)[0].found);
        }
    }
    {   // trecho com emenda solta: a bomba vale para o trecho inteiro
        NetBuilder b;
        const int mid = b.node(60, 43.4f);
        b.pipe(b.tank(0, 42), mid);
        b.pipe(mid, b.discharge(120, 45));
        const auto a = advise(b.net, flat(48), &passes);
        CHECK(a.size() == 1 && a[0].found && a[0].model == PumpModel::M5 && passes);
        CHECK(a[0].inletHeight < 42 && a[0].outletHeight > 45);

        const Terrain secondHalf = [](float x, float) { return std::optional<float>(x > 60 ? 48.f : 40.f); };
        const auto late = advise(b.net, secondHalf, &passes);
        CHECK(late[0].found && late[0].pipe == 1 && late[0].where.x > 60 && passes);
        CHECK_NEAR(late[0].dist, late[0].where.x - 60, 1e-2f);
    }
    {   // cano gravado ao contrário e curto
        NetBuilder b;
        const int from = b.tank(0, 43);
        b.pipe(b.discharge(1.5f, 46), from);
        const auto a = advise(b.net, flat(52), &passes);
        CHECK(a[0].found && a[0].where.x > 0 && a[0].where.x < 1.5f && passes);
    }
    {   // distância mínima dos conectores
        const Network net = arriving(42);
        const Report r = analyze(net, 0, rule);
        PumpOptions far;
        far.clearance = 6;
        const auto a = advisePumps(net, r.paths[0], rule, exampleTerrain, far);
        CHECK(a[0].found && a[0].where.x >= 133 && a[0].where.x <= 134.01f);
    }
    {   // trecho curto demais para a distância mínima
        NetBuilder b;
        b.pipe(b.tank(0, 43), b.discharge(5, 46));
        const Report r = analyze(b.net, 0, rule);
        PumpOptions far;
        far.clearance = 6;
        const auto a = advisePumps(b.net, r.paths[0], rule, flat(48), far);
        CHECK(!a[0].found && a[0].missing == 0 && a[0].reason == "Trecho curto demais para uma bomba");
    }
    return report();
}
