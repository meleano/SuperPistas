#pragma once

#include "core/math.hpp"
#include "gfx/gl_utils.hpp"
#include "gfx/mesh.hpp"
#include "gfx/pbr_textures.hpp"
#include "gfx/shaders.hpp"
#include <vector>
#include <functional>

namespace sp {

enum class QualityPreset : int {
    Medium = 0,
    High = 1,
    Ultra = 2
};

inline const char* qualityPresetName(QualityPreset q) {
    switch (q) {
        case QualityPreset::Medium: return "MED";
        case QualityPreset::High:   return "HIGH";
        case QualityPreset::Ultra:  return "ULTRA";
    }
    return "HIGH";
}

struct Material {
    Vec4 baseColor{1.0f, 1.0f, 1.0f, 1.0f};
    Vec3 emissiveColor{0.0f, 0.0f, 0.0f};
    float roughness = 0.5f;
    float metallic = 0.0f;
    float clearcoat = 0.0f;
    float clearcoatRoughness = 0.05f;
    Vec2 uvScale{1.0f, 1.0f};
    Vec2 uvScroll{0.0f, 0.0f};
    const PbrTextureSet* textures = nullptr;
    float texEmissiveBoost = 0.0f;
    bool castShadow = true;
    bool doubleSided = false;
    bool transparent = false;
};

struct DrawItem {
    const Mesh* mesh = nullptr;
    Mat4 model = Mat4::identity();
    Material mat;
};

struct SceneFrame {
    Mat4 view = Mat4::identity();
    Mat4 proj = Mat4::identity();
    Vec3 cameraPos{0, 5, 10};
    Vec3 shadowFocusPos{0, 0, 0};
    Vec3 sunDir{0.48f, 0.74f, 0.47f};
    Vec3 sunColor{3.6f, 3.45f, 3.15f};
    float timeSec = 0.0f;
    float speedFactor = 0.0f; // [0..1]
};

class Renderer {
public:
    bool init(int screenWidth, int screenHeight);
    void resize(int screenWidth, int screenHeight);
    void setQuality(QualityPreset preset);
    QualityPreset quality() const { return quality_; }
    void destroy();

    void beginScene();
    void submit(const DrawItem& item);
    void renderScene(const SceneFrame& frame, const std::function<void()>& hdrOverlayPass = nullptr);

    TextureLibrary& textures() { return textures_; }
    const ShaderLibrary& shaders() const { return shaders_; }
    int screenWidth() const { return screenW_; }
    int screenHeight() const { return screenH_; }

private:
    void rebuildFramebuffers();
    Mat4 computeLightSpaceMatrix(const Vec3& focusPos, const Vec3& sunDir) const;
    Mat4 invertMat4(const Mat4& m) const;

    ShaderLibrary shaders_;
    TextureLibrary textures_;

    Framebuffer hdrFbo_;
    Framebuffer shadowFbo_;
    Framebuffer bloomA_;
    Framebuffer bloomB_;
    GLuint emptyVao_ = 0;

    QualityPreset quality_ = QualityPreset::High;
    int screenW_ = 1280;
    int screenH_ = 720;

    std::vector<DrawItem> opaqueQueue_;
    std::vector<DrawItem> transparentQueue_;
};

} // namespace sp
