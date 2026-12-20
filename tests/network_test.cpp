#include "../src/core/network.h"
#include "check.h"

#include <cmath>

using namespace esgoto;

static Network twoNodes()
{
    Network n;
    n.nodes.resize(2);
    Pipe p;
    p.a = 0;
    p.b = 1;
    n.pipes.push_back(p);
    n.nodes[0].pipes = n.nodes[1].pipes = {0};
    return n;
}

int main()
{
    CHECK(!validate(twoNodes()));

    Network badEnd = twoNodes();
    badEnd.pipes[0].b = 7;
    CHECK(validate(badEnd).has_value());

    Network negativeEnd = twoNodes();
    negativeEnd.pipes[0].a = -1;
    CHECK(validate(negativeEnd).has_value());

    Network badHeight = twoNodes();
    badHeight.nodes[0].pos.y = NAN;
    CHECK(validate(badHeight).has_value());

    Network badPipeIndex = twoNodes();
    badPipeIndex.nodes[0].pipes.push_back(1);
    CHECK(validate(badPipeIndex).has_value());

    // ligação incoerente entre canos e pontos
    Network foreign = twoNodes();
    foreign.nodes.resize(3);
    foreign.nodes[2].pipes = {0};
    CHECK(validate(foreign).has_value());

    Network forgotten = twoNodes();
    forgotten.nodes[1].pipes.clear();
    CHECK(validate(forgotten).has_value());

    Network twice = twoNodes();
    twice.nodes[0].pipes = {0, 0};
    CHECK(validate(twice).has_value());

    Network badPoint = twoNodes();
    badPoint.pipes[0].points.push_back({0.f, INFINITY, 0.f});
    CHECK(validate(badPoint).has_value());

    return report();
}
