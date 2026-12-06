#pragma once

#include "core/input.hpp"
#include "gfx/renderer.hpp"
#include "ui/ui_renderer.hpp"
#include "world/track_types.hpp"
#include "world/track_mesh_gen.hpp"
#include <array>

namespace sp {

struct RaceHudState {
    AppMode mode = AppMode::Racing;
    const char* trackName = "TUTORIAL 1 - CURVAS";
    float raceTimeSec = 0.0f;
    float bestTimeSec = 0.0f;
    std::array<float, Track::kTrackCount> bestTimePerTrack{};
    std::array<int, Track::kTrackCount> bestMedalPerTrack{}; // 0=none, 1=Bronze, 2=Silver, 3=Gold, 4=Author
    float speedKmh = 0.0f;
    float rpmNorm = 0.0f;
    int gear = 1;
    int checkpointsPassed = 0;
    int checkpointsTotal = 2;
    int currentLap = 1;
    int totalLaps = 1;
    float lapBannerTimer = 0.0f;

    float lastSplitDeltaSec = 0.0f;
    bool hasSplitDelta = false;
    float splitBannerTimer = 0.0f;

    bool drifting = false;
    bool boosting = false;
    bool onIce = false;
    bool offTrack = false;
    bool paused = false;
    bool finished = false;
    float finishTimeSec = 0.0f;
    MedalTimes medals;

    bool autoGas = true;
    bool audioMuted = false;
    bool ghostEnabled = true;
    bool hasPbGhost = false;
    int liveryIndex = 0;
    int totalMedalPoints = 0;
    bool customValidated = false;
    int trackIndex = 0;
    SteerMode steerMode = SteerMode::SplitPlusTilt;
    float activeSteer = 0.0f;
    int cameraMode = 0;
    QualityPreset quality = QualityPreset::High;
    float fps = 60.0f;

    // Editor state readouts
    int editorPieceCount = 0;
    bool editorHasFinish = false;
    bool editorCanCloseCircuit = false;
    bool editorIsClosedCircuit = false;
    float editorSaveToastTimer = 0.0f;
    const char* editorToastText = nullptr;
};

class RacingHud {
public:
    DriveInput evaluateInput(const InputState& raw, float virtW, float virtH,
                             AppMode mode, bool autoGas, SteerMode steerMode, bool paused, bool finished);

    void render(UiRenderer& ui, const RaceHudState& st) const;

private:
    struct Rect {
        float x, y, w, h;
        bool contains(float px, float py) const {
            return px >= x && px <= x + w && py >= y && py <= y + h;
        }
    };

    static constexpr int kPieceBtnCount = kEditorPalettePieceCount;

    struct Layout {
        // Racing controls
        Rect btnLeft, btnRight;
        Rect btnBrake, btnBrakeAlt, btnGas;
        Rect btnPause, btnRestart, btnRespawn, btnCam, btnSteerMode;
        Rect btnOpenTracks, btnOpenEditor;
        bool hasBrakeAlt = false;

        // Pause overlay
        Rect pResume, pRestart, pRespawn;
        Rect pTrack, pAudio;
        Rect pSteer, pAuto, pCam, pQuality, pGhost, pLivery, pExit;

        // Finish overlay
        Rect btnFinishRetry, btnFinishTracks, btnFinishExit;

        // Track selector overlay
        Rect tsClose;
        std::array<Rect, Track::kTrackCount> tsCards;
        Rect tsEditCustom;

        // Level Editor overlay
        Rect edUndo, edClear, edImport, edShare, edCircuit, edSave, edTest, edBack;
        Rect edCamUp, edCamDown, edCamLeft, edCamRight, edCamCenter;
        Rect edDepthFwd, edDepthBack, edZoomIn, edZoomOut, edOverview;
        std::array<Rect, kPieceBtnCount> edPieces;
        float edPaletteTopY = 540.0f;
    };

    Layout computeLayout(float vw, float vh, SteerMode mode, bool autoGas) const;

    bool leftHeld_ = false;
    bool rightHeld_ = false;
    bool brakeHeld_ = false;
    bool gasHeld_ = false;

    // Editor 3D camera navigation button held states (for live highlight)
    bool edUpHeld_ = false;
    bool edDownHeld_ = false;
    bool edLeftHeld_ = false;
    bool edRightHeld_ = false;
    bool edDepthFwdHeld_ = false;
    bool edDepthBackHeld_ = false;
    bool edZoomInHeld_ = false;
    bool edZoomOutHeld_ = false;

    // 1-finger orbit & 2-finger pinch/pan tracking in Editor 3D viewport
    int32_t orbitPointerId_ = -1;
    int32_t pinchPointerId_ = -1;
    float prevOrbitX_ = 0.0f;
    float prevOrbitY_ = 0.0f;
    float prevPinchDist_ = 0.0f;
    float prevPinchMidX_ = 0.0f;
    float prevPinchMidY_ = 0.0f;
};

} // namespace sp
