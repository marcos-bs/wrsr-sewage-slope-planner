// Plugin do Tesmio: liga o leitor do jogo, o cálculo e os textos à tela.
// Escreve no jogo só o botão esquerdo e o Esc, enquanto forem do mod, e a câmera em "Ir até o problema".
// Técnica de desenho e clique em docs/pesquisa/janela-no-jogo.md.
#define NOMINMAX
#include <windows.h>

#include "../game/layout.h"
#include "../ui/language.h"
#include "../ui/view.h"
#include "../../third_party/tesmio/tesmio_api.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

using namespace esgoto;
using namespace esgoto::layout;

namespace {

constexpr size_t kMiddlepoint = 0xA34D90;   // C3D_MIDDLEPOINT
constexpr size_t kFont = 0x9DF330;          // ponteiro para C3D_FONT
constexpr size_t kPanel = 0xA08070;         // C3D_PANEL2D
constexpr size_t kUiEnd = 0x34B1F1;         // retorno do PrintAllTexts que fecha a interface da partida
constexpr size_t kUiScale = 0x9DC08C;       // float
constexpr size_t kCamera = 0xA33D50;        // C3D_CAMERA
constexpr size_t kOrbitOn = 0xFCD, kOrbitTarget = 0xFD0;   // no objeto da partida
constexpr const char* kDll = "C3DDLL64.dll";
constexpr const char* kName = "SewageSlopePlanner";          // DLL, seção do .ini e nome no registro
constexpr const char* kIni = "SewageSlopePlanner.ini";
constexpr float kPickDistance = 6;          // metros entre o clique e o cano
constexpr int kRowsPerPage = 9;
constexpr ULONGLONG kCheckEvery = 1000;     // ms entre conferências da rede com a janela aberta

struct Color { float r, g, b, a; };

const TsmHost* H = nullptr;

using BeginDrawFn = void (*)(void*, const char*, bool);
using EndDrawFn = void (*)(void*);
using DrawFn = void (*)(void*, float, float, float, float, float, bool);
using SetPosFn = void (*)(void*, const Vec3*);
using SetDimFn = void (*)(void*, float, float);
using SetFloatFn = void (*)(void*, float);
using SetColorFn = void (*)(void*, const Color*);
using PrintAllFn = void (*)(void*, char*);
using PrintFn = void (*)(void*, void*, float, float, unsigned long, const wchar_t*, ...);
using GetVecFn = Vec3* (*)(void*, Vec3*);
using SetVecFn = void (*)(void*, const Vec3*);
using RefreshFn = void (*)(void*, HWND, void*);
using GetShaderFn = void* (*)(void*);
using TextureFn = void* (*)(void*, const char*);
using HeightFn = float (*)(void*, Vec3*);
using FontSizeFn = float (*)(void*);

BeginDrawFn eBegin; EndDrawFn eEnd; DrawFn eDraw; SetPosFn eSetPos; SetDimFn eSetDim; SetFloatFn eSetRot;
SetColorFn eSetColor; PrintFn ePrint; GetVecFn eMousePos, eCamPos, eCamFront; SetVecFn eSetCam;
GetShaderFn eGetShader; TextureFn eTexture; HeightFn eHeight; FontSizeFn eFontSize;
PrintAllFn oPrintAll; RefreshFn oRefresh;

// ---- leitura protegida ----

bool copyGuarded(const void* from, void* to, size_t size)
{
    __try {
        std::memcpy(to, from, size);
        return true;
    } __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH) {
        return false;
    }
}

struct GameMemory : Memory {
    bool read(uintptr_t a, void* out, size_t size) const override { return copyGuarded(reinterpret_cast<const void*>(a), out, size); }
} g_memory;

uintptr_t base() { return reinterpret_cast<uintptr_t>(H->exeBase); }
uintptr_t pointerAt(uintptr_t a)
{
    uintptr_t p = 0;
    return a > 0x10000 && g_memory.read(a, &p, sizeof p) ? p : 0;
}

std::optional<float> ground(float x, float z)
{
    const uintptr_t terrain = pointerAt(pointerAt(base() + kWorld) + kTerrain);
    if (!terrain || !std::isfinite(x) || !std::isfinite(z)) return std::nullopt;
    Vec3 p{x, 0, z};
    const float y = eHeight(reinterpret_cast<void*>(terrain), &p);
    return std::isfinite(y) ? std::optional<float>(y) : std::nullopt;
}

// ---- estado ----

struct Row { std::string text; Tone tone; int line; };

struct Profile {
    bool open = false;
    std::string error;                      // preenchido quando a rede não pôde ser lida
    GameNetwork game;
    Report report;
    int pipe = -1;
    std::vector<int> paths;                 // caminhos que passam pelo cano
    size_t shown = 0;                       // índice em paths
    bool whole = false;                     // resultado de "Testar rede"
    std::vector<TextLine> lines;
    std::vector<Row> rows;
    int page = 0, chosen = -1;              // linha para "Ir até o problema"
    Graph graph;
};

