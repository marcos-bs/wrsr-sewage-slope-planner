#include "../src/ui/language.h"
#include "../src/ui/view.h"
#include "check.h"
#include "net_builder.h"

using namespace esgoto;

static Terrain flat(float h) { return [h](float, float) { return std::optional<float>(h); }; }

static std::string joined(const std::vector<TextLine>& lines)
{
    std::string all;
    for (const TextLine& l : lines) all += l.text + "\n";
    return all;
}
static bool has(const std::string& text, const std::string& part)
{
    if (text.find(part) != std::string::npos) return true;
    std::printf("faltou \"%s\" em:\n%s", part.c_str(), text.c_str());
    return false;
}

struct Shown { Report report; int path; std::vector<std::vector<PumpAdvice>> advice; std::vector<TextLine> lines; std::string text; };
static Shown show(const Network& net, int pipe, const Terrain& t, bool whole = false)
{
    Shown s{analyze(net, pipe, kGameRule), -1, {}, {}, {}};
    addLooseSection(s.report, net, pipe, kGameRule);
    s.path = pathToShow(s.report, pipe);
    s.advice = adviseReport(net, s.report, whole ? -1 : s.path, t);
    s.lines = reportLines(net, s.report, s.path, pipe, s.advice, whole);
    s.text = joined(s.lines);
    CHECK(!s.lines.empty() && s.lines.back().text == "Não verifica capacidade do cano nem energia das bombas");
    return s;
}

static GameBuilding site(BuildingKind kind, float terrain, std::optional<float> in, std::optional<float> out, uintptr_t address = 0)
{
    GameBuilding b;
    b.address = address;
    b.kind = kind;
    b.heights = {terrain, in, out};
    return b;
}

static void heights()
{
    const auto tank = site(BuildingKind::Tank, 21.0f, {}, 19.2f, 1);
    const auto lines = [&](const GameBuilding& b, const std::optional<GameBuilding>& ref) {
        return joined(heightLines(b, ref, ref ? compare(ref->heights, b.heights, kGameRule) : HeightCheck{}));
    };
    CHECK(lines(site(BuildingKind::Switch, 20.6f, 17.8f, 17.8f), tank) ==
          "Conector de esgoto\nTerreno: 20,6 m\nEntrada: 17,8 m    Saída: 17,8 m\nVindo de: Tanque (saída 19,2 m)\nDesce 1,4 m: PASSA\n");
    const std::string bad = lines(site(BuildingKind::Switch, 24.9f, 22.1f, 22.1f), tank);
    CHECK(has(bad, "Sobe 2,9 m: NÃO PASSA\nBaixe o terreno 1,0 m\n"));
    CHECK(has(lines(site(BuildingKind::Switch, 24, 21.16f, 21.16f), tank), "Sobe 1,9 m: PASSA"));       // nunca "2,0 passa"
    CHECK(has(lines(site(BuildingKind::Switch, 24, 21.24f, 21.24f), tank), "Sobe 2,1 m: NÃO PASSA"));   // nem "2,0 não passa"
    CHECK(has(lines(site(BuildingKind::Switch, 24, 19.2f, 19.2f), tank), "Mesma altura: PASSA"));
    // referência sem saída: a conta é da nova para a referência
    const auto sea = site(BuildingKind::Discharge, 0, 10.f, {}, 2);
    const std::string up = lines(site(BuildingKind::Switch, 8, 5.f, 5.f), sea);
    CHECK(has(up, "Indo para: Emissário (entrada 10,0 m)\nSobe 5,0 m: NÃO PASSA\nSuba o terreno 3,1 m\n"));
    const auto sw = site(BuildingKind::Switch, 8, 5.f, 5.f, 3);
    CHECK(lines(sw, sw) == lines(sw, {}));
    // sem conta possível, sem referência ou a própria referência: só as alturas
    CHECK(lines(site(BuildingKind::Discharge, 0, 5.f, {}), sea) == "Emissário de esgoto\nTerreno: 0,0 m\nEntrada: 5,0 m\n");
    CHECK(lines(tank, tank) == "Tanque de esgoto\nTerreno: 21,0 m\nSaída: 19,2 m\n" && lines(tank, {}) == lines(tank, tank));
}

