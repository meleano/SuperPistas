#include "gfx/renderer.hpp"
#include "core/log.hpp"
#include <cmath>

namespace sp {

bool Renderer::init(int screenWidth, int screenHeight) {
    screenW_ = std::max(1, screenWidth);
    screenH_ = std::max(1, screenHeight);

    if (!shaders_.init()) {
        return false;
    }
    textures_.init();

    glGenVertexArrays(1, &emptyVao_);
    rebuildFramebuffers();

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);

    SP_LOGI("Renderer initialized (%dx%d, quality=%s)", screenW_, screenH_, qualityPresetName(quality_));
    return true;
}

void Renderer::resize(int screenWidth, int screenHeight) {
    if (screenWidth <= 0 || screenHeight <= 0) return;
    if (screenWidth == screenW_ && screenHeight == screenH_) return;
    screenW_ = screenWidth;
    screenH_ = screenHeight;
    rebuildFramebuffers();
}

void Renderer::setQuality(QualityPreset preset) {
    if (quality_ == preset) return;
    quality_ = preset;
    rebuildFramebuffers();
    SP_LOGI("Renderer quality switched to %s", qualityPresetName(quality_));
}

void Renderer::rebuildFramebuffers() {
    float scale = 1.0f;
    int shadowSize = 1536;
    if (quality_ == QualityPreset::Medium) {
        scale = 0.85f;
        shadowSize = 1024;
    } else if (quality_ == QualityPreset::Ultra) {
        scale = 1.0f;
        shadowSize = 2048;
    }

    int hdrW = std::max(16, static_cast<int>(screenW_ * scale));
    int hdrH = std::max(16, static_cast<int>(screenH_ * scale));
    int bloomW = std::max(16, hdrW / 4);
    int bloomH = std::max(16, hdrH / 4);

    createHdrFramebuffer(hdrFbo_, hdrW, hdrH);
    createShadowFramebuffer(shadowFbo_, shadowSize);
    createBloomFramebuffer(bloomA_, bloomW, bloomH);
    createBloomFramebuffer(bloomB_, bloomW, bloomH);
}

void Renderer::destroy() {
    hdrFbo_.destroy();
    shadowFbo_.destroy();
    bloomA_.destroy();
    bloomB_.destroy();
    if (emptyVao_) { glDeleteVertexArrays(1, &emptyVao_); emptyVao_ = 0; }
    textures_.destroy();
    shaders_.destroy();
    opaqueQueue_.clear();
    transparentQueue_.clear();
}

void Renderer::beginScene() {
    opaqueQueue_.clear();
    transparentQueue_.clear();
}

void Renderer::submit(const DrawItem& item) {
    if (!item.mesh || !item.mesh->valid()) return;
    if (item.mat.transparent) {
        transparentQueue_.push_back(item);
    } else {
        opaqueQueue_.push_back(item);
    }
}

Mat4 Renderer::computeLightSpaceMatrix(const Vec3& focusPos, const Vec3& sunDir) const {
    Vec3 L = normalize(sunDir);
    Vec3 up = (std::fabs(L.y) > 0.95f) ? Vec3{0, 0, 1} : Vec3{0, 1, 0};

    constexpr float halfExtent = 78.0f;
    constexpr float lightDist = 140.0f;

    // Texel-snap focus in light space so shadows never shimmer as the car moves
    Mat4 lightViewRaw = Mat4::lookAt(focusPos + L * lightDist, focusPos, up);
    Vec3 focusLS = lightViewRaw.transformPoint(focusPos);
    float worldUnitsPerTexel = (halfExtent * 2.0f) / static_cast<float>(std::max(1, shadowFbo_.width));
    float snapX = std::floor(focusLS.x / worldUnitsPerTexel) * worldUnitsPerTexel;
    float snapY = std::floor(focusLS.y / worldUnitsPerTexel) * worldUnitsPerTexel;
    float dx = snapX - focusLS.x;
    float dy = snapY - focusLS.y;

    Mat4 lightProj = Mat4::ortho(-halfExtent - dx, halfExtent - dx,
                                 -halfExtent - dy, halfExtent - dy,
                                 5.0f, 340.0f);
    return lightProj * lightViewRaw;
}

