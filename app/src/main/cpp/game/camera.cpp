#include "game/camera.hpp"
#include <cmath>

namespace sp {

void RaceCamera::reset(const Vehicle& car) {
    Vec3 fwd = car.forward();
    Vec3 up  = car.up();
    smoothedFwd_ = fwd;
    upVec_ = normalize(lerp(Vec3{0, 1, 0}, up, 0.55f));
    pos_ = car.position() - fwd * 6.8f + upVec_ * 2.4f;
    lookTarget_ = car.position() + fwd * 4.5f + upVec_ * 0.9f;
    fovDeg_ = 64.0f;
}

void RaceCamera::cycleMode() {
    int next = (static_cast<int>(mode_) + 1) % 3;
    mode_ = static_cast<CameraMode>(next);
}

void RaceCamera::update(const Vehicle& car, float dt) {
    Vec3 carPos = car.position();
    Vec3 carFwd = car.forward();
    Vec3 carUp  = car.up();
    float spd = car.speedMps();

    // Blend heading with velocity direction at speed so drifts frame the car cinematically!
    Vec3 velDir = carFwd;
    if (spd > 8.0f) {
        Vec3 vNorm = normalize(car.velocity());
        if (dot(vNorm, carFwd) > 0.25f) {
            velDir = normalize(lerp(carFwd, vNorm, car.drifting() ? 0.40f : 0.22f));
        }
    }

    // Inside steep loops/wallrides (carUp.y < 0.65), follow car orientation tightly to prevent any gimbal flip!
    bool inExtremeStunt = car.grounded() && (carUp.y < 0.65f);

    float followRate = (mode_ == CameraMode::Hood) ? 28.0f : (inExtremeStunt ? 16.0f : 10.0f);
    smoothedFwd_ = normalize(lerp(smoothedFwd_, velDir, saturate(dt * followRate)));

    // Continuous Up-vector interpolation: smoothly follows 360-deg vertical loops & 80-deg wallrides!
    Vec3 desiredUp = inExtremeStunt
        ? carUp
        : normalize(lerp(Vec3{0, 1, 0}, carUp, (mode_ == CameraMode::Hood) ? 0.90f : 0.55f));

    // Guard against antiparallel lerp degeneracy when flipping quickly
    if (dot(upVec_, desiredUp) < -0.95f) {
        desiredUp = normalize(desiredUp + car.right() * 0.2f);
    }
    upVec_ = normalize(lerp(upVec_, desiredUp, saturate(dt * (inExtremeStunt ? 12.0f : 8.5f))));

    // Orthogonalize upVec against smoothedFwd so lookAt is always rock-solid
    Vec3 rightAxis = cross(smoothedFwd_, upVec_);
    if (lengthSq(rightAxis) > 1e-4f) {
        rightAxis = normalize(rightAxis);
        upVec_ = normalize(cross(rightAxis, smoothedFwd_));
    }

    float speedRatio = saturate((car.speedKmh() - 70.0f) / 270.0f);
    float boostKick = car.boostGlow() * 7.5f;

    if (mode_ == CameraMode::Hood) {
        pos_ = carPos + carUp * 1.02f + carFwd * 0.55f;
        lookTarget_ = pos_ + carFwd * 25.0f - carUp * 0.6f;
        float targetFov = 70.0f + speedRatio * 16.0f + boostKick;
        fovDeg_ = lerpf(fovDeg_, targetFov, saturate(dt * 7.0f));
        return;
    }

    float distBack = (mode_ == CameraMode::ChaseClose) ? 4.9f : (6.5f + speedRatio * 1.10f + car.boostGlow() * 0.60f);
    float heightUp = (mode_ == CameraMode::ChaseClose) ? 1.85f : (2.35f - speedRatio * 0.16f);

    Vec3 desiredPos = carPos - smoothedFwd_ * distBack + upVec_ * heightUp;
    Vec3 desiredTarget = carPos + smoothedFwd_ * 5.2f + upVec_ * 0.95f;

    float posSmooth = saturate(dt * (inExtremeStunt ? 20.0f : 14.5f));
    pos_ = lerp(pos_, desiredPos, posSmooth);
    lookTarget_ = lerp(lookTarget_, desiredTarget, saturate(dt * 19.0f));

    float baseFov = (mode_ == CameraMode::ChaseClose) ? 68.0f : 64.0f;
    float targetFov = baseFov + speedRatio * 16.0f + boostKick;
    fovDeg_ = lerpf(fovDeg_, targetFov, saturate(dt * 6.5f));
}

Mat4 RaceCamera::viewMatrix() const {
    return Mat4::lookAt(pos_, lookTarget_, upVec_);
}

Mat4 RaceCamera::projMatrix(float aspect) const {
    return Mat4::perspective(radians(fovDeg_), aspect, 0.25f, 950.0f);
}

} // namespace sp
