#pragma once

#include "core/math.hpp"
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace sp {

struct GhostSample {
    float t = 0.0f;
    Vec3 pos{0, 0, 0};
    Quat rot{0, 0, 0, 1};
};

class GhostRun {
public:
    static constexpr float kSampleInterval = 1.0f / 30.0f; // 30 Hz keyframes -> silky 120 Hz slerp playback
    static constexpr size_t kMaxSamples = 4500;            // Up to 150 seconds

    void clear() {
        samples_.clear();
        finishTime_ = 0.0f;
        lastSampleT_ = -1.0f;
    }

    bool valid() const { return samples_.size() >= 2 && finishTime_ > 0.0f; }
    float finishTime() const { return finishTime_; }
    size_t size() const { return samples_.size(); }

    void beginRecording(const Vec3& startPos, const Quat& startRot) {
        samples_.clear();
        samples_.reserve(1024);
        finishTime_ = 0.0f;
        lastSampleT_ = 0.0f;
        samples_.push_back({0.0f, startPos, normalize(startRot)});
    }

    void recordStep(float raceTimeSec, const Vec3& pos, const Quat& rot) {
        if (samples_.size() >= kMaxSamples) return;
        if (samples_.empty() || (raceTimeSec - lastSampleT_) >= kSampleInterval) {
            lastSampleT_ = raceTimeSec;
            samples_.push_back({raceTimeSec, pos, normalize(rot)});
        }
    }

    void finishRecording(float raceTimeSec, const Vec3& pos, const Quat& rot) {
        if (samples_.size() < kMaxSamples) {
            samples_.push_back({raceTimeSec, pos, normalize(rot)});
        }
        finishTime_ = raceTimeSec;
    }

    bool evaluate(float t, Vec3& outPos, Quat& outRot) const {
        if (samples_.size() < 2) return false;
        if (t <= samples_.front().t) {
            outPos = samples_.front().pos;
            outRot = samples_.front().rot;
            return true;
        }
        if (t >= samples_.back().t) {
            outPos = samples_.back().pos;
            outRot = samples_.back().rot;
            return true;
        }

        auto it = std::upper_bound(samples_.begin(), samples_.end(), t,
            [](float val, const GhostSample& s) { return val < s.t; });
        if (it == samples_.begin()) {
            outPos = it->pos;
            outRot = it->rot;
            return true;
        }
        const GhostSample& b = *it;
        const GhostSample& a = *(it - 1);
        float span = std::max(1e-5f, b.t - a.t);
        float alpha = clampf((t - a.t) / span, 0.0f, 1.0f);
        outPos = lerp(a.pos, b.pos, alpha);
        outRot = slerp(a.rot, b.rot, alpha);
        return true;
    }

    bool saveToFile(const std::string& path) const {
        if (!valid() || path.empty()) return false;
        FILE* f = std::fopen(path.c_str(), "wb");
        if (!f) return false;
        const uint32_t magic = 0x31475053u; // "SPG1"
        uint32_t count = static_cast<uint32_t>(samples_.size());
        std::fwrite(&magic, sizeof(magic), 1, f);
        std::fwrite(&finishTime_, sizeof(finishTime_), 1, f);
        std::fwrite(&count, sizeof(count), 1, f);
        std::fwrite(samples_.data(), sizeof(GhostSample), count, f);
        std::fclose(f);
        return true;
    }

    bool loadFromFile(const std::string& path) {
        clear();
        if (path.empty()) return false;
        FILE* f = std::fopen(path.c_str(), "rb");
        if (!f) return false;
        uint32_t magic = 0;
        float fin = 0.0f;
        uint32_t count = 0;
        if (std::fread(&magic, sizeof(magic), 1, f) != 1 || magic != 0x31475053u ||
            std::fread(&fin, sizeof(fin), 1, f) != 1 ||
            std::fread(&count, sizeof(count), 1, f) != 1 ||
            count < 2 || count > kMaxSamples) {
            std::fclose(f);
            return false;
        }
        samples_.resize(count);
        if (std::fread(samples_.data(), sizeof(GhostSample), count, f) != count) {
            clear();
            std::fclose(f);
            return false;
        }
        finishTime_ = fin;
        lastSampleT_ = samples_.back().t;
        std::fclose(f);
        return true;
    }

private:
    std::vector<GhostSample> samples_;
    float finishTime_ = 0.0f;
    float lastSampleT_ = -1.0f;
};

} // namespace sp