Mat4 Renderer::invertMat4(const Mat4& mat) const {
    const float* m = mat.m;
    float inv[16];

    inv[0] = m[5]  * m[10] * m[15] - m[5]  * m[11] * m[14] - m[9]  * m[6]  * m[15] +
             m[9]  * m[7]  * m[14] + m[13] * m[6]  * m[11] - m[13] * m[7]  * m[10];
    inv[4] = -m[4]  * m[10] * m[15] + m[4]  * m[11] * m[14] + m[8]  * m[6]  * m[15] -
             m[8]  * m[7]  * m[14] - m[12] * m[6]  * m[11] + m[12] * m[7]  * m[10];
    inv[8] = m[4]  * m[9] * m[15] - m[4]  * m[11] * m[13] - m[8]  * m[5] * m[15] +
             m[8]  * m[7] * m[13] + m[12] * m[5] * m[11] - m[12] * m[7] * m[9];
    inv[12] = -m[4]  * m[9] * m[14] + m[4]  * m[10] * m[13] + m[8]  * m[5] * m[14] -
              m[8]  * m[6] * m[13] - m[12] * m[5] * m[10] + m[12] * m[6] * m[9];

    inv[1] = -m[1]  * m[10] * m[15] + m[1]  * m[11] * m[14] + m[9]  * m[2] * m[15] -
             m[9]  * m[3] * m[14] - m[13] * m[2] * m[11] + m[13] * m[3] * m[10];
    inv[5] = m[0]  * m[10] * m[15] - m[0]  * m[11] * m[14] - m[8]  * m[2] * m[15] +
             m[8]  * m[3] * m[14] + m[12] * m[2] * m[11] - m[12] * m[3] * m[10];
    inv[9] = -m[0]  * m[9] * m[15] + m[0]  * m[11] * m[13] + m[8]  * m[1] * m[15] -
             m[8]  * m[3] * m[13] - m[12] * m[1] * m[11] + m[12] * m[3] * m[9];
    inv[13] = m[0]  * m[9] * m[14] - m[0]  * m[10] * m[13] - m[8]  * m[1] * m[14] +
              m[8]  * m[2] * m[13] + m[12] * m[1] * m[10] - m[12] * m[2] * m[9];

    inv[2] = m[1]  * m[6] * m[15] - m[1]  * m[7] * m[14] - m[5]  * m[2] * m[15] +
             m[5]  * m[3] * m[14] + m[13] * m[2] * m[7] - m[13] * m[3] * m[6];
    inv[6] = -m[0]  * m[6] * m[15] + m[0]  * m[7] * m[14] + m[4]  * m[2] * m[15] -
             m[4]  * m[3] * m[14] - m[12] * m[2] * m[7] + m[12] * m[3] * m[6];
    inv[10] = m[0]  * m[5] * m[15] - m[0]  * m[7] * m[13] - m[4]  * m[1] * m[15] +
              m[4]  * m[3] * m[13] + m[12] * m[1] * m[7] - m[12] * m[3] * m[5];
    inv[14] = -m[0]  * m[5] * m[14] + m[0]  * m[6] * m[13] + m[4]  * m[1] * m[14] -
              m[4]  * m[2] * m[13] - m[12] * m[1] * m[6] + m[12] * m[2] * m[5];

    inv[3] = -m[1] * m[6] * m[11] + m[1] * m[7] * m[10] + m[5] * m[2] * m[11] -
             m[5] * m[3] * m[10] - m[9] * m[2] * m[7] + m[9] * m[3] * m[6];
    inv[7] = m[0] * m[6] * m[11] - m[0] * m[7] * m[10] - m[4] * m[2] * m[11] +
             m[4] * m[3] * m[10] + m[8] * m[2] * m[7] - m[8] * m[3] * m[6];
    inv[11] = -m[0] * m[5] * m[11] + m[0] * m[7] * m[9] + m[4] * m[1] * m[11] -
              m[4] * m[3] * m[9] - m[8] * m[1] * m[7] + m[8] * m[3] * m[5];
    inv[15] = m[0] * m[5] * m[10] - m[0] * m[6] * m[9] - m[4] * m[1] * m[10] +
              m[4] * m[2] * m[9] + m[8] * m[1] * m[6] - m[8] * m[2] * m[5];

    float det = m[0] * inv[0] + m[1] * inv[4] + m[2] * inv[8] + m[3] * inv[12];
    Mat4 out = Mat4::identity();
    if (std::fabs(det) < 1e-8f) return out;
    float invDet = 1.0f / det;
    for (int i = 0; i < 16; ++i) out.m[i] = inv[i] * invDet;
    return out;
}

