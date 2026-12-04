#pragma once

#include <GLES3/gl32.h>

namespace sp {

struct ShaderLibrary {
    GLuint pbrProg = 0;
    GLuint shadowProg = 0;
    GLuint skyProg = 0;
    GLuint bloomExtractProg = 0;
    GLuint bloomBlurProg = 0;
    GLuint compositeProg = 0;
    GLuint uiProg = 0;
    GLuint particleProg = 0;

    // Cached PBR uniform locations for fast hot-loop rendering
    struct PbrLocs {
        GLint uModel = -1;
        GLint uViewProj = -1;
        GLint uLightSpace = -1;
        GLint uCameraPos = -1;
        GLint uSunDir = -1;
        GLint uSunColor = -1;
        GLint uBaseColor = -1;
        GLint uEmissiveColor = -1;
        GLint uMatParams = -1;      // x=roughness, y=metallic, z=clearcoat, w=clearcoatRough
        GLint uTexParams = -1;      // xy=uvScale, zw=uvScroll
        GLint uFlags = -1;          // x=useTextures, y=texEmissiveBoost, z=shadowTexelSize, w=time
        GLint uAlbedoMap = -1;
        GLint uNormalMap = -1;
        GLint uArmMap = -1;
        GLint uShadowMap = -1;
    } pbr;

    bool init();
    void destroy();
};

} // namespace sp