enum class Action { None, Close, CloseReference, Test, Go, NextPath, NextPage, Row };
struct Button { Rect r; Action action; int value; std::string text; };

UiState g_state;
Profile g_profile;
std::vector<TextLine> g_referenceLines;
Rect g_profileRect, g_referenceRect;        // só x e y são do jogador; o tamanho vem da letra
std::vector<Button> g_buttons;              // do último quadro desenhado
FontSize g_font;
float g_screenW = 1920, g_screenH = 1080, g_textSize = 0;
int g_key = 'E';
int g_undrawn = 1000;                       // atualizações desde o último desenho
bool g_failed = false, g_captured = false, g_held = false, g_onMap = false;
Rect* g_dragging = nullptr;
Vec3 g_mouse;
std::vector<GameWindow> g_windows;          // do jogo, na atualização anterior
uintptr_t g_network = 0;
ULONGLONG g_checked = 0;

struct PendingClick { int frames = 0; bool released = false; uintptr_t window = 0; Vec3 ground; } g_click;

float lineHeight() { return g_font.lineHeight; }
float titleHeight() { return lineHeight() * 1.5f; }
float pad() { return lineHeight() * .6f; }

uintptr_t frontWindow()
{
    return hasWindow(g_memory, base()) ? pointerAt(pointerAt(pointerAt(base() + kGame + kWindows)) + kWindowObject) : 0;
}

// ---- análise ----

Rect graphArea(const Rect& r) { return {r.x + pad(), r.y + titleHeight() + pad(), r.w - 2 * pad(), 13 * lineHeight()}; }

void layoutProfile()
{
    g_profileRect.w = 92 * g_font.charWidth + 2 * pad();
    g_profileRect.h = titleHeight() + (13 + kRowsPerPage + 2) * lineHeight() + 4 * pad();
    g_profileRect = fitOnScreen(g_profileRect, g_screenW, g_screenH);
}

void rebuildProfile()
{
    Profile& p = g_profile;
    const int path = p.paths.empty() ? -1 : p.paths[p.shown];
    if (p.error.empty()) {
        const auto advice = adviseReport(p.game.net, p.report, p.whole ? -1 : path, ground);
        p.lines = reportLines(p.game.net, p.report, path, p.pipe, advice, p.whole);
        layoutProfile();
        Rect area = graphArea(g_profileRect);
        area.x = area.y = 0;                // relativo ao quadro, que pode ser arrastado
        p.graph = makeGraph(p.game.net, p.report, path, p.pipe, ground, area, g_font);
    } else {
        p.lines = {{language() == Language::English ? "Could not verify: the game data could not be read (details in tesmioloader.log)"
                                                     : "Não foi possível verificar: " + p.error, Tone::Note, {}}};
        p.graph = {};
    }
    p.rows.clear();
    p.page = 0;
    p.chosen = -1;
    for (int i = 0; i < static_cast<int>(p.lines.size()); ++i) {
        const TextLine& line = p.lines[static_cast<size_t>(i)];
        if (p.chosen < 0 && line.where) p.chosen = i;
        for (const std::string& part : wrap(line.text, 88)) p.rows.push_back({part, line.tone, i});
    }
}

void analyzePipe(uintptr_t address)
{
    Profile& p = g_profile;
    const auto found = std::find(p.game.pipeAddress.begin(), p.game.pipeAddress.end(), address);
    p.pipe = static_cast<int>(found - p.game.pipeAddress.begin());
    p.report = analyze(p.game.net, p.pipe, kGameRule);
    addLooseSection(p.report, p.game.net, p.pipe, kGameRule);
    p.paths.clear();
    p.shown = 0;
    const int first = pathToShow(p.report, p.pipe);
    for (int i = 0; i < static_cast<int>(p.report.paths.size()); ++i)
        for (const Step& s : p.report.paths[static_cast<size_t>(i)].steps)
            if (s.pipe == p.pipe) {
                if (i == first) p.shown = p.paths.size();
                p.paths.push_back(i);
                break;
            }
}

bool loadNetwork()
{
    Profile& p = g_profile;
    p.error.clear();
    std::optional<GameNetwork> game = readNetwork(g_memory, base(), p.error);
    if (!game && p.error.empty()) p.error = "rede ilegível";
    p.game = game ? std::move(*game) : GameNetwork{};
    return game.has_value();
}

