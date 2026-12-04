#include "physics/collision.hpp"
#include <algorithm>
#include <cmath>

namespace sp {

namespace {

bool rayIntersectsAabb(const Vec3& orig, const Vec3& invDir, const Vec3& bMin, const Vec3& bMax, float maxT) {
    float tx1 = (bMin.x - orig.x) * invDir.x;
    float tx2 = (bMax.x - orig.x) * invDir.x;
    float tmin = std::min(tx1, tx2);
    float tmax = std::max(tx1, tx2);

    float ty1 = (bMin.y - orig.y) * invDir.y;
    float ty2 = (bMax.y - orig.y) * invDir.y;
    tmin = std::max(tmin, std::min(ty1, ty2));
    tmax = std::min(tmax, std::max(ty1, ty2));

    float tz1 = (bMin.z - orig.z) * invDir.z;
    float tz2 = (bMax.z - orig.z) * invDir.z;
    tmin = std::max(tmin, std::min(tz1, tz2));
    tmax = std::min(tmax, std::max(tz1, tz2));

    return tmax >= std::max(0.0f, tmin) && tmin <= maxT;
}

bool rayIntersectsTriangleFront(const Vec3& orig, const Vec3& dir, const CollisionTri& tri, float maxT, float& outT) {
    // Only collide with front-facing triangles (approaching from outside/above the surface)
    if (dot(dir, tri.normal) >= -1e-5f) return false;

    constexpr float eps = 1e-6f;
    Vec3 e1 = tri.v1 - tri.v0;
    Vec3 e2 = tri.v2 - tri.v0;
    Vec3 h = cross(dir, e2);
    float a = dot(e1, h);
    if (std::fabs(a) < eps) return false;
    float f = 1.0f / a;
    Vec3 s = orig - tri.v0;
    float u = f * dot(s, h);
    if (u < -0.002f || u > 1.002f) return false;
    Vec3 q = cross(s, e1);
    float v = f * dot(dir, q);
    if (v < -0.002f || u + v > 1.002f) return false;
    float t = f * dot(e2, q);
    if (t >= 0.0f && t <= maxT) {
        outT = t;
        return true;
    }
    return false;
}

Vec3 closestPointOnTriangle(const Vec3& p, const Vec3& a, const Vec3& b, const Vec3& c) {
    Vec3 ab = b - a, ac = c - a, ap = p - a;
    float d1 = dot(ab, ap), d2 = dot(ac, ap);
    if (d1 <= 0.0f && d2 <= 0.0f) return a;

    Vec3 bp = p - b;
    float d3 = dot(ab, bp), d4 = dot(ac, bp);
    if (d3 >= 0.0f && d4 <= d3) return b;

    float vc = d1 * d4 - d3 * d2;
    if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f) {
        float v = d1 / (d1 - d3);
        return a + ab * v;
    }

    Vec3 cp = p - c;
    float d5 = dot(ab, cp), d6 = dot(ac, cp);
    if (d6 >= 0.0f && d5 <= d6) return c;

    float vb = d5 * d2 - d1 * d6;
    if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f) {
        float w = d2 / (d2 - d6);
        return a + ac * w;
    }

    float va = d3 * d6 - d5 * d4;
    if (va <= 0.0f && (d4 - d3) >= 0.0f && (d5 - d6) >= 0.0f) {
        float w = (d4 - d3) / ((d4 - d3) + (d5 - d6));
        return b + (c - b) * w;
    }

    float denom = 1.0f / (va + vb + vc);
    float v = vb * denom;
    float w = vc * denom;
    return a + ab * v + ac * w;
}

} // namespace

void CollisionWorld::build(const std::vector<CollisionTri>& tris) {
    clear();
    if (tris.empty()) return;

    tris_ = tris;
    std::vector<int> indices(tris_.size());
    for (size_t i = 0; i < indices.size(); ++i) indices[i] = static_cast<int>(i);

    nodes_.reserve(tris_.size() * 2);
    buildNode(indices, 0, static_cast<int>(indices.size()));

    std::vector<CollisionTri> reordered(tris_.size());
    for (size_t i = 0; i < indices.size(); ++i) {
        reordered[i] = tris_[static_cast<size_t>(indices[i])];
    }
    tris_.swap(reordered);
}

void CollisionWorld::clear() {
    tris_.clear();
    nodes_.clear();
}

int CollisionWorld::buildNode(std::vector<int>& indices, int start, int end) {
    int nodeIdx = static_cast<int>(nodes_.size());
    nodes_.push_back(BvhNode{});

    Vec3 bMin{1e9f, 1e9f, 1e9f};
    Vec3 bMax{-1e9f, -1e9f, -1e9f};
    for (int i = start; i < end; ++i) {
        const auto& t = tris_[static_cast<size_t>(indices[static_cast<size_t>(i)])];
        bMin = minVec(bMin, t.minB);
        bMax = maxVec(bMax, t.maxB);
    }
    nodes_[static_cast<size_t>(nodeIdx)].minB = bMin;
    nodes_[static_cast<size_t>(nodeIdx)].maxB = bMax;

    int count = end - start;
    if (count <= 6) {
        nodes_[static_cast<size_t>(nodeIdx)].firstTri = start;
        nodes_[static_cast<size_t>(nodeIdx)].triCount = count;
        return nodeIdx;
    }

    Vec3 ext = bMax - bMin;
    int axis = 0;
    if (ext.y > ext.x && ext.y >= ext.z) axis = 1;
    else if (ext.z > ext.x && ext.z >= ext.y) axis = 2;

    int mid = (start + end) / 2;
    std::nth_element(indices.begin() + start, indices.begin() + mid, indices.begin() + end,
                     [&](int a, int b) {
                         const auto& ta = tris_[static_cast<size_t>(a)];
                         const auto& tb = tris_[static_cast<size_t>(b)];
                         float ca = (ta.minB[axis] + ta.maxB[axis]) * 0.5f;
                         float cb = (tb.minB[axis] + tb.maxB[axis]) * 0.5f;
                         return ca < cb;
                     });

    int leftIdx = buildNode(indices, start, mid);
    int rightIdx = buildNode(indices, mid, end);
    nodes_[static_cast<size_t>(nodeIdx)].left = leftIdx;
    nodes_[static_cast<size_t>(nodeIdx)].right = rightIdx;
    return nodeIdx;
}

