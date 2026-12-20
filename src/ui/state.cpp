#include "state.h"

#include <algorithm>
#include <cmath>

namespace esgoto {

EscAction onEscape(const UiState& s, bool placing, bool windowOpen)
{
    return s.reference && !placing && !windowOpen ? EscAction::ClearReference : EscAction::LeaveToGame;
}

bool openedByPlayer(const std::vector<GameWindow>& before, const std::vector<GameWindow>& now)
{
    if (now.empty()) return false;
    const auto same = [](const GameWindow& a, const GameWindow& b) { return a.window == b.window && a.object == b.object; };
    const GameWindow& front = now.front();
    if (!before.empty() && same(before.front(), front)) return false;
    const bool wasOpen = std::any_of(before.begin(), before.end(), [&](const GameWindow& w) { return same(w, front); });
    const bool closed = std::any_of(before.begin(), before.end(), [&](const GameWindow& w) {
        return std::none_of(now.begin(), now.end(), [&](const GameWindow& n) { return n.window == w.window; });
    });
    return !wasOpen || !closed;
}

void onGameLoaded(UiState& s) { dropMissing(s, false, false); }

void dropMissing(UiState& s, bool referenceExists, bool pipeExists)
{
    if (!referenceExists) s.reference.reset();
    if (!pipeExists) s.selectedPipe = 0;
}

Rect fitOnScreen(Rect r, float screenW, float screenH)
{
    if (!std::isfinite(r.x)) r.x = 0;
    if (!std::isfinite(r.y)) r.y = 0;
    r.x = std::min(std::max(r.x, 0.f), screenW - r.w);
    r.y = std::max(std::min(r.y, screenH - r.h), 0.f);
    return r;
}

}  // namespace esgoto