void openAt(const Vec3& point)
{
    Profile fresh;
    std::swap(g_profile, fresh);
    if (loadNetwork()) {
        const int pipe = pipeNear(g_profile.game.net, point, kPickDistance);
        if (pipe < 0) { std::swap(g_profile, fresh); return; }       // clique no vazio não fecha a janela
        g_state.selectedPipe = g_profile.game.pipeAddress[static_cast<size_t>(pipe)];
        analyzePipe(g_state.selectedPipe);
    } else {
        g_state.selectedPipe = 0;
        H->log("SewageSlopePlanner  rede ilegivel: %s", g_profile.error.c_str());
    }
    g_profile.open = true;
    rebuildProfile();
}

void testNetwork()
{
    if (loadNetwork()) {
        const auto& all = g_profile.game.pipeAddress;
        if (std::find(all.begin(), all.end(), g_state.selectedPipe) == all.end()) { g_profile = {}; g_state.selectedPipe = 0; return; }
        analyzePipe(g_state.selectedPipe);
        g_profile.whole = true;
    }
    rebuildProfile();
}

// O jogador pode construir, ligar ou demolir com a janela aberta: o resultado mostrado tem de ser o de agora.
void refreshIfChanged()
{
    Profile& p = g_profile;
    const ULONGLONG now = GetTickCount64();
    if (!p.open || !g_state.selectedPipe || now - g_checked < kCheckEvery) return;
    g_checked = now;
    std::string error;
    std::optional<GameNetwork> game = readNetwork(g_memory, base(), error);
    if (game ? p.error.empty() && sameNetwork(*game, p.game) : error == p.error) return;
    const int page = p.page;
    const size_t shown = p.shown, paths = p.paths.size();
    p.error = error;
    if (game) {
        const bool present = std::find(game->pipeAddress.begin(), game->pipeAddress.end(), g_state.selectedPipe) != game->pipeAddress.end();
        if (!present) { p = {}; g_state.selectedPipe = 0; return; }
        p.game = std::move(*game);
        analyzePipe(g_state.selectedPipe);
        if (p.paths.size() == paths) p.shown = shown;
    }
    rebuildProfile();
    if (page * kRowsPerPage < static_cast<int>(p.rows.size())) p.page = page;
}

void goTo(const Vec3& where)
{
    void* camera = H->exeBase + kCamera;
    Vec3 p, f;
    eCamPos(camera, &p);
    eCamFront(camera, &f);
    const float size = std::sqrt(f.x * f.x + f.y * f.y + f.z * f.z);
    if (!isFinite(p) || !isFinite(where) || !(size > .01f)) return;
    // Desloca a câmera na horizontal até o ponto ficar no centro da tela.
    const float down = -f.y / size;
    const float distance = down > .05f ? std::clamp((p.y - where.y) / down, 0.f, 1500.f) : 100.f;
    const Vec3 to{where.x - f.x / size * distance, p.y, where.z - f.z / size * distance};
    eSetCam(camera, &to);
    unsigned char* game = H->exeBase + kGame;
    if (game[kOrbitOn]) {
        float* target = reinterpret_cast<float*>(game + kOrbitTarget);
        target[0] += to.x - p.x;
        target[2] += to.z - p.z;
    }
}

void doAction(const Button& b)
{
    Profile& p = g_profile;
    switch (b.action) {
    case Action::None: break;
    case Action::Close: p = {}; g_state.selectedPipe = 0; break;
    case Action::CloseReference: g_state.reference.reset(); break;
    case Action::Test: testNetwork(); break;
    case Action::Go:
        if (p.chosen >= 0 && p.lines[static_cast<size_t>(p.chosen)].where) goTo(*p.lines[static_cast<size_t>(p.chosen)].where);
        break;
    case Action::NextPath:
        p.shown = (p.shown + 1) % std::max<size_t>(p.paths.size(), 1);
        p.whole = false;
        rebuildProfile();
        break;
    case Action::NextPage: p.page = b.value; break;
    case Action::Row: p.chosen = b.value; break;
    }
}

// ---- desenho ----

void bind(const char* name)
{
    void* mp = H->exeBase + kMiddlepoint;
    void* tex = eTexture(mp, name);         // pelo nome a cada desenho: o jogo descarta as texturas ao carregar
    if (!tex) return;
    void** vt = *static_cast<void***>(tex);
    reinterpret_cast<void (*)(void*, unsigned, void*)>(vt[0x70 / 8])(tex, 0, eGetShader(mp));
}

void* panel() { return H->exeBase + kPanel; }

void beginDraw(const char* texture) { eBegin(panel(), nullptr, false); bind(texture); }

void box(float cx, float cy, float w, float h, Color c, float rot = 0)
{
    const Vec3 p{cx, cy, 0};
    eSetColor(panel(), &c);
    eSetDim(panel(), w, h);
    eSetPos(panel(), &p);
    eSetRot(panel(), rot);
    eDraw(panel(), 0, 0, 1, 1, 0, true);
}
void box(const Rect& r, Color c) { box(r.x + r.w / 2, r.y + r.h / 2, r.w, r.h, c); }

