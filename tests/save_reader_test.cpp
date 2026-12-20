#include "../tools/save/save_reader.h"
#include "check.h"

#include <cstring>
#include <initializer_list>

using namespace esgoto;
using Bytes = std::vector<uint8_t>;

static void add(Bytes& b, int32_t v)
{
    uint8_t raw[4];
    std::memcpy(raw, &v, 4);
    b.insert(b.end(), raw, raw + 4);
}

static void add(Bytes& b, float v)
{
    int32_t i;
    std::memcpy(&i, &v, 4);
    add(b, i);
}

struct TestNode {
    float x, y, z;
    std::vector<std::pair<int, int>> buildings;             // prédio, conexão
    std::vector<std::pair<int, int>> links;                 // vizinho, cano
};

static Bytes bytesOf(int pipeCount, std::initializer_list<TestNode> nodes)
{
    Bytes b;
    add(b, static_cast<int32_t>(nodes.size()));
    add(b, static_cast<int32_t>(pipeCount));
    add(b, 20);
    for (const TestNode& n : nodes) {
        add(b, n.x); add(b, n.y); add(b, n.z);
        for (int i = 0; i < 4; ++i) add(b, static_cast<int32_t>(n.links.size()));
        add(b, static_cast<int32_t>(n.buildings.size()));
        for (int i = 0; i < 5; ++i) add(b, -1);
        for (int i = 0; i < 5; ++i) add(b, 0);
        for (auto& p : n.buildings) { add(b, p.first); add(b, p.second); add(b, -1); }
        for (auto& l : n.links) add(b, l.first);
        for (auto& l : n.links) add(b, l.second);
        for (size_t i = 0; i < n.links.size(); ++i) add(b, 28);
        for (size_t i = 0; i < n.links.size(); ++i) add(b, 1.5f);
    }
    return b;
}

static void put(Bytes& b, size_t offset, int32_t v) { std::memcpy(b.data() + offset, &v, 4); }

int main()
{
    const Bytes two = bytesOf(1, {{-1912.1f, 46.05f, -7967.3f, {{430, 1}}, {{1, 0}}},
                                  {-1908.0f, 46.72f, -8029.6f, {{433, 2}}, {{0, 0}}}});
    SaveResult r = readNodes(two);
    CHECK(r.value.has_value());
    if (r.value) {
        const Network& n = r.value->net;
        CHECK(n.nodes.size() == 2 && n.pipes.size() == 1);
        CHECK(n.nodes[1].building == 433 && n.nodes[1].connection == 2);
        CHECK_NEAR(n.nodes[0].pos.y, 46.05f, 1e-4f);
        CHECK(n.pipes[0].a == 0 && n.pipes[0].b == 1);
        CHECK(r.value->pipesOffset == two.size());
    }

    // Bytes depois dos pontos pertencem aos canos e não atrapalham.
    Bytes tail = two;
    tail.insert(tail.end(), 37, 0xAB);
    SaveResult t = readNodes(tail);
    CHECK(t.value && t.value->pipesOffset == two.size());

    // Arquivo cortado em qualquer ponto: erro claro, sem rede parcial.
    for (size_t n = 0; n < two.size(); ++n) {
        SaveResult cut = readNodes(Bytes(two.begin(), two.begin() + static_cast<long long>(n)));
        CHECK(!cut.value && !cut.error.empty());
    }

    Bytes huge = two;
    put(huge, 0, 0x7FFFFFFF);
    CHECK(!readNodes(huge).value);
    Bytes negative = two;
    put(negative, 0, -5);
    CHECK(!readNodes(negative).value);
    Bytes hugePipes = two;
    put(hugePipes, 4, 0x7FFFFFFF);
    CHECK(!readNodes(hugePipes).value);

    Bytes badMarker = two;
    put(badMarker, 12 + 12 + 20, 3);                        // primeiro dos cinco -1
    CHECK(!readNodes(badMarker).value);

    const Bytes badPipe = bytesOf(1, {{0, 1, 0, {{430, 1}}, {{1, 5}}}, {9, 1, 0, {{433, 2}}, {{0, 5}}}});
    CHECK(!readNodes(badPipe).value);

    const Bytes oneEnded = bytesOf(1, {{0, 1, 0, {{430, 1}}, {{1, 0}}}, {9, 1, 0, {}, {}}});
    CHECK(!readNodes(oneEnded).value);

    const Bytes joint = bytesOf(2, {{0, 5, 0, {{430, 1}}, {{1, 0}}},
                                    {50, 4, 0, {}, {{0, 0}, {2, 1}}},
                                    {99, 3, 0, {{431, 1}}, {{1, 1}}}});
    SaveResult j = readNodes(joint);
    CHECK(j.value.has_value());
    if (j.value) {
        CHECK(j.value->net.nodes[1].pipes.size() == 2);
        CHECK(j.value->net.nodes[1].building == -1);
        CHECK(j.value->net.pipes[1].a == 1 && j.value->net.pipes[1].b == 2);
    }
    return report();
}