static void reports()
{
    {   // passa
        const auto s = show(chain({{0, 20}, {100, 18}, {300, 15}}).net, 0, flat(22));
        CHECK(has(s.text, "Este caminho: PASSA") && has(s.text, "Rede toda: PASSA"));
        CHECK(has(s.text, "Trecho escolhido, Tanque até Conector: desce 2,0 m em 100 m (-2,0%)"));
        CHECK(s.text.find("NÃO") == std::string::npos);
    }
    {   // trecho ruim: quanto sobe, bomba e distância aos dois prédios
        const auto s = show(chain({{0, 20}, {100, 18}, {400, 26.46f}, {500, 20}}).net, 0, flat(28.9f));
        CHECK(has(s.text, "Este caminho: NÃO PASSA"));
        CHECK(has(s.text, "Conector 1 até Conector 2: sobe 8,5 m (máximo 2 m)"));
        CHECK(has(s.text, "Sugestão: bomba -15 m a "));
        CHECK(has(s.text, " m do Conector 1") || has(s.text, " m do Conector 2"));
        CHECK(has(s.text, "do Conector 1") && has(s.text, "do Conector 2"));
        CHECK(has(s.text, "Confira no mapa se há espaço para a bomba"));
        int places = 0;
        for (const TextLine& l : s.lines) places += l.where.has_value();
        CHECK(places == 2);                              // o problema e o local da bomba
    }
    {   // sem bomba possível
        const auto s = show(chain({{0, 20}, {100, 18}, {400, 60}, {500, 20}}).net, 0, flat(22));
        CHECK(has(s.text, "Nenhuma bomba resolve: ") && has(s.text, "faltam "));
    }
    {   // em projeto
        auto net = chain({{0, 20}, {100, 18}, {300, 15}}).net;
        net.pipes[1].built = false;
        CHECK(has(show(net, 0, flat(22)).text, "Há partes em projeto: o teste vale para quando estiverem prontas"));
    }
    {   // ponta sem saída
        NetBuilder b;
        const int t = b.tank(0, 20);
        const auto [in, out] = b.through(BuildingKind::Switch, 100, 18, 18);
        b.pipe(t, in);
        (void)out;
        const auto s = show(b.net, 0, flat(22));
        CHECK(has(s.text, "Sem saída: o esgoto para no Conector"));
    }
    {   // cano fora de qualquer caminho: não herda o "PASSA"
        NetBuilder b = chain({{0, 20}, {100, 18}, {300, 15}});
        const int sw = b.net.buildings[1].id;
        const int other = b.node(100, 18, sw, Flow::In, 5);
        b.net.nodes[other].connection = 3;
        const int loose = b.node(100, 25, -1, Flow::Unknown, 80);
        const int pipe = b.pipe(loose, other);
        const auto s = show(b.net, pipe, flat(22));
        CHECK(has(s.text, "Este cano não foi testado: nenhum tanque manda esgoto por ele"));
        CHECK(s.text.find("PASSA") == std::string::npos);
    }
    {   // do conector ao emissário, ainda sem tanque: mostra o trecho, sem dizer "PASSA"
        NetBuilder b;
        const auto [in, out] = b.through(BuildingKind::Switch, 0, 10, 10);
        (void)in;
        const int pipe = b.pipe(out, b.discharge(100, 20));
        const auto s = show(b.net, pipe, flat(22));
        CHECK(has(s.text, "Este cano não foi testado: nenhum tanque manda esgoto por ele"));
        CHECK(has(s.text, "Trecho escolhido, Conector até Emissário: sobe 10,0 m em 100 m (10,0%), máximo 2 m"));
        CHECK(s.text.find("PASSA") == std::string::npos && s.text.find("bomba -") == std::string::npos);
        CHECK(!makeGraph(b.net, s.report, s.path, pipe, flat(22), {0, 0, 600, 200}, {}).pipe.empty());
        CHECK(show(b.net, pipe, flat(22), true).text.find("PASSA") == std::string::npos);
    }
    {   // a origem não pôde ser verificada
        auto net = chain({{0, 20}, {100, 18}, {300, 15}}).net;
        net.nodes[0].flow = Flow::Unknown;
        const auto s = show(net, 1, flat(22));
        CHECK(has(s.text, "Este cano não foi verificado: não deu para seguir o esgoto até ele"));
        CHECK(s.text.find("PASSA") == std::string::npos);
    }
    {   // três tanques pelo mesmo trecho ruim: uma sugestão só
        NetBuilder b;
        const int sw = b.building(BuildingKind::Switch), out = b.node(100, 18, sw, Flow::Out);
        b.net.nodes[out].connection = 9;
        for (int i = 0; i < 3; ++i) {
            const int in = b.node(100, 18, sw, Flow::In, static_cast<float>(i));
            b.net.nodes[in].connection = i;
            b.pipe(b.node(0, 20, b.building(BuildingKind::Tank), Flow::Out, static_cast<float>(i)), in);
        }
        const auto [in2, out2] = b.through(BuildingKind::Switch, 400, 26, 26);
        b.pipe(out, in2);
        b.pipe(out2, b.discharge(700, 34));
        const auto s = show(b.net, 0, flat(36.3f), true);
        size_t count = 0;
        for (const TextLine& l : s.lines) count += l.text.rfind("Sugestão", 0) == 0 || l.text.rfind("Nenhuma bomba", 0) == 0;
        CHECK(count == 2);
    }
    {   // dois ramos ruins: o caminho mostra o seu e avisa do outro; "Testar rede" lista os dois
        NetBuilder b;
        const int sea1 = b.discharge(300, 30), sea2 = b.discharge(300, 40);
        b.pipe(b.tank(0, 20), sea1);
        const int sw = b.building(BuildingKind::Switch);
        const int in = b.node(150, 19, sw, Flow::In), out = b.node(150, 19, sw, Flow::Out), out2 = b.node(150, 19, sw, Flow::Out, 3);
        b.net.nodes[in].connection = 0;
        b.net.nodes[out2].connection = 2;
        b.net.pipes.clear();
        for (Node& n : b.net.nodes) n.pipes.clear();
        b.pipe(2, in);
        b.pipe(out, sea1);
        b.pipe(out2, sea2);
        const auto one = show(b.net, 1, flat(22)), all = show(b.net, 1, flat(22), true);
        CHECK(has(one.text, "sobe 11,0 m") && one.text.find("sobe 21,0 m") == std::string::npos);
        CHECK(has(one.text, "Há mais 1 problema na rede: use Testar rede"));
        CHECK(has(all.text, "sobe 11,0 m") && has(all.text, "sobe 21,0 m") && has(all.text, "Rede toda: NÃO PASSA, 2 problemas"));
    }
}