void endDraw()
{
    const Color white{1, 1, 1, 1};
    const Vec3 zero;
    eSetColor(panel(), &white);
    eSetRot(panel(), 0);
    eSetPos(panel(), &zero);
    eEnd(panel());
}

void line(float x0, float y0, float x1, float y1, float t, Color c)
{
    const float dx = x1 - x0, dy = y1 - y0, length = std::sqrt(dx * dx + dy * dy);
    if (length > .01f) box((x0 + x1) / 2, (y0 + y1) / 2, length + .5f, t, c, std::atan2(dy, dx));
}

constexpr Color kBack{.14f, .15f, .17f, .96f}, kBar{.19f, .22f, .24f, 1}, kButton{.27f, .31f, .34f, 1};
constexpr Color kGoodLine{.45f, .78f, .53f, 1}, kBadLine{1, .48f, .41f, 1}, kGroundLine{.62f, .52f, .38f, 1}, kJoint{.91f, .9f, .87f, 1};
constexpr unsigned long kText = 0xFFE8E6DF, kMuted = 0xFFC9C7BF, kGreen = 0xFF8FDDA0, kRed = 0xFFFF9384;

unsigned long colorOf(Tone t) { return t == Tone::Good ? kGreen : t == Tone::Bad ? kRed : t == Tone::Note ? kMuted : kText; }

struct Text { float x, y; unsigned long color; std::string text; };
std::vector<Text> g_texts;                  // impressos depois das caixas

void write(float x, float y, const std::string& text, unsigned long color = kText) { g_texts.push_back({x, y, color, text}); }

void printTexts(void* fonts, void* font)
{
    for (const Text& t : g_texts) {
        wchar_t wide[256];
        const int n = MultiByteToWideChar(CP_UTF8, 0, t.text.c_str(), -1, wide, 256);
        if (n > 0) ePrint(fonts, font, t.x, t.y, t.color, L"%ls", wide);
    }
    g_texts.clear();
}

float textWidth(const std::string& s)
{
    int n = 0;
    for (const char c : s) n += (c & 0xC0) != 0x80;
    return static_cast<float>(n) * g_font.charWidth;
}

void frame(const Rect& r, const std::string& title, Action close)
{
    box(r, kBack);
    box({r.x, r.y, r.w, titleHeight()}, kBar);
    write(r.x + pad(), r.y + lineHeight() * .25f, title);
    if (close == Action::None) return;
    const Rect x{r.x + r.w - titleHeight(), r.y, titleHeight(), titleHeight()};
    write(x.x + x.w / 2 - g_font.charWidth / 2, r.y + lineHeight() * .25f, "x");
    g_buttons.push_back({x, close, 0, {}});
}

void button(float& x, float y, const std::string& text, Action action, int value = 0)
{
    const Rect r{x, y, textWidth(text) + 2 * pad(), lineHeight() * 1.5f};
    box(r, kButton);
    write(r.x + pad(), y + lineHeight() * .25f, text);
    g_buttons.push_back({r, action, value, {}});
    x += r.w + pad();
}

void drawProfile()
{
    const Profile& p = g_profile;
    layoutProfile();
    const Rect& r = g_profileRect;
    frame(r, tr("Perfil da rede de esgoto", "Sewage network profile"), Action::Close);
    const Rect a = graphArea(r);
    for (const GraphLine& l : p.graph.terrain) line(a.x + l.x0, a.y + l.y0, a.x + l.x1, a.y + l.y1, 2, kGroundLine);
    for (const GraphLine& l : p.graph.pipe) line(a.x + l.x0, a.y + l.y0, a.x + l.x1, a.y + l.y1, l.selected ? 6.f : 3.f, l.bad ? kBadLine : kGoodLine);
    for (const GraphPoint& j : p.graph.joints) box(a.x + j.x, a.y + j.y, 7, 7, kJoint);
    for (const GraphLabel& l : p.graph.labels) write(a.x + l.x, a.y + l.y, l.text, kMuted);

    const float top = a.y + a.h + pad();
    const int pages = std::max(1, (static_cast<int>(p.rows.size()) + kRowsPerPage - 1) / kRowsPerPage);
    for (int i = 0; i < kRowsPerPage; ++i) {
        const size_t k = static_cast<size_t>(p.page * kRowsPerPage + i);
        if (k >= p.rows.size()) break;
        const Row& row = p.rows[k];
        const Rect area{a.x - pad() / 2, top + static_cast<float>(i) * lineHeight(), a.w + pad(), lineHeight()};
        if (p.lines[static_cast<size_t>(row.line)].where) {
            if (row.line == p.chosen) box(area, kButton);
            g_buttons.push_back({area, Action::Row, row.line, {}});
        }
        write(a.x, area.y, row.text, colorOf(row.tone));
    }
    float x = a.x;
    const float y = r.y + r.h - pad() - lineHeight() * 1.5f;
    button(x, y, tr("Testar rede", "Test network"), Action::Test);
    if (p.chosen >= 0) button(x, y, tr("Ir até o problema", "Go to problem"), Action::Go);
    if (p.paths.size() > 1) button(x, y, tr("Caminho ", "Path ") + std::to_string(p.shown + 1) + tr(" de ", " of ") + std::to_string(p.paths.size()), Action::NextPath);
    if (pages > 1) button(x, y, tr("Página ", "Page ") + std::to_string(p.page + 1) + tr(" de ", " of ") + std::to_string(pages), Action::NextPage, (p.page + 1) % pages);
}

