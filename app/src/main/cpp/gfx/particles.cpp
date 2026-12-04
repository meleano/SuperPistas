#include "gfx/particles.hpp"
#include <cmath>

namespace sp {

float ParticleSystem::randRange(float lo, float hi) {
    uint32_t x = rng_;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    rng_ = x;
    float t = static_cast<float>(x & 0x00FFFFFFu) / 16777215.0f;
    return lo + (hi - lo) * t;
}

void ParticleSystem::init(GLuint particleProgram) {
    prog_ = particleProgram;
    pool_.assign(kMaxParticles, Particle{});
    verts_.reserve(kMaxParticles * 6);

    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(kMaxParticles * 6 * sizeof(ParticleVert)), nullptr, GL_DYNAMIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(ParticleVert), reinterpret_cast<void*>(0));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(ParticleVert), reinterpret_cast<void*>(12));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(ParticleVert), reinterpret_cast<void*>(20));
    glBindVertexArray(0);
}

void ParticleSystem::destroy() {
    if (vbo_) { glDeleteBuffers(1, &vbo_); vbo_ = 0; }
    if (vao_) { glDeleteVertexArrays(1, &vao_); vao_ = 0; }
    pool_.clear();
    verts_.clear();
}

void ParticleSystem::clear() {
    for (auto& p : pool_) p.active = false;
}

void ParticleSystem::emit(const Vec3& pos, const Vec3& vel, const Vec4& hdrColor,
                          float size, float life, float gravity) {
    if (pool_.empty()) return;
    Particle& p = pool_[writeCursor_];
    writeCursor_ = (writeCursor_ + 1) % kMaxParticles;
    p.pos = pos;
    p.vel = vel;
    p.color = hdrColor;
    p.size = size;
    p.age = 0.0f;
    p.life = std::max(0.05f, life);
    p.gravity = gravity;
    p.active = true;
}

void ParticleSystem::emitBoostExhaust(const Vec3& leftPipe, const Vec3& rightPipe,
                                      const Vec3& carFwd, const Vec3& carVel, float intensity) {
    for (const Vec3& pipe : {leftPipe, rightPipe}) {
        Vec3 jitter{randRange(-0.8f, 0.8f), randRange(-0.6f, 0.6f), randRange(-0.8f, 0.8f)};
        Vec3 v = carVel * 0.45f - carFwd * (16.0f + intensity * 14.0f) + jitter;
        // Core hot cyan-white transitions to fiery orange-gold
        bool hotCore = randRange(0.0f, 1.0f) > 0.45f;
        Vec4 col = hotCore
            ? Vec4{3.8f, 1.6f, 0.35f, 0.85f * intensity}
            : Vec4{0.45f, 2.6f, 4.2f, 0.85f * intensity};
        emit(pipe, v, col, 0.32f + intensity * 0.28f, randRange(0.11f, 0.22f), 0.0f);
    }
}

void ParticleSystem::emitDriftSmoke(const Vec3& rearL, const Vec3& rearR, const Vec3& carUp, bool onIce) {
    for (const Vec3& wheel : {rearL, rearR}) {
        Vec3 v = carUp * randRange(1.0f, 2.8f) + Vec3{randRange(-1.5f, 1.5f), 0.0f, randRange(-1.5f, 1.5f)};
        Vec4 col = onIce
            ? Vec4{0.55f, 1.35f, 1.85f, 0.42f}
            : Vec4{0.85f, 0.88f, 0.94f, 0.30f};
        emit(wheel, v, col, randRange(0.35f, 0.68f), randRange(0.28f, 0.48f), -1.0f);
    }
}

void ParticleSystem::emitSparks(const Vec3& contactPos, const Vec3& normal, int count) {
    for (int i = 0; i < count; ++i) {
        Vec3 dir = normalize(normal + Vec3{randRange(-0.9f, 0.9f), randRange(0.2f, 1.2f), randRange(-0.9f, 0.9f)});
        Vec3 v = dir * randRange(8.0f, 22.0f);
        Vec4 col{4.5f, 2.4f, 0.45f, 0.95f};
        emit(contactPos, v, col, randRange(0.14f, 0.26f), randRange(0.20f, 0.42f), 18.0f);
    }
}

void ParticleSystem::emitCheckpointBurst(const Vec3& pos, const Vec3& right, const Vec3& up, const Vec4& hdrColor) {
    for (int i = 0; i < 22; ++i) {
        float a = static_cast<float>(i) / 22.0f * kTwoPi;
        Vec3 radial = right * std::cos(a) + up * std::sin(a);
        emit(pos + radial * 1.4f, radial * randRange(8.0f, 15.0f), hdrColor, randRange(0.25f, 0.45f), randRange(0.32f, 0.55f), 0.0f);
    }
}

void ParticleSystem::update(float dt) {
    for (auto& p : pool_) {
        if (!p.active) continue;
        p.age += dt;
        if (p.age >= p.life) {
            p.active = false;
            continue;
        }
        p.vel.y -= p.gravity * dt;
        p.pos += p.vel * dt;
    }
}

void ParticleSystem::render(const Mat4& view, const Mat4& proj) {
    if (!prog_ || !vao_) return;

    // Extract camera right & up vectors directly from view matrix rows
    Vec3 camRight{view.at(0, 0), view.at(1, 0), view.at(2, 0)};
    Vec3 camUp{view.at(0, 1), view.at(1, 1), view.at(2, 1)};

    verts_.clear();
    for (const auto& p : pool_) {
        if (!p.active) continue;
        float t = saturate(p.age / p.life);
        float alpha = p.color.w * (1.0f - t) * (1.0f - t);
        float s = p.size * (1.0f + t * 0.75f);
        Vec4 c{p.color.x, p.color.y, p.color.z, alpha};

        Vec3 p0 = p.pos - camRight * s - camUp * s;
        Vec3 p1 = p.pos + camRight * s - camUp * s;
        Vec3 p2 = p.pos + camRight * s + camUp * s;
        Vec3 p3 = p.pos - camRight * s + camUp * s;

        verts_.push_back({p0, {0, 0}, c});
        verts_.push_back({p1, {1, 0}, c});
        verts_.push_back({p2, {1, 1}, c});
        verts_.push_back({p0, {0, 0}, c});
        verts_.push_back({p2, {1, 1}, c});
        verts_.push_back({p3, {0, 1}, c});
    }

    if (verts_.empty()) return;

    Mat4 vp = proj * view;
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE); // Additive HDR glow!

    glUseProgram(prog_);
    glUniformMatrix4fv(glGetUniformLocation(prog_, "uViewProj"), 1, GL_FALSE, vp.data());

    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferSubData(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(verts_.size() * sizeof(ParticleVert)), verts_.data());
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(verts_.size()));
    glBindVertexArray(0);

    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
    glEnable(GL_CULL_FACE);
}

} // namespace sp
