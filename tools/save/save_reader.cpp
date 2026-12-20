#include "save_reader.h"

#include <cstring>

namespace esgoto {
namespace {

// Leitura sequencial; depois da primeira falha tudo devolve zero e ok fica falso.
class Cursor {
public:
    explicit Cursor(const std::vector<uint8_t>& b) : bytes_(b) {}

    int32_t i32() { return take<int32_t>(); }
    float f32() { return take<float>(); }
    bool ok() const { return ok_; }
    size_t offset() const { return offset_; }
    size_t left() const { return bytes_.size() - offset_; }

private:
    template <class T> T take()
    {
        T v{};
        if (!ok_ || left() < sizeof(T)) { ok_ = false; return v; }
        std::memcpy(&v, bytes_.data() + offset_, sizeof(T));
        offset_ += sizeof(T);
        return v;
    }

    const std::vector<uint8_t>& bytes_;
    size_t offset_ = 0;
    bool ok_ = true;
};

constexpr int32_t kMaxPerNode = 64;
constexpr size_t kMinNodeBytes = 18 * 4;
constexpr size_t kMinPipeUse = 2 * 4 * 4;   // cada cano aparece em dois pontos, com quatro valores

SaveResult fail(const std::string& why) { return {std::nullopt, why}; }

}  // namespace

SaveResult readNodes(const std::vector<uint8_t>& bytes)
{
    Cursor c(bytes);
    const int32_t nodeCount = c.i32();
    const int32_t pipeCount = c.i32();
    c.i32();   // significado desconhecido; 20 nos saves conferidos
    if (!c.ok()) return fail("arquivo curto demais para o cabeçalho");
    if (nodeCount < 0 || static_cast<size_t>(nodeCount) > c.left() / kMinNodeBytes)
        return fail("quantidade de pontos impossível para o tamanho do arquivo");
    if (pipeCount < 0 || static_cast<size_t>(pipeCount) > c.left() / kMinPipeUse)
        return fail("quantidade de canos impossível para o tamanho do arquivo");

    SaveNodes out;
    out.net.nodes.reserve(static_cast<size_t>(nodeCount));
    out.net.pipes.resize(static_cast<size_t>(pipeCount));

    for (int32_t i = 0; i < nodeCount; ++i) {
        const std::string where = "ponto " + std::to_string(i);
        Node node;
        node.pos.x = c.f32();
        node.pos.y = c.f32();
        node.pos.z = c.f32();

        int32_t count[5];
        for (int32_t& v : count) v = c.i32();
        bool markers = true;
        for (int k = 0; k < 5; ++k) markers = (c.i32() == -1) && markers;
        for (int k = 0; k < 5; ++k) markers = (c.i32() == 0) && markers;
        if (!c.ok()) return fail("arquivo cortado no " + where);
        if (!markers) return fail("formato inesperado no " + where);
        for (int32_t v : count)
            if (v < 0 || v > kMaxPerNode) return fail("contagem inválida no " + where);

        for (int32_t k = 0; k < count[4]; ++k) {
            const int32_t building = c.i32();
            const int32_t connection = c.i32();
            c.i32();
            if (k == 0) { node.building = building; node.connection = connection; }
        }
        for (int32_t k = 0; k < count[0]; ++k) c.i32();   // vizinhos: deduzidos dos canos
        for (int32_t k = 0; k < count[1]; ++k) node.pipes.push_back(c.i32());
        for (int32_t k = 0; k < count[2]; ++k) c.i32();   // quantidade de segmentos
        for (int32_t k = 0; k < count[3]; ++k) c.f32();   // distâncias
        if (!c.ok()) return fail("arquivo cortado no " + where);

        for (int32_t p : node.pipes) {
            if (p < 0 || p >= pipeCount) return fail(where + " cita cano inexistente");
            Pipe& pipe = out.net.pipes[static_cast<size_t>(p)];
            if (pipe.a < 0) pipe.a = i;
            else if (pipe.b < 0) pipe.b = i;
            else return fail("cano " + std::to_string(p) + " com mais de duas pontas");
        }
        out.net.nodes.push_back(std::move(node));
    }

    if (auto problem = validate(out.net)) return fail(*problem);
    out.pipesOffset = c.offset();
    return {std::move(out), {}};
}

}  // namespace esgoto