// Devolve o quadro já dentro da tela.
Rect drawHeights(Rect r, const std::vector<TextLine>& lines, Action close)
{
    float width = 0;
    for (const TextLine& l : lines) width = std::max(width, textWidth(l.text));
    r.w = width + 2 * pad() + titleHeight();
    r.h = titleHeight() + static_cast<float>(lines.size() - 1) * lineHeight() + 2 * pad();
    r = fitOnScreen(r, g_screenW, g_screenH);
    frame(r, lines.front().text, close);
    for (size_t i = 1; i < lines.size(); ++i)
        write(r.x + pad(), r.y + titleHeight() + pad() + static_cast<float>(i - 1) * lineHeight(), lines[i].text, colorOf(lines[i].tone));
    return r;
}

std::vector<TextLine> linesFor(const GameBuilding& shown, const std::optional<GameBuilding>& reference)
{
    return heightLines(shown, reference, reference ? compare(reference->heights, shown.heights, kGameRule) : HeightCheck{});
}

void drawBanner()
{
    const std::string text = std::string(tr("Esgoto ligado: clique num cano ou numa construção de esgoto. Ctrl+Shift+",
                                            "Sewage tool on: click a sewage pipe or building. Ctrl+Shift+")) +
                             static_cast<char>(g_key) + tr(" desliga.", " turns it off.");
    const float w = textWidth(text) + 2 * pad();
    const Rect r = fitOnScreen({(g_screenW - w) / 2, lineHeight() * 5, w, titleHeight()}, g_screenW, g_screenH);
    box(r, kBack);
    write(r.x + pad(), r.y + lineHeight() * .25f, text, kMuted);
}

bool overWindows(const Vec3& m)
{
    return (g_profile.open && g_profileRect.contains(m.x, m.y)) || (g_state.reference && g_referenceRect.contains(m.x, m.y));
}

// Devolve falso se não há fonte para desenhar.
bool measure(void*& font)
{
    font = reinterpret_cast<void*>(pointerAt(base() + kFont));
    if (!font || !H->readablePtr(font, 0x98)) return false;
    const float size = eFontSize(font);
    if (size != g_textSize) {
        H->log("SewageSlopePlanner  letra %.1f escala %.2f tela %.0f x %.0f", size, *reinterpret_cast<float*>(H->exeBase + kUiScale), g_screenW, g_screenH);
        g_textSize = size;
        const float used = size >= 8 && size <= 80 ? size : 16;
        g_font = {used * .5f, used * 1.3f};
        if (g_profile.open) rebuildProfile();
    }
    return true;
}

void drawAll(void* fonts, char* arg)
{
    void* font = nullptr;
    if (!measure(font)) return;
    g_buttons.clear();
    g_texts.clear();
    const std::optional<GameBuilding> placing = placingBuilding(g_memory, base());
    beginDraw("editor/white.png");
    drawBanner();
    if (g_state.reference && !g_referenceLines.empty()) g_referenceRect = drawHeights(g_referenceRect, g_referenceLines, Action::CloseReference);
    endDraw();
    printTexts(fonts, font);
    oPrintAll(fonts, arg);
    if (g_profile.open) {                   // em camadas: o texto de um quadro não aparece sobre o outro
        beginDraw("editor/white.png");
        drawProfile();
        endDraw();
        printTexts(fonts, font);
        oPrintAll(fonts, arg);
    }
    if (placing && !overWindows(g_mouse)) {
        beginDraw("editor/white.png");
        drawHeights({g_mouse.x + 3 * lineHeight(), g_mouse.y + 2 * lineHeight(), 0, 0}, linesFor(*placing, g_state.reference), Action::None);
        endDraw();
        printTexts(fonts, font);
        oPrintAll(fonts, arg);
    }
    if (overWindows(g_mouse)) {             // o cursor do jogo fica por baixo; repete por cima
        const float size = 40 * *reinterpret_cast<float*>(H->exeBase + kUiScale);
        beginDraw("editor/cursor.png");
        box(g_mouse.x + size / 2, g_mouse.y + size / 2, size, size, {1, 1, 1, 1});
        endDraw();
    }
    g_undrawn = 0;
}

