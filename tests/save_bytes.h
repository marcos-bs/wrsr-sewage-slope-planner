#pragma once
// Monta, nos testes, pastas de save e do jogo no formato descrito em docs/pesquisa/regras-do-esgoto.md.
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

namespace esgoto {

using Bytes = std::vector<uint8_t>;

template <class T> void add(Bytes& b, T v)
{
    uint8_t raw[sizeof(T)];
    std::memcpy(raw, &v, sizeof(T));
    b.insert(b.end(), raw, raw + sizeof(T));
}

template <class T> void put(Bytes& b, size_t offset, T v) { std::memcpy(b.data() + offset, &v, sizeof(T)); }

struct SaveFiles {
    struct N { float x, y, z; int building, connection; };
    struct P { int a, b, size, site; };
    struct B { std::string name; float x, y, z, done; };
    std::vector<N> nodes;
    std::vector<P> pipes;
    std::vector<B> buildings;
    bool curves = true;                       // grava o traçado: 4 pontos, 10 m ao lado da reta

    Bytes pipeBytes() const
    {
        Bytes b;
        add<int32_t>(b, static_cast<int32_t>(nodes.size()));
        add<int32_t>(b, static_cast<int32_t>(pipes.size()));
        add<int32_t>(b, 20);
        for (int i = 0; i < static_cast<int>(nodes.size()); ++i) {
            const N& n = nodes[i];
            std::vector<std::pair<int, int>> links;
            for (int p = 0; p < static_cast<int>(pipes.size()); ++p) {
                if (pipes[p].a == i) links.push_back({pipes[p].b, p});
                if (pipes[p].b == i) links.push_back({pipes[p].a, p});
            }
            add(b, n.x); add(b, n.y); add(b, n.z);
            for (int k = 0; k < 4; ++k) add<int32_t>(b, static_cast<int32_t>(links.size()));
            add<int32_t>(b, n.building >= 0 ? 1 : 0);
            for (int k = 0; k < 5; ++k) add<int32_t>(b, -1);
            for (int k = 0; k < 5; ++k) add<int32_t>(b, 0);
            if (n.building >= 0) { add<int32_t>(b, n.building); add<int32_t>(b, n.connection); add<int32_t>(b, -1); }
            for (auto& l : links) add<int32_t>(b, l.first);
            for (auto& l : links) add<int32_t>(b, l.second);
            for (size_t k = 0; k < links.size(); ++k) add<int32_t>(b, 28);
            for (size_t k = 0; k < links.size(); ++k) add(b, 1.5f);
        }
        for (const P& p : pipes) {
            const int32_t n = 4;
            const int32_t head[14] = {n, p.a, p.b, 0, 0, 2 * (n + 2), 2 * (n + 2), 0, 0, n + 1, 1, n, 0, 0};
            for (int32_t v : head) add(b, v);
            struct { float x, y, z, u, v, dist; } curve[4] = {};
            const N &from = nodes[p.a], &to = nodes[p.b];
            float length = 0, last[3] = {from.x, from.y, from.z};
            const auto advance = [&](float x, float y, float z) {
                length += std::sqrt((x - last[0]) * (x - last[0]) + (y - last[1]) * (y - last[1]) + (z - last[2]) * (z - last[2]));
                last[0] = x; last[1] = y; last[2] = z;
            };
            for (int i = 0; i < n; ++i) {
                const float t = (i + 1) / 5.f;
                curve[i] = {from.x + (to.x - from.x) * t, from.y + (to.y - from.y) * t, from.z + (to.z - from.z) * t + 10, 0, 1, 0};
                advance(curve[i].x, curve[i].y, curve[i].z);
                curve[i].dist = length;
            }
            advance(to.x, to.y, to.z);
            add(b, length); add(b, length);
            for (int32_t v : {20, p.size, 0, 16, p.site}) add<int32_t>(b, v);
            b.insert(b.end(), 704u * (n + 1), 0xCD);
            b.insert(b.end(), 0x34 + sizeof curve, 0xCD);      // o traçado vem depois dos blocos
            if (curves) std::memcpy(b.data() + b.size() - sizeof curve, curve, sizeof curve);
        }
        return b;
    }

    Bytes buildingBytes() const
    {
        Bytes b;
        add<int32_t>(b, static_cast<int32_t>(buildings.size()));
        for (const B& v : buildings) {
            const size_t o = b.size();
            b.resize(o + 0x1000, 0);
            std::memcpy(b.data() + o, v.name.data(), v.name.size());
            put<int32_t>(b, o + 0xD8, 1);
            for (size_t k : {size_t{0x34C}, size_t{0x39C}}) {
                put(b, o + k, v.x); put(b, o + k + 4, v.y); put(b, o + k + 8, v.z);
            }
            put(b, o + 0x358, 1.f);
            put(b, o + 0x398, 1.f);
            put(b, o + 0x3E8, v.done);
        }
        return b;
    }
};

inline void writeFile(const std::filesystem::path& p, const void* data, size_t size)
{
    std::filesystem::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary).write(static_cast<const char*>(data), static_cast<std::streamsize>(size));
}
inline void writeFile(const std::filesystem::path& p, const Bytes& b) { writeFile(p, b.data(), b.size()); }
inline void writeFile(const std::filesystem::path& p, const std::string& s) { writeFile(p, s.data(), s.size()); }

}  // namespace esgoto
