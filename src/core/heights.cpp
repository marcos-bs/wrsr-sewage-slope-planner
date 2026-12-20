#include "heights.h"

#include <cmath>

namespace esgoto {
namespace {

constexpr float kMargin = 0.002f;   // para o resultado não cair no empate, que o jogo recusa

bool known(const std::optional<float>& v) { return v && std::isfinite(*v); }

}  // namespace

HeightCheck compare(const SiteHeights& reference, const SiteHeights& candidate, const SlopeRule& rule)
{
    HeightCheck c;
    float out, in;
    if (known(reference.out) && known(candidate.in)) {
        c.direction = Direction::FromReference;
        out = *reference.out;
        in = *candidate.in;
    } else if (known(candidate.out) && known(reference.in)) {
        c.direction = Direction::ToReference;
        out = *candidate.out;
        in = *reference.in;
    } else {
        return c;
    }
    c.rise = in - out;
    c.passes = flows(out, in, rule);
    if (!c.passes) c.lower = c.rise - rule.maxRise + kMargin;
    return c;
}

std::optional<float> highestTerrain(const SiteHeights& reference, float inletOffset, const SlopeRule& rule)
{
    if (!known(reference.out) || !std::isfinite(inletOffset)) return std::nullopt;
    return *reference.out + rule.maxRise - kMargin - inletOffset;
}

}  // namespace esgoto