// ---- cada quadro ----

void setReference(const GameBuilding& b)
{
    g_referenceLines = linesFor(b, g_state.reference);     // compara com a anterior, que deixa de valer
    g_state.reference = b;
}

void resetOnLoad()
{
    const uintptr_t network = pointerAt(base() + kGame + kWaterPipes);
    const bool gone = network != g_network || (g_state.selectedPipe && !pipeExists(g_memory, base(), g_state.selectedPipe));
    if (network != g_network) onGameLoaded(g_state);
    g_network = network;
    if (gone) { g_profile = {}; g_click = {}; }
    const bool reference = !g_state.reference || stillExists(g_memory, base(), g_state.reference->address);
    dropMissing(g_state, reference, !gone);
    refreshIfChanged();
}

void toggle()
{
    g_state.toolOn = !g_state.toolOn;
    g_profile = {};
    g_state.selectedPipe = 0;
    g_state.reference.reset();
    g_click = {};
    g_windows.clear();
    g_undrawn = 1000;
    H->log("SewageSlopePlanner  ferramenta %s", g_state.toolOn ? "ligada" : "desligada");
}

void clickOnMap(bool pressed, bool down)
{
    if (pressed && g_onMap && !hasTool(g_memory, base())) {
        const auto p = mouseGround(g_memory, base());
        if (p) g_click = {1, false, frontWindow(), *p};
    }
    if (!g_click.frames) return;
    if (!down) g_click.released = true;
    if (!g_click.released) {                // segurar e arrastar é seleção do jogo, não clique
        const auto p = mouseGround(g_memory, base());
        if (!p || std::hypot(p->x - g_click.ground.x, p->z - g_click.ground.z) > 15) g_click = {};
        return;
    }
    // Espera o jogo reagir: se ele abriu a janela de um prédio, o clique foi no prédio.
    if (++g_click.frames < 8) return;
    const PendingClick click = g_click;
    g_click = {};
    if (frontWindow() == click.window || !frontWindow()) openAt(click.ground);
}

void update(unsigned char* in)
{
    eMousePos(in, &g_mouse);
    const bool down = in[kMouseDown] != 0, pressed = down && !g_held;
    g_held = down;
    ++g_undrawn;
    if (g_state.toolOn) {
        resetOnLoad();
        const bool visible = g_undrawn <= 3;      // só retém cliques se os quadros estão mesmo na tela
        if (pressed && visible && overWindows(g_mouse)) {
            g_captured = true;
            Action action = Action::None;
            // De trás para a frente: o último desenhado está por cima.
            for (size_t i = g_buttons.size(); i-- > 0;)
                if (g_buttons[i].r.contains(g_mouse.x, g_mouse.y)) {
                    const bool covered = g_buttons[i].action == Action::CloseReference && g_profile.open && g_profileRect.contains(g_mouse.x, g_mouse.y);
                    if (covered) continue;
                    const Button b = g_buttons[i];
                    action = b.action;
                    doAction(b);
                    break;
                }
            if (action == Action::None)
                g_dragging = g_profile.open && g_profileRect.contains(g_mouse.x, g_mouse.y) ? &g_profileRect : &g_referenceRect;
        } else if (!g_captured && visible) {
            clickOnMap(pressed, down);
        }
        static Vec3 last;
        if (g_dragging && down) {
            g_dragging->x += g_mouse.x - last.x;
            g_dragging->y += g_mouse.y - last.y;
        }
        last = g_mouse;

        std::vector<GameWindow> windows = openWindows(g_memory, base());
        if (openedByPlayer(g_windows, windows))
            if (const auto selected = selectedBuilding(g_memory, base())) setReference(*selected);
        g_windows = std::move(windows);

        if (visible && in[kEscPress] && onEscape(g_state, hasTool(g_memory, base()), hasWindow(g_memory, base())) == EscAction::ClearReference) {
            g_state.reference.reset();
            in[kEscPress] = 0;
        }
    }
    if (g_captured) in[kMouseDown] = in[kMousePress] = 0;
    if (!down) { g_captured = false; g_dragging = nullptr; }
}

// ---- ganchos ----

bool atUiEnd()
{
    void* stack[8];                         // outros plugins podem ficar entre o jogo e este gancho
    const USHORT n = RtlCaptureStackBackTrace(1, 8, stack, nullptr);
    for (USHORT i = 0; i < n; ++i)
        if (static_cast<size_t>(static_cast<unsigned char*>(stack[i]) - H->exeBase) == kUiEnd) return true;
    return false;
}

