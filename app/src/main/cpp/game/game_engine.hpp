#pragma once

#include "audio/audio_engine.hpp"
#include "core/input.hpp"
#include "gfx/particles.hpp"
#include "gfx/renderer.hpp"
#include "ui/ui_renderer.hpp"
#include "ui/hud.hpp"
#include "world/car_mesh_gen.hpp"
#include "world/stadium.hpp"
#include "world/track_mesh_gen.hpp"
#include "physics/collision.hpp"
#include "physics/vehicle.hpp"
#include "game/camera.hpp"
#include "game/ghost.hpp"
#include <EGL/egl.h>
#include <android/native_window.h>
#include <array>
#include <functional>
#include <string>
#include <vector>

namespace sp {

using HapticCallback = std::function<void(int durationMs, int amplitude)>;
using ExitCallback = std::function<void()>;
using ShareTrackCallback = std::function<void(const std::string& code)>;
using ReadClipboardCallback = std::function<std::string()>;

class GameEngine {
public:
    bool initWindow(ANativeWindow* window);
    void termWindow();
    void onFocusChanged(bool focused);
    void setHapticCallback(HapticCallback cb) { hapticCb_ = std::move(cb); }
    void setExitCallback(ExitCallback cb) { exitCb_ = std::move(cb); }
    void setShareTrackCallback(ShareTrackCallback cb) { shareTrackCb_ = std::move(cb); }
    void setReadClipboardCallback(ReadClipboardCallback cb) { readClipCb_ = std::move(cb); }
    void setSaveDir(const std::string& dir) { saveDir_ = dir; }

    bool isReady() const { return surface_ != EGL_NO_SURFACE && initialized_; }
    int screenWidth() const { return width_; }
    int screenHeight() const { return height_; }

    InputState& input() { return input_; }
    void setPaused(bool paused);
    bool isPaused() const { return paused_; }
    void tickFrame();

private:
    struct SavedCustomTrack {
        uint32_t id = 1;
        std::string name = "PISTA PROPIA 01";
        std::vector<EditorPieceType> pieces;
        bool validated = false;
        float authorSec = 0.0f;
        float bestTimeSec = 0.0f;
        int bestMedal = 0;
        std::vector<float> bestSplits;
        GhostRun pbGhost;
    };

    void initGameWorld();
    void enterMainMenu();
    void loadTrack(int trackIdx, bool keepMenuMode = false);
    void loadCustomSlotForRace(int slotIdx);
    void enterEditor(int slotIdx = -2); // -2 = current slot, -1 = brand-new track, >=0 = saved slot
    void rebuildEditorTrack();
    void loadCustomTrackFromDisk();
    void saveCustomTrackToDisk(bool silentToast = false);
    void saveCustomTracksDb();
    void deleteCustomTrackSlot(int slotIdx);
    void syncActiveCustomSlotToTrack();
    void loadRecordsFromDisk();
    void saveRecordsToDisk();
    void loadAllGhostsFromDisk();
    void saveGhostToDisk(int trackIdx);
    void saveCustomSlotGhost(const SavedCustomTrack& ct);
    void invalidateCustomValidation();
    std::string encodeCustomTrackCode() const;
    bool importCustomTrackCode(const std::string& rawText);
    int totalMedalPoints() const;
    int campaignCompletedCount() const;
    int campaignNextTrackIdx() const;
    void cycleUnlockedLivery();
    void showEditorToast(const char* text);
    bool customTrackHasFinish() const;
    bool customTrackIsClosed() const;
    const GhostRun& activePbGhost() const;

    void restartRun();
    void respawnAtCheckpoint();
    void checkGateCrossings(const Vec3& prevPos, const Vec3& curPos);
    void updateSkidmarks(float dt);
    void updateParticles(float dt);
    void triggerHaptic(int durationMs, int amplitude);

