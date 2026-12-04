#pragma once

#include "core/math.hpp"
#include "physics/vehicle.hpp"

namespace sp {

enum class CameraMode : int {
    ChaseDynamic = 0,
    ChaseClose   = 1,
    Hood         = 2
};

class RaceCamera {
public:
    void reset(const Vehicle& car);
    void cycleMode();
    CameraMode mode() const { return mode_; }
    void update(const Vehicle& car, float dt);

    Mat4 viewMatrix() const;
    Mat4 projMatrix(float aspect) const;
    const Vec3& position() const { return pos_; }
    float fovDeg() const { return fovDeg_; }

private:
    CameraMode mode_ = CameraMode::ChaseDynamic;
    Vec3 pos_{0, 5, 10};
    Vec3 lookTarget_{0, 1, 0};
    Vec3 upVec_{0, 1, 0};
    Vec3 smoothedFwd_{0, 0, -1};
    float fovDeg_ = 64.0f;
};

} // namespace sp
