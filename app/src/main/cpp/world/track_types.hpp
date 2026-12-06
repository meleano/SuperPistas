#pragma once

#include "core/math.hpp"
#include <cstdint>
#include <vector>

namespace sp {

enum class SurfaceType : uint8_t {
    Asphalt = 0,
    Boost   = 1,
    Ice     = 2,
    Wall    = 3,
    Ground  = 4,
    Solid   = 5 // Viaduct deck underside/sides, pillars, gantry pylons
};

struct CollisionTri {
    Vec3 v0, v1, v2;
    Vec3 normal;
    Vec3 minB, maxB;
    SurfaceType surface = SurfaceType::Asphalt;
};

struct CheckpointGate {
    Vec3 position;
    Vec3 forward;   // Unit vector along track direction
    Vec3 right;
    Vec3 up;
    float halfWidth = 7.5f;
    float height = 7.5f;
    int index = 0;  // 0..N-1 for checkpoints, -1 for Finish
    bool isFinish = false;
};

struct SpawnTransform {
    Vec3 position{0, 1.0f, 0};
    Vec3 forward{0, 0, -1};
    Vec3 up{0, 1, 0};
};

// Modular snap pieces for the Tactile Level Editor (Hito 3)
enum class EditorPieceType : uint8_t {
    Straight = 0,
    Boost,
    Ice,
    TurnLeft,
    TurnRight,
    BankLeft,
    BankRight,
    Tunnel,
    RampUp,
    RampDown,
    Jump,
    Loop360,
    Wallride,
    Checkpoint,
    Finish,
    WallrideLeft,
    CloseCircuit, // Auto-connects current end smoothly back to origin (closed 3-lap circuit)
    Count
};

inline constexpr int kEditorPalettePieceCount = 16; // Bottom 2x8 tactile palette (excludes CloseCircuit)

inline const char* editorPieceLabel(EditorPieceType p) {
    switch (p) {
        case EditorPieceType::Straight:     return "RECTA";
        case EditorPieceType::Boost:        return "TURBO";
        case EditorPieceType::Ice:          return "HIELO";
        case EditorPieceType::TurnLeft:     return "CURVA I";
        case EditorPieceType::TurnRight:    return "CURVA D";
        case EditorPieceType::BankLeft:     return "PERAL I";
        case EditorPieceType::BankRight:    return "PERAL D";
        case EditorPieceType::Tunnel:       return "TUNEL";
        case EditorPieceType::RampUp:       return "SUBIDA";
        case EditorPieceType::RampDown:     return "BAJADA";
        case EditorPieceType::Jump:         return "SALTO";
        case EditorPieceType::Loop360:      return "LOOP 360";
        case EditorPieceType::Wallride:     return "WALLR D";
        case EditorPieceType::WallrideLeft: return "WALLR I";
        case EditorPieceType::Checkpoint:   return "CP";
        case EditorPieceType::Finish:       return "META";
        case EditorPieceType::CloseCircuit: return "CIRCUITO";
        default:                            return "?";
    }
}

struct TrackMeta {
    const char* name;
    const char* difficulty;
    const char* subtitle;
    bool isCustom;
};

struct TrackNode {
    Vec3 pos;
    Vec3 forward;
    Vec3 right;
    Vec3 up;
    float width = 14.0f;
    SurfaceType surface = SurfaceType::Asphalt;
    bool leftWall = true;
    bool rightWall = true;
    bool isGap = false;     // If true, break road ribbon after this node (for jumps!)
    bool isTube = false;    // If true, generate glowing overhead arch tunnel ribs
    bool suppressPillars = false; // True inside vertical loops & steep wallrides
    float vCoord = 0.0f;
};

struct MedalTimes {
    float authorSec = 24.50f;
    float goldSec   = 27.00f;
    float silverSec = 31.00f;
    float bronzeSec = 38.00f;
};

} // namespace sp
