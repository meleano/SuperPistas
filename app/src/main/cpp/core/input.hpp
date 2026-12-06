#pragma once

#include <cstdint>
#include <array>

namespace sp {

struct TouchPointer {
    int32_t id = -1;
    float x = 0.0f;      // Normalized [0..1] screen X (left to right)
    float y = 0.0f;      // Normalized [0..1] screen Y (top to bottom)
    bool active = false;
    bool justPressed = false;
};

enum class SteerMode : int {
    SplitPlusTilt = 0, // Both 2-thumb buttons AND device tilt active simultaneously
    TiltOnly      = 1, // Pure device tilt steering (clean DRIFT + GAS pads)
    SplitThumbs   = 2, // < on left thumb, > on right thumb (buttons only)
    ButtonsLeft   = 3  // < and > together on left thumb (buttons only)
};

inline const char* steerModeLabel(SteerMode m) {
    switch (m) {
        case SteerMode::SplitPlusTilt: return "2P+GIRO";
        case SteerMode::TiltOnly:      return "INCLINAR";
        case SteerMode::SplitThumbs:   return "2 PULG";
        case SteerMode::ButtonsLeft:   return "BOTONES";
    }
    return "2P+GIRO";
}

enum class AppMode : int {
    MainMenu    = 0,
    Racing      = 1,
    TrackSelect = 2,
    Editor      = 3
};

struct DriveInput {
    float steer = 0.0f;     // [-1 = left, +1 = right]
    float throttle = 0.0f;  // [0..1]
    float brake = 0.0f;     // [0..1]
    bool respawnPressed = false;
    bool restartPressed = false;
    bool cameraTogglePressed = false;
    bool qualityTogglePressed = false;
    bool autoGasTogglePressed = false;
    bool steerModeTogglePressed = false;
    bool pauseTogglePressed = false;
    bool exitPressed = false;
    bool trackSwitchPressed = false;
    bool audioTogglePressed = false;
    bool ghostTogglePressed = false;
    bool liveryCyclePressed = false;

    // Main Menu, Campaign, Track Selector & Multi-Track Editor actions
    bool openMainMenuPressed = false;
    bool startCampaignPressed = false;
    bool restartCampaignPressed = false;
    bool nextCampaignTrackPressed = false;
    bool openTrackSelectPressed = false;
    bool openEditorPressed = false;
    bool closeOverlayPressed = false;
    int trackSelectTab = -1;            // 0 = Official, 1 = My Tracks
    int selectedTrackIndex = -1;        // >=0 when user taps an official circuit card (0..8)
    int selectedCustomTrackSlot = -1;   // >=0 when user taps a saved custom track to race
    int editCustomTrackSlot = -1;       // >=0 when user taps EDITAR on a saved custom track
    int deleteCustomTrackSlot = -1;     // >=0 when user taps X to delete a saved custom track
    bool newCustomTrackPressed = false; // Create brand-new custom track in Editor

    int editorAddPiece = -1;     // EditorPieceType index to snap onto track end
    bool editorUndoPressed = false;
    bool editorClearPressed = false;
    bool editorSavePressed = false;
    bool editorSharePressed = false;
    bool editorImportPressed = false;
    bool editorCloseCircuitPressed = false;
    bool editorTestPressed = false;
    bool editorCenterPressed = false;
    bool editorOverviewPressed = false;
    float editorMoveX = 0.0f;      // [-1..+1] screen-left / screen-right
    float editorMoveY = 0.0f;      // [-1..+1] down / up elevation
    float editorMoveDepth = 0.0f;  // [-1..+1] backward / forward camera depth
    float editorZoomHold = 0.0f;   // [-1..+1] zoom out / zoom in hold
    float editorPinchDelta = 0.0f; // 2-finger pinch zoom delta in virtual px
    float editorPanDeltaX = 0.0f;  // 2-finger viewport pan X
    float editorPanDeltaY = 0.0f;  // 2-finger viewport pan Y
    float editorOrbitDeltaX = 0.0f;
    float editorOrbitDeltaY = 0.0f;
};

struct InputState {
    static constexpr int kMaxPointers = 8;
    std::array<TouchPointer, kMaxPointers> pointers{};

    // Accelerometer tilt steering [-1..+1] (updated natively by ASensorManager)
    float tiltSteer = 0.0f;

    // Gamepad / Keyboard overrides
    float padSteer = 0.0f;
    float padThrottle = 0.0f;
    float padBrake = 0.0f;
    bool keyLeft = false;
    bool keyRight = false;
    bool keyGas = false;
    bool keyBrake = false;

    // One-shot actions queued by hardware keys/gamepad
    bool hwRestart = false;
    bool hwRespawn = false;
    bool hwCamToggle = false;
    bool hwPauseToggle = false;

    void clearFrameEdges() {
        for (auto& p : pointers) {
            p.justPressed = false;
        }
        hwRestart = false;
        hwRespawn = false;
        hwCamToggle = false;
        hwPauseToggle = false;
    }

    void pointerDown(int32_t id, float nx, float ny) {
        for (auto& p : pointers) {
            if (p.active && p.id == id) {
                p.x = nx; p.y = ny; p.justPressed = true;
                return;
            }
        }
        for (auto& p : pointers) {
            if (!p.active) {
                p.id = id; p.x = nx; p.y = ny; p.active = true; p.justPressed = true;
                return;
            }
        }
    }

    void pointerMove(int32_t id, float nx, float ny) {
        for (auto& p : pointers) {
            if (p.active && p.id == id) {
                p.x = nx; p.y = ny;
                return;
            }
        }
    }

    void pointerUp(int32_t id) {
        for (auto& p : pointers) {
            if (p.active && p.id == id) {
                p.active = false; p.id = -1; p.justPressed = false;
                return;
            }
        }
    }

    void clearAllPointers() {
        for (auto& p : pointers) {
            p = TouchPointer{};
        }
    }
};

} // namespace sp
