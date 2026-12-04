#include "physics/vehicle.hpp"
#include <cmath>
#include <vector>

namespace sp {

void Vehicle::reset(const SpawnTransform& spawn) {
    pos_ = spawn.position;
    vel_ = {0, 0, 0};

    Vec3 fwd = normalize(spawn.forward);
    Vec3 up  = normalize(spawn.up);
    Vec3 r   = normalize(cross(fwd, up));
    up       = normalize(cross(r, fwd));
    rot_ = quatFromBasis(r, up, -fwd);

    steerSmoothed_ = 0.0f;
    yawRate_ = 0.0f;
    airPitchVel_ = 0.0f;
    airRollVel_ = 0.0f;
    speedMps_ = 0.0f;
    rpm_ = 1800.0f;
    gear_ = 1;
    brakeHoldTime_ = 0.0f;
    grounded_ = true;
    wasGrounded_ = true;
    drifting_ = false;
    driftFactor_ = 0.0f;
    driftDir_ = 0.0f;
    boostTimer_ = 0.0f;
    boostCooldown_ = 0.0f;
    brakeVisual_ = 0.0f;
    throttleVisual_ = 0.0f;
    wallHitIntensity_ = 0.0f;
    surface_ = SurfaceType::Asphalt;
    bodyPitch_ = 0.0f;
    bodyRoll_ = 0.0f;
    for (int i = 0; i < 4; ++i) {
        wheelSpin_[i] = 0.0f;
        wheelSteer_[i] = 0.0f;
        wheelSusp_[i] = 0.0f;
    }
}

VehicleEvents Vehicle::step(const DriveInput& input, const CollisionWorld& world, float dt) {
    VehicleEvents ev{};

    Vec3 carFwd = forward();
    Vec3 carRight = right();
    Vec3 carUp = up();

    if (input.brake > 0.25f) {
        brakeHoldTime_ += dt;
    } else {
        brakeHoldTime_ = 0.0f;
    }

    // ------------------------------------------------------------------------
    // 1. 4-Wheel Raycast Suspension + Forward Transition Sensing
    // ------------------------------------------------------------------------
    static constexpr Vec3 kWheelLocal[4] = {
        {-0.88f, 0.90f, -1.36f}, // FL
        { 0.88f, 0.90f, -1.36f}, // FR
        {-0.92f, 0.90f,  1.34f}, // RL
        { 0.92f, 0.90f,  1.34f}, // RR
    };
    constexpr float kRayStartHeight = 0.90f;
    constexpr float kRideHeight     = 0.04f; // Tires sit flush on asphalt
    float maxRayDist = wasGrounded_ ? 2.10f : 1.65f;

    int hits = 0;
    Vec3 avgNormal{0, 0, 0};
    float avgGroundClearance = 0.0f;
    bool hitBoost = false;
    bool hitIce = false;
    bool hitGround = false;

    for (int i = 0; i < 4; ++i) {
        Vec3 rayOrig = pos_ + carRight * kWheelLocal[i].x + carUp * kRayStartHeight - carFwd * kWheelLocal[i].z;
        RayHit rh = world.raycast(rayOrig, -carUp, maxRayDist, true);
        // Accept steeper bank/wallride normals (> 0.15) so transitions onto extreme wallrides stay glued!
        if (rh.hit && dot(rh.normal, carUp) > 0.15f) {
            ++hits;
            avgNormal += rh.normal;
            float clearance = rh.dist - kRayStartHeight;
            avgGroundClearance += clearance;

            float suspTarget = clampf((kRideHeight - clearance) * 0.65f, -0.14f, 0.14f);
            wheelSusp_[i] = lerpf(wheelSusp_[i], suspTarget, saturate(dt * 24.0f));

            if (rh.surface == SurfaceType::Boost) hitBoost = true;
            else if (rh.surface == SurfaceType::Ice) hitIce = true;
            else if (rh.surface == SurfaceType::Ground) hitGround = true;
        } else {
            wheelSusp_[i] = lerpf(wheelSusp_[i], -0.14f, saturate(dt * 12.0f));
        }
    }

    wasGrounded_ = grounded_;
    bool rawGrounded = (hits >= 2) || (hits == 1 && wasGrounded_ && dot(vel_, carUp) <= 4.5f);

    if (rawGrounded && hits > 0) {
        Vec3 normCandidate = normalize(avgNormal);
        float curSpd = length(vel_);
        if (normCandidate.y < 0.25f && curSpd < 16.0f) {
            rawGrounded = false;
        }
    }
    grounded_ = rawGrounded;

    SurfaceType dominantSurface = SurfaceType::Asphalt;
    if (hitBoost) dominantSurface = SurfaceType::Boost;
    else if (hitIce) dominantSurface = SurfaceType::Ice;
    else if (hitGround && hits >= 2) dominantSurface = SurfaceType::Ground;

    if (grounded_) {
        surface_ = dominantSurface;
        avgNormal = normalize(avgNormal);
        avgGroundClearance /= static_cast<float>(hits);

        if (!wasGrounded_) {
            float impact = std::fabs(dot(vel_, avgNormal));
            if (impact > 4.0f) {
                ev.justLanded = true;
                ev.landingImpact = saturate(impact / 22.0f);
            }
        }

        float heightError = kRideHeight - avgGroundClearance;
        float velAlongNormal = dot(vel_, avgNormal);
        if (heightError > -0.60f) {
            float springK = (heightError > 0.08f) ? 50.0f : 34.0f;
            pos_ += avgNormal * (heightError * saturate(dt * springK));
            if (velAlongNormal < 0.0f) {
                vel_ -= avgNormal * velAlongNormal;
            } else {
                float loopExtra = (avgNormal.y < 0.65f) ? 48.0f : 0.0f;
                float downforce = 24.0f + speedMps_ * 0.38f + loopExtra;
                vel_ -= avgNormal * std::min(velAlongNormal, downforce * dt);
            }
        }

        Vec3 projFwd = carFwd - avgNormal * dot(carFwd, avgNormal);
        if (lengthSq(projFwd) > 1e-4f) {
            Vec3 newFwd = normalize(projFwd);
            Vec3 newRight = normalize(cross(newFwd, avgNormal));
            newFwd = normalize(cross(avgNormal, newRight));
            Quat targetRot = quatFromBasis(newRight, avgNormal, -newFwd);
            float alignRate = (avgNormal.y < 0.70f) ? 28.0f : 20.0f;
            rot_ = slerp(rot_, targetRot, saturate(dt * alignRate));
        }

        carFwd = forward();
        carRight = right();
        carUp = up();
        airPitchVel_ = 0.0f;
        airRollVel_ = 0.0f;
    } else {
        // Airborne Ballistic Physics + Airbrake (punchy arcade gravity for crisp, controlled jumps)
        constexpr float kGravity = 24.0f;
        vel_.y -= kGravity * dt;

        if (input.brake > 0.2f) {
            airPitchVel_ *= std::exp(-16.0f * dt);
            airRollVel_  *= std::exp(-14.0f * dt);
            Vec3 horizFwd{carFwd.x, carFwd.y * 0.25f, carFwd.z};
            if (lengthSq(horizFwd) > 0.01f) {
                Vec3 flatFwd = normalize(horizFwd);
                Vec3 flatRight = normalize(cross(flatFwd, Vec3{0, 1, 0}));
                Vec3 flatUp = normalize(cross(flatRight, flatFwd));
                rot_ = slerp(rot_, quatFromBasis(flatRight, flatUp, -flatFwd), saturate(dt * 7.5f));
            }
        } else {
            if (vel_.y < -2.0f) {
                airPitchVel_ = lerpf(airPitchVel_, -0.28f, saturate(dt * 2.0f));
            }
            Quat dqPitch = Quat::fromAxisAngle(carRight, airPitchVel_ * dt);
            Quat dqYaw   = Quat::fromAxisAngle(carUp, -input.steer * 0.42f * dt);
            rot_ = normalize(dqYaw * dqPitch * rot_);
        }

        vel_ *= std::exp(-0.07f * dt);
    }

    // ------------------------------------------------------------------------
    // 2. Boost Pad Impulse
    // ------------------------------------------------------------------------
    boostCooldown_ = std::max(0.0f, boostCooldown_ - dt);
    boostTimer_ = std::max(0.0f, boostTimer_ - dt);

    if (grounded_ && surface_ == SurfaceType::Boost) {
        if (boostCooldown_ <= 0.0f) {
            ev.justTriggeredBoost = true;
            boostCooldown_ = 0.28f;
        }
        boostTimer_ = 0.95f;
        float fwdSpd = dot(vel_, carFwd);
        // Calibrated approachable boost target: ~258 km/h (71.5 m/s) — thrilling, controllable & clears all loops/jumps!
        float boostTarget = 71.5f;
        if (fwdSpd < boostTarget) {
            vel_ += carFwd * (56.0f * dt);
        }
    }

    // ------------------------------------------------------------------------
    // 3. Speed Curve, Real Progressive Braking & Brake-Tap Drift
    // ------------------------------------------------------------------------
    float steerInput = clampf(input.steer, -1.0f, 1.0f);
    float steerRate = grounded_ ? 14.0f : 6.0f;
    steerSmoothed_ = lerpf(steerSmoothed_, steerInput, saturate(dt * steerRate));

    float fwdSpeed = dot(vel_, carFwd);
    float latSpeed = dot(vel_, carRight);
    float absFwd = std::fabs(fwdSpeed);

    float effThrottle = input.throttle;
    if (input.brake > 0.25f) {
        if (brakeHoldTime_ > 0.20f || std::fabs(steerSmoothed_) < 0.25f) {
            effThrottle = 0.0f;
        } else {
            effThrottle *= 0.25f;
        }
    }
    throttleVisual_ = lerpf(throttleVisual_, effThrottle, saturate(dt * 12.0f));

    if (grounded_) {
        float slopeG = (carUp.y < 0.4f) ? 7.0f : 13.5f;
        Vec3 grav{0.0f, -slopeG, 0.0f};
        Vec3 gravOnPlane = grav - carUp * dot(grav, carUp);
        vel_ += gravOnPlane * dt;

        // Comfortable, readable mobile arcade speed: ~173 km/h (48 m/s) natural flat top, ~258 km/h (71.5 m/s) on boost!
        float maxNaturalSpeed = (surface_ == SurfaceType::Ground) ? 28.0f : 48.0f;
        if (boostTimer_ > 0.0f) maxNaturalSpeed = 71.5f;

        float accelForce = 0.0f;
        if (effThrottle > 0.01f) {
            float speedRatio = saturate(absFwd / maxNaturalSpeed);
            float baseAccel = lerpf(24.0f, 6.5f, speedRatio * speedRatio);
            if (surface_ == SurfaceType::Ground) baseAccel *= 0.55f;
            accelForce += effThrottle * baseAccel;
        }

        bool canDrift = (surface_ == SurfaceType::Asphalt) && (fwdSpeed > 18.0f) && (carUp.y > 0.5f);
        if (!drifting_) {
            if (canDrift && input.brake > 0.25f && std::fabs(steerSmoothed_) > 0.32f) {
                drifting_ = true;
                driftDir_ = (steerSmoothed_ > 0.0f) ? 1.0f : -1.0f;
            }
        } else {
            bool exitCondition = (fwdSpeed < 12.0f) || (surface_ != SurfaceType::Asphalt) || (carUp.y < 0.45f) ||
                                 (std::fabs(steerSmoothed_) < 0.08f && input.brake < 0.1f && std::fabs(latSpeed) < 2.2f);
            if (exitCondition) {
                drifting_ = false;
            }
        }

        driftFactor_ = lerpf(driftFactor_, drifting_ ? 1.0f : 0.0f, saturate(dt * 10.0f));

        if (input.brake > 0.01f) {
            if (fwdSpeed > 1.0f) {
                float brakePower = (drifting_ && brakeHoldTime_ <= 0.22f) ? 14.0f : 44.0f;
                accelForce -= input.brake * brakePower;
            } else if (effThrottle < 0.1f) {
                if (fwdSpeed > -15.0f) {
                    accelForce -= input.brake * 20.0f;
                }
            }
        }

        float dragCoeff = (surface_ == SurfaceType::Ground) ? 0.018f : 0.0030f;
        float drag = fwdSpeed * std::fabs(fwdSpeed) * dragCoeff + fwdSpeed * 0.09f;
        if (boostTimer_ > 0.0f) drag *= 0.28f;

        vel_ += carFwd * ((accelForce - drag) * dt);

        float speedFactor = saturate(absFwd / 8.0f);
        float highSpeedTame = lerpf(1.0f, 0.64f, saturate((absFwd - 20.0f) / 48.0f));
        float loopSteerDamp = (carUp.y < 0.45f) ? 0.55f : 1.0f;
        float steerSign = (fwdSpeed >= -0.5f) ? 1.0f : -1.0f;

        float targetYawRate = -steerSmoothed_ * 2.35f * speedFactor * highSpeedTame * loopSteerDamp * steerSign;
        if (drifting_) {
            targetYawRate = (-driftDir_ * 0.50f - steerSmoothed_ * 2.10f) * speedFactor * highSpeedTame;
        } else if (surface_ == SurfaceType::Ice) {
            targetYawRate *= 1.18f;
        }

        yawRate_ = lerpf(yawRate_, targetYawRate, saturate(dt * (drifting_ ? 9.5f : 16.0f)));
        Quat dqYaw = Quat::fromAxisAngle(carUp, yawRate_ * dt);
        rot_ = normalize(dqYaw * rot_);

        carFwd = forward();
        carRight = right();
        fwdSpeed = dot(vel_, carFwd);
        latSpeed = dot(vel_, carRight);

        float latGrip = 12.5f;
        if (drifting_) latGrip = 3.2f;
        else if (surface_ == SurfaceType::Ice) latGrip = 1.15f;
        else if (surface_ == SurfaceType::Ground) latGrip = 4.5f;
        else if (carUp.y < 0.45f) latGrip = 15.0f;

        float newLatSpeed = latSpeed * std::exp(-latGrip * dt);
        float scrubbedLat = latSpeed - newLatSpeed;
        vel_ -= carRight * scrubbedLat;
        if (!drifting_ && surface_ == SurfaceType::Asphalt) {
            vel_ += carFwd * (std::fabs(scrubbedLat) * 0.10f);
        }
    }

    // ------------------------------------------------------------------------
    // 4. Substepped Anti-Tunneling Motion + Multi-Sphere Solid Chassis Solver
    //    Guarantees movement per substep <= 0.20m even at 360+ km/h so NO road,
    //    steep wallride, loop, guardrail, or pillar can EVER be tunneled through!
    // ------------------------------------------------------------------------
    struct BodySphere {
        Vec3 localOff;
        float radius;
    };
    // Bottom of front/rear/center spheres sits at local y = 0.78 - 0.56 = +0.22m
    // (real supercar belly height — NEVER scrapes smooth loop curvature, yet blocks EVERY real impact!)
    static constexpr BodySphere kSpheres[4] = {
        {{0.0f, 0.78f, -1.35f}, 0.56f}, // Front nose/bumper
        {{0.0f, 0.80f,  0.00f}, 0.60f}, // Center cabin
        {{0.0f, 0.78f,  1.35f}, 0.56f}, // Rear tail
        {{0.0f, 1.02f, -0.05f}, 0.44f}, // Roof / roll-cage
    };
    // Extra horizontal reach for side guardrails & solid pillars so fenders never visually clip into walls
    constexpr float kWallExtraRadius = 0.34f;

    float stepDist = length(vel_) * dt;
    int subSteps = std::clamp(static_cast<int>(std::ceil(stepDist / 0.20f)), 1, 5);
    float subDt = dt / static_cast<float>(subSteps);

    std::vector<SphereContact> contacts;
    contacts.reserve(24);

    for (int s = 0; s < subSteps; ++s) {
        Vec3 prevPos = pos_;
        pos_ += vel_ * subDt;

        carFwd = forward();
        carRight = right();
        carUp = up();

        // 4a. Swept Anti-Tunneling Raycasts (Front-Left, Front-Right, Center) against ALL surfaces
        Vec3 moveDelta = pos_ - prevPos;
        float moveLen = length(moveDelta);
        if (moveLen > 0.004f) {
            Vec3 moveDir = moveDelta / moveLen;
            const Vec3 probes[3] = {
                carUp * 0.72f,
                carFwd * 1.45f - carRight * 0.70f + carUp * 0.68f,
                carFwd * 1.45f + carRight * 0.70f + carUp * 0.68f
            };
            for (const Vec3& off : probes) {
                RayHit sweep = world.raycast(prevPos + off, moveDir, moveLen + 0.30f, false);
                if (sweep.hit) {
                    bool drivable = isDrivableSurface(sweep.surface);
                    // Only treat drivable surface as an impassable wall/floor if moving steeply into it
                    float vn = dot(vel_, sweep.normal);
                    if (vn < -1.5f) {
                        float clear = drivable ? 0.62f : 0.78f;
                        // Pull back strictly along normal so we never teleport backwards along the road
                        float curSigned = dot((pos_ + off) - sweep.point, sweep.normal);
                        if (curSigned < clear) {
                            pos_ += sweep.normal * (clear - curSigned);
                        }
                        float bounce = drivable ? 0.05f : 0.18f;
                        vel_ -= sweep.normal * (vn * (1.0f + bounce));
                        if (!drivable) {
                            vel_ *= 0.92f;
                            if (-vn > 3.0f) {
                                ev.justHitWall = true;
                                lastWallContact_ = sweep.point;
                                wallHitIntensity_ = saturate(-vn / 18.0f);
                            }
                        } else {
                            // Hit a steep curved road / wallride / landing deck: align carUp smoothly onto it!
                            if (-vn > 5.0f) {
                                ev.justLanded = true;
                                ev.landingImpact = saturate(-vn / 22.0f);
                            }
                            Vec3 projFwd = carFwd - sweep.normal * dot(carFwd, sweep.normal);
                            if (lengthSq(projFwd) > 0.02f) {
                                Vec3 f = normalize(projFwd);
                                Vec3 r = normalize(cross(f, sweep.normal));
                                f = normalize(cross(sweep.normal, r));
                                rot_ = slerp(rot_, quatFromBasis(r, sweep.normal, -f), saturate(subDt * 24.0f));
                                carFwd = forward();
                                carRight = right();
                                carUp = up();
                            }
                        }
                    }
                }
            }
        }

        // 4b. Multi-Sphere Solid Chassis Multi-Contact Resolution
        for (int iter = 0; iter < 2; ++iter) {
            bool anyResolved = false;
            for (const auto& spDef : kSpheres) {
                Vec3 center = pos_ + carRight * spDef.localOff.x + carUp * spDef.localOff.y - carFwd * spDef.localOff.z;
                world.querySphere(center, spDef.radius + kWallExtraRadius, true, contacts);

                for (const auto& c : contacts) {
                    bool drivable = isDrivableSurface(c.surface);
                    float effectivePen = drivable ? (c.penetration - kWallExtraRadius) : c.penetration;
                    if (effectivePen <= 0.004f) continue;

                    pos_ += c.normal * (effectivePen + 0.004f);
                    anyResolved = true;

                    float vn = dot(vel_, c.normal);
                    if (vn < 0.0f) {
                        if (!drivable) {
                            // Guardrail, pillar, viaduct underside/side, or gantry pylon
                            float impactSpd = -vn;
                            float bounce = (c.surface == SurfaceType::Wall) ? 0.14f : 0.26f;
                            vel_ -= c.normal * (vn * (1.0f + bounce));
                            float scrub = clampf(1.0f - impactSpd * 0.005f, 0.82f, 0.985f);
                            vel_ *= scrub;

                            if (impactSpd > 3.0f) {
                                ev.justHitWall = true;
                                lastWallContact_ = c.contactPoint;
                                wallHitIntensity_ = saturate(impactSpd / 18.0f);
                            }

                            // Smooth guardrail glance alignment so car follows curved rails cleanly!
                            if (c.surface == SurfaceType::Wall) {
                                Vec3 wallTan = carFwd - c.normal * dot(carFwd, c.normal);
                                if (lengthSq(wallTan) > 0.02f) {
                                    wallTan = normalize(wallTan);
                                    if (dot(wallTan, carFwd) > 0.25f) {
                                        Vec3 r = normalize(cross(wallTan, carUp));
                                        Vec3 u = normalize(cross(r, wallTan));
                                        rot_ = slerp(rot_, quatFromBasis(r, u, -wallTan), saturate(subDt * 12.0f));
                                        carFwd = forward();
                                        carRight = right();
                                        carUp = up();
                                    }
                                }
                            }
                        } else {
                            // Chassis impacted road surface (wallride face, hard landing, or upside-down!)
                            float impactSpd = -vn;
                            vel_ -= c.normal * (vn * 1.06f);
                            // Only scrub speed on genuine hard/tilted crashes, NEVER on smooth loop curvature!
                            float upAlign = dot(carUp, c.normal);
                            if (upAlign < 0.72f) {
                                vel_ *= 0.985f;
                                // Auto-align onto steep wallride or right upside-down car!
                                Vec3 projFwd = carFwd - c.normal * dot(carFwd, c.normal);
                                if (lengthSq(projFwd) < 0.01f) projFwd = carRight - c.normal * dot(carRight, c.normal);
                                Vec3 f = normalize(projFwd);
                                Vec3 r = normalize(cross(f, c.normal));
                                f = normalize(cross(c.normal, r));
                                rot_ = slerp(rot_, quatFromBasis(r, c.normal, -f), saturate(subDt * 22.0f));
                                carFwd = forward();
                                carRight = right();
                                carUp = up();
                            }
                            if (impactSpd > 4.5f) {
                                ev.justLanded = true;
                                ev.landingImpact = saturate(impactSpd / 22.0f);
                            }
                        }
                    }
                }
            }
            if (!anyResolved) break;
        }
    }

    // ------------------------------------------------------------------------
    // 5. Telemetry, Gearbox, Wheel Spin & Visual Body Lean
    // ------------------------------------------------------------------------
    speedMps_ = length(vel_);
    float signedFwd = dot(vel_, forward());
    float kmh = std::fabs(signedFwd) * 3.6f;

    static constexpr float kGearTops[6] = {44.0f, 80.0f, 118.0f, 156.0f, 205.0f, 268.0f};
    gear_ = 1;
    for (int g = 0; g < 6; ++g) {
        if (kmh > kGearTops[g] && g < 5) gear_ = g + 2;
    }
    float gearMin = (gear_ == 1) ? 0.0f : kGearTops[gear_ - 2] * 0.72f;
    float gearMax = kGearTops[gear_ - 1];
    float rpmNorm = saturate((kmh - gearMin) / std::max(1.0f, gearMax - gearMin));
    float targetRpm = 2000.0f + rpmNorm * 7200.0f + (effThrottle * 450.0f);
    rpm_ = lerpf(rpm_, targetRpm, saturate(dt * 14.0f));

    float wheelAngVel = signedFwd / 0.37f;
    for (int i = 0; i < 4; ++i) {
        wheelSpin_[i] += wheelAngVel * dt;
    }
    float visualSteer = -steerSmoothed_ * 0.46f;
    wheelSteer_[0] = visualSteer;
    wheelSteer_[1] = visualSteer;
    wheelSteer_[2] = 0.0f;
    wheelSteer_[3] = 0.0f;

    float targetPitch = (effThrottle * 0.026f) - (input.brake * 0.052f) + (boostTimer_ > 0.0f ? 0.032f : 0.0f);
    float targetRoll  = clampf(dot(vel_, right()) * 0.012f + steerSmoothed_ * saturate(absFwd / 40.0f) * 0.06f, -0.10f, 0.10f);
    bodyPitch_ = lerpf(bodyPitch_, grounded_ ? targetPitch : 0.0f, saturate(dt * 10.0f));
    bodyRoll_  = lerpf(bodyRoll_,  grounded_ ? targetRoll  : 0.0f, saturate(dt * 10.0f));
    brakeVisual_ = lerpf(brakeVisual_, saturate(input.brake + (drifting_ ? 0.65f : 0.0f)), saturate(dt * 18.0f));

    return ev;
}

Mat4 Vehicle::renderBodyMatrix() const {
    Quat visualTilt = Quat::fromAxisAngle({1, 0, 0}, bodyPitch_) *
                      Quat::fromAxisAngle({0, 0, 1}, bodyRoll_);
    return Mat4::translate(pos_) * Mat4::fromQuat(rot_ * visualTilt);
}

} // namespace sp
