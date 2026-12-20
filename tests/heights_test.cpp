#include "../src/core/heights.h"
#include "check.h"

#include <cmath>

using namespace esgoto;

int main()
{
    const SiteHeights tank{20.92f, {}, 19.16f}, sw{20.6f, 17.78f, 17.78f}, high{24.9f, 22.08f, 22.08f}, sea{0.35f, -3.47f, {}};
    {   // da referência para a nova
        const auto a = compare(tank, sw, kGameRule);
        CHECK(a.direction == Direction::FromReference && a.passes && a.lower == 0);
        CHECK_NEAR(a.rise, -1.38f, 1e-3f);
    }
    {   // não passa: diz quanto baixar
        const auto b = compare(tank, high, kGameRule);
        CHECK(b.direction == Direction::FromReference && !b.passes);
        CHECK_NEAR(b.rise, 2.92f, 1e-3f);
        CHECK(b.lower > 0.92f && b.lower < 0.93f);
    }
    {   // a nova é um tanque: o esgoto vem dela
        const auto c = compare(sw, tank, kGameRule);
        CHECK(c.direction == Direction::ToReference && c.passes);
        CHECK_NEAR(c.rise, -1.38f, 1e-3f);
        const auto up = compare(high, tank, kGameRule);
        CHECK(up.direction == Direction::ToReference && !up.passes && up.lower > 0.92f && up.lower < 0.93f);
    }
    CHECK(compare(sea, sea, kGameRule).direction == Direction::None && !compare(sea, sea, kGameRule).passes);
    CHECK(compare(tank, tank, kGameRule).direction == Direction::None);
    {   // altura inválida nunca passa
        const auto n = compare(SiteHeights{0, {}, NAN}, sw, kGameRule);
        CHECK(!n.passes && n.direction == Direction::None);
        CHECK(!highestTerrain(SiteHeights{0, {}, NAN}, -2.82f, kGameRule) && !highestTerrain(tank, NAN, kGameRule));
    }
    {   // terreno mais alto que ainda serve para um conector
        const auto t = highestTerrain(tank, -2.82f, kGameRule);
        CHECK(t && *t > 23.97f && *t < 23.98f);
        CHECK(t && flows(19.16f, *t - 2.82f, kGameRule));
        CHECK(!highestTerrain(sea, -2.82f, kGameRule));
    }
    for (int i = 0; i < 100; ++i) {   // baixar o que o mod manda sempre resolve
        const float in = 22.1f + i * 17.9f / 99;
        const auto c = compare(tank, SiteHeights{in + 2.82f, in, in}, kGameRule);
        CHECK(!c.passes || in < 21.2f);
        CHECK(compare(tank, SiteHeights{in + 2.82f - c.lower, in - c.lower, in - c.lower}, kGameRule).passes);
    }
    return report();
}
