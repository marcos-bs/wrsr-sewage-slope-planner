#pragma once
// Tipos da rede de esgoto. Não conhece o jogo, o save nem a memória.
#include <cmath>
#include <optional>
#include <string>
#include <vector>

namespace esgoto {

struct Vec3 { float x = 0, y = 0, z = 0; };   // y = altura, em metros

enum class Flow { Unknown, In, Out };          // sentido visto do prédio
enum class BuildingKind { Unknown, Tank, Switch, Pump, Treatment, Discharge, VehicleStation, Other };

struct Node {
    Vec3 pos;
    int building = -1;
    int connection = -1;
    Flow flow = Flow::Unknown;
    std::vector<int> pipes;
};

struct Pipe {
    int a = -1, b = -1;
    bool built = true;
    std::vector<Vec3> points;                  // de a para b
};

struct Building {
    int id = -1;
    BuildingKind kind = BuildingKind::Unknown;
    bool built = true;
};

struct Network {
    std::vector<Node> nodes;
    std::vector<Pipe> pipes;
    std::vector<Building> buildings;
};

inline bool isFinite(const Vec3& v)
{
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

// nullopt = rede coerente; senão, o motivo.
inline std::optional<std::string> validate(const Network& n)
{
    const int nodeCount = static_cast<int>(n.nodes.size());
    const int pipeCount = static_cast<int>(n.pipes.size());
    std::vector<int> cited(n.pipes.size(), 0);     // pontos que citam cada cano
    for (int i = 0; i < nodeCount; ++i) {
        const Node& node = n.nodes[i];
        if (!isFinite(node.pos)) return "ponto " + std::to_string(i) + " com coordenada inválida";
        for (int p : node.pipes) {
            if (p < 0 || p >= pipeCount) return "ponto " + std::to_string(i) + " cita cano inexistente";
            if ((n.pipes[p].a == i) == (n.pipes[p].b == i))
                return "ponto " + std::to_string(i) + " cita cano que não termina nele";
            ++cited[p];
        }
        for (size_t k = 1; k < node.pipes.size(); ++k)
            for (size_t j = 0; j < k; ++j)
                if (node.pipes[j] == node.pipes[k]) return "ponto " + std::to_string(i) + " cita o mesmo cano duas vezes";
    }
    for (int i = 0; i < pipeCount; ++i) {
        const Pipe& pipe = n.pipes[i];
        if (pipe.a < 0 || pipe.a >= nodeCount || pipe.b < 0 || pipe.b >= nodeCount)
            return "cano " + std::to_string(i) + " com ponta inexistente";
        if (cited[i] != 2) return "cano " + std::to_string(i) + " não é citado pelas duas pontas";
        for (const Vec3& v : pipe.points)
            if (!isFinite(v)) return "cano " + std::to_string(i) + " com coordenada inválida";
    }
    return std::nullopt;
}

}  // namespace esgoto
