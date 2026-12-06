#include "game/game_engine.hpp"
#include "core/log.hpp"
#include <cmath>
#include <cstdio>

namespace sp {

bool GameEngine::initWindow(ANativeWindow* window) {
    if (!window) return false;

    if (display_ == EGL_NO_DISPLAY) {
        display_ = eglGetDisplay(EGL_DEFAULT_DISPLAY);
        if (display_ == EGL_NO_DISPLAY) {
            SP_LOGE("eglGetDisplay failed");
            return false;
        }
        if (!eglInitialize(display_, nullptr, nullptr)) {
            SP_LOGE("eglInitialize failed");
            return false;
        }
    }

    const EGLint configAttribs[] = {
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
        EGL_SURFACE_TYPE,    EGL_WINDOW_BIT,
        EGL_RED_SIZE,        8,
        EGL_GREEN_SIZE,      8,
        EGL_BLUE_SIZE,       8,
        EGL_ALPHA_SIZE,      8,
        EGL_DEPTH_SIZE,      24,
        EGL_NONE
    };

    EGLConfig config = nullptr;
    EGLint numConfigs = 0;
    if (!eglChooseConfig(display_, configAttribs, &config, 1, &numConfigs) || numConfigs == 0) {
        SP_LOGE("eglChooseConfig failed");
        return false;
    }

    EGLint format = 0;
    eglGetConfigAttrib(display_, config, EGL_NATIVE_VISUAL_ID, &format);
    ANativeWindow_setBuffersGeometry(window, 0, 0, format);

    surface_ = eglCreateWindowSurface(display_, config, window, nullptr);
    if (surface_ == EGL_NO_SURFACE) {
        SP_LOGE("eglCreateWindowSurface failed");
        return false;
    }

    if (context_ == EGL_NO_CONTEXT) {
        const EGLint ctxAttribs[] = {
            EGL_CONTEXT_MAJOR_VERSION, 3,
            EGL_CONTEXT_MINOR_VERSION, 2,
            EGL_NONE
        };
        context_ = eglCreateContext(display_, config, EGL_NO_CONTEXT, ctxAttribs);
        if (context_ == EGL_NO_CONTEXT) {
            SP_LOGW("GLES 3.2 context creation failed, trying GLES 3.0");
            const EGLint ctx30[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
            context_ = eglCreateContext(display_, config, EGL_NO_CONTEXT, ctx30);
        }
        if (context_ == EGL_NO_CONTEXT) {
            SP_LOGE("eglCreateContext failed");
            return false;
        }
    }

    if (!eglMakeCurrent(display_, surface_, surface_, context_)) {
        SP_LOGE("eglMakeCurrent failed");
        return false;
    }

    eglSwapInterval(display_, 1);
    eglQuerySurface(display_, surface_, EGL_WIDTH, &width_);
    eglQuerySurface(display_, surface_, EGL_HEIGHT, &height_);

    SP_LOGI("EGL ready: %dx%d | GL=%s | GPU=%s",
            width_, height_,
            reinterpret_cast<const char*>(glGetString(GL_VERSION)),
            reinterpret_cast<const char*>(glGetString(GL_RENDERER)));

    if (!initialized_) {
        if (!renderer_.init(width_, height_)) {
            SP_LOGE("Renderer init failed");
            return false;
        }
        particles_.init(renderer_.shaders().particleProg);
        ui_.init(renderer_.shaders().uiProg);
        audio_.init();
        initGameWorld();
        initialized_ = true;
    } else {
        renderer_.resize(width_, height_);
        audio_.setActive(true);
    }

    lastFrameTime_ = nowSeconds();
    return true;
}

void GameEngine::termWindow() {
    audio_.setActive(false);
    if (display_ != EGL_NO_DISPLAY) {
        eglMakeCurrent(display_, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        if (surface_ != EGL_NO_SURFACE) {
            eglDestroySurface(display_, surface_);
            surface_ = EGL_NO_SURFACE;
        }
    }
    input_.clearAllPointers();
}

void GameEngine::onFocusChanged(bool focused) {
    audio_.setActive(focused);
}

void GameEngine::initGameWorld() {
    if (worldBuilt_) return;
    stadium_.init();
    carVisuals_.init();

    // Pre-allocate skidmarks mesh buffer
    skidData_.vertices.assign(kMaxSkidQuads * 4, Vertex{{0,-100,0}, {0,1,0}, {1,0,0,1}, {0,0}, {0.03f,0.03f,0.04f,0.55f}});
    skidData_.indices.reserve(kMaxSkidQuads * 6);
    for (uint32_t i = 0; i < kMaxSkidQuads; ++i) {
        uint32_t b = i * 4;
        skidData_.indices.push_back(b + 0); skidData_.indices.push_back(b + 1); skidData_.indices.push_back(b + 2);
        skidData_.indices.push_back(b + 0); skidData_.indices.push_back(b + 2); skidData_.indices.push_back(b + 3);
    }
    skidMesh_.upload(skidData_, true);

    loadCustomTrackFromDisk();
    loadRecordsFromDisk();
    loadAllGhostsFromDisk();
    loadTrack(currentTrackIdx_);
    worldBuilt_ = true;
}

void GameEngine::loadCustomTrackFromDisk() {
    customPieces_.clear();
    if (!saveDir_.empty()) {
        std::string path = saveDir_ + "/custom_track.spista";
        FILE* f = std::fopen(path.c_str(), "r");
        if (f) {
            int val = 0;
            while (std::fscanf(f, "%d", &val) == 1) {
                if (val >= 0 && val < static_cast<int>(EditorPieceType::Count)) {
                    customPieces_.push_back(static_cast<EditorPieceType>(val));
                }
            }
            std::fclose(f);
            SP_LOGI("Loaded custom track (%zu pieces) from %s", customPieces_.size(), path.c_str());
        }
    }

    // Seed a fun starter custom circuit if no saved track exists yet
    if (customPieces_.empty()) {
        customPieces_ = {
            EditorPieceType::Boost,
            EditorPieceType::BankRight,
            EditorPieceType::Checkpoint,
            EditorPieceType::Jump,
            EditorPieceType::BankRight,
            EditorPieceType::Tunnel,
            EditorPieceType::Finish
        };
    }
}

void GameEngine::saveCustomTrackToDisk() {
    if (saveDir_.empty()) return;
    std::string path = saveDir_ + "/custom_track.spista";
    FILE* f = std::fopen(path.c_str(), "w");
    if (f) {
        for (size_t i = 0; i < customPieces_.size(); ++i) {
            std::fprintf(f, "%d%s", static_cast<int>(customPieces_[i]), (i + 1 < customPieces_.size()) ? " " : "\n");
        }
        std::fclose(f);
        showEditorToast("CIRCUITO GUARDADO!");
        SP_LOGI("Saved custom track (%zu pieces) to %s", customPieces_.size(), path.c_str());
    }
}

void GameEngine::showEditorToast(const char* text) {
    edToastText_ = text ? text : "";
    edSaveToastTimer_ = 2.4f;
}

void GameEngine::invalidateCustomValidation() {
    customValidated_ = false;
    customAuthorSec_ = 0.0f;
    bestTimePerTrack_[Track::kCustomTrackIdx] = 0.0f;
    bestMedalPerTrack_[Track::kCustomTrackIdx] = 0;
    bestSplitsPerTrack_[Track::kCustomTrackIdx].clear();
    pbGhosts_[Track::kCustomTrackIdx].clear();
    saveRecordsToDisk();
}

int GameEngine::totalMedalPoints() const {
    int sum = 0;
    for (int m : bestMedalPerTrack_) sum += std::clamp(m, 0, 4);
    return sum;
}

void GameEngine::cycleUnlockedLivery() {
    int pts = totalMedalPoints();
    for (int step = 1; step <= CarVisuals::kLiveryCount; ++step) {
        int cand = (liveryIndex_ + step) % CarVisuals::kLiveryCount;
        if (CarVisuals::livery(cand).medalsRequired <= pts) {
            liveryIndex_ = cand;
            saveRecordsToDisk();
            return;
        }
    }
}

std::string GameEngine::encodeCustomTrackCode() const {
    static constexpr char kHex[] = "0123456789ABCDEF";
    std::string code = "SP1:";
    for (EditorPieceType p : customPieces_) {
        if (p == EditorPieceType::CloseCircuit) {
            code.push_back('Z');
        } else {
            int idx = static_cast<int>(p);
            if (idx >= 0 && idx < 16) code.push_back(kHex[idx]);
        }
    }
    if (customValidated_ && customAuthorSec_ > 1.0f) {
        char buf[24];
        std::snprintf(buf, sizeof(buf), ":%d", static_cast<int>(customAuthorSec_ * 100.0f + 0.5f));
        code += buf;
    }
    return code;
}

bool GameEngine::importCustomTrackCode(const std::string& rawText) {
    size_t pos = rawText.find("SP1:");
    if (pos == std::string::npos) return false;
    pos += 4;
    std::vector<EditorPieceType> parsed;
    while (pos < rawText.size() && parsed.size() < 48) {
        char c = rawText[pos];
        int val = -1;
        if (c >= '0' && c <= '9') val = c - '0';
        else if (c >= 'A' && c <= 'F') val = 10 + (c - 'A');
        else if (c >= 'a' && c <= 'f') val = 10 + (c - 'a');
        else if (c == 'Z' || c == 'z') val = static_cast<int>(EditorPieceType::CloseCircuit);
        else break;
        if (val >= 0 && val < static_cast<int>(EditorPieceType::Count)) {
            parsed.push_back(static_cast<EditorPieceType>(val));
        }
        ++pos;
    }
    if (parsed.empty()) return false;

    float importedAuthorSec = 0.0f;
    if (pos < rawText.size() && rawText[pos] == ':') {
        int cs = 0;
        if (std::sscanf(rawText.c_str() + pos + 1, "%d", &cs) == 1 && cs >= 200 && cs <= 60000) {
            importedAuthorSec = static_cast<float>(cs) * 0.01f;
        }
    }

    customPieces_ = std::move(parsed);
    invalidateCustomValidation();
    if (importedAuthorSec > 1.0f) {
        customValidated_ = true;
        customAuthorSec_ = importedAuthorSec;
    }
    saveCustomTrackToDisk();
    saveRecordsToDisk();
    rebuildEditorTrack();
    edCamFocus_ = track_.endPos();
    showEditorToast("CIRCUITO IMPORTADO!");
    return true;
}

void GameEngine::loadRecordsFromDisk() {
    if (saveDir_.empty()) return;
    std::string path = saveDir_ + "/records.sp";
    FILE* f = std::fopen(path.c_str(), "r");
    if (!f) return;

    char hdr[16] = {};
    int liv = 0, ghostOn = 1, steerM = 0, autoG = 1, muted = 0, valFlag = 0;
    float authSec = 0.0f;
    if (std::fscanf(f, "%15s %d %d %d %d %d %d %f",
                    hdr, &liv, &ghostOn, &steerM, &autoG, &muted, &valFlag, &authSec) == 8 &&
        std::string(hdr) == "SPR1") {
        liveryIndex_ = std::clamp(liv, 0, CarVisuals::kLiveryCount - 1);
        ghostEnabled_ = (ghostOn != 0);
        steerMode_ = static_cast<SteerMode>(std::clamp(steerM, 0, 3));
        autoGas_ = (autoG != 0);
        audio_.setMuted(muted != 0);
        customValidated_ = (valFlag != 0 && authSec > 1.0f);
        customAuthorSec_ = customValidated_ ? authSec : 0.0f;

        int trackCountInFile = 0;
        if (std::fscanf(f, "%d", &trackCountInFile) == 1) {
            int n = std::min(trackCountInFile, Track::kTrackCount);
            for (int i = 0; i < n; ++i) {
                float pb = 0.0f;
                int medal = 0, sc = 0;
                if (std::fscanf(f, "%f %d %d", &pb, &medal, &sc) != 3) break;
                bestTimePerTrack_[static_cast<size_t>(i)] = std::max(0.0f, pb);
                bestMedalPerTrack_[static_cast<size_t>(i)] = std::clamp(medal, 0, 4);
                sc = std::clamp(sc, 0, 32);
                bestSplitsPerTrack_[static_cast<size_t>(i)].resize(static_cast<size_t>(sc), 0.0f);
                for (int s = 0; s < sc; ++s) {
                    float sv = 0.0f;
                    if (std::fscanf(f, "%f", &sv) == 1) {
                        bestSplitsPerTrack_[static_cast<size_t>(i)][static_cast<size_t>(s)] = sv;
                    }
                }
            }
        }
        // Ensure selected livery is unlocked
        if (CarVisuals::livery(liveryIndex_).medalsRequired > totalMedalPoints()) {
            liveryIndex_ = 0;
        }
        SP_LOGI("Loaded persistent records (%d medal pts, livery=%d)", totalMedalPoints(), liveryIndex_);
    }
    std::fclose(f);
}

void GameEngine::saveRecordsToDisk() {
    if (saveDir_.empty()) return;
    std::string path = saveDir_ + "/records.sp";
    FILE* f = std::fopen(path.c_str(), "w");
    if (!f) return;

    std::fprintf(f, "SPR1 %d %d %d %d %d %d %.3f\n",
                 liveryIndex_, ghostEnabled_ ? 1 : 0, static_cast<int>(steerMode_),
                 autoGas_ ? 1 : 0, audio_.isMuted() ? 1 : 0,
                 customValidated_ ? 1 : 0, customAuthorSec_);
    std::fprintf(f, "%d\n", Track::kTrackCount);
    for (int i = 0; i < Track::kTrackCount; ++i) {
        const auto& sp = bestSplitsPerTrack_[static_cast<size_t>(i)];
        std::fprintf(f, "%.3f %d %zu",
                     bestTimePerTrack_[static_cast<size_t>(i)],
                     bestMedalPerTrack_[static_cast<size_t>(i)],
                     sp.size());
        for (float v : sp) {
            std::fprintf(f, " %.3f", v);
        }
        std::fprintf(f, "\n");
    }
    std::fclose(f);
}

void GameEngine::loadAllGhostsFromDisk() {
    if (saveDir_.empty()) return;
    for (int i = 0; i < Track::kTrackCount; ++i) {
        char path[512];
        std::snprintf(path, sizeof(path), "%s/ghost_%d.spg", saveDir_.c_str(), i);
        pbGhosts_[static_cast<size_t>(i)].loadFromFile(path);
    }
}

void GameEngine::saveGhostToDisk(int trackIdx) {
    if (saveDir_.empty() || trackIdx < 0 || trackIdx >= Track::kTrackCount) return;
    char path[512];
    std::snprintf(path, sizeof(path), "%s/ghost_%d.spg", saveDir_.c_str(), trackIdx);
    pbGhosts_[static_cast<size_t>(trackIdx)].saveToFile(path);
}

bool GameEngine::customTrackHasFinish() const {
    for (auto p : customPieces_) {
        if (p == EditorPieceType::Finish || p == EditorPieceType::CloseCircuit) return true;
    }
    return false;
}

bool GameEngine::customTrackIsClosed() const {
    for (auto p : customPieces_) {
        if (p == EditorPieceType::CloseCircuit) return true;
    }
    return false;
}

void GameEngine::loadTrack(int trackIdx) {
    currentTrackIdx_ = (trackIdx % Track::kTrackCount + Track::kTrackCount) % Track::kTrackCount;
    track_.buildTrack(currentTrackIdx_, &customPieces_);
    if (currentTrackIdx_ == Track::kCustomTrackIdx && customValidated_ && customAuthorSec_ > 1.0f) {
        track_.setCustomAuthorTime(customAuthorSec_);
    }
    collision_.build(track_.collisionTris());

    size_t gateCount = track_.checkpoints().size();
    if (bestSplitsPerTrack_[static_cast<size_t>(currentTrackIdx_)].size() != gateCount) {
        bestSplitsPerTrack_[static_cast<size_t>(currentTrackIdx_)].assign(gateCount, 0.0f);
    }
    currentSplits_.assign(gateCount, 0.0f);

    for (auto& v : skidData_.vertices) v.pos = {0, -100, 0};
    skidDirty_ = true;
    skidWriteIdx_ = 0;
    particles_.clear();

    mode_ = AppMode::Racing;
    restartRun();
}

void GameEngine::enterEditor() {
    mode_ = AppMode::Editor;
    paused_ = false;
    currentTrackIdx_ = Track::kCustomTrackIdx;
    rebuildEditorTrack();
    edCamFreeMove_ = false;
    edCamFocus_ = track_.endPos();
    edOrbitDist_ = 56.0f;
    edOrbitPitch_ = 0.52f;
}

void GameEngine::rebuildEditorTrack() {
    track_.buildTrack(Track::kCustomTrackIdx, &customPieces_);
    collision_.build(track_.collisionTris());
    car_.reset(track_.startSpawn());
    closurePlan_ = Track::evaluateCircuitClosure(customPieces_);
}

void GameEngine::setPaused(bool paused) {
    if (mode_ != AppMode::Racing || raceFinished_) {
        paused_ = false;
        return;
    }
    paused_ = paused;
    if (paused_) {
        physAccum_ = 0.0f;
    }
}

void GameEngine::restartRun() {
    activeRespawn_ = track_.startSpawn();
    car_.reset(activeRespawn_);
    camera_.reset(car_);
    particles_.clear();
    paused_ = false;
    physAccum_ = 0.0f;
    raceTimeSec_ = 0.0f;
    raceFinished_ = false;
    finishTimeSec_ = 0.0f;
    nextCheckpointIdx_ = 0;
    currentLap_ = 1;
    totalLaps_ = track_.totalLaps();
    lapBannerTimer_ = 0.0f;
    splitBannerTimer_ = 0.0f;
    hasSplitDelta_ = false;
    hadPrevSkid_ = false;
    std::fill(currentSplits_.begin(), currentSplits_.end(), 0.0f);
    activeGhostRec_.beginRecording(car_.position(), car_.orientation());
    triggerHaptic(12, 80);
}

void GameEngine::respawnAtCheckpoint() {
    car_.reset(activeRespawn_);
    camera_.reset(car_);
    paused_ = false;
    physAccum_ = 0.0f;
    hadPrevSkid_ = false;
    triggerHaptic(15, 100);
}

void GameEngine::triggerHaptic(int durationMs, int amplitude) {
    if (hapticCb_) {
        hapticCb_(durationMs, amplitude);
    }
}

void GameEngine::checkGateCrossings(const Vec3& prevPos, const Vec3& curPos) {
    if (raceFinished_) return;
    const auto& gates = track_.checkpoints();
    if (nextCheckpointIdx_ < 0 || nextCheckpointIdx_ >= static_cast<int>(gates.size())) return;

    const CheckpointGate& gate = gates[static_cast<size_t>(nextCheckpointIdx_)];
    float dPrev = dot(prevPos - gate.position, gate.forward);
    float dCur  = dot(curPos - gate.position, gate.forward);

    if (dPrev <= 0.0f && dCur > 0.0f) {
        Vec3 rel = curPos - gate.position;
        float lateral = std::fabs(dot(rel, gate.right));
        float vertical = dot(rel, gate.up);
        if (lateral <= gate.halfWidth + 2.5f && vertical >= -2.5f && vertical <= gate.height + 5.0f) {
            auto& pbTime = bestTimePerTrack_[static_cast<size_t>(currentTrackIdx_)];
            auto& pbSplits = bestSplitsPerTrack_[static_cast<size_t>(currentTrackIdx_)];

            if (gate.isFinish) {
                if (currentLap_ < totalLaps_) {
                    ++currentLap_;
                    nextCheckpointIdx_ = 0;
                    lapBannerTimer_ = 2.6f;
                    activeRespawn_.position = gate.position + gate.up * 0.65f;
                    activeRespawn_.forward  = gate.forward;
                    activeRespawn_.up       = gate.up;
                    particles_.emitCheckpointBurst(curPos + gate.up * 1.2f, gate.right, gate.up, {0.35f, 3.8f, 1.8f, 1.0f});
                    audio_.playCheckpoint();
                    triggerHaptic(28, 190);
                    SP_LOGI("LAP %d/%d [%s] at %.2fs", currentLap_, totalLaps_, track_.name(), raceTimeSec_);
                    return;
                }

                raceFinished_ = true;
                finishTimeSec_ = raceTimeSec_;
                activeGhostRec_.finishRecording(finishTimeSec_, car_.position(), car_.orientation());

                // Official Author Validation for Custom Editor Track!
                if (currentTrackIdx_ == Track::kCustomTrackIdx) {
                    if (!customValidated_ || finishTimeSec_ < customAuthorSec_) {
                        customValidated_ = true;
                        customAuthorSec_ = finishTimeSec_;
                        track_.setCustomAuthorTime(customAuthorSec_);
                    }
                }

                // Compute earned medal tier (4=Author, 3=Gold, 2=Silver, 1=Bronze)
                const MedalTimes& mt = track_.medalTimes();
                int earnedTier = 0;
                if (finishTimeSec_ <= mt.authorSec)      earnedTier = 4;
                else if (finishTimeSec_ <= mt.goldSec)   earnedTier = 3;
                else if (finishTimeSec_ <= mt.silverSec) earnedTier = 2;
                else if (finishTimeSec_ <= mt.bronzeSec) earnedTier = 1;

                auto& bestMedal = bestMedalPerTrack_[static_cast<size_t>(currentTrackIdx_)];
                if (earnedTier > bestMedal) bestMedal = earnedTier;

                if (pbTime <= 0.0f || finishTimeSec_ < pbTime) {
                    pbTime = finishTimeSec_;
                    pbSplits = currentSplits_;
                    pbGhosts_[static_cast<size_t>(currentTrackIdx_)] = activeGhostRec_;
                    saveGhostToDisk(currentTrackIdx_);
                }
                saveRecordsToDisk();

                particles_.emitCheckpointBurst(curPos + gate.up * 1.2f, gate.right, gate.up, {4.2f, 2.0f, 0.35f, 1.0f});
                audio_.playFinish();
                triggerHaptic(45, 220);
                SP_LOGI("FINISH [%s]! Time=%.2fs (PB=%.2fs, medal=%d)", track_.name(), finishTimeSec_, pbTime, earnedTier);
            } else {
                activeRespawn_.position = gate.position + gate.up * 0.65f;
                activeRespawn_.forward  = gate.forward;
                activeRespawn_.up       = gate.up;

                currentSplits_[static_cast<size_t>(nextCheckpointIdx_)] = raceTimeSec_;
                if (pbSplits[static_cast<size_t>(nextCheckpointIdx_)] > 0.0f) {
                    lastSplitDelta_ = raceTimeSec_ - pbSplits[static_cast<size_t>(nextCheckpointIdx_)];
                    hasSplitDelta_ = true;
                } else {
                    hasSplitDelta_ = false;
                }
                splitBannerTimer_ = 2.6f;
                ++nextCheckpointIdx_;
                particles_.emitCheckpointBurst(curPos + gate.up * 1.0f, gate.right, gate.up, {0.35f, 3.2f, 4.5f, 1.0f});
                audio_.playCheckpoint();
                triggerHaptic(22, 160);
            }
        }
    }
}

void GameEngine::updateSkidmarks(float dt) {
    skidEmitCooldown_ -= dt;
    bool shouldEmit = car_.grounded() &&
                      car_.currentSurface() == SurfaceType::Asphalt &&
                      (car_.drifting() || (car_.brakeLight() > 0.65f && car_.speedKmh() > 55.0f));

    if (!shouldEmit) {
        hadPrevSkid_ = false;
        return;
    }

    if (skidEmitCooldown_ > 0.0f) return;
    skidEmitCooldown_ = 0.025f;

    Vec3 up = car_.up();
    Vec3 right = car_.right();
    Vec3 fwd = car_.forward();
    Vec3 rearL = car_.position() - right * 0.90f - fwd * 1.32f + up * 0.04f;
    Vec3 rearR = car_.position() + right * 0.90f - fwd * 1.32f + up * 0.04f;

    if (hadPrevSkid_ && lengthSq(rearL - prevRearL_) < 25.0f && lengthSq(rearL - prevRearL_) > 0.04f) {
        auto writeQuad = [&](const Vec3& a, const Vec3& b) {
            Vec3 w = right * 0.17f;
            size_t base = skidWriteIdx_ * 4;
            Vec4 col{0.02f, 0.02f, 0.025f, 0.58f};
            skidData_.vertices[base + 0] = {a - w, up, {1,0,0,1}, {0,0}, col};
            skidData_.vertices[base + 1] = {a + w, up, {1,0,0,1}, {1,0}, col};
            skidData_.vertices[base + 2] = {b + w, up, {1,0,0,1}, {1,1}, col};
            skidData_.vertices[base + 3] = {b - w, up, {1,0,0,1}, {0,1}, col};
            skidWriteIdx_ = (skidWriteIdx_ + 1) % kMaxSkidQuads;
            skidDirty_ = true;
        };
        writeQuad(prevRearL_, rearL);
        writeQuad(prevRearR_, rearR);
    }

    prevRearL_ = rearL;
    prevRearR_ = rearR;
    hadPrevSkid_ = true;
}

void GameEngine::updateParticles(float dt) {
    particleEmitAccum_ += dt;
    if (particleEmitAccum_ >= 0.018f) {
        particleEmitAccum_ = 0.0f;
        Vec3 fwd = car_.forward();
        Vec3 right = car_.right();
        Vec3 up = car_.up();

        float boost = car_.boostGlow();
        if (boost > 0.08f || (car_.speedKmh() > 195.0f && car_.throttleLevel() > 0.5f)) {
            Vec3 pipeL = car_.position() - fwd * 2.18f - right * 0.28f + up * 0.44f;
            Vec3 pipeR = car_.position() - fwd * 2.18f + right * 0.28f + up * 0.44f;
            particles_.emitBoostExhaust(pipeL, pipeR, fwd, car_.velocity(), std::max(boost, 0.35f));
        }

        bool onIceFast = car_.grounded() && car_.currentSurface() == SurfaceType::Ice && car_.speedKmh() > 50.0f;
        if (car_.drifting() || onIceFast) {
            Vec3 rearL = car_.position() - right * 0.92f - fwd * 1.35f + up * 0.14f;
            Vec3 rearR = car_.position() + right * 0.92f - fwd * 1.35f + up * 0.14f;
            particles_.emitDriftSmoke(rearL, rearR, up, onIceFast);
        }
    }
    particles_.update(dt);
}

void GameEngine::tickFrame() {
    if (!isReady()) return;

    double now = nowSeconds();
    float frameDt = static_cast<float>(now - lastFrameTime_);
    lastFrameTime_ = now;
    if (frameDt <= 0.0f || frameDt > 0.1f) frameDt = 1.0f / 60.0f;

    fpsSmoothed_ = lerpf(fpsSmoothed_, 1.0f / frameDt, 0.08f);
    totalTimeSec_ += frameDt;
    if (splitBannerTimer_ > 0.0f && mode_ == AppMode::Racing && !paused_) {
        splitBannerTimer_ = std::max(0.0f, splitBannerTimer_ - frameDt);
    }
    if (lapBannerTimer_ > 0.0f && mode_ == AppMode::Racing && !paused_) {
        lapBannerTimer_ = std::max(0.0f, lapBannerTimer_ - frameDt);
    }
    if (edSaveToastTimer_ > 0.0f) {
        edSaveToastTimer_ = std::max(0.0f, edSaveToastTimer_ - frameDt);
    }

    EGLint curW = 0, curH = 0;
    eglQuerySurface(display_, surface_, EGL_WIDTH, &curW);
    eglQuerySurface(display_, surface_, EGL_HEIGHT, &curH);
    if (curW > 0 && curH > 0 && (curW != width_ || curH != height_)) {
        width_ = curW;
        height_ = curH;
        renderer_.resize(width_, height_);
    }

    // 1. Evaluate Input for current mode (Racing / TrackSelect / Editor)
    float virtH = 720.0f;
    float virtW = virtH * (static_cast<float>(width_) / static_cast<float>(height_));
    DriveInput drive = hud_.evaluateInput(input_, virtW, virtH, mode_, autoGas_, steerMode_, paused_, raceFinished_);
    lastActiveSteer_ = drive.steer;
    input_.clearFrameEdges();

    if (drive.exitPressed) {
        triggerHaptic(15, 90);
        audio_.setActive(false);
        if (exitCb_) exitCb_();
        return;
    }

    // Mode transitions
    if (drive.openTrackSelectPressed) {
        mode_ = AppMode::TrackSelect;
        paused_ = false;
        triggerHaptic(12, 70);
    } else if (drive.openEditorPressed) {
        enterEditor();
        triggerHaptic(14, 90);
    } else if (drive.closeOverlayPressed && mode_ == AppMode::TrackSelect) {
        mode_ = AppMode::Racing;
        triggerHaptic(10, 60);
    } else if (drive.selectedTrackIndex >= 0) {
        loadTrack(drive.selectedTrackIndex);
        triggerHaptic(16, 110);
    }

    // Level Editor actions
    if (mode_ == AppMode::Editor) {
        if (drive.editorAddPiece >= 0 && customPieces_.size() < 48) {
            if (customTrackIsClosed()) {
                showEditorToast("PULSA DESHACER PARA ABRIR CIRCUITO");
                triggerHaptic(10, 60);
            } else {
                customPieces_.push_back(static_cast<EditorPieceType>(drive.editorAddPiece));
                invalidateCustomValidation();
                rebuildEditorTrack();
                edCamFreeMove_ = false;
                triggerHaptic(14, 95);
            }
        } else if (drive.editorUndoPressed && !customPieces_.empty()) {
            customPieces_.pop_back();
            invalidateCustomValidation();
            rebuildEditorTrack();
            edCamFreeMove_ = false;
            triggerHaptic(12, 70);
        } else if (drive.editorClearPressed) {
            customPieces_.clear();
            invalidateCustomValidation();
            rebuildEditorTrack();
            edCamFreeMove_ = false;
            triggerHaptic(18, 120);
        } else if (drive.editorCloseCircuitPressed) {
            if (closurePlan_.alreadyClosed) {
                showEditorToast("CIRCUITO YA CERRADO (PULSA DESHACER)");
                triggerHaptic(10, 60);
            } else if (closurePlan_.canClose && !closurePlan_.piecesToAdd.empty()) {
                for (EditorPieceType p : closurePlan_.piecesToAdd) {
                    customPieces_.push_back(p);
                }
                invalidateCustomValidation();
                rebuildEditorTrack();
                saveCustomTrackToDisk();
                // Frame the newly closed circuit from an elevated overview so the player sees the whole loop!
                edCamFreeMove_ = true;
                edCamFocus_ = track_.boundsCenter();
                edOrbitDist_ = clampf(track_.boundsRadius() * 1.65f, 75.0f, 260.0f);
                edOrbitPitch_ = 0.85f;
                showEditorToast("CIRCUITO CERRADO (3 VUELTAS)!");
                triggerHaptic(26, 200);
            } else {
                showEditorToast(closurePlan_.reason);
                triggerHaptic(12, 75);
            }
        } else if (drive.editorSavePressed) {
            saveCustomTrackToDisk();
            triggerHaptic(18, 130);
        } else if (drive.editorSharePressed) {
            saveCustomTrackToDisk();
            std::string code = encodeCustomTrackCode();
            if (shareTrackCb_) shareTrackCb_(code);
            showEditorToast("CODIGO COPIADO Y COMPARTIDO!");
            triggerHaptic(20, 150);
        } else if (drive.editorImportPressed) {
            std::string clip = readClipCb_ ? readClipCb_() : "";
            if (!importCustomTrackCode(clip)) {
                showEditorToast("PORTAPAPELES SIN CODIGO SP1:");
            } else {
                edCamFreeMove_ = false;
            }
            triggerHaptic(18, 130);
        } else if (drive.editorTestPressed) {
            // Auto-append a Finish gate if user didn't place one yet so it's immediately raceable!
            if (!customTrackHasFinish()) {
                customPieces_.push_back(EditorPieceType::Finish);
                invalidateCustomValidation();
            }
            saveCustomTrackToDisk();
            loadTrack(Track::kCustomTrackIdx);
            triggerHaptic(22, 160);
        }

        // 3D Editor Camera Navigation:
        // - Center (C): snap back to active snap end
        // - Overview (VER TODO): elevated bird's-eye framing entire circuit
        // - 4-way D-pad (X/Y) + Depth (AVZ/RET) + 2-finger Pan: free 3D focus translation
        // - Zoom (+/-) + 2-finger Pinch: smooth orbit distance [18..280m]
        // - 1-finger drag: orbit yaw/pitch
        if (drive.editorCenterPressed) {
            edCamFreeMove_ = false;
            edOrbitDist_ = 56.0f;
            edOrbitPitch_ = 0.52f;
            triggerHaptic(10, 60);
        } else if (drive.editorOverviewPressed) {
            edCamFreeMove_ = true;
            edCamFocus_ = track_.boundsCenter();
            edOrbitDist_ = clampf(track_.boundsRadius() * 1.65f, 75.0f, 260.0f);
            edOrbitPitch_ = 0.88f;
            triggerHaptic(12, 80);
        }

        float zoomRate = clampf(edOrbitDist_ * 1.10f, 38.0f, 180.0f);
        if (std::fabs(drive.editorZoomHold) > 0.01f) {
            edOrbitDist_ = clampf(edOrbitDist_ - drive.editorZoomHold * zoomRate * frameDt, 18.0f, 280.0f);
        }
        if (std::fabs(drive.editorPinchDelta) > 0.01f) {
            edOrbitDist_ = clampf(edOrbitDist_ - drive.editorPinchDelta * (edOrbitDist_ * 0.0045f), 18.0f, 280.0f);
        }

        edOrbitYaw_   -= drive.editorOrbitDeltaX * 0.0065f;
        edOrbitPitch_ = clampf(edOrbitPitch_ + drive.editorOrbitDeltaY * 0.0055f, 0.08f, 1.42f);

        // Camera-aligned horizontal basis for intuitive 3D screen + depth navigation
        Vec3 camFwdHoriz{-std::sin(edOrbitYaw_), 0.0f, -std::cos(edOrbitYaw_)};
        Vec3 camRight{std::cos(edOrbitYaw_), 0.0f, -std::sin(edOrbitYaw_)};
        float moveSpeed = clampf(edOrbitDist_ * 1.15f, 32.0f, 165.0f);

        bool manualMove = (std::fabs(drive.editorMoveX) > 0.01f) ||
                          (std::fabs(drive.editorMoveY) > 0.01f) ||
                          (std::fabs(drive.editorMoveDepth) > 0.01f) ||
                          (std::fabs(drive.editorPanDeltaX) > 0.01f) ||
                          (std::fabs(drive.editorPanDeltaY) > 0.01f);
        if (manualMove) {
            edCamFreeMove_ = true;
            edCamFocus_ += camRight * (drive.editorMoveX * moveSpeed * frameDt);
            edCamFocus_ += camFwdHoriz * (drive.editorMoveDepth * moveSpeed * frameDt);
            edCamFocus_.y += drive.editorMoveY * (moveSpeed * 0.65f) * frameDt;

            // 2-finger screen pan (dragging right pulls the world right -> moves focus left)
            float panScale = edOrbitDist_ * 0.0022f;
            edCamFocus_ -= camRight * (drive.editorPanDeltaX * panScale);
            edCamFocus_ += camFwdHoriz * (drive.editorPanDeltaY * panScale);

            edCamFocus_.x = clampf(edCamFocus_.x, -360.0f, 360.0f);
            edCamFocus_.y = clampf(edCamFocus_.y, 2.0f, 130.0f);
            edCamFocus_.z = clampf(edCamFocus_.z, -360.0f, 360.0f);
        } else if (!edCamFreeMove_) {
            edCamFocus_ = lerp(edCamFocus_, track_.endPos(), saturate(frameDt * 7.5f));
        }
    } else if (mode_ == AppMode::Racing) {
        if (drive.pauseTogglePressed && !raceFinished_) {
            setPaused(!paused_);
            triggerHaptic(12, 70);
        }
        if (drive.audioTogglePressed) {
            audio_.setMuted(!audio_.isMuted());
            saveRecordsToDisk();
            triggerHaptic(10, 60);
        }
        if (drive.ghostTogglePressed) {
            ghostEnabled_ = !ghostEnabled_;
            saveRecordsToDisk();
            triggerHaptic(10, 60);
        }
        if (drive.liveryCyclePressed) {
            cycleUnlockedLivery();
            triggerHaptic(14, 90);
        }
        if (drive.restartPressed) {
            restartRun();
        } else if (drive.respawnPressed && !raceFinished_) {
            respawnAtCheckpoint();
        }
        if (drive.cameraTogglePressed) {
            camera_.cycleMode();
            triggerHaptic(10, 60);
        }
        if (drive.autoGasTogglePressed) {
            autoGas_ = !autoGas_;
            saveRecordsToDisk();
            triggerHaptic(10, 60);
        }
        if (drive.steerModeTogglePressed) {
            int nextM = (static_cast<int>(steerMode_) + 1) % 4;
            steerMode_ = static_cast<SteerMode>(nextM);
            saveRecordsToDisk();
            triggerHaptic(12, 80);
        }
        if (drive.qualityTogglePressed) {
            int nextQ = (static_cast<int>(renderer_.quality()) + 1) % 3;
            renderer_.setQuality(static_cast<QualityPreset>(nextQ));
            triggerHaptic(10, 60);
        }
    }

    // 2. Deterministic 120Hz Physics Loop (active ONLY during active Racing)
    bool simulateCar = (mode_ == AppMode::Racing && !paused_);
    if (simulateCar) {
        physAccum_ += frameDt;
        int maxSteps = 6;
        while (physAccum_ >= Vehicle::kFixedDt && maxSteps-- > 0) {
            Vec3 prevPos = car_.position();
            DriveInput simIn = raceFinished_ ? DriveInput{0.0f, 0.0f, 0.75f} : drive;
            VehicleEvents ev = car_.step(simIn, collision_, Vehicle::kFixedDt);
            if (!raceFinished_) {
                raceTimeSec_ += Vehicle::kFixedDt;
                activeGhostRec_.recordStep(raceTimeSec_, car_.position(), car_.orientation());
                checkGateCrossings(prevPos, car_.position());
            }

            if (ev.justTriggeredBoost) {
                audio_.playBoost();
                triggerHaptic(26, 200);
            } else if (ev.justLanded && ev.landingImpact > 0.25f) {
                audio_.playLanding(ev.landingImpact);
                if (ev.landingImpact > 0.45f) {
                    particles_.emitSparks(car_.position(), car_.up(), 12);
                }
                triggerHaptic(18, static_cast<int>(90 + ev.landingImpact * 140));
            } else if (ev.justHitWall) {
                audio_.playWallHit();
                particles_.emitSparks(car_.lastWallContact(), car_.up(), 10);
                triggerHaptic(14, 120);
            }

            physAccum_ -= Vehicle::kFixedDt;
        }

        updateSkidmarks(frameDt);
        if (skidDirty_) {
            skidMesh_.updateVertices(skidData_.vertices);
            skidDirty_ = false;
        }
        updateParticles(frameDt);
        camera_.update(car_, frameDt);
    } else {
        physAccum_ = 0.0f;
    }

    // 3. Procedural Audio Telemetry + Auto-Recovery on Route Disconnect
    audio_.checkAndRecover();
    AudioTelemetry at;
    at.rpm = car_.rpm();
    at.throttle = raceFinished_ ? 0.0f : car_.throttleLevel();
    at.speedKmh = car_.speedKmh();
    at.driftAmount = car_.drifting() ? 1.0f : ((car_.brakeLight() > 0.7f && car_.speedKmh() > 65.0f && car_.grounded()) ? 0.55f : 0.0f);
    at.boostGlow = car_.boostGlow();
    at.paused = !simulateCar;
    audio_.updateTelemetry(at);

    // 4. Submit 3D Scene to PBR Renderer
    renderer_.beginScene();
    stadium_.submit(renderer_);
    track_.submit(renderer_, totalTimeSec_, nextCheckpointIdx_, mode_ == AppMode::Editor);
    carVisuals_.submit(renderer_,
                       car_.renderBodyMatrix(),
                       car_.wheelSpinRad(),
                       car_.wheelSteerRad(),
                       car_.wheelSuspOffset(),
                       car_.brakeLight(),
                       car_.boostGlow(),
                       liveryIndex_);

    // Submit Holographic PB Ghost Car (fades smoothly when overlapping player car!)
    const GhostRun& pbGhost = pbGhosts_[static_cast<size_t>(currentTrackIdx_)];
    if (mode_ == AppMode::Racing && ghostEnabled_ && pbGhost.valid()) {
        Vec3 gPos;
        Quat gRot;
        if (pbGhost.evaluate(raceTimeSec_, gPos, gRot)) {
            float distToCar = length(gPos - car_.position());
            float proxAlpha = saturate((distToCar - 1.6f) / 3.2f);
            Mat4 ghostModel = Mat4::translate(gPos) * Mat4::fromQuat(gRot);
            carVisuals_.submitGhost(renderer_, ghostModel, proxAlpha);
        }
    }

    if (mode_ == AppMode::Racing) {
        Material skidMat;
        skidMat.baseColor = {1, 1, 1, 0.60f};
        skidMat.roughness = 0.85f;
        skidMat.castShadow = false;
        skidMat.doubleSided = true;
        skidMat.transparent = true;
        renderer_.submit({&skidMesh_, Mat4::identity(), skidMat});
    }

    float aspect = static_cast<float>(width_) / static_cast<float>(std::max(1, height_));
    SceneFrame sf;
    if (mode_ == AppMode::Editor) {
        float cp = std::cos(edOrbitPitch_), sp = std::sin(edOrbitPitch_);
        Vec3 camPos = edCamFocus_ + Vec3{std::sin(edOrbitYaw_) * cp, sp, std::cos(edOrbitYaw_) * cp} * edOrbitDist_;
        sf.view = Mat4::lookAt(camPos, edCamFocus_, {0, 1, 0});
        sf.proj = Mat4::perspective(radians(58.0f), aspect, 0.5f, 1100.0f);
        sf.cameraPos = camPos;
        sf.shadowFocusPos = edCamFocus_;
        sf.speedFactor = 0.0f;
    } else {
        sf.view = camera_.viewMatrix();
        sf.proj = camera_.projMatrix(aspect);
        sf.cameraPos = camera_.position();
        sf.shadowFocusPos = car_.position() + car_.forward() * 14.0f;
        sf.speedFactor = saturate((car_.speedKmh() - 165.0f) / 110.0f + car_.boostGlow() * 0.40f);
    }
    sf.sunDir = normalize(Vec3{0.46f, 0.72f, 0.52f});
    sf.sunColor = {3.65f, 3.45f, 3.12f};
    sf.timeSec = totalTimeSec_;

    renderer_.renderScene(sf, [&]() {
        if (mode_ == AppMode::Racing) {
            particles_.render(sf.view, sf.proj);
        }
    });

    // 5. Render Crisp 2D UI (Racing HUD / Track Selector / Level Editor)
    RaceHudState hudState;
    hudState.mode = mode_;
    hudState.trackName = track_.name();
    hudState.raceTimeSec = raceTimeSec_;
    hudState.bestTimeSec = bestTimePerTrack_[static_cast<size_t>(currentTrackIdx_)];
    hudState.bestTimePerTrack = bestTimePerTrack_;
    hudState.bestMedalPerTrack = bestMedalPerTrack_;
    hudState.speedKmh = car_.speedKmh();
    hudState.rpmNorm = saturate((car_.rpm() - 1800.0f) / 7600.0f);
    hudState.gear = car_.gear();
    hudState.checkpointsPassed = nextCheckpointIdx_;
    hudState.checkpointsTotal = std::max(0, static_cast<int>(track_.checkpoints().size()) - 1);
    hudState.currentLap = currentLap_;
    hudState.totalLaps = totalLaps_;
    hudState.lapBannerTimer = lapBannerTimer_;
    hudState.lastSplitDeltaSec = lastSplitDelta_;
    hudState.hasSplitDelta = hasSplitDelta_;
    hudState.splitBannerTimer = splitBannerTimer_;
    hudState.drifting = car_.drifting();
    hudState.boosting = car_.boostGlow() > 0.1f;
    hudState.onIce = car_.grounded() && car_.currentSurface() == SurfaceType::Ice;
    hudState.offTrack = car_.offTrack();
    hudState.paused = paused_;
    hudState.finished = raceFinished_;
    hudState.finishTimeSec = finishTimeSec_;
    hudState.medals = track_.medalTimes();
    hudState.autoGas = autoGas_;
    hudState.audioMuted = audio_.isMuted();
    hudState.ghostEnabled = ghostEnabled_;
    hudState.hasPbGhost = pbGhost.valid();
    hudState.liveryIndex = liveryIndex_;
    hudState.totalMedalPoints = totalMedalPoints();
    hudState.customValidated = customValidated_;
    hudState.trackIndex = currentTrackIdx_;
    hudState.steerMode = steerMode_;
    hudState.activeSteer = lastActiveSteer_;
    hudState.cameraMode = static_cast<int>(camera_.mode());
    hudState.quality = renderer_.quality();
    hudState.fps = fpsSmoothed_;
    hudState.editorPieceCount = static_cast<int>(customPieces_.size());
    hudState.editorHasFinish = customTrackHasFinish();
    hudState.editorCanCloseCircuit = closurePlan_.canClose;
    hudState.editorIsClosedCircuit = closurePlan_.alreadyClosed;
    hudState.editorSaveToastTimer = edSaveToastTimer_;
    hudState.editorToastText = edToastText_.empty() ? nullptr : edToastText_.c_str();

    ui_.begin(width_, height_);
    hud_.render(ui_, hudState);
    ui_.end();

    eglSwapBuffers(display_, surface_);
}

} // namespace sp
