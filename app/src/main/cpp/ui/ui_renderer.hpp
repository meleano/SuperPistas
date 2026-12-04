#pragma once

#include "core/math.hpp"
#include <GLES3/gl32.h>
#include <vector>
#include <string>

namespace sp {

struct UiVertex {
    float x, y;
    float u, v;
    float r, g, b, a;
};

class UiRenderer {
public:
    void init(GLuint uiProgram);
    void destroy();

    // Virtual height is fixed to 720px; virtual width = 720 * aspect
    void begin(int screenW, int screenH);
    void end();

    float width() const { return virtW_; }
    float height() const { return virtH_; }

    void drawRect(float x, float y, float w, float h, const Vec4& col);
    void drawChamferRect(float x, float y, float w, float h, float chamfer, const Vec4& col);
    void drawRectOutline(float x, float y, float w, float h, float thick, const Vec4& col);
    void drawTriangle(const Vec2& a, const Vec2& b, const Vec2& c, const Vec4& col);

    // Crisp 5x7 pixel-vector HUD font with subtle shadow
    void drawText(const char* text, float x, float y, float scale, const Vec4& col, bool centered = false, bool shadow = true);
    float measureText(const char* text, float scale) const;

private:
    Vec2 toNdc(float vx, float vy) const;
    void pushTri(const Vec2& a, const Vec2& b, const Vec2& c, const Vec4& col);

    GLuint prog_ = 0;
    GLuint vao_ = 0;
    GLuint vbo_ = 0;
    size_t vboCap_ = 0;

    int screenW_ = 1280;
    int screenH_ = 720;
    float virtW_ = 1280.0f;
    float virtH_ = 720.0f;

    std::vector<UiVertex> verts_;
};

} // namespace sp
