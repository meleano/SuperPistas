#include "world/track_mesh_gen.hpp"
#include "core/log.hpp"
#include <cmath>

namespace sp {

namespace {

void addTriCollision(std::vector<CollisionTri>& out, const Vec3& a, const Vec3& b, const Vec3& c, SurfaceType surf) {
    Vec3 e1 = b - a;
    Vec3 e2 = c - a;
    Vec3 cr = cross(e1, e2);
    if (lengthSq(cr) < 1e-8f) return;
    CollisionTri tri;
    tri.v0 = a;
    tri.v1 = b;
    tri.v2 = c;
    tri.normal = normalize(cr);
    tri.minB = minVec(a, minVec(b, c));
    tri.maxB = maxVec(a, maxVec(b, c));
    tri.surface = surf;
    out.push_back(tri);
}

void addQuadCollision(std::vector<CollisionTri>& out, const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d, SurfaceType surf) {
    addTriCollision(out, a, b, c, surf);
    addTriCollision(out, a, c, d, surf);
}

void pushRibbonQuad(MeshData& md,
                    const Vec3& p00, const Vec3& p10, const Vec3& p11, const Vec3& p01,
                    const Vec3& n0, const Vec3& n1,
                    Vec2 uv00, Vec2 uv10, Vec2 uv11, Vec2 uv01,
                    const Vec4& col = {1, 1, 1, 1}) {
    uint32_t base = static_cast<uint32_t>(md.vertices.size());
    md.vertices.push_back({p00, n0, {1, 0, 0, 1}, uv00, col});
    md.vertices.push_back({p10, n0, {1, 0, 0, 1}, uv10, col});
    md.vertices.push_back({p11, n1, {1, 0, 0, 1}, uv11, col});
    md.vertices.push_back({p01, n1, {1, 0, 0, 1}, uv01, col});
    md.indices.push_back(base + 0); md.indices.push_back(base + 1); md.indices.push_back(base + 2);
    md.indices.push_back(base + 0); md.indices.push_back(base + 2); md.indices.push_back(base + 3);
}

void pushFlatQuad(MeshData& md,
                  const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d,
                  Vec2 uvA, Vec2 uvB, Vec2 uvC, Vec2 uvD,
                  const Vec4& col = {1, 1, 1, 1}) {
    Vec3 n = normalize(cross(b - a, c - a));
    uint32_t base = static_cast<uint32_t>(md.vertices.size());
    md.vertices.push_back({a, n, {1, 0, 0, 1}, uvA, col});
    md.vertices.push_back({b, n, {1, 0, 0, 1}, uvB, col});
    md.vertices.push_back({c, n, {1, 0, 0, 1}, uvC, col});
    md.vertices.push_back({d, n, {1, 0, 0, 1}, uvD, col});
    md.indices.push_back(base + 0); md.indices.push_back(base + 1); md.indices.push_back(base + 2);
    md.indices.push_back(base + 0); md.indices.push_back(base + 2); md.indices.push_back(base + 3);
}

void pushOrientedBox(MeshData& md, const Vec3& center,
                     const Vec3& right, const Vec3& up, const Vec3& fwd,
                     const Vec3& halfExtents, const Vec4& col = {1, 1, 1, 1},
                     std::vector<CollisionTri>* colOut = nullptr, SurfaceType colSurf = SurfaceType::Solid) {
    auto pt = [&](float sx, float sy, float sz) {
        return center + right * (sx * halfExtents.x) + up * (sy * halfExtents.y) + fwd * (sz * halfExtents.z);
    };
    Vec3 p000 = pt(-1,-1,-1), p100 = pt( 1,-1,-1), p110 = pt( 1, 1,-1), p010 = pt(-1, 1,-1);
    Vec3 p001 = pt(-1,-1, 1), p101 = pt( 1,-1, 1), p111 = pt( 1, 1, 1), p011 = pt(-1, 1, 1);

    pushFlatQuad(md, p101, p001, p011, p111, {0,0},{1,0},{1,1},{0,1}, col);
    pushFlatQuad(md, p000, p100, p110, p010, {0,0},{1,0},{1,1},{0,1}, col);
    pushFlatQuad(md, p100, p101, p111, p110, {0,0},{1,0},{1,1},{0,1}, col);
    pushFlatQuad(md, p001, p000, p010, p011, {0,0},{1,0},{1,1},{0,1}, col);
    pushFlatQuad(md, p010, p110, p111, p011, {0,0},{1,0},{1,1},{0,1}, col);
    pushFlatQuad(md, p001, p101, p100, p000, {0,0},{1,0},{1,1},{0,1}, col);

    if (colOut) {
        addQuadCollision(*colOut, p101, p001, p011, p111, colSurf);
        addQuadCollision(*colOut, p000, p100, p110, p010, colSurf);
        addQuadCollision(*colOut, p100, p101, p111, p110, colSurf);
        addQuadCollision(*colOut, p001, p000, p010, p011, colSurf);
        addQuadCollision(*colOut, p010, p110, p111, p011, colSurf);
        addQuadCollision(*colOut, p001, p101, p100, p000, colSurf);
    }
}

void addPillar(MeshData& concreteMd, std::vector<CollisionTri>& colOut,
               const Vec3& topCenter, const Vec3& right, const Vec3& fwd, float roadWidth) {
    float h = topCenter.y - 1.45f;
    if (h < 1.5f) return;
    float offset = roadWidth * 0.30f;
    for (float side : {-1.0f, 1.0f}) {
        Vec3 c = topCenter + right * (side * offset);
        Vec3 colCenter{c.x, h * 0.5f, c.z};
        pushOrientedBox(concreteMd, colCenter, right, {0, 1, 0}, fwd, {0.82f, h * 0.5f, 1.05f}, {0.86f, 0.88f, 0.91f, 1.0f}, &colOut, SurfaceType::Solid);
        pushOrientedBox(concreteMd, {c.x, 0.55f, c.z}, right, {0, 1, 0}, fwd, {1.30f, 0.55f, 1.50f}, {0.72f, 0.75f, 0.79f, 1.0f}, &colOut, SurfaceType::Solid);
    }
    // Tucked safely beneath the road deck so it never pokes through sloped decks
    pushOrientedBox(concreteMd, {topCenter.x, topCenter.y - 1.45f, topCenter.z},
                    right, {0, 1, 0}, fwd, {roadWidth * 0.44f, 0.40f, 0.85f}, {0.82f, 0.85f, 0.89f, 1.0f}, &colOut, SurfaceType::Solid);
}

void addStartGantry(MeshData& frameMd, MeshData& glowMd, std::vector<CollisionTri>& colOut,
                    const Vec3& pos, const Vec3& right, const Vec3& up, const Vec3& fwd,
                    float roadWidth, const Vec4& glowColor) {
    // Tall high-clearance Start arch positioned cleanly outside the guardrails (overhead beam is visual-only)
    float hw = roadWidth * 0.5f + 1.65f;
    float archH = 10.2f;
    pushOrientedBox(frameMd, pos - right * hw + up * (archH * 0.5f), right, up, fwd, {0.55f, archH * 0.5f, 0.85f}, {0.20f, 0.24f, 0.30f, 1.0f}, &colOut, SurfaceType::Solid);
    pushOrientedBox(frameMd, pos + right * hw + up * (archH * 0.5f), right, up, fwd, {0.55f, archH * 0.5f, 0.85f}, {0.20f, 0.24f, 0.30f, 1.0f}, &colOut, SurfaceType::Solid);
    pushOrientedBox(frameMd, pos + up * (archH + 0.35f), right, up, fwd, {hw + 0.6f, 0.52f, 0.85f}, {0.16f, 0.20f, 0.26f, 1.0f});
    pushOrientedBox(glowMd, pos + up * (archH - 0.15f), right, up, fwd, {hw - 0.3f, 0.22f, 0.35f}, glowColor);
    pushOrientedBox(glowMd, pos - right * (hw - 0.55f) + up * (archH * 0.48f), right, up, fwd, {0.14f, archH * 0.44f, 0.28f}, glowColor);
    pushOrientedBox(glowMd, pos + right * (hw - 0.55f) + up * (archH * 0.48f), right, up, fwd, {0.14f, archH * 0.44f, 0.28f}, glowColor);
}

void addOpenGate(MeshData& frameMd, MeshData& glowMd, std::vector<CollisionTri>& colOut,
                 const Vec3& pos, const Vec3& right, const Vec3& up, const Vec3& fwd,
                 float roadWidth, const Vec4& glowColor, bool isFinish) {
    // Open-sky twin beacon pylons: ZERO overhead horizontal crossbeam so jumps & sightlines are 100% unobstructed!
    float hw = roadWidth * 0.5f + 1.65f;
    float towerH = isFinish ? 10.5f : 8.5f;
    for (float side : {-1.0f, 1.0f}) {
        Vec3 base = pos + right * (side * hw);
        // Sculpted outer metallic pylon (outside guardrails)
        pushOrientedBox(frameMd, base + up * (towerH * 0.5f), right, up, fwd,
                        {0.52f, towerH * 0.5f, 0.82f}, {0.20f, 0.24f, 0.30f, 1.0f}, &colOut, SurfaceType::Solid);
        // Top cantilevered light-wing cap (visual-only, stays outside driving lane)
        pushOrientedBox(frameMd, base - right * (side * 0.55f) + up * (towerH + 0.25f), right, up, fwd,
                        {1.05f, 0.34f, 0.72f}, {0.16f, 0.20f, 0.26f, 1.0f});
        // Tall glowing vertical beacon strip facing the track
        pushOrientedBox(glowMd, base - right * (side * 0.56f) + up * (towerH * 0.50f), right, up, fwd,
                        {0.16f, towerH * 0.46f, 0.32f}, glowColor);
        // Top wing glowing tip
        pushOrientedBox(glowMd, base - right * (side * 0.95f) + up * (towerH - 0.08f), right, up, fwd,
                        {0.55f, 0.18f, 0.34f}, glowColor);
    }
    // Flush luminous threshold strip embedded along road surface (visual-only)
    pushOrientedBox(glowMd, pos + up * 0.04f, right, up, fwd,
                    {roadWidth * 0.50f, 0.035f, isFinish ? 0.85f : 0.48f}, glowColor);
}

void addStuntJumpRing(MeshData& frameMd, MeshData& glowMd,
                      const Vec3& center, const Vec3& right, const Vec3& up, const Vec3& fwd,
                      float radius) {
    constexpr int segs = 24;
    for (int i = 0; i < segs; ++i) {
        float a0 = static_cast<float>(i) / segs * kTwoPi;
        float a1 = static_cast<float>(i + 1) / segs * kTwoPi;
        float am = 0.5f * (a0 + a1);
        float segLen = radius * (kTwoPi / segs) * 0.54f;

        Vec3 radDir = right * std::cos(am) + up * std::sin(am);
        Vec3 tanDir = -right * std::sin(am) + up * std::cos(am);
        Vec3 pFrame = center + radDir * (radius + 0.45f);
        Vec3 pGlow  = center + radDir * (radius - 0.05f);

        pushOrientedBox(frameMd, pFrame, radDir, tanDir, fwd, {0.35f, segLen, 0.65f}, {0.22f, 0.26f, 0.32f, 1.0f});
        pushOrientedBox(glowMd,  pGlow,  radDir, tanDir, fwd, {0.18f, segLen, 0.35f}, {1.0f, 0.48f, 0.08f, 1.0f});
    }
}

void addTubeRib(MeshData& frameMd, MeshData& glowMd, const TrackNode& n) {
    constexpr int segs = 12;
    float radius = n.width * 0.5f + 0.85f;
    for (int i = 0; i < segs; ++i) {
        float a0 = static_cast<float>(i) / segs * kPi;
        float a1 = static_cast<float>(i + 1) / segs * kPi;
        float am = 0.5f * (a0 + a1);
        float segLen = radius * (kPi / segs) * 0.56f;

        Vec3 radDir = n.right * std::cos(am) + n.up * std::sin(am);
        Vec3 tanDir = -n.right * std::sin(am) + n.up * std::cos(am);
        Vec3 pFrame = n.pos + radDir * (radius + 0.35f);
        Vec3 pGlow  = n.pos + radDir * (radius - 0.06f);

        pushOrientedBox(frameMd, pFrame, radDir, tanDir, n.forward, {0.28f, segLen, 0.50f}, {0.20f, 0.25f, 0.32f, 1.0f});
        if (i >= 2 && i <= segs - 3) {
            pushOrientedBox(glowMd, pGlow, radDir, tanDir, n.forward, {0.12f, segLen * 0.85f, 0.22f}, {0.12f, 0.88f, 1.0f, 1.0f});
        }
    }
}

struct RibbonCursor {
    Vec3 pos{0, 6.0f, 120.0f};
    float yaw = 0.0f;
    float pitch = 0.0f;
    float bank = 0.0f;
    float width = 14.5f;
    float vDist = 0.0f;