static void graphs()
{
    const Rect area{100, 50, 600, 200};
    const auto inside = [&](float x, float y) { return x >= area.x - .01f && x <= area.x + area.w + .01f && y >= area.y - .01f && y <= area.y + area.h + .01f; };
    const auto check = [&](const Network& net, int selected) {
        const Report r = analyze(net, 0, kGameRule);
        const Graph g = makeGraph(net, r, pathToShow(r, 0), selected, flat(30), area, {});
        CHECK(!g.pipe.empty() && !g.terrain.empty() && g.pipe.size() < 400);
        for (const auto* lines : {&g.pipe, &g.terrain})
            for (const GraphLine& l : *lines) CHECK(inside(l.x0, l.y0) && inside(l.x1, l.y1));
        for (const GraphPoint& p : g.joints) CHECK(inside(p.x, p.y));
        for (const GraphLabel& l : g.labels) CHECK(inside(l.x, l.y));
        return g;
    };
    const Graph g = check(chain({{0, 20}, {100, 18}, {400, 26}, {500, 20}}).net, 1);
    int bad = 0, selected = 0;
    float badPixels = 0, badFirst = 1e9f, badLast = 0;
    for (const GraphLine& l : g.pipe) {
        bad += l.bad;
        selected += l.selected;
        if (l.bad) { badPixels += l.x1 - l.x0; badFirst = std::fmin(badFirst, l.x0); badLast = std::fmax(badLast, l.x1); }
        CHECK(l.bad == l.selected);
    }
    CHECK(bad > 5 && badPixels < (badLast - badFirst) * .8f);        // tracejado
    CHECK(bad < static_cast<int>(g.pipe.size()));
    CHECK(g.joints.size() == 6);
    std::string labels;
    for (const GraphLabel& l : g.labels) labels += l.text + "|";
    CHECK(has(labels, "Tanque 20,0") && has(labels, "Conector 1 18,0") && has(labels, "Conector 2 26,0") && has(labels, "Emissário 20,0") && has(labels, "2,7%"));
    CHECK(g.pipe.front().y0 < g.pipe[2].y0);                         // mais alto fica mais em cima
    for (size_t i = 0; i < g.labels.size(); ++i)                     // rótulos não se cobrem
        for (size_t j = i + 1; j < g.labels.size(); ++j) {
            const GraphLabel &a = g.labels[i], &b = g.labels[j];
            CHECK(std::fabs(a.y - b.y) > 15 || a.x + 7 * a.text.size() <= b.x + 14 || b.x + 7 * b.text.size() <= a.x + 14);
        }
    // Sem espaço para todos os nomes, os das pontas do trecho ruim vêm primeiro.
    const Graph tight = check(chain({{0, 20}, {10, 20}, {20, 20}, {30, 20}, {40, 20}, {50, 25}, {60, 20}, {2000, 10}}).net, 0);
    labels.clear();
    for (const GraphLabel& l : tight.labels) labels += l.text + "|";
    CHECK(has(labels, "Conector 4 20,0") && has(labels, "Conector 5 25,0"));
    check(chain({{0, 30}, {100, 30}, {300, 30}}).net, -1);           // tudo na mesma altura do terreno
    check(chain({{0, 20}, {0, 18}}).net, 0);                         // sem comprimento
    std::vector<ChainPoint> many;
    for (int i = 0; i < 300; ++i) many.push_back({i * 10.f, 20});
    const auto net = chain(many).net;
    const Report r = analyze(net, 0, kGameRule);
    CHECK(makeGraph(net, r, pathToShow(r, 0), 0, flat(30), area, {}).pipe.size() < 1000);
    const Graph none = makeGraph(net, r, pathToShow(r, 0), 0, [](float, float) { return std::optional<float>(); }, area, {});
    CHECK(none.terrain.empty() && !none.pipe.empty());
    CHECK(makeGraph(net, r, -1, 0, flat(30), area, {}).pipe.empty());
}

