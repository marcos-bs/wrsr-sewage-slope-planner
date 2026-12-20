#pragma once
// Monta redes pequenas para os testes.
#include "../src/core/network.h"

#include <utility>
#include <vector>

namespace esgoto {

struct ChainPoint { float first, second; };   // distância, altura

struct NetBuilder {
    Network net;

    int building(BuildingKind kind)
    {
        const int id = 400 + static_cast<int>(net.buildings.size());
        net.buildings.push_back({id, kind, true});
        return id;
    }
    int node(float x, float y, int building = -1, Flow flow = Flow::Unknown, float z = 0)
    {
        Node n;
        n.pos = {x, y, z};
        n.building = building;
        n.connection = building < 0 ? -1 : 1;
        n.flow = flow;
        net.nodes.push_back(n);
        return static_cast<int>(net.nodes.size()) - 1;
    }
    int pipe(int a, int b)
    {
        Pipe p;
        p.a = a;
        p.b = b;
        p.points = {net.nodes[a].pos, net.nodes[b].pos};
        net.pipes.push_back(p);
        const int id = static_cast<int>(net.pipes.size()) - 1;
        net.nodes[a].pipes.push_back(id);
        net.nodes[b].pipes.push_back(id);
        return id;
    }
    // Prédio de passagem: devolve {entrada, saída}.
    std::pair<int, int> through(BuildingKind kind, float x, float yIn, float yOut)
    {
        const int b = building(kind);
        const int in = node(x, yIn, b, Flow::In);
        return {in, node(x, yOut, b, Flow::Out)};
    }
    int tank(float x, float y) { return node(x, y, building(BuildingKind::Tank), Flow::Out); }
    int discharge(float x, float y) { return node(x, y, building(BuildingKind::Discharge), Flow::In); }
};

// Tanque, conectores e emissário; pontos = {distância, altura}. Cano i liga os pontos i e i+1.
inline NetBuilder chain(const std::vector<ChainPoint>& pts)
{
    NetBuilder b;
    int from = b.tank(pts.front().first, pts.front().second);
    for (size_t i = 1; i < pts.size(); ++i) {
        const auto [x, y] = pts[i];
        if (i + 1 == pts.size()) {
            b.pipe(from, b.discharge(x, y));
        } else {
            const auto [in, out] = b.through(BuildingKind::Switch, x, y, y);
            b.pipe(from, in);
            from = out;
        }
    }
    return b;
}

}  // namespace esgoto