RayHit CollisionWorld::raycast(const Vec3& origin, const Vec3& dir, float maxDist, bool drivableOnly) const {
    RayHit res;
    if (nodes_.empty() || maxDist <= 1e-6f) return res;

    Vec3 d = normalize(dir);
    Vec3 invDir{
        std::fabs(d.x) > 1e-7f ? 1.0f / d.x : 1e7f,
        std::fabs(d.y) > 1e-7f ? 1.0f / d.y : 1e7f,
        std::fabs(d.z) > 1e-7f ? 1.0f / d.z : 1e7f
    };
    float bestT = maxDist;
    raycastNode(0, origin, d, invDir, bestT, drivableOnly, res);
    return res;
}

void CollisionWorld::raycastNode(int nodeIdx, const Vec3& orig, const Vec3& dir, const Vec3& invDir,
                                 float& bestT, bool drivableOnly, RayHit& out) const {
    const auto& n = nodes_[static_cast<size_t>(nodeIdx)];
    if (!rayIntersectsAabb(orig, invDir, n.minB, n.maxB, bestT)) return;

    if (n.triCount > 0) {
        for (int i = 0; i < n.triCount; ++i) {
            const auto& tri = tris_[static_cast<size_t>(n.firstTri + i)];
            if (drivableOnly && !isDrivableSurface(tri.surface)) continue;
            float t = 0.0f;
            if (rayIntersectsTriangleFront(orig, dir, tri, bestT, t)) {
                bestT = t;
                out.hit = true;
                out.dist = t;
                out.point = orig + dir * t;
                out.normal = tri.normal;
                out.surface = tri.surface;
            }
        }
        return;
    }

    if (n.left >= 0)  raycastNode(n.left, orig, dir, invDir, bestT, drivableOnly, out);
    if (n.right >= 0) raycastNode(n.right, orig, dir, invDir, bestT, drivableOnly, out);
}

void CollisionWorld::querySphere(const Vec3& center, float radius, bool includeDrivable,
                                 std::vector<SphereContact>& outContacts) const {
    outContacts.clear();
    if (nodes_.empty()) return;
    sphereNode(0, center, radius, includeDrivable, outContacts);
}

void CollisionWorld::sphereNode(int nodeIdx, const Vec3& center, float radius, bool includeDrivable,
                                std::vector<SphereContact>& outContacts) const {
    if (outContacts.size() >= 24) return;

    const auto& n = nodes_[static_cast<size_t>(nodeIdx)];
    if (center.x + radius < n.minB.x || center.x - radius > n.maxB.x ||
        center.y + radius < n.minB.y || center.y - radius > n.maxB.y ||
        center.z + radius < n.minB.z || center.z - radius > n.maxB.z) {
        return;
    }

    if (n.triCount > 0) {
        float r2 = radius * radius;
        for (int i = 0; i < n.triCount; ++i) {
            const auto& tri = tris_[static_cast<size_t>(n.firstTri + i)];
            bool drivable = isDrivableSurface(tri.surface);
            if (drivable && !includeDrivable) continue;

            // Strictly front-facing check: NEVER trigger the underside/backface of a 0.95m-thick road slab
            // from above! Substepped movement (<=0.20m) + swept rays guarantee spheres always meet front faces.
            float signedPlaneDist = dot(center - tri.v0, tri.normal);
            if (signedPlaneDist < -0.08f || signedPlaneDist > radius) continue;

            Vec3 cp = closestPointOnTriangle(center, tri.v0, tri.v1, tri.v2);
            Vec3 delta = center - cp;
            float d2 = lengthSq(delta);
            if (d2 < r2) {
                float d = std::sqrt(d2);
                SphereContact sc;
                sc.contactPoint = cp;
                sc.surface = tri.surface;

                if (signedPlaneDist >= 0.0f && d > 1e-4f) {
                    Vec3 radial = delta / d;
                    sc.normal = (dot(radial, tri.normal) > 0.35f) ? normalize(lerp(tri.normal, radial, 0.30f)) : tri.normal;
                    sc.penetration = radius - d;
                } else {
                    sc.normal = tri.normal;
                    sc.penetration = radius - signedPlaneDist;
                }

                if (sc.penetration > 0.001f) {
                    outContacts.push_back(sc);
                    if (outContacts.size() >= 24) return;
                }
            }
        }
        return;
    }

    if (n.left >= 0)  sphereNode(n.left, center, radius, includeDrivable, outContacts);
    if (n.right >= 0) sphereNode(n.right, center, radius, includeDrivable, outContacts);
}

} // namespace sp