static void english()
{
    CHECK(chooseLanguage("pt", false) == Language::Portuguese && chooseLanguage("en", true) == Language::English);
    CHECK(chooseLanguage("auto", true) == Language::Portuguese && chooseLanguage("auto", false) == Language::English);
    CHECK(chooseLanguage("EN", true) == Language::English && chooseLanguage("", false) == Language::English);
    setLanguage(Language::English);
    const char* disclaimer = "Does not check pipe capacity or pump power";
    std::string all;                                     // todo texto visto, para procurar português esquecido
    const auto run = [&](const Network& net, int pipe, const Terrain& t, bool whole = false) {
        Report r = analyze(net, pipe, kGameRule);
        addLooseSection(r, net, pipe, kGameRule);
        const int path = pathToShow(r, pipe);
        const auto lines = reportLines(net, r, path, pipe, adviseReport(net, r, whole ? -1 : path, t), whole);
        CHECK(lines.back().text == disclaimer);
        for (const GraphLabel& l : makeGraph(net, r, path, pipe, t, {0, 0, 700, 250}, {}).labels) all += l.text + "\n";
        const std::string text = joined(lines);
        all += text;
        return text;
    };
    std::string text = run(chain({{0, 20}, {100, 18}, {300, 15}}).net, 0, flat(22));
    CHECK(has(text, "This path: PASS\nWhole network: PASS\n") && has(text, "Selected section, Tank to Switch: drops 2.0 m over 100 m (-2.0%)"));
    auto net = chain({{0, 20}, {100, 18}, {400, 26.46f}, {500, 20}}).net;
    net.pipes[0].built = false;
    text = run(net, 0, flat(28.9f));
    CHECK(has(text, "This path: FAIL") && has(text, "Whole network: FAIL, 1 problem\n"));
    CHECK(has(text, "Switch 1 to Switch 2: rises 8.5 m (maximum 2 m)"));
    CHECK(has(text, "Suggestion: -15 m pump, ") && has(text, " m from Switch 1") && has(text, " m from Switch 2") && has(text, ", ground at 28.9 m"));
    CHECK(has(text, "Check on the map that there is room for the pump") && has(text, "Some parts are planned: the test applies once they are built"));
    run(chain({{0, 20}, {100, 18}, {400, 60}, {500, 20}}).net, 0, flat(22), true);
    run(chain({{0, 20}, {5, 40}, {10, 20}}).net, 0, [](float, float) { return std::optional<float>(); });
    run(chain({{0, 20}, {100, 18}, {400, 26.46f}, {500, 20}}).net, 1, [](float, float) { return std::optional<float>(); });
    NetBuilder b;
    const auto [in, out] = b.through(BuildingKind::Switch, 0, 10, 10);
    const int tank = b.pipe(b.tank(-50, 10), in), loose = b.pipe(out, b.node(50, 10));
    (void)tank;
    CHECK(has(run(b.net, loose, flat(12)), "No outlet: the sewage stops at loose joint"));
    NetBuilder s;
    const auto through = s.through(BuildingKind::Switch, 0, 10, 10);
    CHECK(has(run(s.net, s.pipe(through.second, s.discharge(100, 20)), flat(12)), "Not tested: no tank sends sewage through this pipe"));
    auto unknown = chain({{0, 20}, {100, 18}}).net;
    unknown.nodes[0].flow = Flow::Unknown;
    CHECK(has(run(unknown, 0, flat(12)), "Not verified: the sewage could not be traced to this pipe"));

    const auto heightsOf = [&](const GameBuilding& shown, const GameBuilding& ref) {
        const std::string t = joined(heightLines(shown, ref, compare(ref.heights, shown.heights, kGameRule)));
        all += t;
        return t;
    };
    const auto tankSite = site(BuildingKind::Tank, 21, {}, 19.2f, 1);
    CHECK(heightsOf(site(BuildingKind::Switch, 24.9f, 22.1f, 22.1f), tankSite) ==
          "Sewage: Switch\nGround: 24.9 m\nInlet: 22.1 m    Outlet: 22.1 m\nFrom: Tank (outlet 19.2 m)\nRises 2.9 m: FAIL\nLower the ground by 1.0 m\n");
    CHECK(has(heightsOf(site(BuildingKind::Switch, 8, 5.f, 5.f), site(BuildingKind::Discharge, 0, 10.f, {}, 2)), "To: Discharge (inlet 10.0 m)\nRises 5.0 m: FAIL\nRaise the ground by 3.1 m"));
    CHECK(has(heightsOf(site(BuildingKind::Switch, 20, 19.2f, 19.2f), tankSite), "Same height: PASS"));
    for (const char c : all) CHECK(static_cast<unsigned char>(c) < 0x80);
    for (const char* word : {"bomba", "cano", "caminho", "altura", "terreno", "trecho", " para ", "Nenhum"})
        if (all.find(word) != std::string::npos) { std::printf("portugues no ingles: %s\n", word); CHECK(false); }
    setLanguage(Language::Portuguese);
}

int main()
{
    english();
    heights();
    reports();
    graphs();
    const auto w = wrap("Sugestão: bomba ação", 9);
    CHECK((w == std::vector<std::string>{"Sugestão:", "bomba", "ação"}));
    CHECK(wrap("abcdefghij kl", 4).size() >= 1 && wrap("", 4).size() == 1);
    return ::report();
}
