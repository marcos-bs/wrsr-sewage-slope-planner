#pragma once
// O que está ligado e selecionado no mod, e o que a tecla Esc faz.
#include "../game/reader.h"

#include <optional>

namespace esgoto {

struct Rect {
    float x = 0, y = 0, w = 0, h = 0;
    bool contains(float px, float py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};

struct UiState {
    bool toolOn = false;
    std::optional<GameBuilding> reference;   // construção comparada com a que está no mouse
    uintptr_t selectedPipe = 0;              // cano no jogo; 0 = janela fechada
};

enum class EscAction { LeaveToGame, ClearReference };

// placing = construção presa ao mouse; windowOpen = janela do próprio jogo aberta.
EscAction onEscape(const UiState& s, bool placing, bool windowOpen);

// Verdadeiro se o jogador acabou de abrir ou trazer para a frente a janela da frente; falso se ela só
// reapareceu porque outra foi fechada.
bool openedByPlayer(const std::vector<GameWindow>& before, const std::vector<GameWindow>& now);

void onGameLoaded(UiState& s);               // limpa tudo, menos a ferramenta

// Larga o que não existe mais no jogo.
void dropMissing(UiState& s, bool referenceExists, bool pipeExists);

// Move o quadro para dentro da tela; se não couber, mantém visível o canto superior direito, onde fica o "x".
Rect fitOnScreen(Rect wanted, float screenW, float screenH);

}  // namespace esgoto
