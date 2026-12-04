#pragma once

#include <GLES3/gl32.h>
#include <string>

namespace sp {

GLuint compileShader(GLenum type, const char* src, const char* debugName);
GLuint linkProgram(const char* vsSrc, const char* fsSrc, const char* debugName);
void checkGlError(const char* where);

struct Framebuffer {
    GLuint fbo = 0;
    GLuint colorTex = 0;
    GLuint depthTex = 0;
    GLuint depthRbo = 0;
    int width = 0;
    int height = 0;

    void destroy();
};

bool createHdrFramebuffer(Framebuffer& fb, int width, int height);
bool createBloomFramebuffer(Framebuffer& fb, int width, int height);
bool createShadowFramebuffer(Framebuffer& fb, int size);

GLuint createTexture2D(int width, int height, const uint8_t* rgbaData, bool srgb, bool repeat = true);

} // namespace sp