void Renderer::renderScene(const SceneFrame& frame, const std::function<void()>& hdrOverlayPass) {
    Mat4 viewProj = frame.proj * frame.view;
    Mat4 invViewProj = invertMat4(viewProj);
    Vec3 sunDir = normalize(frame.sunDir);
    Mat4 lightSpace = computeLightSpaceMatrix(frame.shadowFocusPos, sunDir);

    // ------------------------------------------------------------------------
    // PASS 1: Directional Shadow Map
    // ------------------------------------------------------------------------
    if (shadowFbo_.fbo) {
        glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo_.fbo);
        glViewport(0, 0, shadowFbo_.width, shadowFbo_.height);
        glClear(GL_DEPTH_BUFFER_BIT);
        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_TRUE);
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(1.8f, 2.5f);

        glUseProgram(shaders_.shadowProg);
        GLint uLightMvp = glGetUniformLocation(shaders_.shadowProg, "uLightMVP");
        for (const auto& item : opaqueQueue_) {
            if (!item.mat.castShadow) continue;
            if (item.mat.doubleSided) glDisable(GL_CULL_FACE);
            else glEnable(GL_CULL_FACE);
            Mat4 mvp = lightSpace * item.model;
            glUniformMatrix4fv(uLightMvp, 1, GL_FALSE, mvp.data());
            item.mesh->draw();
        }
        glDisable(GL_POLYGON_OFFSET_FILL);
        glEnable(GL_CULL_FACE);
    }

    // ------------------------------------------------------------------------
    // PASS 2: Main HDR Scene (Sky + PBR Opaque + Transparent Skidmarks/FX)
    // ------------------------------------------------------------------------
    glBindFramebuffer(GL_FRAMEBUFFER, hdrFbo_.fbo);
    glViewport(0, 0, hdrFbo_.width, hdrFbo_.height);
    glClearColor(0.25f, 0.55f, 0.90f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // 2a. Procedural Atmospheric Sky Dome
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);
    glUseProgram(shaders_.skyProg);
    glUniformMatrix4fv(glGetUniformLocation(shaders_.skyProg, "uInvViewProj"), 1, GL_FALSE, invViewProj.data());
    glUniform3f(glGetUniformLocation(shaders_.skyProg, "uCameraPos"), frame.cameraPos.x, frame.cameraPos.y, frame.cameraPos.z);
    glUniform3f(glGetUniformLocation(shaders_.skyProg, "uSunDir"), sunDir.x, sunDir.y, sunDir.z);
    glUniform1f(glGetUniformLocation(shaders_.skyProg, "uTime"), frame.timeSec);
    glBindVertexArray(emptyVao_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);

    // 2b. PBR Opaque Geometry
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glEnable(GL_CULL_FACE);
    glDisable(GL_BLEND);

    glUseProgram(shaders_.pbrProg);
    const auto& p = shaders_.pbr;
    glUniformMatrix4fv(p.uViewProj, 1, GL_FALSE, viewProj.data());
    glUniformMatrix4fv(p.uLightSpace, 1, GL_FALSE, lightSpace.data());
    glUniform3f(p.uCameraPos, frame.cameraPos.x, frame.cameraPos.y, frame.cameraPos.z);
    glUniform3f(p.uSunDir, sunDir.x, sunDir.y, sunDir.z);
    glUniform3f(p.uSunColor, frame.sunColor.x, frame.sunColor.y, frame.sunColor.z);

    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D, shadowFbo_.depthTex);
    glUniform1i(p.uShadowMap, 3);
    glUniform1i(p.uAlbedoMap, 0);
    glUniform1i(p.uNormalMap, 1);
    glUniform1i(p.uArmMap, 2);

    float shadowTexel = 1.0f / static_cast<float>(std::max(1, shadowFbo_.width));

    auto drawPbrList = [&](const std::vector<DrawItem>& list) {
        for (const auto& item : list) {
            const Material& m = item.mat;
            if (m.doubleSided) glDisable(GL_CULL_FACE);
            else glEnable(GL_CULL_FACE);

            glUniformMatrix4fv(p.uModel, 1, GL_FALSE, item.model.data());
            glUniform4f(p.uBaseColor, m.baseColor.x, m.baseColor.y, m.baseColor.z, m.baseColor.w);
            glUniform3f(p.uEmissiveColor, m.emissiveColor.x, m.emissiveColor.y, m.emissiveColor.z);
            glUniform4f(p.uMatParams, m.roughness, m.metallic, m.clearcoat, m.clearcoatRoughness);
            glUniform4f(p.uTexParams, m.uvScale.x, m.uvScale.y, m.uvScroll.x, m.uvScroll.y);

            bool hasTex = (m.textures != nullptr && m.textures->albedo != 0);
            glUniform4f(p.uFlags, hasTex ? 1.0f : 0.0f, m.texEmissiveBoost, shadowTexel, frame.timeSec);

            if (hasTex) {
                glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, m.textures->albedo);
                glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, m.textures->normal);
                glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, m.textures->arm);
            } else {
                glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, textures_.whiteTex);
                glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, textures_.flatNormalTex);
                glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, textures_.whiteTex);
            }

            item.mesh->draw();
        }
    };

    drawPbrList(opaqueQueue_);

    // 2c. Transparent items (skidmarks, energy fields)
    if (!transparentQueue_.empty()) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        drawPbrList(transparentQueue_);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }

    // 2d. HDR Additive Particle Pass (feeds straight into Bloom!)
    if (hdrOverlayPass) {
        hdrOverlayPass();
    }

    // ------------------------------------------------------------------------
    // PASS 3: Quarter-Res Bloom Extract + Separable Gaussian Blur
    // ------------------------------------------------------------------------
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glBindVertexArray(emptyVao_);

    if (bloomA_.fbo && bloomB_.fbo) {
        glBindFramebuffer(GL_FRAMEBUFFER, bloomA_.fbo);
        glViewport(0, 0, bloomA_.width, bloomA_.height);
        glUseProgram(shaders_.bloomExtractProg);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, hdrFbo_.colorTex);
        glUniform1i(glGetUniformLocation(shaders_.bloomExtractProg, "uScene"), 0);
        glUniform1f(glGetUniformLocation(shaders_.bloomExtractProg, "uThreshold"), 1.05f);
        glDrawArrays(GL_TRIANGLES, 0, 3);

        int blurIters = (quality_ == QualityPreset::Medium) ? 1 : ((quality_ == QualityPreset::High) ? 2 : 3);
        glUseProgram(shaders_.bloomBlurProg);
        GLint uTexLoc = glGetUniformLocation(shaders_.bloomBlurProg, "uTex");
        GLint uOffLoc = glGetUniformLocation(shaders_.bloomBlurProg, "uTexelOffset");
        glUniform1i(uTexLoc, 0);

        float tx = 1.35f / static_cast<float>(bloomA_.width);
        float ty = 1.35f / static_cast<float>(bloomA_.height);
        for (int i = 0; i < blurIters; ++i) {
            // Horizontal A -> B
            glBindFramebuffer(GL_FRAMEBUFFER, bloomB_.fbo);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, bloomA_.colorTex);
            glUniform2f(uOffLoc, tx, 0.0f);
            glDrawArrays(GL_TRIANGLES, 0, 3);

            // Vertical B -> A
            glBindFramebuffer(GL_FRAMEBUFFER, bloomA_.fbo);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, bloomB_.colorTex);
            glUniform2f(uOffLoc, 0.0f, ty);
            glDrawArrays(GL_TRIANGLES, 0, 3);
        }
    }

    // ------------------------------------------------------------------------
    // PASS 4: ACES Filmic Tonemap + Bloom Composite to Screen
    // ------------------------------------------------------------------------
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, screenW_, screenH_);
    glUseProgram(shaders_.compositeProg);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, hdrFbo_.colorTex);
    glUniform1i(glGetUniformLocation(shaders_.compositeProg, "uScene"), 0);

    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, bloomA_.colorTex);
    glUniform1i(glGetUniformLocation(shaders_.compositeProg, "uBloom"), 1);

    glUniform1f(glGetUniformLocation(shaders_.compositeProg, "uExposure"), 1.06f);
    glUniform1f(glGetUniformLocation(shaders_.compositeProg, "uBloomStrength"), 0.55f);
    glUniform1f(glGetUniformLocation(shaders_.compositeProg, "uSpeedFactor"), frame.speedFactor);

    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
}

} // namespace sp
