#include "world/stadium.hpp"
#include <cmath>

namespace sp {

namespace {

void pushQuad(MeshData& md, const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d,
              Vec2 uvA, Vec2 uvB, Vec2 uvC, Vec2 uvD, const Vec4& col = {1, 1, 1, 1}) {
    Vec3 n = normalize(cross(b - a, c - a));
    uint32_t base = static_cast<uint32_t>(md.vertices.size());
    md.vertices.push_back({a, n, {1, 0, 0, 1}, uvA, col});
    md.vertices.push_back({b, n, {1, 0, 0, 1}, uvB, col});
    md.vertices.push_back({c, n, {1, 0, 0, 1}, uvC, col});
    md.vertices.push_back({d, n, {1, 0, 0, 1}, uvD, col});
    md.indices.push_back(base + 0); md.indices.push_back(base + 1); md.indices.push_back(base + 2);
    md.indices.push_back(base + 0); md.indices.push_back(base + 2); md.indices.push_back(base + 3);
}

void pushBox(MeshData& md, const Vec3& c, const Vec3& h, const Vec4& col = {1, 1, 1, 1}) {
    Vec3 mn = c - h, mx = c + h;
    pushQuad(md, {mn.x, mn.y, mx.z}, {mx.x, mn.y, mx.z}, {mx.x, mx.y, mx.z}, {mn.x, mx.y, mx.z}, {0,0},{1,0},{1,1},{0,1}, col);
    pushQuad(md, {mx.x, mn.y, mn.z}, {mn.x, mn.y, mn.z}, {mn.x, mx.y, mn.z}, {mx.x, mx.y, mn.z}, {0,0},{1,0},{1,1},{0,1}, col);
    pushQuad(md, {mx.x, mn.y, mx.z}, {mx.x, mn.y, mn.z}, {mx.x, mx.y, mn.z}, {mx.x, mx.y, mx.z}, {0,0},{1,0},{1,1},{0,1}, col);
    pushQuad(md, {mn.x, mn.y, mn.z}, {mn.x, mn.y, mx.z}, {mn.x, mx.y, mx.z}, {mn.x, mx.y, mn.z}, {0,0},{1,0},{1,1},{0,1}, col);
    pushQuad(md, {mn.x, mx.y, mx.z}, {mx.x, mx.y, mx.z}, {mx.x, mx.y, mn.z}, {mn.x, mx.y, mn.z}, {0,0},{1,0},{1,1},{0,1}, col);
    pushQuad(md, {mn.x, mn.y, mn.z}, {mx.x, mn.y, mn.z}, {mx.x, mn.y, mx.z}, {mn.x, mn.y, mx.z}, {0,0},{1,0},{1,1},{0,1}, col);
}

} // namespace

void Stadium::init() {
    // 1. Expansive mowed stadium turf floor (y = 0)
    {
        MeshData md;
        constexpr float R = 520.0f;
        pushQuad(md,
                 {-R, 0.0f,  R}, { R, 0.0f,  R},
                 { R, 0.0f, -R}, {-R, 0.0f, -R},
                 {0, 0}, {32, 0}, {32, 32}, {0, 32},
                 {1, 1, 1, 1});
        md.computeTangents();
        groundMesh_.upload(md);
    }

    // 2. Architectural Stadium Bowl Perimeter (32-sided terraced concrete grandstands)
    {
        MeshData wallMd;
        MeshData accentMd;
        constexpr int N = 32;
        constexpr float rInner = 340.0f;
        constexpr float rMid   = 370.0f;
        constexpr float rOuter = 405.0f;
        constexpr float hLower = 18.0f;
        constexpr float hUpper = 46.0f;

        for (int i = 0; i < N; ++i) {
            float a0 = static_cast<float>(i) / N * kTwoPi;
            float a1 = static_cast<float>(i + 1) / N * kTwoPi;
            Vec2 d0{std::cos(a0), std::sin(a0)};
            Vec2 d1{std::cos(a1), std::sin(a1)};

            // Lower retaining wall facing inward
            pushQuad(wallMd,
                     {d1.x * rInner, 0.0f, d1.y * rInner},
                     {d0.x * rInner, 0.0f, d0.y * rInner},
                     {d0.x * rInner, hLower, d0.y * rInner},
                     {d1.x * rInner, hLower, d1.y * rInner},
                     {0, 0}, {4, 0}, {4, 1}, {0, 1}, {0.9f, 0.92f, 0.95f, 1.0f});

            // Sloped tiered seating bowl
            pushQuad(wallMd,
                     {d1.x * rInner, hLower, d1.y * rInner},
                     {d0.x * rInner, hLower, d0.y * rInner},
                     {d0.x * rMid, hUpper, d0.y * rMid},
                     {d1.x * rMid, hUpper, d1.y * rMid},
                     {0, 0}, {4, 0}, {4, 2}, {0, 2}, {0.72f, 0.77f, 0.85f, 1.0f});

            // Upper roof canopy lip
            pushQuad(wallMd,
                     {d1.x * rMid, hUpper, d1.y * rMid},
                     {d0.x * rMid, hUpper, d0.y * rMid},
                     {d0.x * rOuter, hUpper + 4.0f, d0.y * rOuter},
                     {d1.x * rOuter, hUpper + 4.0f, d1.y * rOuter},
                     {0, 0}, {4, 0}, {4, 1}, {0, 1}, {0.95f, 0.96f, 0.98f, 1.0f});

            // Vibrant Trackmania/Hot-Wheels stadium banner band
            pushQuad(accentMd,
                     {d1.x * (rInner - 0.5f), hLower - 2.6f, d1.y * (rInner - 0.5f)},
                     {d0.x * (rInner - 0.5f), hLower - 2.6f, d0.y * (rInner - 0.5f)},
                     {d0.x * (rInner - 0.5f), hLower - 0.2f, d0.y * (rInner - 0.5f)},
                     {d1.x * (rInner - 0.5f), hLower - 0.2f, d1.y * (rInner - 0.5f)},
                     {0, 0}, {1, 0}, {1, 1}, {0, 1},
                     (i % 2 == 0) ? Vec4{1.0f, 0.36f, 0.08f, 1.0f} : Vec4{0.08f, 0.76f, 0.98f, 1.0f});
        }
        wallMd.computeTangents();
        accentMd.computeTangents();
        bowlWallMesh_.upload(wallMd);
        accentRingMesh_.upload(accentMd);
    }

    // 3. Eight Tall Stadium Pylon Floodlight Towers for speed parallax
    {
        MeshData pylonMd;
        MeshData lightMd;
        constexpr int kTowers = 8;
        constexpr float rTower = 355.0f;
        for (int i = 0; i < kTowers; ++i) {
            float a = static_cast<float>(i) / kTowers * kTwoPi + 0.2f;
            Vec3 pos{std::cos(a) * rTower, 0.0f, std::sin(a) * rTower};
            pushBox(pylonMd, {pos.x, 42.0f, pos.z}, {2.6f, 42.0f, 2.6f}, {0.85f, 0.88f, 0.92f, 1.0f});
            pushBox(pylonMd, {pos.x, 86.0f, pos.z}, {8.5f, 4.0f, 8.5f}, {0.18f, 0.22f, 0.28f, 1.0f});
            pushBox(lightMd, {pos.x * 0.98f, 85.0f, pos.z * 0.98f}, {6.0f, 2.6f, 6.0f}, {1.0f, 0.98f, 0.92f, 1.0f});
        }
        pylonMd.computeTangents();
        lightMd.computeTangents();
        towersMesh_.upload(pylonMd);
        towerLightsMesh_.upload(lightMd);
    }
}

void Stadium::destroy() {
    groundMesh_.destroy();
    bowlWallMesh_.destroy();
    accentRingMesh_.destroy();
    towersMesh_.destroy();
    towerLightsMesh_.destroy();
}

void Stadium::submit(Renderer& renderer) const {
    auto& tex = renderer.textures();

    Material grassMat;
    grassMat.baseColor = {1.0f, 1.0f, 1.0f, 1.0f};
    grassMat.roughness = 0.95f;
    grassMat.textures = &tex.stadiumGrass;
    grassMat.castShadow = false;
    renderer.submit({&groundMesh_, Mat4::identity(), grassMat});

    Material wallMat;
    wallMat.baseColor = {0.95f, 0.96f, 0.98f, 1.0f};
    wallMat.roughness = 0.85f;
    wallMat.textures = &tex.concrete;
    wallMat.castShadow = false;
    renderer.submit({&bowlWallMesh_, Mat4::identity(), wallMat});

    Material accentMat;
    accentMat.baseColor = {1.0f, 1.0f, 1.0f, 1.0f};
    accentMat.emissiveColor = {0.35f, 0.22f, 0.12f};
    accentMat.roughness = 0.25f;
    accentMat.metallic = 0.3f;
    accentMat.castShadow = false;
    renderer.submit({&accentRingMesh_, Mat4::identity(), accentMat});

    Material pylonMat;
    pylonMat.baseColor = {0.82f, 0.85f, 0.90f, 1.0f};
    pylonMat.roughness = 0.38f;
    pylonMat.metallic = 0.65f;
    pylonMat.castShadow = false;
    renderer.submit({&towersMesh_, Mat4::identity(), pylonMat});

    Material lightMat;
    lightMat.baseColor = {1.0f, 0.98f, 0.94f, 1.0f};
    lightMat.emissiveColor = {3.2f, 3.0f, 2.6f};
    lightMat.castShadow = false;
    renderer.submit({&towerLightsMesh_, Mat4::identity(), lightMat});
}

} // namespace sp
