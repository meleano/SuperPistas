#pragma once

#include "core/math.hpp"
#include "world/track_types.hpp"
#include <vector>

namespace sp {

inline bool isDrivableSurface(SurfaceType s) {
    return s == SurfaceType::Asphalt || s == SurfaceType::Boost ||
           s == SurfaceType::Ice     || s == SurfaceType::Ground;
}

struct RayHit {
    bool hit = false;
    float dist = 1e9f;
    Vec3 point{0, 0, 0};
    Vec3 normal{0, 1, 0};
    SurfaceType surface = SurfaceType::Asphalt;
};

struct SphereContact {
    float penetration = 0.0f;
    Vec3 normal{0, 1, 0};
    Vec3 contactPoint{0, 0, 0};
    SurfaceType surface = SurfaceType::Wall;
};

class CollisionWorld {
public:
    void build(const std::vector<CollisionTri>& tris);
    void clear();

    // Front-facing raycast: drivableOnly=true for wheel suspension, false for swept anti-tunneling against ALL solids
    RayHit raycast(const Vec3& origin, const Vec3& dir, float maxDist, bool drivableOnly = true) const;

    // Multi-contact sphere query against Walls, Solids, and (optionally) drivable road decks
    void querySphere(const Vec3& center, float radius, bool includeDrivable,
                     std::vector<SphereContact>& outContacts) const;

private:
    struct BvhNode {
        Vec3 minB, maxB;
        int left = -1;
        int right = -1;
        int firstTri = 0;
        int triCount = 0;
    };

    int buildNode(std::vector<int>& indices, int start, int end);
    void raycastNode(int nodeIdx, const Vec3& orig, const Vec3& dir, const Vec3& invDir,
                     float& bestT, bool drivableOnly, RayHit& out) const;
    void sphereNode(int nodeIdx, const Vec3& center, float radius, bool includeDrivable,
                    std::vector<SphereContact>& outContacts) const;

    std::vector<CollisionTri> tris_;
    std::vector<BvhNode> nodes_;
};

} // namespace sp