void fail(const char* where)
{
    g_failed = true;
    H->log("SewageSlopePlanner  falha em %s; mod desligado ate reiniciar o jogo", where);
}

void hPrintAll(void* self, char* a)
{
    oPrintAll(self, a);
    if (!g_state.toolOn || g_failed || !atUiEnd()) return;
    __try {
        g_onMap = mouseOnMap(g_memory, base());      // aqui o jogo já decidiu se o mouse está na interface
        drawAll(self, a);
    } __except (H->faultFilter("SewageSlopePlanner desenho", GetExceptionInformation())) {
        fail("desenho");
    }
}

void readScreen(HWND wnd)
{
    RECT r{};
    if (GetClientRect(wnd, &r) && r.right > 0 && r.bottom > 0) {
        g_screenW = static_cast<float>(r.right);
        g_screenH = static_cast<float>(r.bottom);
    }
}

bool hotkey(HWND wnd)
{
    static bool was = false;
    const bool now = (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState(VK_SHIFT) & 0x8000) && (GetAsyncKeyState(g_key) & 0x8000);
    const bool hit = now && !was && (GetForegroundWindow() == wnd || GetActiveWindow() == wnd);
    was = now;
    return hit;
}

void hRefresh(void* self, HWND wnd, void* timer)
{
    oRefresh(self, wnd, timer);
    if (g_failed) return;
    __try {
        readScreen(wnd);
        if (hotkey(wnd)) toggle();
        update(static_cast<unsigned char*>(self));
    } __except (H->faultFilter("SewageSlopePlanner clique", GetExceptionInformation())) {
        fail("clique");
    }
}

template <class F> bool imp(const char* name, F& out)
{
    out = reinterpret_cast<F>(GetProcAddress(static_cast<HMODULE>(H->engineModule), name));
    if (!out) H->log("SewageSlopePlanner  funcao ausente: %s", name);
    return out != nullptr;
}

template <class F> bool hook(const char* name, F detour, F& original, const char* label)
{
    void* old = nullptr;
    if (!H->patchIat(H->exeModule, kDll, name, reinterpret_cast<void*>(detour), &old, label) || !old) {
        H->log("SewageSlopePlanner  gancho falhou: %s", label);
        return false;
    }
    original = reinterpret_cast<F>(old);
    return true;
}

// Dentro da função do motor, e não na chamada do jogo: outros plugins (Residence Selector) só desenham
// se o endereço de retorno for do jogo, e um gancho nosso por cima do deles o esconderia.
bool hookPrintAll()
{
    static const unsigned char start[] = {  // push rdi, r12, r15; sub rsp,30; mov r9,[rcx]; mov r12,imm64
        0x40, 0x57, 0x41, 0x54, 0x41, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x4C, 0x8B, 0x09,
        0x49, 0xBC, 0x2B, 0x47, 0xE8, 0x07, 0xA8, 0x72, 0x84, 0x7E};
    void* target = reinterpret_cast<void*>(oPrintAll);
    void* rest = nullptr;
    if (H->readablePtr(target, sizeof start) &&
        H->installInlineHook(target, reinterpret_cast<void*>(hPrintAll), &rest, start, sizeof start, "SewageSlopePlanner PrintAllTexts") && rest) {
        oPrintAll = reinterpret_cast<PrintAllFn>(rest);
        return true;
    }
    H->log("SewageSlopePlanner  gancho no motor recusado; usando a chamada do jogo (pode impedir outros plugins de desenhar)");
    return hook("?PrintAllTexts@C3D_FONTMANAGER@@QEAAXPEAD@Z", hPrintAll, oPrintAll, "SewageSlopePlanner PrintAllTexts");
}

// O .ini da pasta tesmioloader vale mais; na falta dele, o que veio ao lado da DLL (na Oficina, uma atualização o troca).
void setting(const char* key, char (&out)[8], const char* fallback)
{
    char beside[8];
    strcpy_s(beside, fallback);
    HMODULE self = nullptr;
    wchar_t path[MAX_PATH]{};
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(&kIni), &self)) {
        const DWORD n = GetModuleFileNameW(self, path, MAX_PATH);
        if (n > 4 && n < MAX_PATH) {
            wcscpy_s(path + n - 3, 4, L"ini");
            wchar_t wideKey[16]{}, value[8]{};
            for (size_t i = 0; key[i] && i < 15; ++i) wideKey[i] = static_cast<wchar_t>(key[i]);
            GetPrivateProfileStringW(L"SewageSlopePlanner", wideKey, L"", value, 8, path);
            if (value[0])
                for (size_t i = 0; i < 8; ++i) beside[i] = value[i] < 0x80 ? static_cast<char>(value[i]) : '?';
        }
    }
    H->configString(kIni, kName, key, out, static_cast<int>(sizeof out), beside);
}

}  // namespace