    std::vector<TrackNode> nodes;

    void computeFrame(float yw, float pt, float bk, Vec3& fwd, Vec3& right, Vec3& up) const {
        float cp = std::cos(pt), sp = std::sin(pt);
        float sy = std::sin(yw), cy = std::cos(yw);
        fwd = normalize(Vec3{sy * cp, sp, -cy * cp});
        Vec3 flatRight = normalize(cross(fwd, Vec3{0, 1, 0}));
        Vec3 up0 = normalize(cross(flatRight, fwd));
        float cb = std::cos(bk), sb = std::sin(bk);
        right = normalize(flatRight * cb - up0 * sb);
        up    = normalize(flatRight * sb + up0 * cb);
    }

    void emitNode(SurfaceType surf, bool leftWall = true, bool rightWall = true,
                  bool isGap = false, bool isTube = false, bool noPillars = false) {
        TrackNode n;
        n.pos = pos;
        computeFrame(yaw, pitch, bank, n.forward, n.right, n.up);
        n.width = width;
        n.surface = surf;
        n.leftWall = leftWall;
        n.rightWall = rightWall;
        n.isGap = isGap;
        n.isTube = isTube;
        n.suppressPillars = noPillars;
        n.vCoord = vDist / 12.0f;
        nodes.push_back(n);
    }

    void addSegment(int steps, float totalLen,
                    float deltaYawDeg, float targetPitchDeg, float targetBankDeg, float targetWidth,
                    SurfaceType surf, bool leftWall = true, bool rightWall = true, bool isTube = false,
                    bool noPillars = false) {
        float startYaw = yaw;
        float startPitch = pitch;
        float startBank = bank;
        float startWidth = width;
        float endYaw = startYaw + radians(deltaYawDeg);
        float endPitch = radians(targetPitchDeg);
        float endBank = radians(targetBankDeg);
        float ds = totalLen / static_cast<float>(steps);

        for (int i = 1; i <= steps; ++i) {
            float t = static_cast<float>(i) / static_cast<float>(steps);
            float ts = t * t * (3.0f - 2.0f * t);

            yaw = lerpf(startYaw, endYaw, t);
            pitch = lerpf(startPitch, endPitch, ts);
            bank = lerpf(startBank, endBank, ts);
            width = lerpf(startWidth, targetWidth, ts);

            Vec3 fwd, r, u;
            computeFrame(yaw, pitch, bank, fwd, r, u);
            pos += fwd * ds;
            if (pos.y < 3.0f) pos.y = 3.0f;
            vDist += ds;
            emitNode(surf, leftWall, rightWall, false, isTube, noPillars);
        }
    }

    void addElevationRamp(int steps, float lengthHoriz, float deltaY, SurfaceType surf) {
        float startY = pos.y;
        float endY = std::max(3.0f, startY + deltaY);
        float actualDy = endY - startY;
        float ds = lengthHoriz / static_cast<float>(steps);
        Vec3 fwdHoriz{std::sin(yaw), 0.0f, -std::cos(yaw)};
        for (int i = 1; i <= steps; ++i) {
            float t = static_cast<float>(i) / static_cast<float>(steps);
            float ts = t * t * (3.0f - 2.0f * t);
            float dts = 6.0f * t * (1.0f - t);
            pitch = std::atan((actualDy * dts) / std::max(lengthHoriz, 1.0f));
            pos.x += fwdHoriz.x * ds;
            pos.z += fwdHoriz.z * ds;
            pos.y = startY + actualDy * ts;
            vDist += ds;
            emitNode(surf, true, true, false, false, false);
        }
        pitch = 0.0f;
    }

    void addBankedTurn(int steps, float radius, float angleDeg, float peakBankDeg,
                       float targetYDelta, SurfaceType surf, bool isWallride = false) {
        float totalLen = std::fabs(radians(angleDeg)) * radius;
        float startYaw = yaw;
        float endYaw = startYaw + radians(angleDeg);
        float startBank = bank;
        float peakBank = radians(peakBankDeg);
        float ds = totalLen / static_cast<float>(steps);
        float startY = pos.y;

        for (int i = 1; i <= steps; ++i) {
            float t = static_cast<float>(i) / static_cast<float>(steps);
            yaw = lerpf(startYaw, endYaw, t);
            float rampFrac = isWallride ? 0.30f : 0.25f;
            float bankEnv = smoothstep(0.0f, rampFrac, t) * (1.0f - smoothstep(1.0f - rampFrac, 1.0f, t));
            bank = lerpf(startBank, peakBank, bankEnv);

            float ySlope = (targetYDelta / std::max(totalLen, 1.0f));
            pitch = std::atan(ySlope * std::sin(t * kPi) * 1.57f);

            Vec3 fwd, r, u;
            computeFrame(yaw, 0.0f, bank, fwd, r, u);
            pos.x += fwd.x * ds;
            pos.z += fwd.z * ds;
            pos.y = std::max(3.0f, startY + targetYDelta * (t * t * (3.0f - 2.0f * t)));
            vDist += ds;
            emitNode(surf, true, true, false, false, isWallride);
        }
        pitch = 0.0f;
        bank = 0.0f;
    }

    void addVerticalLoop(int steps, float radius, float lateralOffset) {
        Vec3 entryPos = pos;
        Vec3 F0{std::sin(yaw), 0.0f, -std::cos(yaw)};
        Vec3 U0{0.0f, 1.0f, 0.0f};
        Vec3 R0 = normalize(cross(F0, U0));
        Vec3 center = entryPos + U0 * radius;

        Vec3 prevP = entryPos;
        for (int i = 1; i <= steps; ++i) {
            float t = static_cast<float>(i) / static_cast<float>(steps);
            float theta = t * kTwoPi;
            float latEase = t * t * (3.0f - 2.0f * t);
            float dLatDt  = 6.0f * t * (1.0f - t);

            Vec3 p = center
                   + F0 * (radius * std::sin(theta))
                   - U0 * (radius * std::cos(theta))
                   + R0 * (lateralOffset * latEase);

            Vec3 tanVec = F0 * (radius * kTwoPi * std::cos(theta))
                        + U0 * (radius * kTwoPi * std::sin(theta))
                        + R0 * (lateralOffset * dLatDt);
            Vec3 fwd = normalize(tanVec);
            Vec3 inwardUp = normalize(-F0 * std::sin(theta) + U0 * std::cos(theta));
            Vec3 right = normalize(cross(fwd, inwardUp));
            Vec3 up    = normalize(cross(right, fwd));

            vDist += length(p - prevP);
            prevP = p;

            TrackNode n;
            n.pos = p;
            n.forward = fwd;
            n.right = right;
            n.up = up;
            n.width = width;
            n.surface = (t <= 0.28f) ? SurfaceType::Boost : SurfaceType::Asphalt;
            n.leftWall = true;
            n.rightWall = true;
            n.isGap = false;
            n.isTube = (i % 6 == 0);
            n.suppressPillars = true;
            n.vCoord = vDist / 12.0f;
            nodes.push_back(n);
        }

        pos = prevP;
        pitch = 0.0f;
        bank = 0.0f;
    }

    void addJumpGap(float forwardDist, float deltaY, float landingPitchDeg, float landingWidth) {
        if (!nodes.empty()) {
            nodes.back().isGap = true;
        }
        Vec3 fwdHoriz{std::sin(yaw), 0.0f, -std::cos(yaw)};
        pos += fwdHoriz * forwardDist;
        pos.y = std::max(3.5f, pos.y + deltaY);
        pitch = radians(landingPitchDeg);
        bank = 0.0f;
        width = landingWidth;
        vDist += forwardDist;
        emitNode(SurfaceType::Asphalt, true, true, false, false, false);
    }

    struct HermiteMetrics {
        bool valid = false;
        float arcLen = 0.0f;
        float minRadius = 9999.0f;
        float maxSlope = 0.0f;
        float minY = 9999.0f;
        float maxStadiumR = 0.0f;
    };

