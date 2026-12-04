#include "audio/audio_engine.hpp"
#include "core/math.hpp"
#include "core/log.hpp"
#include <cmath>
#include <cstring>

namespace sp {

float AudioEngine::nextNoise() {
    uint32_t x = rngState_;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rngState_ = x;
    return (static_cast<float>(x & 0x00FFFFFFu) / 8388607.5f) - 1.0f;
}

bool AudioEngine::init() {
    if (stream_) return true;

    AAudioStreamBuilder* builder = nullptr;
    aaudio_result_t res = AAudio_createStreamBuilder(&builder);
    if (res != AAUDIO_OK || !builder) {
        SP_LOGE("AAudio_createStreamBuilder failed: %d", res);
        return false;
    }

    AAudioStreamBuilder_setDirection(builder, AAUDIO_DIRECTION_OUTPUT);
    AAudioStreamBuilder_setSharingMode(builder, AAUDIO_SHARING_MODE_SHARED);
    AAudioStreamBuilder_setPerformanceMode(builder, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
    AAudioStreamBuilder_setFormat(builder, AAUDIO_FORMAT_PCM_FLOAT);
    AAudioStreamBuilder_setChannelCount(builder, 2);
    AAudioStreamBuilder_setDataCallback(builder, dataCallback, this);
    AAudioStreamBuilder_setErrorCallback(builder, errorCallback, this);

    res = AAudioStreamBuilder_openStream(builder, &stream_);
    AAudioStreamBuilder_delete(builder);

    if (res != AAUDIO_OK || !stream_) {
        SP_LOGE("AAudioStreamBuilder_openStream failed: %d", res);
        stream_ = nullptr;
        return false;
    }

    sampleRate_ = static_cast<float>(AAudioStream_getSampleRate(stream_));
    if (sampleRate_ < 8000.0f) sampleRate_ = 48000.0f;

    res = AAudioStream_requestStart(stream_);
    if (res != AAUDIO_OK) {
        SP_LOGE("AAudioStream_requestStart failed: %d", res);
        AAudioStream_close(stream_);
        stream_ = nullptr;
        return false;
    }

    started_ = true;
    SP_LOGI("AAudio procedural synth started (%.0f Hz, stereo float)", sampleRate_);
    return true;
}

void AudioEngine::destroy() {
    if (stream_) {
        AAudioStream_requestStop(stream_);
        AAudioStream_close(stream_);
        stream_ = nullptr;
        started_ = false;
    }
}

void AudioEngine::setActive(bool active) {
    if (!stream_) {
        if (active) init();
        return;
    }
    if (active && !started_) {
        if (AAudioStream_requestStart(stream_) == AAUDIO_OK) {
            started_ = true;
        }
    } else if (!active && started_) {
        AAudioStream_requestPause(stream_);
        started_ = false;
    }
}

void AudioEngine::setMuted(bool muted) {
    muted_.store(muted, std::memory_order_relaxed);
}

void AudioEngine::updateTelemetry(const AudioTelemetry& t) {
    rpm_.store(t.rpm, std::memory_order_relaxed);
    throttle_.store(t.throttle, std::memory_order_relaxed);
    speedKmh_.store(t.speedKmh, std::memory_order_relaxed);
    drift_.store(t.driftAmount, std::memory_order_relaxed);
    boostGlow_.store(t.boostGlow, std::memory_order_relaxed);
    paused_.store(t.paused, std::memory_order_relaxed);
}

void AudioEngine::playBoost() { trigBoost_.fetch_add(1, std::memory_order_relaxed); }
void AudioEngine::playCheckpoint() { trigCp_.fetch_add(1, std::memory_order_relaxed); }
void AudioEngine::playFinish() { trigFinish_.fetch_add(1, std::memory_order_relaxed); }
void AudioEngine::playLanding(float intensity) {
    landStrength_.store(saturate(intensity), std::memory_order_relaxed);
    trigLand_.fetch_add(1, std::memory_order_relaxed);
}
void AudioEngine::playWallHit() { trigWall_.fetch_add(1, std::memory_order_relaxed); }

aaudio_data_callback_result_t AudioEngine::dataCallback(
        AAudioStream*, void* userData, void* audioData, int32_t numFrames) {
    auto* self = static_cast<AudioEngine*>(userData);
    self->renderAudio(static_cast<float*>(audioData), numFrames);
    return AAUDIO_CALLBACK_RESULT_CONTINUE;
}

void AudioEngine::checkAndRecover() {
    if (needsRestart_.exchange(false, std::memory_order_acq_rel)) {
        SP_LOGI("AAudio stream disconnected -> recreating cleanly on new audio route");
        destroy();
        init();
    }
}

void AudioEngine::errorCallback(AAudioStream*, void* userData, aaudio_result_t error) {
    SP_LOGW("AAudio stream error callback: %d", error);
    if (userData && error == AAUDIO_ERROR_DISCONNECTED) {
        auto* self = static_cast<AudioEngine*>(userData);
        self->needsRestart_.store(true, std::memory_order_release);
    }
}

void AudioEngine::renderAudio(float* outStereo, int32_t numFrames) {
    if (muted_.load(std::memory_order_relaxed) || paused_.load(std::memory_order_relaxed)) {
        std::memset(outStereo, 0, static_cast<size_t>(numFrames) * 2 * sizeof(float));
        return;
    }

    // Consume pending one-shot triggers
    uint32_t tb = trigBoost_.load(std::memory_order_relaxed);
    if (tb != seenBoost_) { seenBoost_ = tb; sfxBoostT_ = 0.55f; sfxBoostPhase_ = 0.0f; }

    uint32_t tc = trigCp_.load(std::memory_order_relaxed);
    if (tc != seenCp_) { seenCp_ = tc; sfxCpT_ = 0.34f; sfxCpPhase_ = 0.0f; }

    uint32_t tf = trigFinish_.load(std::memory_order_relaxed);
    if (tf != seenFinish_) { seenFinish_ = tf; sfxFinishT_ = 0.72f; sfxFinishPhase_ = 0.0f; }

    uint32_t tl = trigLand_.load(std::memory_order_relaxed);
    if (tl != seenLand_) {
        seenLand_ = tl;
        sfxLandT_ = 0.16f;
        sfxLandAmp_ = 0.25f + landStrength_.load(std::memory_order_relaxed) * 0.45f;
        sfxLandPhase_ = 0.0f;
    }

    uint32_t tw = trigWall_.load(std::memory_order_relaxed);
    if (tw != seenWall_) { seenWall_ = tw; sfxWallT_ = 0.11f; }

    const float tgtRpm   = rpm_.load(std::memory_order_relaxed);
    const float tgtThrot = throttle_.load(std::memory_order_relaxed);
    const float tgtSpd   = speedKmh_.load(std::memory_order_relaxed);
    const float tgtDrift = drift_.load(std::memory_order_relaxed);
    const float invSr    = 1.0f / sampleRate_;
    const float smoothK  = 1.0f - std::exp(-24.0f * invSr);

    for (int32_t i = 0; i < numFrames; ++i) {
        smRpm_      += (tgtRpm   - smRpm_)      * smoothK;
        smThrottle_ += (tgtThrot - smThrottle_) * smoothK;
        smSpeed_    += (tgtSpd   - smSpeed_)    * smoothK;
        smDrift_    += (tgtDrift - smDrift_)    * smoothK;

        // --------------------------------------------------------------------
        // 1. Warm Sporty Prototype GT Engine (Fundamental + Sub + Fifth -> 2-pole LPF)
        // --------------------------------------------------------------------
        float rpmNorm = saturate((smRpm_ - 1800.0f) / 7600.0f);
        float baseFreq = 54.0f + rpmNorm * 225.0f;

        phaseMain_  += baseFreq * invSr;
        phaseSub_   += (baseFreq * 0.5f) * invSr;
        phaseFifth_ += (baseFreq * 1.498f) * invSr;
        if (phaseMain_  >= 1.0f) phaseMain_  -= 1.0f;
        if (phaseSub_   >= 1.0f) phaseSub_   -= 1.0f;
        if (phaseFifth_ >= 1.0f) phaseFifth_ -= 1.0f;

        // Soft sawtooth + rich sub sine + GT fifth overtone
        float saw = (phaseMain_ * 2.0f - 1.0f);
        float sub = std::sin(phaseSub_ * kTwoPi);
        float fifth = std::sin(phaseFifth_ * kTwoPi);
        float engRaw = saw * 0.42f + sub * 0.48f + fifth * (0.22f + smThrottle_ * 0.18f);

        // Dynamic low-pass filter opens up aggressively when throttle & RPM rise
        float cutoff = 280.0f + rpmNorm * 950.0f + smThrottle_ * 680.0f;
        float lpAlpha = clampf(kTwoPi * cutoff * invSr, 0.01f, 0.65f);
        engLp1_ += (engRaw - engLp1_) * lpAlpha;
        engLp2_ += (engLp1_ - engLp2_) * lpAlpha;
        float engineOut = std::tanh(engLp2_ * (1.25f + smThrottle_ * 0.65f)) * (0.14f + smThrottle_ * 0.08f);

        // --------------------------------------------------------------------
        // 2. High-Speed Aerodynamic Wind Rush
        // --------------------------------------------------------------------
        float noise = nextNoise();
        float speedNorm = saturate(smSpeed_ / 330.0f);
        windLp_ += (noise - windLp_) * (0.04f + speedNorm * 0.18f);
        float windBand = windLp_ - windPrev_ * 0.82f;
        windPrev_ = windLp_;
        float windOut = windBand * (speedNorm * speedNorm) * 0.22f;

        // --------------------------------------------------------------------
        // 3. Controlled Tire Drift Screech
        // --------------------------------------------------------------------
        float driftOut = 0.0f;
        if (smDrift_ > 0.05f) {
            screechPhase1_ += (760.0f + speedNorm * 160.0f) * invSr;
            screechPhase2_ += (1110.0f + speedNorm * 210.0f) * invSr;
            if (screechPhase1_ >= 1.0f) screechPhase1_ -= 1.0f;
            if (screechPhase2_ >= 1.0f) screechPhase2_ -= 1.0f;
            float s1 = std::sin(screechPhase1_ * kTwoPi);
            float s2 = std::sin(screechPhase2_ * kTwoPi);
            driftOut = (s1 * 0.45f + s2 * 0.30f + noise * 0.35f) * smDrift_ * 0.10f;
        }

        // --------------------------------------------------------------------
        // 4. One-Shot SFX (Boost Sweep, Checkpoint Chime, Finish, Landing, Wall)
        // --------------------------------------------------------------------
        float sfx = 0.0f;

        if (sfxBoostT_ > 0.0f) {
            float prog = 1.0f - (sfxBoostT_ / 0.55f);
            float env = std::sin(saturate(prog) * kPi);
            float fBoost = 220.0f + prog * 760.0f;
            sfxBoostPhase_ += fBoost * invSr;
            if (sfxBoostPhase_ >= 1.0f) sfxBoostPhase_ -= 1.0f;
            sfx += (std::sin(sfxBoostPhase_ * kTwoPi) * 0.55f + windBand * 0.75f) * env * 0.28f;
            sfxBoostT_ -= invSr;
        }

        if (sfxCpT_ > 0.0f) {
            float prog = 1.0f - (sfxCpT_ / 0.34f);
            float fCp = (prog < 0.42f) ? 880.0f : 1318.5f; // Crisp A5 -> E6 chime
            sfxCpPhase_ += fCp * invSr;
            if (sfxCpPhase_ >= 1.0f) sfxCpPhase_ -= 1.0f;
            float env = (1.0f - prog) * saturate(prog * 22.0f);
            sfx += std::sin(sfxCpPhase_ * kTwoPi) * env * 0.22f;
            sfxCpT_ -= invSr;
        }

        if (sfxFinishT_ > 0.0f) {
            float prog = 1.0f - (sfxFinishT_ / 0.72f);
            float fFin = 523.25f;
            if (prog > 0.22f) fFin = 659.25f;
            if (prog > 0.44f) fFin = 783.99f;
            if (prog > 0.66f) fFin = 1046.50f;
            sfxFinishPhase_ += fFin * invSr;
            if (sfxFinishPhase_ >= 1.0f) sfxFinishPhase_ -= 1.0f;
            float env = (1.0f - prog * 0.85f) * saturate(prog * 20.0f);
            sfx += (std::sin(sfxFinishPhase_ * kTwoPi) * 0.7f + std::sin(sfxFinishPhase_ * kTwoPi * 2.0f) * 0.25f) * env * 0.24f;
            sfxFinishT_ -= invSr;
        }

        if (sfxLandT_ > 0.0f) {
            float prog = 1.0f - (sfxLandT_ / 0.16f);
            float fLand = lerpf(98.0f, 34.0f, prog);
            sfxLandPhase_ += fLand * invSr;
            if (sfxLandPhase_ >= 1.0f) sfxLandPhase_ -= 1.0f;
            float env = (1.0f - prog) * (1.0f - prog);
            sfx += std::sin(sfxLandPhase_ * kTwoPi) * env * sfxLandAmp_;
            sfxLandT_ -= invSr;
        }

        if (sfxWallT_ > 0.0f) {
            float env = sfxWallT_ / 0.11f;
            sfx += noise * env * 0.16f;
            sfxWallT_ -= invSr;
        }

        float mix = clampf((engineOut + windOut + driftOut + sfx) * 0.92f, -0.95f, 0.95f);
        outStereo[i * 2 + 0] = mix;
        outStereo[i * 2 + 1] = mix;
    }
}

} // namespace sp