extern "C" __declspec(dllexport) unsigned TsmPluginApiVersion() { return TSM_API_VERSION; }

extern "C" __declspec(dllexport) int TsmPluginInit(const TsmHost* host, TsmPluginInfo* info)
{
    H = host;
    info->name = "Sewage Slope Planner";
    info->version = "1.0.1";
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(host->exeBase);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(host->exeBase + dos->e_lfanew);
    if (nt->FileHeader.TimeDateStamp != kStamp) {
        host->log("SewageSlopePlanner  feito para o jogo 1.2.0.9; esta versao e outra (%08X). Inativo", nt->FileHeader.TimeDateStamp);
        return 1;
    }
    return 0;
}

extern "C" __declspec(dllexport) int TsmPluginStart()
{
    const bool ok =
        imp("?BeginDraw@C3D_PANEL2D@@QEAAXPEBD_N@Z", eBegin) &&
        imp("?EndDraw@C3D_PANEL2D@@QEAAXXZ", eEnd) &&
        imp("?Draw@C3D_PANEL2D@@QEAAXMMMMM_N@Z", eDraw) &&
        imp("?SetPosition@C3D_PANEL2D@@QEAAXAEBVC3DVECTOR3@@@Z", eSetPos) &&
        imp("?SetDimensions@C3D_PANEL2D@@QEAAXMM@Z", eSetDim) &&
        imp("?SetRotation@C3D_PANEL2D@@QEAAXM@Z", eSetRot) &&
        imp("?SetColor@C3D_PANEL2D@@QEAAXAEBVC3DFCOLOR@@@Z", eSetColor) &&
        imp("?PrintLeftUnicode@C3D_FONTMANAGER@@QEAAXPEAVC3D_FONT@@MMKPEB_WZZ", ePrint) &&
        imp("?GetMouseSolid@C3D_INPUT@@QEAA?AVC3DVECTOR3@@XZ", eMousePos) &&
        imp("?RenderingGetShader@C3D_MIDDLEPOINT@@QEAAPEAVC3DAPI_SHADERS@@XZ", eGetShader) &&
        imp("?CreateManagedTexture@C3D_MIDDLEPOINT@@QEAAPEAVC3DAPI_TEXTURE@@PEBD@Z", eTexture) &&
        imp("?ViewSetPosition@C3D_CAMERA@@QEAAXVC3DVECTOR3@@@Z", eSetCam) &&
        imp("?ViewGetPosition@C3D_CAMERA@@QEAA?AVC3DVECTOR3@@XZ", eCamPos) &&
        imp("?ViewGetFrontVector@C3D_CAMERA@@QEAA?AVC3DVECTOR3@@XZ", eCamFront) &&
        imp("?GetSize@C3D_FONT@@QEAAMXZ", eFontSize) &&
        imp("?CollisionTerrainHeightOverPoint@C3D_TERRAIN@@QEAAMVC3DVECTOR3@@@Z", eHeight) &&
        imp("?PrintAllTexts@C3D_FONTMANAGER@@QEAAXPEAD@Z", oPrintAll) &&
        imp("?RefreshData@C3D_INPUT@@QEAAXPEAUHWND__@@PEAVC3D_TIMER@@@Z", oRefresh);
    if (!ok) return 1;                      // nada foi ligado ainda

    char key[8] = "E";
    setting("key", key, "E");
    const char letter = key[0] >= 'a' && key[0] <= 'z' ? static_cast<char>(key[0] - 32) : key[0];
    if ((letter >= 'A' && letter <= 'Z') || (letter >= '0' && letter <= '9')) g_key = letter;
    char text[8];
    setting("language", text, "auto");
    setLanguage(chooseLanguage(text, PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_PORTUGUESE));
    setting("x", text, "80");
    g_referenceRect.x = g_profileRect.x = static_cast<float>(std::atoi(text));
    setting("y", text, "140");
    g_referenceRect.y = static_cast<float>(std::atoi(text));
    g_profileRect.y = g_referenceRect.y + 220;

    // Um gancho só não atrapalha o jogo: sem o outro, a ferramenta não desenha ou não liga.
    // Daqui em diante a DLL não pode ser descarregada.
    hookPrintAll();
    hook("?RefreshData@C3D_INPUT@@QEAAXPEAUHWND__@@PEAVC3D_TIMER@@@Z", hRefresh, oRefresh, "SewageSlopePlanner RefreshData");
    H->log("SewageSlopePlanner  ativo; Ctrl+Shift+%c; idioma %s", g_key, tr("pt", "en"));
    return 0;
}
