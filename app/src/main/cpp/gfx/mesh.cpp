#include "gfx/mesh.hpp"
#include <cstddef>

namespace sp {

void MeshData::computeTangents() {
    std::vector<Vec3> tan1(vertices.size(), Vec3{0, 0, 0});
    std::vector<Vec3> tan2(vertices.size(), Vec3{0, 0, 0});

    for (size_t i = 0; i + 2 < indices.size(); i += 3) {
        uint32_t i0 = indices[i];
        uint32_t i1 = indices[i + 1];
        uint32_t i2 = indices[i + 2];
        const auto& v0 = vertices[i0];
        const auto& v1 = vertices[i1];
        const auto& v2 = vertices[i2];

        Vec3 e1 = v1.pos - v0.pos;
        Vec3 e2 = v2.pos - v0.pos;
        float du1 = v1.uv.x - v0.uv.x;
        float dv1 = v1.uv.y - v0.uv.y;
        float du2 = v2.uv.x - v0.uv.x;
        float dv2 = v2.uv.y - v0.uv.y;

        float denom = du1 * dv2 - du2 * dv1;
        if (std::fabs(denom) < 1e-7f) continue;
        float r = 1.0f / denom;

        Vec3 sdir = (e1 * dv2 - e2 * dv1) * r;
        Vec3 tdir = (e2 * du1 - e1 * du2) * r;

        tan1[i0] += sdir; tan1[i1] += sdir; tan1[i2] += sdir;
        tan2[i0] += tdir; tan2[i1] += tdir; tan2[i2] += tdir;
    }

    for (size_t i = 0; i < vertices.size(); ++i) {
        Vec3 n = normalize(vertices[i].normal);
        Vec3 t = tan1[i];
        if (lengthSq(t) < 1e-6f) {
            Vec3 fallback = (std::fabs(n.y) < 0.9f) ? Vec3{0, 1, 0} : Vec3{1, 0, 0};
            t = normalize(cross(fallback, n));
            vertices[i].tangent = Vec4(t, 1.0f);
        } else {
            // Gram-Schmidt orthogonalize
            t = normalize(t - n * dot(n, t));
            float w = (dot(cross(n, t), tan2[i]) < 0.0f) ? -1.0f : 1.0f;
            vertices[i].tangent = Vec4(t, w);
        }
    }
}

Mesh::Mesh(Mesh&& o) noexcept
    : vao_(o.vao_), vbo_(o.vbo_), ebo_(o.ebo_), indexCount_(o.indexCount_), vertexCapacity_(o.vertexCapacity_) {
    o.vao_ = o.vbo_ = o.ebo_ = 0;
    o.indexCount_ = o.vertexCapacity_ = 0;
}

Mesh& Mesh::operator=(Mesh&& o) noexcept {
    if (this != &o) {
        destroy();
        vao_ = o.vao_; vbo_ = o.vbo_; ebo_ = o.ebo_;
        indexCount_ = o.indexCount_; vertexCapacity_ = o.vertexCapacity_;
        o.vao_ = o.vbo_ = o.ebo_ = 0;
        o.indexCount_ = o.vertexCapacity_ = 0;
    }
    return *this;
}

void Mesh::upload(const MeshData& data, bool dynamic) {
    destroy();
    if (data.vertices.empty() || data.indices.empty()) return;

    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);
    glGenBuffers(1, &ebo_);

    glBindVertexArray(vao_);

    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(data.vertices.size() * sizeof(Vertex)),
                 data.vertices.data(),
                 dynamic ? GL_DYNAMIC_DRAW : GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(data.indices.size() * sizeof(uint32_t)),
                 data.indices.data(),
                 GL_STATIC_DRAW);

    // layout(location = 0) vec3 pos
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, pos)));

    // layout(location = 1) vec3 normal
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, normal)));

    // layout(location = 2) vec4 tangent
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, tangent)));

    // layout(location = 3) vec2 uv
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, uv)));

    // layout(location = 4) vec4 color
    glEnableVertexAttribArray(4);
    glVertexAttribPointer(4, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, color)));

    glBindVertexArray(0);

    indexCount_ = static_cast<uint32_t>(data.indices.size());
    vertexCapacity_ = static_cast<uint32_t>(data.vertices.size());
}

void Mesh::updateVertices(const std::vector<Vertex>& vertices) {
    if (!vbo_ || vertices.empty()) return;
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    if (vertices.size() <= vertexCapacity_) {
        glBufferSubData(GL_ARRAY_BUFFER, 0,
                        static_cast<GLsizeiptr>(vertices.size() * sizeof(Vertex)),
                        vertices.data());
    } else {
        glBufferData(GL_ARRAY_BUFFER,
                     static_cast<GLsizeiptr>(vertices.size() * sizeof(Vertex)),
                     vertices.data(), GL_DYNAMIC_DRAW);
        vertexCapacity_ = static_cast<uint32_t>(vertices.size());
    }
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void Mesh::draw() const {
    if (!vao_ || indexCount_ == 0) return;
    glBindVertexArray(vao_);
    glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(indexCount_), GL_UNSIGNED_INT, nullptr);
    glBindVertexArray(0);
}

void Mesh::destroy() {
    if (ebo_) { glDeleteBuffers(1, &ebo_); ebo_ = 0; }
    if (vbo_) { glDeleteBuffers(1, &vbo_); vbo_ = 0; }
    if (vao_) { glDeleteVertexArrays(1, &vao_); vao_ = 0; }
    indexCount_ = 0;
    vertexCapacity_ = 0;
}

} // namespace sp
