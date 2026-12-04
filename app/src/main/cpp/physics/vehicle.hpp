#pragma once

#include "core/math.hpp"
#include "core/input.hpp"
#include "physics/collision.hpp"
#include "world/track_types.hpp"

namespace sp {

struct VehicleEvents {
    bool justTriggeredBoost = false;
    bool justLanded = false;
    float landingImpact = 0.0f;
    bool justHitWall = false;
};

class Vehicle {
public:
    static constexpr float kFixedDt = 1.0f / 120.0f;

    void reset(const SpawnTransform& spawn);
    VehicleEvents step(const DriveInput& input, const CollisionWorld& world, float dt);

    Mat4 renderBodyMatrix() const;

    const Vec3& position() const { return pos_; }
    const Vec3& velocity() const { return vel_; }
    const Quat& orientation() const { return rot_; }
    Vec3 forward() const { return rot_.rotate({0, 0, -1}); }
    Vec3 right() const { return rot_.rotate({1, 0, 0}); }
    Vec3 up() const { return rot_.rotate({0, 1, 0}); }

    float speedMps() const { return speedMps_; }
    float speedKmh() const { return speedMps_ * 3.6f; }
    float rpm() const { return rpm_; }
    int gear() const { return gear_; }
    bool grounded() const { return grounded_; }
    bool drifting() const { return drifting_; }
    float driftFactor() const { return driftFactor_; }
    float boostGlow() const { return saturate(boostTimer_ / 0.85f); }
    float brakeLight() const { return brakeVisual_; }
    float throttleLevel() const { return throttleVisual_; }
    const Vec3& lastWallContact() const { return lastWallContact_; }
    SurfaceType currentSurface() const { return surface_; }
    bool offTrack() const { return surface_ == SurfaceType::Ground && grounded_; }

    const float* wheelSpinRad() const { return wheelSpin_; }
    const float* wheelSteerRad() const { return wheelSteer_; }
    const float* wheelSuspOffset() const { return wheelSusp_; }

private:
    Vec3 pos_{0, 1, 0};
    Vec3 vel_{0, 0, 0};
    Quat rot_ = Quat::identity();

    float steerSmoothed_ = 0.0f;
    float yawRate_ = 0.0f;
    float airPitchVel_ = 0.0f;
    float airRollVel_ = 0.0f;

    float speedMps_ = 0.0f;
    float rpm_ = 1800.0f;
    int gear_ = 1;

    float brakeHoldTime_ = 0.0f;
    bool grounded_ = false;
    bool wasGrounded_ = false;
    bool drifting_ = false;
    float driftFactor_ = 0.0f;
    float driftDir_ = 0.0f;
    float boostTimer_ = 0.0f;
    float boostCooldown_ = 0.0f;
    float brakeVisual_ = 0.0f;
    float throttleVisual_ = 0.0f;
    float wallHitIntensity_ = 0.0f;
    Vec3 lastWallContact_{0, 0, 0};

    SurfaceType surface_ = SurfaceType::Asphalt;

    // Visual body dynamics (pitch squat/dive, roll lean, suspension travel)
    float bodyPitch_ = 0.0f;
    float bodyRoll_ = 0.0f;
    float wheelSpin_[4] = {0, 0, 0, 0};
    float wheelSteer_[4] = {0, 0, 0, 0};
    float wheelSusp_[4] = {0, 0, 0, 0};
};

} // namespace sp
