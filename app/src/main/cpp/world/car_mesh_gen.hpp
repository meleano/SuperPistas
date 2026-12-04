#pragma once

#include "gfx/mesh.hpp"
#include "gfx/renderer.hpp"

namespace sp {

struct CarLivery {
    const char* name;
    Vec4 baseColor;
    float roughness;
    float metallic;
    float clearcoat;
    int medalsRequired;
};

struct CarVisuals {
    static constexpr int kLiveryCount = 5;
    static const CarLivery& livery(int index);

    Mesh bodyPaint;
    Mesh cockpitGlass;
    Mesh carbonAero;
    Mesh headlights;
    Mesh brakeLights;
    Mesh exhaustGlow;
    Mesh wheelTire;
    Mesh wheelRim;

    // 4 wheel local rest offsets (FL, FR, RL, RR) in car local space (+X right, +Y up, -Z forward)
    Vec3 wheelOffsets[4] = {
        {-0.88f, 0.36f, -1.36f}, // Front-Left
        { 0.88f, 0.36f, -1.36f}, // Front-Right
        {-0.92f, 0.38f,  1.34f}, // Rear-Left
        { 0.92f, 0.38f,  1.34f}, // Rear-Right
    };
    float wheelRadius = 0.37f;

    void init();
    void destroy();
    void submit(Renderer& renderer,
                const Mat4& bodyModel,
                const float wheelSpinRad[4],
                const float wheelSteerRad[4],
                const float wheelSuspOffset[4],
                float brakeIntensity,
                float boostIntensity,
                int liveryIndex = 0) const;

    void submitGhost(Renderer& renderer,
                     const Mat4& bodyModel,
                     float alphaScale = 1.0f) const;
};

} // namespace sp
