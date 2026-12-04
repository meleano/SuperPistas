#include "world/car_mesh_gen.hpp"
#include <cmath>
#include <vector>

namespace sp {

namespace {

void addQuad(MeshData& md, const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d,
             const Vec4& color = {1, 1, 1, 1}, Vec2 uvScale = {1, 1}) {
    Vec3 n = normalize(cross(b - a, c - a));
    uint32_t base = static_cast<uint32_t>(md.vertices.size());
    md.vertices.push_back({a, n, {1, 0, 0, 1}, {0, 0}, color});
    md.vertices.push_back({b, n, {1, 0, 0, 1}, {uvScale.x, 0}, color});
    md.vertices.push_back({c, n, {1, 0, 0, 1}, {uvScale.x, uvScale.y}, color});
    md.vertices.push_back({d, n, {1, 0, 0, 1}, {0, uvScale.y}, color});
    md.indices.push_back(base + 0);
    md.indices.push_back(base + 1);
    md.indices.push_back(base + 2);
    md.indices.push_back(base + 0);
    md.indices.push_back(base + 2);
    md.indices.push_back(base + 3);
}

void addBox(MeshData& md, const Vec3& center, const Vec3& halfExtents, const Vec4& color = {1, 1, 1, 1}) {
    Vec3 mn = center - halfExtents;
    Vec3 mx = center + halfExtents;
    // +Z
    addQuad(md, {mn.x, mn.y, mx.z}, {mx.x, mn.y, mx.z}, {mx.x, mx.y, mx.z}, {mn.x, mx.y, mx.z}, color);
    // -Z
    addQuad(md, {mx.x, mn.y, mn.z}, {mn.x, mn.y, mn.z}, {mn.x, mx.y, mn.z}, {mx.x, mx.y, mn.z}, color);
    // +X
    addQuad(md, {mx.x, mn.y, mx.z}, {mx.x, mn.y, mn.z}, {mx.x, mx.y, mn.z}, {mx.x, mx.y, mx.z}, color);
    // -X
    addQuad(md, {mn.x, mn.y, mn.z}, {mn.x, mn.y, mx.z}, {mn.x, mx.y, mx.z}, {mn.x, mx.y, mn.z}, color);
    // +Y
    addQuad(md, {mn.x, mx.y, mx.z}, {mx.x, mx.y, mx.z}, {mx.x, mx.y, mn.z}, {mn.x, mx.y, mn.z}, color);
    // -Y
    addQuad(md, {mn.x, mn.y, mn.z}, {mx.x, mn.y, mn.z}, {mx.x, mn.y, mx.z}, {mn.x, mn.y, mx.z}, color);
}

// Smooth lofted closed rings along Z (each ring has M points in CCW order around +Z)
void addLoft(MeshData& md, const std::vector<std::vector<Vec3>>& rings, const Vec4& color) {
    if (rings.size() < 2) return;
    const size_t nRings = rings.size();
    const size_t nPts = rings[0].size();
    uint32_t base = static_cast<uint32_t>(md.vertices.size());

    // Add vertices first
    for (size_t r = 0; r < nRings; ++r) {
        float v = static_cast<float>(r) / static_cast<float>(nRings - 1);
        for (size_t p = 0; p < nPts; ++p) {
            float u = static_cast<float>(p) / static_cast<float>(nPts);
            md.vertices.push_back({rings[r][p], {0, 1, 0}, {1, 0, 0, 1}, {u * 2.0f, v * 4.0f}, color});
        }
    }

    // Add triangles and accumulate smooth vertex normals
    std::vector<Vec3> accNorm(nRings * nPts, Vec3{0, 0, 0});
    for (size_t r = 0; r + 1 < nRings; ++r) {
        for (size_t p = 0; p < nPts; ++p) {
            size_t pn = (p + 1) % nPts;
            uint32_t i00 = base + static_cast<uint32_t>(r * nPts + p);
            uint32_t i10 = base + static_cast<uint32_t>((r + 1) * nPts + p);
            uint32_t i11 = base + static_cast<uint32_t>((r + 1) * nPts + pn);
            uint32_t i01 = base + static_cast<uint32_t>(r * nPts + pn);

            md.indices.push_back(i00); md.indices.push_back(i11); md.indices.push_back(i10);
            md.indices.push_back(i00); md.indices.push_back(i01); md.indices.push_back(i11);

            Vec3 n1 = cross(md.vertices[i11].pos - md.vertices[i00].pos,
                            md.vertices[i10].pos - md.vertices[i00].pos);
            Vec3 n2 = cross(md.vertices[i01].pos - md.vertices[i00].pos,
                            md.vertices[i11].pos - md.vertices[i00].pos);
            accNorm[r * nPts + p] += n1 + n2;
            accNorm[(r + 1) * nPts + p] += n1;
            accNorm[(r + 1) * nPts + pn] += n1 + n2;
            accNorm[r * nPts + pn] += n2;
        }
    }

    for (size_t i = 0; i < accNorm.size(); ++i) {
        md.vertices[base + i].normal = normalize(accNorm[i]);
    }

    // Cap front (r=0) and back (r=nRings-1)
    auto addCap = [&](size_t ringIdx, bool flip) {
        Vec3 center{0, 0, 0};
        for (const auto& pt : rings[ringIdx]) center += pt;
        center = center / static_cast<float>(nPts);
        Vec3 n = flip ? Vec3{0, 0, 1} : Vec3{0, 0, -1};
        uint32_t cIdx = static_cast<uint32_t>(md.vertices.size());
        md.vertices.push_back({center, n, {1, 0, 0, 1}, {0.5f, 0.5f}, color});
        for (size_t p = 0; p < nPts; ++p) {
            uint32_t cur = static_cast<uint32_t>(md.vertices.size());
            md.vertices.push_back({rings[ringIdx][p], n, {1, 0, 0, 1}, {0.5f, 0.5f}, color});
            (void)cur;
        }
        uint32_t ringBase = cIdx + 1;
        for (size_t p = 0; p < nPts; ++p) {
            uint32_t a = ringBase + static_cast<uint32_t>(p);
            uint32_t b = ringBase + static_cast<uint32_t>((p + 1) % nPts);
            if (flip) {
                md.indices.push_back(cIdx); md.indices.push_back(a); md.indices.push_back(b);
            } else {
                md.indices.push_back(cIdx); md.indices.push_back(b); md.indices.push_back(a);
            }
        }
    };
    addCap(0, false);
    addCap(nRings - 1, true);
}

struct BodyStation {
    float z;
    float halfW;
    float bottomY;
    float beltY;
    float topY;
    float topHalfW;
};

// Build a sculpted hypercar body shell from 11 smooth longitudinal cross-sections (-Z = front nose, +Z = rear tail)
MeshData buildHypercarBody() {
    const std::vector<BodyStation> stations = {
        {-2.18f, 0.42f, 0.24f, 0.34f, 0.38f, 0.30f}, // Sharp aero nose tip
        {-2.02f, 0.78f, 0.22f, 0.46f, 0.50f, 0.58f}, // Front bumper
        {-1.65f, 0.96f, 0.24f, 0.62f, 0.66f, 0.72f}, // Front wheel arches peak
        {-1.10f, 0.98f, 0.23f, 0.68f, 0.72f, 0.78f}, // Hood/A-pillar base
        {-0.45f, 0.91f, 0.22f, 0.69f, 0.76f, 0.72f}, // Sculpted side waist intake
        { 0.30f, 0.94f, 0.22f, 0.73f, 0.80f, 0.75f}, // Mid-engine haunch rise
        { 0.95f, 1.02f, 0.24f, 0.80f, 0.86f, 0.82f}, // Muscular rear fenders
        { 1.50f, 1.00f, 0.26f, 0.82f, 0.87f, 0.80f}, // Rear deck
        { 1.92f, 0.92f, 0.30f, 0.78f, 0.83f, 0.74f}, // Rear taper
        { 2.12f, 0.82f, 0.36f, 0.72f, 0.76f, 0.66f}, // Rear transom
    };

    std::vector<std::vector<Vec3>> rings;
    rings.reserve(stations.size());

    for (const auto& s : stations) {
        // 12-point smooth cross section around +Z (CCW when viewed from +Z)
        float midSideY = lerpf(s.bottomY, s.beltY, 0.55f);
        float shoulderX = lerpf(s.halfW, s.topHalfW, 0.35f);
        float shoulderY = lerpf(s.beltY, s.topY, 0.68f);
        float deckCrown = s.topY + 0.03f;

        std::vector<Vec3> ring = {
            { 0.0f,        s.bottomY, s.z}, // 0 bottom center
            { s.halfW*0.86f, s.bottomY + 0.04f, s.z}, // 1 bottom-right sill
            { s.halfW,     midSideY,  s.z}, // 2 right lower flank
            { s.halfW*0.98f, s.beltY, s.z}, // 3 right beltline
            { shoulderX,   shoulderY, s.z}, // 4 right fender shoulder
            { s.topHalfW,  s.topY,    s.z}, // 5 right upper deck
            { 0.0f,        deckCrown, s.z}, // 6 top centerline
            {-s.topHalfW,  s.topY,    s.z}, // 7 left upper deck
            {-shoulderX,   shoulderY, s.z}, // 8 left fender shoulder
            {-s.halfW*0.98f, s.beltY, s.z}, // 9 left beltline
            {-s.halfW,     midSideY,  s.z}, // 10 left lower flank
            {-s.halfW*0.86f, s.bottomY + 0.04f, s.z}, // 11 bottom-left sill
        };
        rings.push_back(std::move(ring));
    }

    MeshData md;
    addLoft(md, rings, {1, 1, 1, 1});
    md.computeTangents();
    return md;
}

// Teardrop jet-fighter cockpit canopy
MeshData buildCockpitCanopy() {
    struct CStation { float z, hw, by, ty, thw; };
    const std::vector<CStation> st = {
        {-1.08f, 0.42f, 0.66f, 0.72f, 0.24f},
        {-0.75f, 0.64f, 0.68f, 0.96f, 0.44f},
        {-0.25f, 0.68f, 0.70f, 1.14f, 0.48f},
        { 0.30f, 0.64f, 0.73f, 1.13f, 0.44f},
        { 0.85f, 0.52f, 0.78f, 1.00f, 0.32f},
        { 1.38f, 0.32f, 0.82f, 0.87f, 0.16f},
    };
    std::vector<std::vector<Vec3>> rings;
    for (const auto& s : st) {
        std::vector<Vec3> r = {
            { 0.0f,  s.by, s.z},
            { s.hw,  s.by, s.z},
            { lerpf(s.hw, s.thw, 0.45f), lerpf(s.by, s.ty, 0.58f), s.z},
            { s.thw, s.ty - 0.02f, s.z},
            { 0.0f,  s.ty + 0.02f, s.z},
            {-s.thw, s.ty - 0.02f, s.z},
            {-lerpf(s.hw, s.thw, 0.45f), lerpf(s.by, s.ty, 0.58f), s.z},
            {-s.hw,  s.by, s.z},
        };
        rings.push_back(std::move(r));
    }
    MeshData md;
    addLoft(md, rings, {1, 1, 1, 1});
    md.computeTangents();
    return md;
}

// Carbon fiber front splitter, side skirts, rear diffuser & sculpted GT wing
MeshData buildCarbonAero() {
    MeshData md;
    // Front aero splitter
    addBox(md, {0.0f, 0.19f, -2.02f}, {0.96f, 0.03f, 0.30f});
    // Front splitter side canards
    addBox(md, {-0.96f, 0.26f, -1.96f}, {0.025f, 0.08f, 0.22f});
    addBox(md, { 0.96f, 0.26f, -1.96f}, {0.025f, 0.08f, 0.22f});

    // Side skirts
    addBox(md, {-0.94f, 0.20f, 0.0f}, {0.08f, 0.035f, 1.05f});
    addBox(md, { 0.94f, 0.20f, 0.0f}, {0.08f, 0.035f, 1.05f});

    // Rear diffuser + vertical aero strakes
    addBox(md, {0.0f, 0.26f, 2.02f}, {0.82f, 0.09f, 0.16f});
    for (float sx : {-0.52f, -0.26f, 0.0f, 0.26f, 0.52f}) {
        addBox(md, {sx, 0.25f, 2.12f}, {0.02f, 0.10f, 0.12f});
    }

    // Sculpted GT rear wing: dual swan-neck pylons + swept airfoil + endplates
    addBox(md, {-0.40f, 0.98f, 1.84f}, {0.03f, 0.22f, 0.12f});
    addBox(md, { 0.40f, 0.98f, 1.84f}, {0.03f, 0.22f, 0.12f});
    // Main wing blade (slightly pitched for downforce look)
    addQuad(md, {-1.04f, 1.15f, 1.72f}, {1.04f, 1.15f, 1.72f}, {1.04f, 1.24f, 2.12f}, {-1.04f, 1.24f, 2.12f});
    addQuad(md, {-1.04f, 1.12f, 1.74f}, {-1.04f, 1.20f, 2.12f}, {1.04f, 1.20f, 2.12f}, {1.04f, 1.12f, 1.74f});
    addQuad(md, {-1.04f, 1.24f, 2.12f}, {1.04f, 1.24f, 2.12f}, {1.04f, 1.20f, 2.12f}, {-1.04f, 1.20f, 2.12f});
    addQuad(md, {1.04f, 1.15f, 1.72f}, {-1.04f, 1.15f, 1.72f}, {-1.04f, 1.12f, 1.74f}, {1.04f, 1.12f, 1.74f});
    // Wing endplates
    addBox(md, {-1.05f, 1.16f, 1.92f}, {0.025f, 0.14f, 0.26f});
    addBox(md, { 1.05f, 1.16f, 1.92f}, {0.025f, 0.14f, 0.26f});

    // Dorsal shark fin on rear deck
    addBox(md, {0.0f, 0.96f, 1.28f}, {0.022f, 0.14f, 0.42f});

    md.computeTangents();
    return md;
}

MeshData buildHeadlights() {
    MeshData md;
    // Sleek angular DRL blades
    addBox(md, {-0.64f, 0.48f, -1.97f}, {0.20f, 0.045f, 0.08f});
    addBox(md, { 0.64f, 0.48f, -1.97f}, {0.20f, 0.045f, 0.08f});
    md.computeTangents();
    return md;
}

MeshData buildBrakeLights() {
    MeshData md;
    // Full-width aggressive hypercar LED rear bar + side fangs
    addBox(md, {0.0f, 0.68f, 2.12f}, {0.78f, 0.038f, 0.04f});
    addBox(md, {-0.76f, 0.62f, 2.11f}, {0.04f, 0.07f, 0.04f});
    addBox(md, { 0.76f, 0.62f, 2.11f}, {0.04f, 0.07f, 0.04f});
    md.computeTangents();
    return md;
}

MeshData buildExhaustGlow() {
    MeshData md;
    addBox(md, {-0.28f, 0.44f, 2.14f}, {0.09f, 0.055f, 0.05f});
    addBox(md, { 0.28f, 0.44f, 2.14f}, {0.09f, 0.055f, 0.05f});
    md.computeTangents();
    return md;
}

void buildWheelMeshes(Mesh& tireOut, Mesh& rimOut, float radius) {
    constexpr int segs = 24;
    const float halfW = 0.165f;
    const float rimR = radius * 0.64f;

    MeshData tireMd;
    MeshData rimMd;

    // Tire outer tread + beveled sidewalls (wheel spins around X axis)
    auto addCylinderBand = [](MeshData& md, float r0, float x0, float r1, float x1, int nSegs, bool flip) {
        uint32_t base = static_cast<uint32_t>(md.vertices.size());
        for (int i = 0; i <= nSegs; ++i) {
            float a = static_cast<float>(i) / static_cast<float>(nSegs) * kTwoPi;
            float ca = std::cos(a), sa = std::sin(a);
            Vec3 p0{x0, ca * r0, sa * r0};
            Vec3 p1{x1, ca * r1, sa * r1};
            Vec3 n = normalize(Vec3{r0 - r1, ca * (x1 - x0), sa * (x1 - x0)});
            if (flip) n = -n;
            float u = static_cast<float>(i) / static_cast<float>(nSegs);
            md.vertices.push_back({p0, n, {1, 0, 0, 1}, {u, 0}, {1, 1, 1, 1}});
            md.vertices.push_back({p1, n, {1, 0, 0, 1}, {u, 1}, {1, 1, 1, 1}});
        }
        for (int i = 0; i < nSegs; ++i) {
            uint32_t i0 = base + static_cast<uint32_t>(i * 2);
            if (!flip) {
                md.indices.push_back(i0); md.indices.push_back(i0 + 1); md.indices.push_back(i0 + 3);
                md.indices.push_back(i0); md.indices.push_back(i0 + 3); md.indices.push_back(i0 + 2);
            } else {
                md.indices.push_back(i0); md.indices.push_back(i0 + 3); md.indices.push_back(i0 + 1);
                md.indices.push_back(i0); md.indices.push_back(i0 + 2); md.indices.push_back(i0 + 3);
            }
        }
    };

    // Tire profile: left rim -> left shoulder -> tread -> right shoulder -> right rim
    addCylinderBand(tireMd, rimR, -halfW * 0.90f, radius * 0.94f, -halfW, segs, false);
    addCylinderBand(tireMd, radius * 0.94f, -halfW, radius, -halfW * 0.72f, segs, false);
    addCylinderBand(tireMd, radius, -halfW * 0.72f, radius, halfW * 0.72f, segs, false);
    addCylinderBand(tireMd, radius, halfW * 0.72f, radius * 0.94f, halfW, segs, false);
    addCylinderBand(tireMd, radius * 0.94f, halfW, rimR, halfW * 0.90f, segs, false);

    // Metallic alloy rim barrel + 5 sculpted spokes + hub
    addCylinderBand(rimMd, rimR * 0.98f, -halfW * 0.88f, rimR * 0.98f, halfW * 0.88f, segs, true);
    addCylinderBand(rimMd, rimR * 0.25f, -halfW * 0.72f, rimR * 0.25f, halfW * 0.72f, 12, false);

    for (int s = 0; s < 5; ++s) {
        float a = static_cast<float>(s) / 5.0f * kTwoPi;
        float ca = std::cos(a), sa = std::sin(a);
        Vec3 dir{0.0f, ca, sa};
        Vec3 perp{0.0f, -sa, ca};
        float spokeW = 0.032f;
        float rIn = rimR * 0.20f;
        float rOut = rimR * 0.98f;

        for (float side : {-1.0f, 1.0f}) {
            float xOut = side * halfW * 0.76f;
            float xIn  = side * halfW * 0.56f;
            Vec3 p0 = dir * rIn  - perp * spokeW + Vec3{xIn, 0, 0};
            Vec3 p1 = dir * rOut - perp * (spokeW * 0.7f) + Vec3{xOut, 0, 0};
            Vec3 p2 = dir * rOut + perp * (spokeW * 0.7f) + Vec3{xOut, 0, 0};
            Vec3 p3 = dir * rIn  + perp * spokeW + Vec3{xIn, 0, 0};
            if (side > 0.0f) {
                addQuad(rimMd, p0, p1, p2, p3);
            } else {
                addQuad(rimMd, p0, p3, p2, p1);
            }
        }
    }

    tireMd.computeTangents();
    rimMd.computeTangents();
    tireOut.upload(tireMd);
    rimOut.upload(rimMd);
}

} // namespace

void CarVisuals::init() {
    bodyPaint.upload(buildHypercarBody());
    cockpitGlass.upload(buildCockpitCanopy());
    carbonAero.upload(buildCarbonAero());
    headlights.upload(buildHeadlights());
    brakeLights.upload(buildBrakeLights());
    exhaustGlow.upload(buildExhaustGlow());
    buildWheelMeshes(wheelTire, wheelRim, wheelRadius);
}

void CarVisuals::destroy() {
    bodyPaint.destroy();
    cockpitGlass.destroy();
    carbonAero.destroy();
    headlights.destroy();
    brakeLights.destroy();
    exhaustGlow.destroy();
    wheelTire.destroy();
    wheelRim.destroy();
}

const CarLivery& CarVisuals::livery(int index) {
    static constexpr CarLivery kLiveries[kLiveryCount] = {
        {"ROJO SUPER",   {0.95f, 0.19f, 0.06f, 1.0f}, 0.24f, 0.68f, 1.0f, 0},
        {"AZUL COBALTO", {0.06f, 0.38f, 0.96f, 1.0f}, 0.20f, 0.78f, 1.0f, 2},
        {"ESMERALDA GT", {0.05f, 0.72f, 0.36f, 1.0f}, 0.22f, 0.72f, 1.0f, 4},
        {"ORO CAMPEON",  {0.98f, 0.74f, 0.12f, 1.0f}, 0.18f, 0.90f, 1.0f, 7},
        {"PERLA CARBON", {0.94f, 0.96f, 0.99f, 1.0f}, 0.16f, 0.42f, 1.0f, 10},
    };
    int idx = (index % kLiveryCount + kLiveryCount) % kLiveryCount;
    return kLiveries[idx];
}

void CarVisuals::submit(Renderer& renderer,
                        const Mat4& bodyModel,
                        const float wheelSpinRad[4],
                        const float wheelSteerRad[4],
                        const float wheelSuspOffset[4],
                        float brakeIntensity,
                        float boostIntensity,
                        int liveryIndex) const {
    auto& tex = renderer.textures();
    const CarLivery& liv = livery(liveryIndex);

    // 1. Metallic Clearcoat Automotive Paint
    Material paintMat;
    paintMat.baseColor = liv.baseColor;
    paintMat.roughness = liv.roughness;
    paintMat.metallic = liv.metallic;
    paintMat.clearcoat = liv.clearcoat;
    paintMat.clearcoatRoughness = 0.035f;
    renderer.submit({&bodyPaint, bodyModel, paintMat});

    // 2. Tinted Reflective Jet Canopy Glass
    Material glassMat;
    glassMat.baseColor = {0.03f, 0.05f, 0.09f, 1.0f};
    glassMat.roughness = 0.04f;
    glassMat.metallic = 0.15f;
    glassMat.clearcoat = 1.0f;
    glassMat.clearcoatRoughness = 0.02f;
    renderer.submit({&cockpitGlass, bodyModel, glassMat});

    // 3. Carbon Fiber Aero Kit
    Material carbonMat;
    carbonMat.baseColor = {0.85f, 0.85f, 0.88f, 1.0f};
    carbonMat.roughness = 0.95f;
    carbonMat.metallic = 0.1f;
    carbonMat.clearcoat = 0.45f;
    carbonMat.clearcoatRoughness = 0.08f;
    carbonMat.textures = &tex.carbon;
    carbonMat.uvScale = {3.0f, 3.0f};
    renderer.submit({&carbonAero, bodyModel, carbonMat});

    // 4. Crisp HDR LED Headlights
    Material headMat;
    headMat.baseColor = {1.0f, 1.0f, 1.0f, 1.0f};
    headMat.emissiveColor = {2.4f, 2.8f, 3.4f};
    headMat.roughness = 0.1f;
    headMat.castShadow = false;
    renderer.submit({&headlights, bodyModel, headMat});

    // 5. Dynamic HDR Brake / Tail LED Lightbar
    Material brakeMat;
    float b = 0.65f + brakeIntensity * 5.8f;
    brakeMat.baseColor = {0.9f, 0.05f, 0.02f, 1.0f};
    brakeMat.emissiveColor = {b * 1.15f, b * 0.06f, b * 0.03f};
    brakeMat.roughness = 0.12f;
    brakeMat.castShadow = false;
    renderer.submit({&brakeLights, bodyModel, brakeMat});

    // 6. Dynamic Exhaust Plasma / Boost Glow
    Material exhaustMat;
    exhaustMat.baseColor = {0.1f, 0.1f, 0.12f, 1.0f};
    exhaustMat.emissiveColor = {
        0.5f + boostIntensity * 4.5f,
        0.25f + boostIntensity * 2.8f,
        0.10f + boostIntensity * 5.5f
    };
    exhaustMat.castShadow = false;
    renderer.submit({&exhaustGlow, bodyModel, exhaustMat});

    // 7. Four Individual Articulated 3D Wheels
    Material tireMat;
    tireMat.baseColor = {0.06f, 0.065f, 0.075f, 1.0f};
    tireMat.roughness = 0.72f;
    tireMat.metallic = 0.0f;

    Material rimMat;
    rimMat.baseColor = {0.82f, 0.85f, 0.90f, 1.0f};
    rimMat.roughness = 0.16f;
    rimMat.metallic = 0.95f;
    rimMat.clearcoat = 0.5f;

    for (int i = 0; i < 4; ++i) {
        Vec3 pos = wheelOffsets[i];
        pos.y += wheelSuspOffset[i];
        Quat qSteer = Quat::fromAxisAngle({0, 1, 0}, wheelSteerRad[i]);
        Quat qSpin  = Quat::fromAxisAngle({1, 0, 0}, -wheelSpinRad[i]);
        Mat4 wheelLocal = Mat4::translate(pos) * Mat4::fromQuat(qSteer * qSpin);
        Mat4 wheelWorld = bodyModel * wheelLocal;

        renderer.submit({&wheelTire, wheelWorld, tireMat});
        renderer.submit({&wheelRim, wheelWorld, rimMat});
    }
}

void CarVisuals::submitGhost(Renderer& renderer, const Mat4& bodyModel, float alphaScale) const {
    float a = clampf(alphaScale, 0.0f, 1.0f);
    if (a < 0.03f) return;

    Material ghostBody;
    ghostBody.baseColor = {0.10f, 0.88f, 1.0f, 0.34f * a};
    ghostBody.emissiveColor = {0.16f * a, 1.35f * a, 2.05f * a};
    ghostBody.roughness = 0.18f;
    ghostBody.metallic = 0.35f;
    ghostBody.clearcoat = 0.8f;
    ghostBody.castShadow = false;
    ghostBody.transparent = true;
    renderer.submit({&bodyPaint, bodyModel, ghostBody});

    Material ghostAccent = ghostBody;
    ghostAccent.baseColor = {0.35f, 0.95f, 1.0f, 0.26f * a};
    ghostAccent.emissiveColor = {0.22f * a, 1.05f * a, 1.65f * a};
    renderer.submit({&cockpitGlass, bodyModel, ghostAccent});
    renderer.submit({&carbonAero, bodyModel, ghostAccent});

    for (int i = 0; i < 4; ++i) {
        Mat4 wheelWorld = bodyModel * Mat4::translate(wheelOffsets[i]);
        renderer.submit({&wheelTire, wheelWorld, ghostAccent});
    }
}

} // namespace sp
