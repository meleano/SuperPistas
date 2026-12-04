#pragma once

#include <GLES3/gl32.h>

namespace sp {

struct PbrTextureSet {
    GLuint albedo = 0;   // sRGB RGBA (A = emissive mask for boost/gantries)
    GLuint normal = 0;   // Linear tangent-space normal map
    GLuint arm = 0;      // Linear R=AO, G=Roughness, B=Metallic, A=unused

    void destroy();
};

struct TextureLibrary {
    PbrTextureSet asphalt;
    PbrTextureSet boostPad;
    PbrTextureSet iceTrack;
    PbrTextureSet concrete;
    PbrTextureSet curb;
    PbrTextureSet carbon;
    PbrTextureSet stadiumGrass;
    GLuint whiteTex = 0;
    GLuint flatNormalTex = 0;

    void init();
    void destroy();
};

} // namespace sp
