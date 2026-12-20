#include "../src/core/profile.h"
#include "check.h"

using namespace esgoto;

int main()
{
    // Regra do jogo: a entrada pode ficar até 2 m acima da saída.
    CHECK(flows(44, 40, kGameRule));
    CHECK(flows(44, 44, kGameRule));
    CHECK(flows(44, 45.9f, kGameRule));
    CHECK(!flows(44, 46.1f, kGameRule));
    CHECK(!flows(44, 46, kGameRule));                       // no limite: não arrisca
    CHECK(!flows(44, 44, SlopeRule{0}));                    // sem folga, precisa descer
    CHECK(flows(44, 43.9f, SlopeRule{0}));
    CHECK(!flows(NAN, 40, kGameRule) && !flows(44, NAN, kGameRule));

    const Profile down = makeProfile({{0, 44.2f, 0}, {80, 43.0f, 0}});
    CHECK_NEAR(down.slope, -0.015f, 1e-5f);
    CHECK_NEAR(down.length, 80, 1e-4f);
    CHECK(down.steepest == -1);

    const Profile up = makeProfile({{80, 43.0f, 0}, {140, 44.8f, 0}});
    CHECK_NEAR(up.slope, 0.03f, 1e-5f);
    CHECK(up.steepest == 0);

    // Distância horizontal usa x e z.
    CHECK_NEAR(makeProfile({{0, 10, 0}, {30, 5, 40}}).length, 50, 1e-4f);

    const Profile hump = makeProfile({{0, 44, 0}, {10, 44.5f, 0}, {20, 46, 0}, {100, 40, 0}});
    CHECK(hump.segments.size() == 3 && hump.steepest == 1);
    CHECK_NEAR(hump.segments[2].startDist, 20, 1e-4f);
    CHECK_NEAR(hump.segments[2].endHeight, 40, 1e-4f);

    // Pontos repetidos não criam trecho; cano vertical não divide por zero.
    CHECK(makeProfile({{0, 44, 0}, {0, 44, 0}, {100, 40, 0}}).segments.size() == 1);
    const Profile vertical = makeProfile({{5, 44, 5}, {5, 40, 5}});
    CHECK(vertical.segments.empty() && vertical.length == 0 && vertical.slope == 0);
    CHECK(makeProfile({{0, 44, 0}}).segments.empty());
    CHECK(makeProfile({}).segments.empty());
    CHECK(makeProfile({{0, NAN, 0}, {9, 1, 0}}).segments.empty());

    return report();
}
