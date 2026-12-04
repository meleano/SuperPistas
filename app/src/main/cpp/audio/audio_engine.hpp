#pragma once

#include <aaudio/AAudio.h>
#include <atomic>
#include <cstdint>

namespace sp {

struct AudioTelemetry {
    float rpm = 2000.0f;       // [1800..9500]
    float throttle = 0.0f;     // [0..1]
    float speedKmh = 0.0f;     // [0..400]
    float driftAmount = 0.0f;  // [0..1]
    float boostGlow = 0.0f;    // [0..1]
    bool paused = false;
};

class AudioEngine {
public:
    bool init();
    void destroy();
    void setActive(bool active);
    void setMuted(bool muted);
    bool isMuted() const { return muted_.load(std::memory_order_relaxed); }
    void checkAndRecover();

    void updateTelemetry(const AudioTelemetry& t);

    // Lock-free one-shot SFX triggers
    void playBoost();
    void playCheckpoint();
    void playFinish();
    void playLanding(float intensity);
    void playWallHit();

private:
    static aaudio_data_callback_result_t dataCallback(
            AAudioStream* stream, void* userData, void* audioData, int32_t numFrames);
    static void errorCallback(AAudioStream* stream, void* userData, aaudio_result_t error);

    void renderAudio(float* outStereo, int32_t numFrames);

    AAudioStream* stream_ = nullptr;
    float sampleRate_ = 48000.0f;
    bool started_ = false;

    // Lock-free shared telemetry (written by game thread, read by audio thread)
    std::atomic<float> rpm_{2000.0f};
    std::atomic<float> throttle_{0.0f};
    std::atomic<float> speedKmh_{0.0f};
    std::atomic<float> drift_{0.0f};
    std::atomic<float> boostGlow_{0.0f};
    std::atomic<bool>  paused_{false};
    std::atomic<bool>  muted_{false};
    std::atomic<bool>  needsRestart_{false};

    // Lock-free SFX trigger counters
    std::atomic<uint32_t> trigBoost_{0};
    std::atomic<uint32_t> trigCp_{0};
    std::atomic<uint32_t> trigFinish_{0};
    std::atomic<uint32_t> trigLand_{0};
    std::atomic<float>    landStrength_{0.5f};
    std::atomic<uint32_t> trigWall_{0};

    // Audio-thread-only synthesis state
    uint32_t seenBoost_ = 0;
    uint32_t seenCp_ = 0;
    uint32_t seenFinish_ = 0;
    uint32_t seenLand_ = 0;
    uint32_t seenWall_ = 0;

    float smRpm_ = 2000.0f;
    float smThrottle_ = 0.0f;
    float smSpeed_ = 0.0f;
    float smDrift_ = 0.0f;

    float phaseMain_ = 0.0f;
    float phaseSub_ = 0.0f;
    float phaseFifth_ = 0.0f;
    float engLp1_ = 0.0f;
    float engLp2_ = 0.0f;

    float windLp_ = 0.0f;
    float windPrev_ = 0.0f;
    float screechPhase1_ = 0.0f;
    float screechPhase2_ = 0.0f;

    // One-shot envelope timers (seconds remaining)
    float sfxBoostT_ = 0.0f;
    float sfxBoostPhase_ = 0.0f;
    float sfxCpT_ = 0.0f;
    float sfxCpPhase_ = 0.0f;
    float sfxFinishT_ = 0.0f;
    float sfxFinishPhase_ = 0.0f;
    float sfxLandT_ = 0.0f;
    float sfxLandAmp_ = 0.0f;
    float sfxLandPhase_ = 0.0f;
    float sfxWallT_ = 0.0f;

    uint32_t rngState_ = 0x12345678u;
    float nextNoise();
};

} // namespace sp
