#pragma once

#include "world/track_types.hpp"
#include "gfx/mesh.hpp"
#include "gfx/renderer.hpp"
#include <vector>
#include <string>

namespace sp {

struct CircuitClosurePlan {
    bool canClose = false;
    bool alreadyClosed = false;
    const char* reason = "";
    std::vector<EditorPieceType> piecesToAdd;
};

class Track {
public:
    static constexpr int kOfficialTrackCount = 9;
    static constexpr int kTrackCount = 10;
    static constexpr int kCustomTrackIdx = 9;

    static TrackMeta metaForTrack(int index);
    static CircuitClosurePlan evaluateCircuitClosure(const std::vector<EditorPieceType>& customPieces);

    void buildTrack(int trackIndex,
                    const std::vector<EditorPieceType>* customPieces = nullptr,
                    const char* customNameOverride = nullptr);
    void destroy();
    void submit(Renderer& renderer, float timeSec, int nextCheckpointIdx, bool showSnapCursor = false) const;

    const std::vector<CollisionTri>& collisionTris() const { return collisionTris_; }
    const std::vector<CheckpointGate>& checkpoints() const { return checkpoints_; }
    const SpawnTransform& startSpawn() const { return startSpawn_; }
    const MedalTimes& medalTimes() const { return medalTimes_; }
    void setCustomAuthorTime(float authorSec) {
        if (authorSec > 1.0f) {
            medalTimes_ = {authorSec, authorSec * 1.08f, authorSec * 1.22f, authorSec * 1.45f};
        }
    }
    const char* name() const { return trackName_.c_str(); }
    int trackIndex() const { return trackIndex_; }
    bool isClosedCircuit() const { return closedCircuit_; }
    int totalLaps() const { return closedCircuit_ ? 3 : 1; }

    const Vec3& endPos() const { return endPos_; }
    const Vec3& endForward() const { return endForward_; }
    const Vec3& boundsCenter() const { return boundsCenter_; }
    float boundsRadius() const { return boundsRadius_; }

private:
    Mesh asphaltMesh_;
    Mesh boostMesh_;
    Mesh iceMesh_;
    Mesh curbMesh_;
    Mesh concreteMesh_;
    Mesh guardrailMesh_;
    Mesh gantryFrameMesh_;
    Mesh gantryStartGlowMesh_;
    Mesh gantryFinishGlowMesh_;
    Mesh stuntRingGlowMesh_;
    Mesh snapCursorMesh_;
    std::vector<Mesh> checkpointGlowMeshes_;

    std::vector<CollisionTri> collisionTris_;
    std::vector<CheckpointGate> checkpoints_;
    SpawnTransform startSpawn_;
    MedalTimes medalTimes_;
    std::string trackName_ = "TUTORIAL 1 - CURVAS";
    int trackIndex_ = 0;
    bool closedCircuit_ = false;

    Vec3 endPos_{0, 6, 100};
    Vec3 endForward_{0, 0, -1};
    Vec3 boundsCenter_{0, 6, 100};
    float boundsRadius_ = 60.0f;
};

} // namespace sp
