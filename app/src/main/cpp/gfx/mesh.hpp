#pragma once

#include "core/math.hpp"
#include <GLES3/gl32.h>
#include <vector>
#include <cstdint>

namespace sp {

struct Vertex {
    Vec3 pos;
    Vec3 normal;
    Vec4 tangent; // xyz = tangent, w = handedness (+1 / -1)
    Vec2 uv;
    Vec4 color;   // rgb = vertex color multiplier, a = AO / emissive mask
};

struct MeshData {
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;

    void clear() {
        vertices.clear();
        indices.clear();
    }

    void computeTangents();
};

class Mesh {
public:
    Mesh() = default;
    ~Mesh() { destroy(); }

    Mesh(const Mesh&) = delete;
    Mesh& operator=(const Mesh&) = delete;
    Mesh(Mesh&& o) noexcept;
    Mesh& operator=(Mesh&& o) noexcept;

    void upload(const MeshData& data, bool dynamic = false);
    void updateVertices(const std::vector<Vertex>& vertices);
    void draw() const;
    void destroy();

    bool valid() const { return vao_ != 0 && indexCount_ > 0; }
    uint32_t indexCount() const { return indexCount_; }

private:
    GLuint vao_ = 0;
    GLuint vbo_ = 0;
    GLuint ebo_ = 0;
    uint32_t indexCount_ = 0;
    uint32_t vertexCapacity_ = 0;
};

} // namespace sp