    void addHermiteClose(const TrackNode& target, size_t existingNodeCount, HermiteMetrics* outMetrics = nullptr) {
        HermiteMetrics m{};
        Vec3 P0 = pos;
        Vec3 P1 = target.pos;
        Vec3 T0 = normalize(Vec3{std::sin(yaw), 0.0f, -std::cos(yaw)});
        Vec3 T1 = normalize(Vec3{target.forward.x, 0.0f, target.forward.z});
        float startW = width;
        float endW = target.width;

        float chord = length(P1 - P0);
        if (chord < 10.0f) {
            if (outMetrics) *outMetrics = m;
            return;
        }

        float align = clampf(dot(T0, T1), -1.0f, 1.0f);
        float hScale = lerpf(1.42f, 0.78f, (align + 1.0f) * 0.5f);
        float h = clampf(chord * hScale, 24.0f, 130.0f);
        Vec3 M0 = T0 * h;
        Vec3 M1 = T1 * h;

        int steps = std::clamp(static_cast<int>(std::round(chord * 0.42f)), 18, 68);
        Vec3 prevP = P0;
        m.valid = true;

        for (int i = 1; i <= steps; ++i) {
            float t = static_cast<float>(i) / static_cast<float>(steps);
            float t2 = t * t;
            float t3 = t2 * t;

            float h00 = 2.0f * t3 - 3.0f * t2 + 1.0f;
            float h10 = t3 - 2.0f * t2 + t;
            float h01 = -2.0f * t3 + 3.0f * t2;
            float h11 = t3 - t2;

            Vec3 p = P0 * h00 + M0 * h10 + P1 * h01 + M1 * h11;
            // Smooth zero-slope vertical elevation transition
            float tsY = 3.0f * t2 - 2.0f * t3;
            p.y = lerpf(P0.y, P1.y, tsY);

            float dh00 = 6.0f * t2 - 6.0f * t;
            float dh10 = 3.0f * t2 - 4.0f * t + 1.0f;
            float dh01 = -6.0f * t2 + 6.0f * t;
            float dh11 = 3.0f * t2 - 2.0f * t;
            Vec3 dp = P0 * dh00 + M0 * dh10 + P1 * dh01 + M1 * dh11;
            dp.y = (P1.y - P0.y) * (6.0f * t - 6.0f * t2);

            float ddh00 = 12.0f * t - 6.0f;
            float ddh10 = 6.0f * t - 4.0f;
            float ddh01 = -12.0f * t + 6.0f;
            float ddh11 = 6.0f * t - 2.0f;
            Vec3 ddp = P0 * ddh00 + M0 * ddh10 + P1 * ddh01 + M1 * ddh11;

            float horizSpd = std::sqrt(dp.x * dp.x + dp.z * dp.z);
            float fullSpd = length(dp);
            if (horizSpd < 1.5f || fullSpd < 1.5f) {
                m.valid = false;
                break;
            }

            float slope = std::fabs(dp.y) / horizSpd;
            float signedCurv = (dp.x * ddp.z - dp.z * ddp.x) / (horizSpd * horizSpd * horizSpd);
            float absCurv = std::fabs(signedCurv);
            float radius = (absCurv > 1e-5f) ? (1.0f / absCurv) : 9999.0f;

            float segD = length(p - prevP);
            m.arcLen += segD;
            m.minRadius = std::min(m.minRadius, radius);
            m.maxSlope = std::max(m.maxSlope, slope);
            m.minY = std::min(m.minY, p.y);
            m.maxStadiumR = std::max(m.maxStadiumR, std::sqrt(p.x * p.x + p.z * p.z));
            vDist += segD;
            prevP = p;

            // Suppress pillars if passing elevated over an existing track section
            bool overExisting = false;
            size_t checkEnd = (existingNodeCount > 4) ? (existingNodeCount - 4) : 0;
            for (size_t j = 4; j < checkEnd; ++j) {
                float dx = p.x - nodes[j].pos.x;
                float dz = p.z - nodes[j].pos.z;
                if (dx * dx + dz * dz < 22.0f * 22.0f && p.y > nodes[j].pos.y + 7.0f) {
                    overExisting = true;
                    break;
                }
            }

            TrackNode n;
            if (i == steps) {
                // Exact 0.000mm flush stitch into origin node 0!
                n.pos = target.pos;
                n.forward = target.forward;
                n.right = target.right;
                n.up = target.up;
                n.width = endW;
            } else {
                Vec3 fwd = dp / fullSpd;
                Vec3 flatR = normalize(cross(fwd, Vec3{0, 1, 0}));
                Vec3 up0 = normalize(cross(flatR, fwd));
                float bankEnv = std::sin(t * kPi);
                float bk = clampf(signedCurv * 14.0f, -radians(24.0f), radians(24.0f)) * bankEnv;
                float cb = std::cos(bk), sb = std::sin(bk);
                n.pos = p;
                n.forward = fwd;
                n.right = normalize(flatR * cb - up0 * sb);
                n.up    = normalize(flatR * sb + up0 * cb);
                n.width = lerpf(startW, endW, tsY);
            }
            n.surface = SurfaceType::Asphalt;
            n.leftWall = true;
            n.rightWall = true;
            n.isGap = false;
            n.isTube = false;
            n.suppressPillars = overExisting;
            n.vCoord = vDist / 12.0f;
            nodes.push_back(n);
        }

        pos = target.pos;
        yaw = 0.0f;
        pitch = 0.0f;
        bank = 0.0f;
        width = endW;
        if (outMetrics) *outMetrics = m;
    }
};

struct RingPlacement {
    Vec3 center;
    Vec3 right;
    Vec3 up;
    Vec3 forward;
    float radius;
};

void initCustomTrackCursor(RibbonCursor& cur, SpawnTransform& startSpawn, size_t& startGateIdx) {
    cur.pos = {0.0f, 6.0f, 115.0f};
    cur.yaw = 0.0f;
    cur.pitch = 0.0f;
    cur.bank = 0.0f;
    cur.width = 15.5f;
    cur.vDist = 0.0f;
    cur.nodes.clear();
    cur.emitNode(SurfaceType::Asphalt);

    startSpawn.position = {0.0f, 6.60f, 109.0f};
    startSpawn.forward  = {0.0f, 0.0f, -1.0f};
    startSpawn.up       = {0.0f, 1.0f, 0.0f};

    cur.addSegment(5, 22.0f, 0.0f, 0.0f, 0.0f, 15.5f, SurfaceType::Asphalt);
    startGateIdx = 2;
}

void applyEditorPiece(RibbonCursor& cur,
                      EditorPieceType piece,
                      std::vector<size_t>* cpIndices,
                      size_t* finishGateIdx,
                      bool* hasFinishGate,
                      std::vector<RingPlacement>* stuntRings,
                      bool* closedCircuit,
                      RibbonCursor::HermiteMetrics* closeMetrics = nullptr) {
    switch (piece) {
        case EditorPieceType::Straight:
            cur.addSegment(5, 24.0f, 0.0f, 0.0f, 0.0f, 15.5f, SurfaceType::Asphalt);
            break;
        case EditorPieceType::Boost:
            cur.addSegment(6, 26.0f, 0.0f, 0.0f, 0.0f, 15.5f, SurfaceType::Boost);
            break;
        case EditorPieceType::Ice:
            cur.addSegment(6, 26.0f, 0.0f, 0.0f, 0.0f, 16.0f, SurfaceType::Ice);
            break;
        case EditorPieceType::TurnLeft:
            cur.addBankedTurn(20, 38.0f, -90.0f, -12.0f, 0.0f, SurfaceType::Asphalt);
            break;
        case EditorPieceType::TurnRight:
            cur.addBankedTurn(20, 38.0f, 90.0f, 12.0f, 0.0f, SurfaceType::Asphalt);
            break;
        case EditorPieceType::BankLeft:
            cur.addBankedTurn(24, 44.0f, -90.0f, -28.0f, 0.0f, SurfaceType::Asphalt);
            break;
        case EditorPieceType::BankRight:
            cur.addBankedTurn(24, 44.0f, 90.0f, 28.0f, 0.0f, SurfaceType::Asphalt);
            break;
        case EditorPieceType::Tunnel:
            cur.addSegment(8, 32.0f, 0.0f, 0.0f, 0.0f, 15.5f, SurfaceType::Boost, true, true, true);
            break;
        case EditorPieceType::RampUp:
            cur.addElevationRamp(8, 28.0f, 5.5f, SurfaceType::Asphalt);
            break;
        case EditorPieceType::RampDown:
            cur.addElevationRamp(8, 28.0f, -5.5f, SurfaceType::Asphalt);
            break;
        case EditorPieceType::Jump: {
            cur.addSegment(5, 18.0f, 0.0f, 8.0f, 0.0f, 15.5f, SurfaceType::Boost, false, false);
            if (stuntRings && !cur.nodes.empty()) {
                const TrackNode& lip = cur.nodes.back();
                stuntRings->push_back({lip.pos + lip.forward * 9.0f + Vec3{0, 2.3f, 0}, lip.right, {0,1,0}, lip.forward, 7.2f});
            }
            cur.addJumpGap(15.0f, -2.6f, -6.0f, 19.5f);
            cur.addSegment(6, 26.0f, 0.0f, -1.5f, 0.0f, 17.5f, SurfaceType::Asphalt);
            cur.addSegment(6, 26.0f, 0.0f, 0.0f, 0.0f, 15.5f, SurfaceType::Asphalt);
            break;
        }
        case EditorPieceType::Loop360:
            cur.addSegment(4, 16.0f, 0.0f, 0.0f, 0.0f, 15.5f, SurfaceType::Boost);
            cur.addVerticalLoop(46, 18.5f, 17.5f);
            cur.addSegment(4, 14.0f, 0.0f, 0.0f, 0.0f, 15.5f, SurfaceType::Asphalt);
            break;
        case EditorPieceType::Wallride:
            cur.addSegment(4, 16.0f, 0.0f, 0.0f, 0.0f, 15.5f, SurfaceType::Boost);
            cur.addBankedTurn(40, 46.0f, 180.0f, 60.0f, 1.5f, SurfaceType::Asphalt, true);
            cur.addSegment(4, 14.0f, 0.0f, 0.0f, 0.0f, 15.5f, SurfaceType::Asphalt);
            break;
        case EditorPieceType::WallrideLeft:
            cur.addSegment(4, 16.0f, 0.0f, 0.0f, 0.0f, 15.5f, SurfaceType::Boost);
            cur.addBankedTurn(40, 46.0f, -180.0f, -60.0f, 1.5f, SurfaceType::Asphalt, true);
            cur.addSegment(4, 14.0f, 0.0f, 0.0f, 0.0f, 15.5f, SurfaceType::Asphalt);
            break;
        case EditorPieceType::Checkpoint:
            cur.addSegment(5, 22.0f, 0.0f, 0.0f, 0.0f, 15.5f, SurfaceType::Asphalt);
            if (cpIndices) cpIndices->push_back(cur.nodes.size() - 3);
            break;
        case EditorPieceType::Finish:
            cur.addSegment(8, 36.0f, 0.0f, 0.0f, 0.0f, 16.5f, SurfaceType::Asphalt);
            if (finishGateIdx) *finishGateIdx = cur.nodes.size() - 6;
            if (hasFinishGate) *hasFinishGate = true;
            break;
        case EditorPieceType::CloseCircuit:
            if (!cur.nodes.empty()) {
                TrackNode originNode = cur.nodes.front();
                size_t existingCount = cur.nodes.size();
                cur.addHermiteClose(originNode, existingCount, closeMetrics);
                if (closedCircuit) *closedCircuit = true;
            }
            break;
        default:
            break;
    }
}

} // namespace

CircuitClosurePlan Track::evaluateCircuitClosure(const std::vector<EditorPieceType>& customPieces) {
    CircuitClosurePlan plan{};

    for (EditorPieceType p : customPieces) {
        if (p == EditorPieceType::CloseCircuit) {
            plan.alreadyClosed = true;
            plan.reason = "CIRCUITO YA CERRADO";
            return plan;
        }
        if (p == EditorPieceType::Finish) {
            plan.reason = "QUITA META PARA CERRAR CIRCUITO";
            return plan;
        }
    }

    if (customPieces.size() < 3) {
        plan.reason = "ANADE AL MENOS 3 PIEZAS";
        return plan;
    }
    if (customPieces.size() >= 45) {
        plan.reason = "LIMITE DE PIEZAS ALCANZADO";
        return plan;
    }

    RibbonCursor baseCur;
    SpawnTransform dummySpawn;
    size_t dummyStart = 2;
    initCustomTrackCursor(baseCur, dummySpawn, dummyStart);
    for (EditorPieceType p : customPieces) {
        applyEditorPiece(baseCur, p, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
    }

    const size_t baseNodeCount = baseCur.nodes.size();
    const Vec3 originPos = baseCur.nodes.front().pos;
    if (length(baseCur.pos - originPos) < 20.0f) {
        plan.reason = "DEMASIADO CERCA DEL ORIGEN";
        return plan;
    }

    // Hybrid candidate prefixes (standard editor turns/straights) followed by smooth C1 CloseCircuit
    const std::vector<std::vector<EditorPieceType>> candidates = {
        {},
        {EditorPieceType::TurnRight},
        {EditorPieceType::TurnLeft},
        {EditorPieceType::BankRight},
        {EditorPieceType::BankLeft},
        {EditorPieceType::Straight},
        {EditorPieceType::TurnRight, EditorPieceType::TurnRight},
        {EditorPieceType::TurnLeft,  EditorPieceType::TurnLeft},
        {EditorPieceType::BankRight, EditorPieceType::BankRight},
        {EditorPieceType::BankLeft,  EditorPieceType::BankLeft},
        {EditorPieceType::Straight,  EditorPieceType::TurnRight},
        {EditorPieceType::Straight,  EditorPieceType::TurnLeft},
        {EditorPieceType::Straight,  EditorPieceType::TurnRight, EditorPieceType::TurnRight},
        {EditorPieceType::Straight,  EditorPieceType::TurnLeft,  EditorPieceType::TurnLeft},
    };

    float bestScore = 1e9f;
    bool hadSlopeIssue = false;
    bool hadOverlapIssue = false;

    for (const auto& prefix : candidates) {
        if (customPieces.size() + prefix.size() + 1 > 48) continue;

        RibbonCursor testCur = baseCur;
        for (EditorPieceType p : prefix) {
            applyEditorPiece(testCur, p, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
        }

        // Reject if any prefix node leaves stadium bounds
        bool prefixOutOfBounds = false;
        for (size_t k = baseNodeCount; k < testCur.nodes.size(); ++k) {
            const Vec3& q = testCur.nodes[k].pos;
            if (q.x * q.x + q.z * q.z > 315.0f * 315.0f) {
                prefixOutOfBounds = true;
                break;
            }
        }
        if (prefixOutOfBounds) continue;

        RibbonCursor::HermiteMetrics m{};
        applyEditorPiece(testCur, EditorPieceType::CloseCircuit, nullptr, nullptr, nullptr, nullptr, nullptr, &m);

        if (!m.valid || m.arcLen < 18.0f || m.arcLen > 280.0f || m.minY < 2.8f || m.maxStadiumR > 315.0f) {
            continue;
        }
        if (m.maxSlope > 0.25f) {
            hadSlopeIssue = true;
            continue;
        }
        if (m.minRadius < 23.0f) {
            continue;
        }

        // Verify zero same-level self-intersections with existing track or within newly added path
        bool collision = false;
        const size_t totalN = testCur.nodes.size();
        const size_t newStart = std::min(baseNodeCount + 5, totalN);
        const size_t newEnd   = (totalN > 6) ? (totalN - 6) : 0;
        const size_t oldEnd   = (baseNodeCount > 6) ? (baseNodeCount - 6) : 0;

        for (size_t k = newStart; k < newEnd && !collision; ++k) {
            const Vec3& p = testCur.nodes[k].pos;
            for (size_t j = 6; j < oldEnd; ++j) {
                const Vec3& q = testCur.nodes[j].pos;
                float dx = p.x - q.x;
                float dz = p.z - q.z;
                if (dx * dx + dz * dz < 16.5f * 16.5f && std::fabs(p.y - q.y) < 8.5f) {
                    collision = true;
                    break;
                }
            }
            for (size_t k2 = k + 8; k2 < newEnd && !collision; ++k2) {
                const Vec3& q = testCur.nodes[k2].pos;
                float dx = p.x - q.x;
                float dz = p.z - q.z;
                if (dx * dx + dz * dz < 15.0f * 15.0f && std::fabs(p.y - q.y) < 8.5f) {
                    collision = true;
                    break;
                }
            }
        }

        if (collision) {
            hadOverlapIssue = true;
            continue;
        }

        float score = m.arcLen + static_cast<float>(prefix.size()) * 14.0f
                    + std::max(0.0f, 45.0f - m.minRadius) * 4.5f
                    + m.maxSlope * 80.0f;
        if (score < bestScore) {
            bestScore = score;
            plan.canClose = true;
            plan.reason = "LISTO PARA CERRAR CIRCUITO";
            plan.piecesToAdd = prefix;
            plan.piecesToAdd.push_back(EditorPieceType::CloseCircuit);
        }
    }

    if (!plan.canClose) {
        if (hadOverlapIssue)    plan.reason = "CRUCE CON PISTA - ANADE CURVA";
        else if (hadSlopeIssue) plan.reason = "AJUSTA ALTURA PARA CERRAR";
        else                    plan.reason = "GIRA HACIA EL ORIGEN PARA CERRAR";
    }
    return plan;
}

TrackMeta Track::metaForTrack(int index) {
    switch (index) {
        case 0: return {"01 TUTORIAL 1 - CURVAS",   "TUTORIAL", "ANCHA Y PLANA - DIRECCION Y FRENO",      false};
        case 1: return {"02 TUTORIAL 2 - TURBO",    "TUTORIAL", "TURBO, SALTO CON ARO, HIELO Y TUNEL",    false};
        case 2: return {"03 ESTADIO SOL 01",        "FACIL",    "PERALTES, DRIFT, HIELO Y DOBLE SALTO",   false};
        case 3: return {"04 SERPENTIN PERALTADO",   "FACIL",    "S ENLAZADAS PERALTADAS Y COLINA RAPIDA", false};
        case 4: return {"05 PISTA DE HIELO",        "MEDIO",    "ARENA HELADA ANCHA, DRIFT Y SALTO",      false};
        case 5: return {"06 MONTANA RUSA",          "MEDIO",    "SUBIDAS A 22M, PUENTE ELEVADO Y SALTOS", false};
        case 6: return {"07 DOBLE WALLRIDE",        "DIFICIL",  "WALLRIDE DER + IZQ 62G Y CHICANE",       false};
        case 7: return {"08 MEGA LOOP EXTREMO",     "DIFICIL",  "LOOP 360, TUNEL LED, WALLRIDE Y AROS",   false};
        case 8: return {"09 GRAN FINAL EXTREMO",    "EXTREMO",  "2 LOOPS 360, WALLRIDE, HIELO Y SALTOS",  false};
        case 9: return {"10 MI PISTA (EDITOR)",     "EDITOR",   "CREA Y PRUEBA TU CIRCUITO (16 PIEZAS)",  true};
        default: return {"01 TUTORIAL 1 - CURVAS",  "TUTORIAL", "", false};
    }
}

void Track::buildTrack(int trackIndex,
                       const std::vector<EditorPieceType>* customPieces,
                       const char* customNameOverride) {
    destroy();
    trackIndex_ = (trackIndex % kTrackCount + kTrackCount) % kTrackCount;
    closedCircuit_ = false;

    RibbonCursor cur;
    size_t startGateIdx = 2;
    std::vector<size_t> cpIndices;
    size_t finishGateIdx = 0;
    bool hasFinishGate = false;
    std::vector<RingPlacement> stuntRings;

    if (trackIndex_ == kCustomTrackIdx && customNameOverride && customNameOverride[0] != '\0') {
        trackName_ = customNameOverride;
    } else {
        trackName_ = metaForTrack(trackIndex_).name;
    }

    if (trackIndex_ == 0) {
        // ====================================================================
        // TRACK 01: TUTORIAL 1 - CURVAS (Wide, flat, gentle turns, no jumps!)
        // ====================================================================
        cur.pos = {0.0f, 4.5f, 110.0f};
        cur.yaw = 0.0f;
        cur.width = 17.0f; // Extra wide forgiving road!
        cur.emitNode(SurfaceType::Asphalt);

        startSpawn_.position = {0.0f, 5.10f, 104.0f};
        startSpawn_.forward  = {0.0f, 0.0f, -1.0f};
        startSpawn_.up       = {0.0f, 1.0f, 0.0f};

        cur.addSegment(8, 42.0f, 0.0f, 0.0f, 0.0f, 17.0f, SurfaceType::Asphalt);
        startGateIdx = 2;
        // Wide gentle right turn
        cur.addBankedTurn(22, 46.0f, 90.0f, 10.0f, 0.0f, SurfaceType::Asphalt);
        cur.addSegment(6, 30.0f, 0.0f, 0.0f, 0.0f, 17.0f, SurfaceType::Asphalt);
        cpIndices.push_back(cur.nodes.size() - 2);
        // Gentle left turn + straight
        cur.addBankedTurn(22, 46.0f, -90.0f, -10.0f, 0.0f, SurfaceType::Asphalt);
        cur.addSegment(6, 26.0f, 0.0f, 0.0f, 0.0f, 17.0f, SurfaceType::Asphalt);
        // Gentle sweeping right turn to Finish
        cur.addBankedTurn(24, 42.0f, 90.0f, 12.0f, 0.0f, SurfaceType::Asphalt);
        cur.addSegment(10, 48.0f, 0.0f, 0.0f, 0.0f, 17.0f, SurfaceType::Asphalt);
        finishGateIdx = cur.nodes.size() - 6;
        hasFinishGate = true;

        medalTimes_ = {19.50f, 22.50f, 27.00f, 36.00f};
    } else if (trackIndex_ == 1) {
        // ====================================================================
        // TRACK 02: TUTORIAL 2 - TURBO Y SALTO (Boost, easy jump, ice strip!)
        // ====================================================================
        cur.pos = {0.0f, 5.5f, 120.0f};
        cur.yaw = 0.0f;
        cur.width = 16.0f;
        cur.emitNode(SurfaceType::Asphalt);

        startSpawn_.position = {0.0f, 6.10f, 114.0f};
        startSpawn_.forward  = {0.0f, 0.0f, -1.0f};
        startSpawn_.up       = {0.0f, 1.0f, 0.0f};

        cur.addSegment(6, 26.0f, 0.0f, 0.0f, 0.0f, 16.0f, SurfaceType::Asphalt);
        startGateIdx = 2;
        // First Boost straight + smooth jump ramp with glowing ring & generous landing runway
        cur.addSegment(6, 24.0f, 0.0f, 0.0f, 0.0f, 16.0f, SurfaceType::Boost);
        cur.addSegment(5, 16.0f, 0.0f, 7.5f, 0.0f, 16.0f, SurfaceType::Asphalt, false, false);
        {
            const TrackNode& lip = cur.nodes.back();
            stuntRings.push_back({lip.pos + lip.forward * 9.0f + Vec3{0, 2.2f, 0}, lip.right, {0,1,0}, lip.forward, 7.4f});
        }
        cur.addJumpGap(14.0f, -2.4f, -6.0f, 19.5f);
        cur.addSegment(6, 24.0f, 0.0f, -2.0f, 0.0f, 18.0f, SurfaceType::Asphalt);
        cur.addSegment(8, 34.0f, 0.0f, 0.0f, 0.0f, 16.5f, SurfaceType::Asphalt);
        cpIndices.push_back(cur.nodes.size() - 3);

        // Smooth banked right sweeper
        cur.addBankedTurn(24, 44.0f, 90.0f, 20.0f, 0.0f, SurfaceType::Asphalt);
        // Short Ice practice straight + recovery asphalt
        cur.addSegment(8, 28.0f, 0.0f, 0.0f, 0.0f, 16.5f, SurfaceType::Ice);
        cur.addSegment(6, 24.0f, 0.0f, 0.0f, 0.0f, 16.0f, SurfaceType::Asphalt);
        cpIndices.push_back(cur.nodes.size() - 2);

        // Sweeping banked right turn + Boost sprint through LED tunnel into Finish!
        cur.addBankedTurn(24, 44.0f, 90.0f, 22.0f, 0.0f, SurfaceType::Asphalt);
        cur.addSegment(8, 30.0f, 0.0f, 0.0f, 0.0f, 16.0f, SurfaceType::Boost, true, true, true);
        cur.addSegment(8, 36.0f, 0.0f, 0.0f, 0.0f, 16.5f, SurfaceType::Asphalt);
        finishGateIdx = cur.nodes.size() - 5;
        hasFinishGate = true;

        medalTimes_ = {21.50f, 24.50f, 29.00f, 38.00f};
    } else if (trackIndex_ == 2) {
        // ====================================================================
        // TRACK 03: ESTADIO SOL 01 (Fast Technical + Banked Turns + Jumps + Ice)
        // ====================================================================
        cur.pos = {0.0f, 6.0f, 120.0f};
        cur.yaw = 0.0f;
        cur.width = 14.5f;
        cur.emitNode(SurfaceType::Asphalt);

        startSpawn_.position = {0.0f, 6.60f, 114.0f};
        startSpawn_.forward  = {0.0f, 0.0f, -1.0f};
        startSpawn_.up       = {0.0f, 1.0f, 0.0f};

        cur.addSegment(6, 26.0f, 0.0f, 0.0f, 0.0f, 14.5f, SurfaceType::Asphalt);
        startGateIdx = 2;
        cur.addSegment(6, 22.0f, 0.0f, 0.0f, 0.0f, 14.5f, SurfaceType::Boost);
        cur.addSegment(3, 10.0f, 0.0f, 0.0f, 0.0f, 14.5f, SurfaceType::Asphalt);

        cur.addBankedTurn(24, 44.0f, 90.0f, 24.0f, 1.5f, SurfaceType::Asphalt);

        cur.addSegment(7, 18.0f, 0.0f, 7.5f, 0.0f, 14.5f, SurfaceType::Asphalt, true, true);
        cur.addSegment(4, 12.0f, 0.0f, 8.0f, 0.0f, 14.5f, SurfaceType::Boost, false, false);
        {
            const TrackNode& lip = cur.nodes.back();
            stuntRings.push_back({lip.pos + lip.forward * 10.0f + Vec3{0, 2.5f, 0}, lip.right, {0,1,0}, lip.forward, 7.2f});
        }
        cur.addJumpGap(16.0f, -2.8f, -7.0f, 19.5f);

        cur.addSegment(7, 26.0f, 0.0f, -2.0f, 0.0f, 17.5f, SurfaceType::Asphalt);
        cur.addSegment(8, 34.0f, 0.0f, 0.0f, 0.0f, 15.5f, SurfaceType::Asphalt);
        cpIndices.push_back(cur.nodes.size() - 3);

        cur.addBankedTurn(32, 36.0f, -180.0f, -20.0f, -1.5f, SurfaceType::Asphalt);

        cur.addSegment(10, 34.0f, 0.0f, 0.0f, 0.0f, 15.5f, SurfaceType::Ice);
        cur.addSegment(7, 28.0f, 0.0f, 0.0f, 0.0f, 15.0f, SurfaceType::Asphalt);
        cpIndices.push_back(cur.nodes.size() - 2);

        cur.addSegment(8, 30.0f, 0.0f, 2.0f, 0.0f, 15.0f, SurfaceType::Boost, true, true, true);
        cur.addSegment(6, 24.0f, 0.0f, 3.0f, 0.0f, 15.0f, SurfaceType::Asphalt, true, true, true);
        cur.addSegment(6, 22.0f, 0.0f, 0.0f, 0.0f, 15.0f, SurfaceType::Boost, true, true, false);

        cur.addBankedTurn(26, 48.0f, -90.0f, -30.0f, 2.0f, SurfaceType::Asphalt);

        cur.addSegment(6, 22.0f, 0.0f, 0.0f, 0.0f, 14.5f, SurfaceType::Asphalt);
        cur.addSegment(5, 18.0f, 0.0f, 8.0f, 0.0f, 14.5f, SurfaceType::Boost, false, false);
        {
            const TrackNode& lip = cur.nodes.back();
            stuntRings.push_back({lip.pos + lip.forward * 9.5f + Vec3{0, 2.4f, 0}, lip.right, {0,1,0}, lip.forward, 7.2f});
        }
        cur.addJumpGap(15.0f, -2.6f, -6.0f, 19.5f);

        cur.addSegment(7, 28.0f, 0.0f, -1.0f, 0.0f, 18.0f, SurfaceType::Asphalt);
        cur.addSegment(6, 22.0f, 0.0f, 0.0f, 0.0f, 16.5f, SurfaceType::Asphalt);
        finishGateIdx = cur.nodes.size() - 3;
        hasFinishGate = true;
        cur.addSegment(10, 42.0f, 0.0f, 0.0f, 0.0f, 16.0f, SurfaceType::Asphalt);

        medalTimes_ = {29.50f, 33.50f, 39.00f, 48.00f};
    } else if (trackIndex_ == 3) {
        // ====================================================================
        // TRACK 04: SERPENTIN PERALTADO (Flowing Banked S-Chicanes & Hill!)
        // ====================================================================
        cur.pos = {-60.0f, 6.0f, 130.0f};
        cur.yaw = 0.0f;
        cur.width = 15.5f;
        cur.emitNode(SurfaceType::Asphalt);

        startSpawn_.position = {-60.0f, 6.60f, 124.0f};
        startSpawn_.forward  = {0.0f, 0.0f, -1.0f};
        startSpawn_.up       = {0.0f, 1.0f, 0.0f};

        cur.addSegment(6, 24.0f, 0.0f, 0.0f, 0.0f, 15.5f, SurfaceType::Asphalt);
        startGateIdx = 2;
        cur.addSegment(6, 22.0f, 0.0f, 0.0f, 0.0f, 15.5f, SurfaceType::Boost);

        // Flowing uphill banked S-bend
        cur.addBankedTurn(18, 42.0f, 60.0f, 28.0f, 4.0f, SurfaceType::Asphalt);
        cur.addSegment(5, 18.0f, 0.0f, 0.0f, 0.0f, 15.5f, SurfaceType::Asphalt);
        cur.addBankedTurn(30, 42.0f, -120.0f, -32.0f, 4.0f, SurfaceType::Asphalt);
        cur.addSegment(5, 18.0f, 0.0f, 0.0f, 0.0f, 15.5f, SurfaceType::Asphalt);
        cpIndices.push_back(cur.nodes.size() - 2);

        // Sweeping 150-deg banked descent into elevation hill
        cur.addBankedTurn(32, 38.0f, 150.0f, 34.0f, -4.0f, SurfaceType::Asphalt);
        cur.addElevationRamp(9, 28.0f, 6.0f, SurfaceType::Asphalt);
        cur.addSegment(6, 24.0f, 0.0f, 0.0f, 0.0f, 15.5f, SurfaceType::Boost);
        cur.addElevationRamp(10, 32.0f, -9.0f, SurfaceType::Asphalt);
        cpIndices.push_back(cur.nodes.size() - 2);

        // Fast banked right turn into LED tunnel + rhythmic S-chicane sprint!
        cur.addBankedTurn(24, 44.0f, 90.0f, 32.0f, 0.0f, SurfaceType::Asphalt);
        cur.addSegment(8, 26.0f, 0.0f, 0.0f, 0.0f, 15.5f, SurfaceType::Boost, true, true, true);
        cur.addBankedTurn(18, 42.0f, -60.0f, -28.0f, 0.0f, SurfaceType::Asphalt);
        cur.addBankedTurn(30, 42.0f, 120.0f, 30.0f, 0.0f, SurfaceType::Asphalt);
        cur.addBankedTurn(18, 42.0f, -60.0f, -26.0f, 0.0f, SurfaceType::Asphalt);

        cur.addSegment(6, 24.0f, 0.0f, 0.0f, 0.0f, 16.0f, SurfaceType::Boost);
        cur.addSegment(10, 44.0f, 0.0f, 0.0f, 0.0f, 16.5f, SurfaceType::Asphalt);
        finishGateIdx = cur.nodes.size() - 5;
        hasFinishGate = true;

        medalTimes_ = {27.50f, 31.00f, 36.50f, 45.00f};
    } else if (trackIndex_ == 4) {
        // ====================================================================
        // TRACK 05: PISTA DE HIELO (Wide Ice Arena, Banked Ice Curves & Jump!)
        // ====================================================================
        cur.pos = {-70.0f, 5.5f, 115.0f};
        cur.yaw = 0.0f;
        cur.width = 17.5f; // Extra wide for expressive ice slides!
        cur.emitNode(SurfaceType::Asphalt);

        startSpawn_.position = {-70.0f, 6.10f, 109.0f};
        startSpawn_.forward  = {0.0f, 0.0f, -1.0f};
        startSpawn_.up       = {0.0f, 1.0f, 0.0f};

        cur.addSegment(6, 24.0f, 0.0f, 0.0f, 0.0f, 17.5f, SurfaceType::Asphalt);
        startGateIdx = 2;
        cur.addSegment(5, 20.0f, 0.0f, 0.0f, 0.0f, 17.5f, SurfaceType::Boost);
        cur.addSegment(9, 36.0f, 0.0f, 0.0f, 0.0f, 17.5f, SurfaceType::Ice);

        // Wide banked ice sweeper right
        cur.addBankedTurn(26, 50.0f, 90.0f, 16.0f, 0.0f, SurfaceType::Ice);
        cur.addSegment(6, 22.0f, 0.0f, 0.0f, 0.0f, 17.5f, SurfaceType::Asphalt);
        cpIndices.push_back(cur.nodes.size() - 2);

        // Ice S-complex: sweeping left 90 into wide 180 ice hairpin
        cur.addBankedTurn(24, 46.0f, -90.0f, -16.0f, 0.0f, SurfaceType::Ice);
        cur.addBankedTurn(36, 44.0f, 180.0f, 18.0f, 0.0f, SurfaceType::Ice);
        cur.addSegment(6, 22.0f, 0.0f, 0.0f, 0.0f, 17.5f, SurfaceType::Asphalt);
        cpIndices.push_back(cur.nodes.size() - 2);

        // LED Boost tunnel into high-speed ice drift turn
        cur.addSegment(8, 30.0f, 0.0f, 0.0f, 0.0f, 17.5f, SurfaceType::Boost, true, true, true);
        cur.addSegment(7, 26.0f, 0.0f, 0.0f, 0.0f, 17.5f, SurfaceType::Ice);
        cur.addBankedTurn(26, 48.0f, 90.0f, 18.0f, 0.0f, SurfaceType::Ice);

        // Grip align + clean jump ring into Finish
        cur.addSegment(5, 20.0f, 0.0f, 0.0f, 0.0f, 16.5f, SurfaceType::Asphalt);
        cur.addSegment(5, 18.0f, 0.0f, 7.5f, 0.0f, 16.5f, SurfaceType::Boost, false, false);
        {
            const TrackNode& lip = cur.nodes.back();
            stuntRings.push_back({lip.pos + lip.forward * 9.0f + Vec3{0, 2.2f, 0}, lip.right, {0,1,0}, lip.forward, 7.4f});
        }
        cur.addJumpGap(14.0f, -2.0f, -5.0f, 20.0f);
        cur.addSegment(7, 26.0f, 0.0f, 0.0f, 0.0f, 18.5f, SurfaceType::Asphalt);
        cur.addSegment(9, 36.0f, 0.0f, 0.0f, 0.0f, 17.5f, SurfaceType::Asphalt);
        finishGateIdx = cur.nodes.size() - 5;
        hasFinishGate = true;

        medalTimes_ = {28.50f, 32.50f, 38.00f, 47.00f};
    } else if (trackIndex_ == 5) {
        // ====================================================================
        // TRACK 06: MONTANA RUSA (22m Climbs, +14m Skybridge Overpass & Jumps)
        // ====================================================================
        cur.pos = {0.0f, 5.0f, 140.0f};
        cur.yaw = 0.0f;
        cur.width = 15.5f;
        cur.emitNode(SurfaceType::Asphalt);

        startSpawn_.position = {0.0f, 5.60f, 134.0f};
        startSpawn_.forward  = {0.0f, 0.0f, -1.0f};
        startSpawn_.up       = {0.0f, 1.0f, 0.0f};

        cur.addSegment(6, 24.0f, 0.0f, 0.0f, 0.0f, 15.5f, SurfaceType::Asphalt);
        startGateIdx = 2;
        cur.addSegment(6, 24.0f, 0.0f, 0.0f, 0.0f, 15.5f, SurfaceType::Boost);
        // Passes underneath the future +19m Skybridge at z = +72!
        cur.addSegment(10, 46.0f, 0.0f, 0.0f, 0.0f, 15.5f, SurfaceType::Asphalt);

        // Big Climb #1 up to y = 19m!
        cur.addElevationRamp(14, 48.0f, 14.0f, SurfaceType::Boost);
        cur.addBankedTurn(24, 46.0f, 90.0f, 22.0f, 3.0f, SurfaceType::Asphalt);

        // Sky-High Stunt Jump #1 at y = 22m!
        cur.addSegment(5, 16.0f, 0.0f, 7.5f, 0.0f, 15.5f, SurfaceType::Boost, false, false);
        {
            const TrackNode& lip = cur.nodes.back();
            stuntRings.push_back({lip.pos + lip.forward * 9.5f + Vec3{0, 2.3f, 0}, lip.right, {0,1,0}, lip.forward, 7.2f});
        }
        cur.addJumpGap(16.0f, -3.0f, -6.0f, 19.5f);
        cur.addSegment(7, 28.0f, 0.0f, -1.5f, 0.0f, 18.0f, SurfaceType::Asphalt);
        cur.addSegment(7, 26.0f, 0.0f, 0.0f, 0.0f, 16.0f, SurfaceType::Asphalt);
        cpIndices.push_back(cur.nodes.size() - 3);

        // Sweeping elevated sky-turns back toward the Overpass
        cur.addBankedTurn(24, 46.0f, 90.0f, 26.0f, 0.0f, SurfaceType::Asphalt);
        cur.addSegment(7, 28.0f, 0.0f, 0.0f, 0.0f, 16.0f, SurfaceType::Asphalt);
        cur.addBankedTurn(24, 46.0f, 90.0f, 24.0f, 1.5f, SurfaceType::Asphalt);
        cur.addSegment(12, 52.0f, 0.0f, 0.0f, 0.0f, 16.0f, SurfaceType::Asphalt);
        cpIndices.push_back(cur.nodes.size() - 2);

        // LED SKYBRIDGE OVERPASS (+14m directly above the lower road — pillars suppressed!)
        cur.addSegment(9, 35.0f, 0.0f, 0.0f, 0.0f, 16.0f, SurfaceType::Asphalt, true, true, true, true);
        cur.addSegment(10, 40.0f, 0.0f, 0.0f, 0.0f, 16.0f, SurfaceType::Boost,  true, true, true, true);
        cur.addSegment(9, 35.0f, 0.0f, 0.0f, 0.0f, 16.0f, SurfaceType::Asphalt, true, true, true, true);

        // Steep Rollercoaster Plunge from y = 19m down to y = 6m!
        cur.addElevationRamp(14, 52.0f, -13.0f, SurfaceType::Asphalt);
        cur.addSegment(6, 24.0f, 0.0f, 0.0f, 0.0f, 16.0f, SurfaceType::Boost);
        cur.addBankedTurn(24, 44.0f, 90.0f, 26.0f, 0.0f, SurfaceType::Asphalt);

        // Final Victory Jump into Finish
        cur.addSegment(5, 18.0f, 0.0f, 8.0f, 0.0f, 15.5f, SurfaceType::Boost, false, false);
        {
            const TrackNode& lip = cur.nodes.back();
            stuntRings.push_back({lip.pos + lip.forward * 9.5f + Vec3{0, 2.4f, 0}, lip.right, {0,1,0}, lip.forward, 7.2f});
        }
        cur.addJumpGap(15.0f, -2.4f, -6.0f, 19.5f);
        cur.addSegment(7, 28.0f, 0.0f, -1.0f, 0.0f, 18.0f, SurfaceType::Asphalt);
        cur.addSegment(10, 44.0f, 0.0f, 0.0f, 0.0f, 16.5f, SurfaceType::Asphalt);
        finishGateIdx = cur.nodes.size() - 5;
        hasFinishGate = true;

        medalTimes_ = {32.00f, 36.50f, 43.00f, 52.00f};
    } else if (trackIndex_ == 6) {
        // ====================================================================
        // TRACK 07: DOBLE WALLRIDE (Back-to-back Right +62 & Left -62 Wallrides)
        // ====================================================================
        cur.pos = {-60.0f, 6.0f, 125.0f};
        cur.yaw = 0.0f;
        cur.width = 15.5f;
        cur.emitNode(SurfaceType::Asphalt);

        startSpawn_.position = {-60.0f, 6.60f, 119.0f};
        startSpawn_.forward  = {0.0f, 0.0f, -1.0f};
        startSpawn_.up       = {0.0f, 1.0f, 0.0f};

        cur.addSegment(5, 22.0f, 0.0f, 0.0f, 0.0f, 15.5f, SurfaceType::Asphalt);
        startGateIdx = 2;
        cur.addSegment(10, 36.0f, 0.0f, 0.0f, 0.0f, 15.5f, SurfaceType::Boost, true, true, true);

        // Wallride #1: Right-hand +62 deg 180-deg wallride
        cur.addBankedTurn(44, 48.0f, 180.0f, 62.0f, 2.0f, SurfaceType::Asphalt, true);
        cur.addSegment(6, 24.0f, 0.0f, 0.0f, 0.0f, 15.5f, SurfaceType::Asphalt);
        cpIndices.push_back(cur.nodes.size() - 2);

        // LED Boost transfer into Wallride #2
        cur.addSegment(10, 34.0f, 0.0f, 0.0f, 0.0f, 15.5f, SurfaceType::Boost, true, true, true);

        // Wallride #2: Left-hand -62 deg 180-deg wallride!
        cur.addBankedTurn(44, 48.0f, -180.0f, -62.0f, -2.0f, SurfaceType::Asphalt, true);
        cur.addSegment(6, 24.0f, 0.0f, 0.0f, 0.0f, 15.5f, SurfaceType::Asphalt);
        cpIndices.push_back(cur.nodes.size() - 2);

        // High-speed banked S-chicane
        cur.addSegment(6, 24.0f, 0.0f, 0.0f, 0.0f, 15.5f, SurfaceType::Boost);
        cur.addBankedTurn(14, 42.0f, -45.0f, -28.0f, 0.0f, SurfaceType::Asphalt);
        cur.addBankedTurn(24, 42.0f,  90.0f,  28.0f, 0.0f, SurfaceType::Asphalt);
        cur.addBankedTurn(14, 42.0f, -45.0f, -28.0f, 0.0f, SurfaceType::Asphalt);

        // Double-Ring Stunt Jump into Finish
        cur.addSegment(6, 20.0f, 0.0f, 8.0f, 0.0f, 15.5f, SurfaceType::Boost, false, false);
        {
            const TrackNode& lip = cur.nodes.back();
            stuntRings.push_back({lip.pos + lip.forward * 8.5f  + Vec3{0, 2.2f, 0}, lip.right, {0,1,0}, lip.forward, 7.2f});
            stuntRings.push_back({lip.pos + lip.forward * 17.0f + Vec3{0, 2.7f, 0}, lip.right, {0,1,0}, lip.forward, 7.6f});
        }
        cur.addJumpGap(16.0f, -2.6f, -6.0f, 19.5f);
        cur.addSegment(7, 28.0f, 0.0f, -1.0f, 0.0f, 18.0f, SurfaceType::Asphalt);
        cur.addSegment(11, 48.0f, 0.0f, 0.0f, 0.0f, 16.5f, SurfaceType::Asphalt);
        finishGateIdx = cur.nodes.size() - 6;
        hasFinishGate = true;

        medalTimes_ = {27.00f, 30.50f, 36.00f, 44.00f};
    } else if (trackIndex_ == 7) {
        // ====================================================================
        // TRACK 08: MEGA LOOP EXTREMO (360 Loop + LED Tunnel + 62-deg Wallride)
        // ====================================================================
        cur.pos = {-25.0f, 6.0f, 140.0f};
        cur.yaw = 0.0f;
        cur.width = 15.0f;
        cur.emitNode(SurfaceType::Asphalt);

        startSpawn_.position = {-25.0f, 6.60f, 134.0f};
        startSpawn_.forward  = {0.0f, 0.0f, -1.0f};
        startSpawn_.up       = {0.0f, 1.0f, 0.0f};

        cur.addSegment(5, 22.0f, 0.0f, 0.0f, 0.0f, 15.0f, SurfaceType::Asphalt);
        startGateIdx = 2;
        cur.addSegment(8, 34.0f, 0.0f, 0.0f, 0.0f, 15.0f, SurfaceType::Boost);
        cur.addSegment(3, 10.0f, 0.0f, 0.0f, 0.0f, 15.0f, SurfaceType::Asphalt);

        // Giant 360-deg vertical helical loop (radius 19m, cleanly cleared at ~255 km/h!)
        cur.addVerticalLoop(48, 19.0f, 17.5f);

        cur.addSegment(6, 22.0f, 0.0f, 0.0f, 0.0f, 15.5f, SurfaceType::Asphalt);
        cpIndices.push_back(cur.nodes.size() - 2);
        cur.addSegment(12, 42.0f, 0.0f, 0.0f, 0.0f, 15.5f, SurfaceType::Boost, true, true, true);

        // Smooth 62-degree Curved Wallride
        cur.addBankedTurn(44, 48.0f, 180.0f, 62.0f, 2.0f, SurfaceType::Asphalt, true);

        cur.addSegment(5, 20.0f, 0.0f, 0.0f, 0.0f, 15.5f, SurfaceType::Asphalt);
        cur.addSegment(6, 22.0f, 0.0f, 8.5f, 0.0f, 15.5f, SurfaceType::Boost, false, false);
        {
            const TrackNode& lip = cur.nodes.back();
            stuntRings.push_back({lip.pos + lip.forward * 8.5f  + Vec3{0, 2.2f, 0}, lip.right, {0,1,0}, lip.forward, 7.2f});
            stuntRings.push_back({lip.pos + lip.forward * 17.5f + Vec3{0, 2.8f, 0}, lip.right, {0,1,0}, lip.forward, 7.6f});
        }
        cur.addJumpGap(16.0f, -2.8f, -6.0f, 19.5f);

        cur.addSegment(7, 28.0f, 0.0f, -2.0f, 0.0f, 18.0f, SurfaceType::Asphalt);
        cur.addSegment(8, 32.0f, 0.0f, 0.0f, 0.0f, 16.0f, SurfaceType::Asphalt);
        cpIndices.push_back(cur.nodes.size() - 3);

        cur.addSegment(9, 34.0f, 0.0f, 0.0f, 0.0f, 16.0f, SurfaceType::Ice);
        cur.addSegment(5, 18.0f, 0.0f, 0.0f, 0.0f, 15.5f, SurfaceType::Asphalt);
        cur.addBankedTurn(24, 42.0f, 90.0f, 28.0f, 0.0f, SurfaceType::Asphalt);

        cur.addSegment(7, 28.0f, 0.0f, 0.0f, 0.0f, 15.5f, SurfaceType::Boost, true, true, true);
        cur.addSegment(6, 24.0f, 0.0f, 0.0f, 0.0f, 16.0f, SurfaceType::Asphalt);
        finishGateIdx = cur.nodes.size() - 5;
        hasFinishGate = true;
        cur.addSegment(10, 42.0f, 0.0f, 0.0f, 0.0f, 16.0f, SurfaceType::Asphalt);

        medalTimes_ = {28.00f, 32.00f, 37.50f, 46.00f};
    } else if (trackIndex_ == 8) {
        // ====================================================================
        // TRACK 09: GRAN FINAL EXTREMO (ALL Components Combined in 1 Showcase!)
        // ====================================================================
        cur.pos = {-110.0f, 6.0f, 145.0f};
        cur.yaw = 0.0f;
        cur.width = 15.5f;
        cur.emitNode(SurfaceType::Asphalt);

        startSpawn_.position = {-110.0f, 6.60f, 139.0f};
        startSpawn_.forward  = {0.0f, 0.0f, -1.0f};
        startSpawn_.up       = {0.0f, 1.0f, 0.0f};

        // Launch + 360-deg Vertical Loop #1
        cur.addSegment(5, 22.0f, 0.0f, 0.0f, 0.0f, 15.5f, SurfaceType::Asphalt);
        startGateIdx = 2;
        cur.addSegment(9, 36.0f, 0.0f, 0.0f, 0.0f, 15.5f, SurfaceType::Boost);
        cur.addVerticalLoop(48, 19.0f, 17.5f);
        cur.addSegment(6, 22.0f, 0.0f, 0.0f, 0.0f, 15.5f, SurfaceType::Asphalt);
        cpIndices.push_back(cur.nodes.size() - 2);

        // High Climb + Banked Sky-Turn + Double-Ring Stunt Jump
        cur.addElevationRamp(10, 36.0f, 10.0f, SurfaceType::Boost);
        cur.addBankedTurn(24, 46.0f, 90.0f, 28.0f, 0.0f, SurfaceType::Asphalt);
        cur.addSegment(6, 20.0f, 0.0f, 8.0f, 0.0f, 15.5f, SurfaceType::Boost, false, false);
        {
            const TrackNode& lip = cur.nodes.back();
            stuntRings.push_back({lip.pos + lip.forward * 8.5f  + Vec3{0, 2.2f, 0}, lip.right, {0,1,0}, lip.forward, 7.2f});
            stuntRings.push_back({lip.pos + lip.forward * 17.0f + Vec3{0, 2.7f, 0}, lip.right, {0,1,0}, lip.forward, 7.6f});
        }
        cur.addJumpGap(16.0f, -3.0f, -6.0f, 19.5f);
        cur.addSegment(7, 28.0f, 0.0f, -1.5f, 0.0f, 18.0f, SurfaceType::Asphalt);
        cur.addSegment(7, 28.0f, 0.0f, 0.0f, 0.0f, 16.0f, SurfaceType::Asphalt);
        cpIndices.push_back(cur.nodes.size() - 3);

        // LED Boost Tunnel + 62-deg Curved Wallride
        cur.addSegment(9, 32.0f, 0.0f, 0.0f, 0.0f, 15.5f, SurfaceType::Boost, true, true, true);
        cur.addBankedTurn(44, 48.0f, 180.0f, 62.0f, -2.0f, SurfaceType::Asphalt, true);
        cur.addSegment(6, 24.0f, 0.0f, 0.0f, 0.0f, 16.0f, SurfaceType::Asphalt);
        cpIndices.push_back(cur.nodes.size() - 2);

        // Plunge + Sweeping Ice Curve + Banked Recovery
        cur.addElevationRamp(9, 30.0f, -3.5f, SurfaceType::Asphalt);
        cur.addSegment(8, 32.0f, 0.0f, 0.0f, 0.0f, 16.5f, SurfaceType::Ice);
        cur.addBankedTurn(24, 42.0f, -90.0f, -20.0f, 0.0f, SurfaceType::Ice);
        cur.addBankedTurn(24, 42.0f, -90.0f, -28.0f, 0.0f, SurfaceType::Asphalt);

        // LED Boost Tunnel + 360-deg Vertical Loop #2!
        cur.addSegment(10, 36.0f, 0.0f, 0.0f, 0.0f, 15.5f, SurfaceType::Boost, true, true, true);
        cur.addVerticalLoop(48, 19.0f, 17.5f);

        // Final Victory Jump Ring into Open Finish!
        cur.addSegment(5, 18.0f, 0.0f, 8.0f, 0.0f, 15.5f, SurfaceType::Boost, false, false);
        {
            const TrackNode& lip = cur.nodes.back();
            stuntRings.push_back({lip.pos + lip.forward * 9.5f + Vec3{0, 2.4f, 0}, lip.right, {0,1,0}, lip.forward, 7.4f});
        }
        cur.addJumpGap(15.0f, -2.4f, -6.0f, 19.5f);
        cur.addSegment(7, 28.0f, 0.0f, -1.0f, 0.0f, 18.0f, SurfaceType::Asphalt);
        cur.addSegment(11, 48.0f, 0.0f, 0.0f, 0.0f, 16.5f, SurfaceType::Asphalt);
        finishGateIdx = cur.nodes.size() - 6;
        hasFinishGate = true;

        medalTimes_ = {38.00f, 43.00f, 50.00f, 62.00f};
    } else {
        // ====================================================================
        // TRACK 10: MI PISTA (Tactile Snap Level Editor Circuit!)
        // ====================================================================
        initCustomTrackCursor(cur, startSpawn_, startGateIdx);

        if (customPieces) {
            for (EditorPieceType piece : *customPieces) {
                applyEditorPiece(cur, piece, &cpIndices, &finishGateIdx, &hasFinishGate, &stuntRings, &closedCircuit_);
            }
        }

        if (closedCircuit_) {
            // Ensure at least 1 mid-circuit checkpoint so laps cannot be cheesed in reverse!
            if (cpIndices.empty() && cur.nodes.size() > 16) {
                cpIndices.push_back(cur.nodes.size() / 2);
            }
            // The Start Gantry acts as the official Lap / Finish line on closed circuits!
            finishGateIdx = startGateIdx;
            hasFinishGate = true;
        }

        // Default medal estimates scaled by track length (3x for 3-lap closed circuits, replaced by Author time once validated!)
        float lapScale = closedCircuit_ ? 3.0f : 1.0f;
        float estSec = std::max(10.0f, (cur.vDist / 42.0f) * lapScale);
        medalTimes_ = {estSec * 0.90f, estSec * 1.05f, estSec * 1.25f, estSec * 1.60f};
    }

    // Store active snap end cursor & bounding sphere for Editor 3D camera navigation / overview
    if (!cur.nodes.empty()) {
        endPos_ = cur.nodes.back().pos;
        endForward_ = cur.nodes.back().forward;
        Vec3 mn = cur.nodes.front().pos;
        Vec3 mx = cur.nodes.front().pos;
        for (const auto& n : cur.nodes) {
            mn = minVec(mn, n.pos);
            mx = maxVec(mx, n.pos);
        }
        boundsCenter_ = (mn + mx) * 0.5f;
        boundsRadius_ = std::max(45.0f, length(mx - mn) * 0.55f);
    }

    // ------------------------------------------------------------------------
    // Build GPU Meshes + Solid Collision Mesh from TrackNodes
    // ------------------------------------------------------------------------
    MeshData asphaltMd, boostMd, iceMd, curbMd, concreteMd, guardrailMd;
    MeshData gantryFrameMd, gantryStartGlowMd, gantryFinishGlowMd, stuntRingGlowMd, snapCursorMd;
    std::vector<MeshData> cpGlowMds;

    const auto& nodes = cur.nodes;
    float pillarAccum = 0.0f;
    float tubeRibAccum = 0.0f;

    for (size_t i = 0; i + 1 < nodes.size(); ++i) {
        const TrackNode& a = nodes[i];
        const TrackNode& b = nodes[i + 1];
        if (a.isGap) {
            // Never place a pillar or cross-beam right at the front lip of a jump landing deck!
            pillarAccum = 0.0f;
            continue;
        }

        float segLen = length(b.pos - a.pos);
        pillarAccum += segLen;
        tubeRibAccum += segLen;

        float hwa = a.width * 0.5f;
        float hwb = b.width * 0.5f;
        float curbW = 0.72f;
        float deckThick = 0.95f;
        float railH = 0.98f;

        Vec3 aL = a.pos - a.right * hwa;
        Vec3 aR = a.pos + a.right * hwa;
        Vec3 bL = b.pos - b.right * hwb;
        Vec3 bR = b.pos + b.right * hwb;

        MeshData* surfMd = &asphaltMd;
        if (b.surface == SurfaceType::Boost) surfMd = &boostMd;
        else if (b.surface == SurfaceType::Ice) surfMd = &iceMd;

        pushRibbonQuad(*surfMd, aL, aR, bR, bL, a.up, b.up,
                       {0.0f, a.vCoord}, {1.0f, a.vCoord}, {1.0f, b.vCoord}, {0.0f, b.vCoord},
                       {1, 1, 1, 1});

        addTriCollision(collisionTris_, aL, aR, bR, b.surface);
        addTriCollision(collisionTris_, aL, bR, bL, b.surface);

        // Curbs
        Vec3 aCL = aL - a.right * curbW + a.up * 0.08f;
        Vec3 aCR = aR + a.right * curbW + a.up * 0.08f;
        Vec3 bCL = bL - b.right * curbW + b.up * 0.08f;
        Vec3 bCR = bR + b.right * curbW + b.up * 0.08f;

        pushRibbonQuad(curbMd, aCL, aL, bL, bCL, a.up, b.up,
                       {0, a.vCoord * 2.0f}, {1, a.vCoord * 2.0f}, {1, b.vCoord * 2.0f}, {0, b.vCoord * 2.0f});
        pushRibbonQuad(curbMd, aR, aCR, bCR, bR, a.up, b.up,
                       {0, a.vCoord * 2.0f}, {1, a.vCoord * 2.0f}, {1, b.vCoord * 2.0f}, {0, b.vCoord * 2.0f});

        addQuadCollision(collisionTris_, aCL, aL, bL, bCL, SurfaceType::Asphalt);
        addQuadCollision(collisionTris_, aR, aCR, bCR, bR, SurfaceType::Asphalt);

        // Viaduct Deck Structural Sides & Underside (Visual + front-facing Solid Collision)
        Vec3 aBL = aCL - a.up * deckThick;
        Vec3 aBR = aCR - a.up * deckThick;
        Vec3 bBL = bCL - b.up * deckThick;
        Vec3 bBR = bCR - b.up * deckThick;

        pushFlatQuad(concreteMd, aBL, aCL, bCL, bBL, {0, a.vCoord}, {0.3f, a.vCoord}, {0.3f, b.vCoord}, {0, b.vCoord}, {0.82f, 0.85f, 0.90f, 1.0f});
        pushFlatQuad(concreteMd, aCR, aBR, bBR, bCR, {0, a.vCoord}, {0.3f, a.vCoord}, {0.3f, b.vCoord}, {0, b.vCoord}, {0.82f, 0.85f, 0.90f, 1.0f});
        pushFlatQuad(concreteMd, aBR, aBL, bBL, bBR, {0, a.vCoord}, {1, a.vCoord}, {1, b.vCoord}, {0, b.vCoord}, {0.58f, 0.62f, 0.68f, 1.0f});

        addQuadCollision(collisionTris_, aBL, aCL, bCL, bBL, SurfaceType::Solid);
        addQuadCollision(collisionTris_, aCR, aBR, bBR, bCR, SurfaceType::Solid);
        addQuadCollision(collisionTris_, aBR, aBL, bBL, bBR, SurfaceType::Solid);

        // Guardrails (Visual 0.98m rail + tall 2.4m inward collision barrier so curves/wallrides NEVER leak!)
        auto addWallRail = [&](const Vec3& pA, const Vec3& pB, const Vec3& outDirA, const Vec3& outDirB, bool isRight) {
            Vec3 topA = pA + a.up * railH;
            Vec3 topB = pB + b.up * railH;
            Vec3 colTopA = pA + a.up * 2.40f;
            Vec3 colTopB = pB + b.up * 2.40f;
            Vec3 colBotA = pA - a.up * 0.25f;
            Vec3 colBotB = pB - b.up * 0.25f;
            Vec3 outerA = pA + outDirA * 0.28f;
            Vec3 outerB = pB + outDirB * 0.28f;
            Vec3 outerTopA = topA + outDirA * 0.28f;
            Vec3 outerTopB = topB + outDirB * 0.28f;

            Vec4 railCol = {0.92f, 0.94f, 0.98f, 1.0f};
            if (isRight) {
                pushFlatQuad(guardrailMd, pA, topA, topB, pB, {0, a.vCoord}, {1, a.vCoord}, {1, b.vCoord}, {0, b.vCoord}, railCol);
                pushFlatQuad(guardrailMd, topA, outerTopA, outerTopB, topB, {0, a.vCoord}, {0.3f, a.vCoord}, {0.3f, b.vCoord}, {0, b.vCoord}, {1.0f, 0.40f, 0.10f, 1.0f});
                pushFlatQuad(guardrailMd, outerTopA, outerA, outerB, outerTopB, {0, a.vCoord}, {1, a.vCoord}, {1, b.vCoord}, {0, b.vCoord}, railCol);
                addQuadCollision(collisionTris_, colBotA, colTopA, colTopB, colBotB, SurfaceType::Wall);
            } else {
                pushFlatQuad(guardrailMd, topA, pA, pB, topB, {0, a.vCoord}, {1, a.vCoord}, {1, b.vCoord}, {0, b.vCoord}, railCol);
                pushFlatQuad(guardrailMd, outerTopA, topA, topB, outerTopB, {0, a.vCoord}, {0.3f, a.vCoord}, {0.3f, b.vCoord}, {0, b.vCoord}, {0.10f, 0.78f, 1.0f, 1.0f});
                pushFlatQuad(guardrailMd, outerA, outerTopA, outerTopB, outerB, {0, a.vCoord}, {1, a.vCoord}, {1, b.vCoord}, {0, b.vCoord}, railCol);
                addQuadCollision(collisionTris_, colTopA, colBotA, colBotB, colTopB, SurfaceType::Wall);
            }
        };

        if (b.leftWall)  addWallRail(aCL, bCL, -a.right, -b.right, false);
        if (b.rightWall) addWallRail(aCR, bCR,  a.right,  b.right, true);

        if (b.isTube && (b.suppressPillars || tubeRibAccum >= 7.5f)) {
            tubeRibAccum = 0.0f;
            addTubeRib(gantryFrameMd, stuntRingGlowMd, b);
        }

        if (!a.suppressPillars && a.up.y > 0.90f && std::fabs(a.forward.y) < 0.14f && pillarAccum >= 26.0f) {
            pillarAccum = 0.0f;
            addPillar(concreteMd, collisionTris_, a.pos, a.right, a.forward, a.width);
        }
    }

    // Glowing Editor Snap Cursor marker at the active end of the track (hidden once circuit is closed!)
    if (!nodes.empty() && !closedCircuit_) {
        const TrackNode& last = nodes.back();
        Vec3 c = last.pos + last.forward * 3.5f + last.up * 0.65f;
        pushOrientedBox(snapCursorMd, c, last.right, last.up, last.forward, {last.width * 0.45f, 0.22f, 0.55f}, {0.12f, 0.96f, 1.0f, 1.0f});
        pushOrientedBox(snapCursorMd, c + last.forward * 2.8f, last.right, last.up, last.forward, {2.2f, 0.28f, 2.2f}, {1.0f, 0.52f, 0.08f, 1.0f});
    }

    for (const auto& ring : stuntRings) {
        addStuntJumpRing(gantryFrameMd, stuntRingGlowMd, ring.center, ring.right, ring.up, ring.forward, ring.radius);
    }

    // Stadium ground fallback collision
    {
        constexpr float G = 420.0f;
        addTriCollision(collisionTris_, {-G, 0, G}, {G, 0, G}, {G, 0, -G}, SurfaceType::Ground);
        addTriCollision(collisionTris_, {-G, 0, G}, {G, 0, -G}, {-G, 0, -G}, SurfaceType::Ground);
    }

    // Start, Checkpoints, and Finish Gates
    auto addGateAt = [&](size_t idx, int cpIndex, bool isFinish, bool isStart) {
        if (idx >= nodes.size()) return;
        const TrackNode& n = nodes[idx];
        if (isStart) {
            addStartGantry(gantryFrameMd, gantryStartGlowMd, collisionTris_, n.pos, n.right, n.up, n.forward, n.width, {0.15f, 1.0f, 0.45f, 1.0f});
            return;
        }
        CheckpointGate gate;
        gate.position = n.pos;
        gate.forward  = n.forward;
        gate.right    = n.right;
        gate.up       = n.up;
        gate.halfWidth = n.width * 0.5f + 1.8f;
        gate.height    = 24.0f; // Tall trigger volume so high jumps always register!
        gate.index     = cpIndex;
        gate.isFinish  = isFinish;
        checkpoints_.push_back(gate);

        if (isFinish) {
            // On a closed circuit, Start Gantry is already drawn at finishGateIdx == startGateIdx!
            if (!(closedCircuit_ && idx == startGateIdx)) {
                addOpenGate(gantryFrameMd, gantryFinishGlowMd, collisionTris_, n.pos, n.right, n.up, n.forward, n.width, {1.0f, 0.55f, 0.08f, 1.0f}, true);
            } else {
                // Add glowing checkered orange-gold threshold strip under the Start/Finish gantry!
                pushOrientedBox(gantryFinishGlowMd, n.pos + n.up * 0.045f, n.right, n.up, n.forward,
                                {n.width * 0.50f, 0.035f, 0.90f}, {1.0f, 0.58f, 0.10f, 1.0f});
            }
        } else {
            MeshData cpGlow;
            addOpenGate(gantryFrameMd, cpGlow, collisionTris_, n.pos, n.right, n.up, n.forward, n.width, {0.08f, 0.88f, 1.0f, 1.0f}, false);
            cpGlow.computeTangents();
            cpGlowMds.push_back(std::move(cpGlow));
        }
    };

    addGateAt(startGateIdx, -1, false, true);
    for (size_t i = 0; i < cpIndices.size(); ++i) {
        addGateAt(cpIndices[i], static_cast<int>(i), false, false);
    }
    if (hasFinishGate) {
        addGateAt(finishGateIdx, static_cast<int>(cpIndices.size()), true, false);
    }

    asphaltMd.computeTangents();
    boostMd.computeTangents();
    iceMd.computeTangents();
    curbMd.computeTangents();
    concreteMd.computeTangents();
    guardrailMd.computeTangents();
    gantryFrameMd.computeTangents();
    gantryStartGlowMd.computeTangents();
    gantryFinishGlowMd.computeTangents();
    stuntRingGlowMd.computeTangents();
    snapCursorMd.computeTangents();

    asphaltMesh_.upload(asphaltMd);
    boostMesh_.upload(boostMd);
    iceMesh_.upload(iceMd);
    curbMesh_.upload(curbMd);
    concreteMesh_.upload(concreteMd);
    guardrailMesh_.upload(guardrailMd);
    gantryFrameMesh_.upload(gantryFrameMd);
    gantryStartGlowMesh_.upload(gantryStartGlowMd);
    gantryFinishGlowMesh_.upload(gantryFinishGlowMd);
    stuntRingGlowMesh_.upload(stuntRingGlowMd);
    snapCursorMesh_.upload(snapCursorMd);

    checkpointGlowMeshes_.resize(cpGlowMds.size());
    for (size_t i = 0; i < cpGlowMds.size(); ++i) {
        checkpointGlowMeshes_[i].upload(cpGlowMds[i]);
    }

    SP_LOGI("Track [%s] built: %zu nodes, %zu collision tris, %zu gates",
            trackName_.c_str(), nodes.size(), collisionTris_.size(), checkpoints_.size());
}

void Track::destroy() {
    asphaltMesh_.destroy();
    boostMesh_.destroy();
    iceMesh_.destroy();
    curbMesh_.destroy();
    concreteMesh_.destroy();
    guardrailMesh_.destroy();
    gantryFrameMesh_.destroy();
    gantryStartGlowMesh_.destroy();
    gantryFinishGlowMesh_.destroy();
    stuntRingGlowMesh_.destroy();
    snapCursorMesh_.destroy();
    for (auto& m : checkpointGlowMeshes_) m.destroy();
    checkpointGlowMeshes_.clear();
    collisionTris_.clear();
    checkpoints_.clear();
}

void Track::submit(Renderer& renderer, float timeSec, int nextCheckpointIdx, bool showSnapCursor) const {
    auto& tex = renderer.textures();

    Material asphaltMat;
    asphaltMat.baseColor = {1, 1, 1, 1};
    asphaltMat.roughness = 0.92f;
    asphaltMat.textures = &tex.asphalt;
    renderer.submit({&asphaltMesh_, Mat4::identity(), asphaltMat});

    Material boostMat;
    boostMat.baseColor = {1, 1, 1, 1};
    boostMat.roughness = 0.75f;
    boostMat.metallic = 0.2f;
    boostMat.textures = &tex.boostPad;
    boostMat.texEmissiveBoost = 3.8f;
    boostMat.uvScroll = {0.0f, -std::fmod(timeSec * 2.2f, 1.0f)};
    renderer.submit({&boostMesh_, Mat4::identity(), boostMat});

    Material iceMat;
    iceMat.baseColor = {0.95f, 0.98f, 1.0f, 1.0f};
    iceMat.roughness = 0.85f;
    iceMat.metallic = 0.05f;
    iceMat.clearcoat = 0.9f;
    iceMat.clearcoatRoughness = 0.04f;
    iceMat.textures = &tex.iceTrack;
    renderer.submit({&iceMesh_, Mat4::identity(), iceMat});

    Material curbMat;
    curbMat.baseColor = {1, 1, 1, 1};
    curbMat.roughness = 0.9f;
    curbMat.textures = &tex.curb;
    renderer.submit({&curbMesh_, Mat4::identity(), curbMat});

    Material concreteMat;
    concreteMat.baseColor = {1, 1, 1, 1};
    concreteMat.roughness = 0.92f;
    concreteMat.textures = &tex.concrete;
    renderer.submit({&concreteMesh_, Mat4::identity(), concreteMat});

    Material railMat;
    railMat.baseColor = {1, 1, 1, 1};
    railMat.roughness = 0.28f;
    railMat.metallic = 0.78f;
    railMat.clearcoat = 0.35f;
    renderer.submit({&guardrailMesh_, Mat4::identity(), railMat});

    Material gantryMat;
    gantryMat.baseColor = {1, 1, 1, 1};
    gantryMat.roughness = 0.34f;
    gantryMat.metallic = 0.72f;
    renderer.submit({&gantryFrameMesh_, Mat4::identity(), gantryMat});

    Material startGlow;
    startGlow.baseColor = {0.2f, 1.0f, 0.45f, 1.0f};
    startGlow.emissiveColor = {0.4f, 3.0f, 1.1f};
    startGlow.castShadow = false;
    renderer.submit({&gantryStartGlowMesh_, Mat4::identity(), startGlow});

    for (size_t i = 0; i < checkpointGlowMeshes_.size(); ++i) {
        bool passed = static_cast<int>(i) < nextCheckpointIdx;
        bool active = static_cast<int>(i) == nextCheckpointIdx;
        Material cpGlow;
        if (passed) {
            cpGlow.baseColor = {0.2f, 1.0f, 0.45f, 1.0f};
            cpGlow.emissiveColor = {0.25f, 2.2f, 0.75f};
        } else if (active) {
            float pulse = 0.85f + 0.25f * std::sin(timeSec * 5.0f);
            cpGlow.baseColor = {0.15f, 0.92f, 1.0f, 1.0f};
            cpGlow.emissiveColor = {0.35f * pulse, 2.8f * pulse, 4.2f * pulse};
        } else {
            cpGlow.baseColor = {0.5f, 0.65f, 0.8f, 1.0f};
            cpGlow.emissiveColor = {0.3f, 0.7f, 1.1f};
        }
        cpGlow.castShadow = false;
        renderer.submit({&checkpointGlowMeshes_[i], Mat4::identity(), cpGlow});
    }

    if (gantryFinishGlowMesh_.valid()) {
        Material finishGlow;
        float fPulse = 0.9f + 0.25f * std::sin(timeSec * 6.5f);
        finishGlow.baseColor = {1.0f, 0.55f, 0.08f, 1.0f};
        finishGlow.emissiveColor = {4.2f * fPulse, 1.8f * fPulse, 0.2f};
        finishGlow.castShadow = false;
        renderer.submit({&gantryFinishGlowMesh_, Mat4::identity(), finishGlow});
    }

    if (stuntRingGlowMesh_.valid()) {
        Material ringGlow;
        float rPulse = 0.9f + 0.2f * std::sin(timeSec * 5.0f);
        ringGlow.baseColor = {1.0f, 1.0f, 1.0f, 1.0f};
        ringGlow.emissiveColor = {2.4f * rPulse, 1.6f * rPulse, 0.9f * rPulse};
        ringGlow.castShadow = false;
        renderer.submit({&stuntRingGlowMesh_, Mat4::identity(), ringGlow});
    }

    if (showSnapCursor && snapCursorMesh_.valid()) {
        Material cursorMat;
        float cPulse = 0.8f + 0.4f * std::sin(timeSec * 6.0f);
        cursorMat.baseColor = {1.0f, 1.0f, 1.0f, 1.0f};
        cursorMat.emissiveColor = {1.2f * cPulse, 3.2f * cPulse, 4.0f * cPulse};
        cursorMat.castShadow = false;
        renderer.submit({&snapCursorMesh_, Mat4::identity(), cursorMat});
    }
}

} // namespace sp
