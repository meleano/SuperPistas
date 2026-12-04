#pragma once

#include "core/math.hpp"
#include <GLES3/gl32.h>
#include <vector>

namespace sp {

struct Particle {
    Vec3 pos;
    Vec3 vel;
    Vec4 color; // RGB can exceed 1.0 (HDR for Bloom!)
    float size = 0.4f;
    float age = 0.0f;
    float life = 0.4f;
    float gravity = 0.0f;
    bool active = false;
};

class ParticleSystem {
public:
    static constexpr size_t kMaxParticles = 512;

    void init(GLuint particleProgram);
    void destroy();
    void clear();

    void emit(const Vec3& pos, const Vec3& vel, const Vec4& hdrColor,
              float size, float life, float gravity = 0.0f);

    void emitBoostExhaust(const Vec3& leftPipe, const Vec3& rightPipe, const Vec3& carFwd, const Vec3& carVel, float intensity);
    void emitDriftSmoke(const Vec3& rearL, const Vec3& rearR, const Vec3& carUp, bool onIce);
    void emitSparks(const Vec3& contactPos, const Vec3& normal, int count);
    void emitCheckpointBurst(const Vec3& pos, const Vec3& right, const Vec3& up, const Vec4& hdrColor);

    void update(float dt);
    void render(const Mat4& view, const Mat4& proj);

private:
    struct ParticleVert {
        Vec3 pos;
        Vec2 uv;
        Vec4 color;
    };

    float randRange(float lo, float hi);

    GLuint prog_ = 0;
    GLuint vao_ = 0;
    GLuint vbo_ = 0;
    uint32_t rng_ = 0xA511E9B3u;

    std::vector<Particle> pool_;
    size_t writeCursor_ = 0;
    std::vector<ParticleVert> verts_;
};

} // namespace sp