    // EGL state
    EGLDisplay display_ = EGL_NO_DISPLAY;
    EGLSurface surface_ = EGL_NO_SURFACE;
    EGLContext context_ = EGL_NO_CONTEXT;
    int width_ = 0;
    int height_ = 0;
    bool initialized_ = false;
    bool worldBuilt_ = false;

    // Core systems
    Renderer renderer_;
    ParticleSystem particles_;
    AudioEngine audio_;
    UiRenderer ui_;
    RacingHud hud_;
    Stadium stadium_;
    Track track_;
    CarVisuals carVisuals_;
    CollisionWorld collision_;
    Vehicle car_;
    RaceCamera camera_;
    InputState input_;
    HapticCallback hapticCb_;
    ExitCallback exitCb_;
    ShareTrackCallback shareTrackCb_;
    ReadClipboardCallback readClipCb_;
    std::string saveDir_;

    // App mode, Main Menu, Campaign & Multi-Track Level Editor state
    AppMode mode_ = AppMode::MainMenu;
    AppMode trackSelectReturnMode_ = AppMode::MainMenu;
    int trackSelectTab_ = 0; // 0 = Official (9), 1 = My Tracks
    bool campaignMode_ = false;
    bool justValidatedCustom_ = false;

    std::vector<SavedCustomTrack> savedCustomTracks_;
    uint32_t nextCustomTrackId_ = 1;
    int editingCustomSlot_ = -1; // -1 = brand-new unsaved draft, >=0 = index in savedCustomTracks_
    std::string customDraftName_ = "PISTA PROPIA 01";
    std::vector<EditorPieceType> customPieces_;
    CircuitClosurePlan closurePlan_{};
    bool customValidated_ = false;
    float customAuthorSec_ = 0.0f;
    Vec3 edCamFocus_{0, 6, 95};
    bool edCamFreeMove_ = false;
    float edOrbitYaw_ = 0.55f;
    float edOrbitPitch_ = 0.55f;
    float edOrbitDist_ = 54.0f;
    float edSaveToastTimer_ = 0.0f;
    std::string edToastText_;

    // Race timing, Ghost replay & competitive progression state
    double lastFrameTime_ = 0.0;
    float physAccum_ = 0.0f;
    float totalTimeSec_ = 0.0f;
    float raceTimeSec_ = 0.0f;
    bool paused_ = false;
    bool raceFinished_ = false;
    float finishTimeSec_ = 0.0f;
    bool autoGas_ = true;
    bool ghostEnabled_ = true;
    int liveryIndex_ = 0;
    int currentTrackIdx_ = 0; // Start on friendly Tutorial 1 - Curvas!
    SteerMode steerMode_ = SteerMode::SplitPlusTilt;
    float lastActiveSteer_ = 0.0f;

    int nextCheckpointIdx_ = 0;
    int currentLap_ = 1;
    int totalLaps_ = 1;
    float lapBannerTimer_ = 0.0f;
    SpawnTransform activeRespawn_{};
    std::array<float, Track::kTrackCount> bestTimePerTrack_{};
    std::array<int, Track::kTrackCount> bestMedalPerTrack_{};
    std::array<std::vector<float>, Track::kTrackCount> bestSplitsPerTrack_;
    std::array<GhostRun, Track::kTrackCount> pbGhosts_;
    GhostRun activeGhostRec_;
    std::vector<float> currentSplits_;
    float lastSplitDelta_ = 0.0f;
    bool hasSplitDelta_ = false;
    float splitBannerTimer_ = 0.0f;

    float fpsSmoothed_ = 60.0f;
    float particleEmitAccum_ = 0.0f;

    // Dynamic tire skidmarks ring buffer
    static constexpr size_t kMaxSkidQuads = 240;
    MeshData skidData_;
    Mesh skidMesh_;
    size_t skidWriteIdx_ = 0;
    bool skidDirty_ = false;
    float skidEmitCooldown_ = 0.0f;
    Vec3 prevRearL_{0, 0, 0}, prevRearR_{0, 0, 0};
    bool hadPrevSkid_ = false;
};

} // namespace sp
