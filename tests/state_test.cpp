#include "../src/ui/state.h"
#include "check.h"

using namespace esgoto;

int main()
{
    UiState s;
    s.toolOn = true;
    CHECK(onEscape(s, false, false) == EscAction::LeaveToGame);       // sem referência
    s.reference = GameBuilding{};
    CHECK(onEscape(s, false, false) == EscAction::ClearReference);
    CHECK(onEscape(s, true, false) == EscAction::LeaveToGame);        // o jogo solta a construção
    CHECK(onEscape(s, false, true) == EscAction::LeaveToGame);        // o jogo fecha a janela dele

    s.selectedPipe = 5;
    dropMissing(s, true, true);
    CHECK(s.reference && s.selectedPipe == 5);
    dropMissing(s, false, true);
    CHECK(!s.reference && s.selectedPipe == 5);
    s.reference = GameBuilding{};
    dropMissing(s, true, false);
    CHECK(s.reference && s.selectedPipe == 0);
    s.selectedPipe = 5;
    onGameLoaded(s);
    CHECK(!s.reference && s.selectedPipe == 0 && s.toolOn);

    {   // janelas do jogo, a da frente primeiro
        const GameWindow a{1, 10}, b{2, 20}, c{3, 30};
        CHECK(openedByPlayer({}, {a}) && openedByPlayer({a}, {b, a}));
        CHECK(!openedByPlayer({b, a}, {a}));                          // fechou B: A só reapareceu
        CHECK(!openedByPlayer({a}, {a}) && !openedByPlayer({a, b}, {a}) && !openedByPlayer({a}, {}));
        CHECK(openedByPlayer({b, a}, {a, b}));                        // clicou de novo em A
        CHECK(openedByPlayer({a}, {{1, 40}}));                        // a mesma janela com outro prédio
        CHECK(openedByPlayer({a}, {c}));                              // trocou A por C
    }

    const auto same = [](Rect a, float x, float y) { return a.x == x && a.y == y; };
    CHECK(same(fitOnScreen({100, 50, 400, 300}, 1920, 1080), 100, 50));
    CHECK(same(fitOnScreen({1800, 1000, 400, 300}, 1920, 1080), 1520, 780));
    CHECK(same(fitOnScreen({-50, -20, 400, 300}, 1920, 1080), 0, 0));
    CHECK(same(fitOnScreen({100, 50, 800, 900}, 640, 480), -160, 0));  // não cabe: o "x" continua na tela
    CHECK(same(fitOnScreen({NAN, NAN, 400, 300}, 1920, 1080), 0, 0));
    return report();
}
