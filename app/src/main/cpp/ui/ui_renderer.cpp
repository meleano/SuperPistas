#include "ui/ui_renderer.hpp"
#include <cctype>
#include <cstring>

namespace sp {

namespace {

// Compact 5x7 uppercase + digit + punctuation bitmap glyphs (5 bits wide, 7 rows)
struct Glyph5x7 {
    char ch;
    uint8_t rows[7];
};

constexpr Glyph5x7 kFontTable[] = {
    {'0', {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}},
    {'1', {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}},
    {'2', {0x0E, 0x11, 0x01, 0x06, 0x08, 0x10, 0x1F}},
    {'3', {0x1E, 0x01, 0x01, 0x0E, 0x01, 0x01, 0x1E}},
    {'4', {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}},
    {'5', {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E}},
    {'6', {0x0E, 0x10, 0x10, 0x1E, 0x11, 0x11, 0x0E}},
    {'7', {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}},
    {'8', {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}},
    {'9', {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x01, 0x0E}},
    {'A', {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}},
    {'B', {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E}},
    {'C', {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}},
    {'D', {0x1C, 0x12, 0x11, 0x11, 0x11, 0x12, 0x1C}},
    {'E', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}},
    {'F', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10}},
    {'G', {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F}},
    {'H', {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}},
    {'I', {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E}},
    {'J', {0x07, 0x02, 0x02, 0x02, 0x12, 0x12, 0x0C}},
    {'K', {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}},
    {'L', {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F}},
    {'M', {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}},
    {'N', {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11}},
    {'O', {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}},
    {'P', {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10}},
    {'Q', {0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D}},
    {'R', {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11}},
    {'S', {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}},
    {'T', {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}},
    {'U', {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}},
    {'V', {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04}},
    {'W', {0x11, 0x11, 0x11, 0x15, 0x15, 0x1B, 0x11}},
    {'X', {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11}},
    {'Y', {0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04}},
    {'Z', {0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F}},
    {':', {0x00, 0x04, 0x04, 0x00, 0x04, 0x04, 0x00}},
    {'.', {0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C}},
    {'-', {0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00}},
    {'+', {0x00, 0x04, 0x04, 0x1F, 0x04, 0x04, 0x00}},
    {'/', {0x01, 0x02, 0x02, 0x04, 0x08, 0x08, 0x10}},
    {'!', {0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x04}},
    {'<', {0x02, 0x04, 0x08, 0x10, 0x08, 0x04, 0x02}},
    {'>', {0x08, 0x04, 0x02, 0x01, 0x02, 0x04, 0x08}},
    {' ', {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
};

const Glyph5x7* findGlyph(char c) {
    char u = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    for (const auto& g : kFontTable) {
        if (g.ch == u) return &g;
    }
    return &kFontTable[sizeof(kFontTable) / sizeof(kFontTable[0]) - 1];
}

} // namespace

void UiRenderer::init(GLuint uiProgram) {
    prog_ = uiProgram;
    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    vboCap_ = 8192;
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vboCap_ * sizeof(UiVertex)), nullptr, GL_DYNAMIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(UiVertex), reinterpret_cast<void*>(0));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(UiVertex), reinterpret_cast<void*>(8));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(UiVertex), reinterpret_cast<void*>(16));
    glBindVertexArray(0);
}

void UiRenderer::destroy() {
    if (vbo_) { glDeleteBuffers(1, &vbo_); vbo_ = 0; }
    if (vao_) { glDeleteVertexArrays(1, &vao_); vao_ = 0; }
    verts_.clear();
}

void UiRenderer::begin(int screenW, int screenH) {
    screenW_ = std::max(1, screenW);
    screenH_ = std::max(1, screenH);
    virtH_ = 720.0f;
    virtW_ = virtH_ * (static_cast<float>(screenW_) / static_cast<float>(screenH_));
    verts_.clear();
}

Vec2 UiRenderer::toNdc(float vx, float vy) const {
    return {
        (vx / virtW_) * 2.0f - 1.0f,
        1.0f - (vy / virtH_) * 2.0f
    };
}

void UiRenderer::pushTri(const Vec2& a, const Vec2& b, const Vec2& c, const Vec4& col) {
    Vec2 na = toNdc(a.x, a.y);
    Vec2 nb = toNdc(b.x, b.y);
    Vec2 nc = toNdc(c.x, c.y);
    verts_.push_back({na.x, na.y, 0, 0, col.x, col.y, col.z, col.w});
    verts_.push_back({nb.x, nb.y, 0, 0, col.x, col.y, col.z, col.w});
    verts_.push_back({nc.x, nc.y, 0, 0, col.x, col.y, col.z, col.w});
}

void UiRenderer::drawRect(float x, float y, float w, float h, const Vec4& col) {
    Vec2 p0{x, y}, p1{x + w, y}, p2{x + w, y + h}, p3{x, y + h};
    pushTri(p0, p2, p1, col);
    pushTri(p0, p3, p2, col);
}

void UiRenderer::drawChamferRect(float x, float y, float w, float h, float c, const Vec4& col) {
    c = std::min(c, std::min(w, h) * 0.4f);
    Vec2 pts[8] = {
        {x + c, y}, {x + w - c, y},
        {x + w, y + c}, {x + w, y + h - c},
        {x + w - c, y + h}, {x + c, y + h},
        {x, y + h - c}, {x, y + c}
    };
    Vec2 center{x + w * 0.5f, y + h * 0.5f};
    for (int i = 0; i < 8; ++i) {
        pushTri(center, pts[(i + 1) % 8], pts[i], col);
    }
}

void UiRenderer::drawRectOutline(float x, float y, float w, float h, float thick, const Vec4& col) {
    drawRect(x, y, w, thick, col);
    drawRect(x, y + h - thick, w, thick, col);
    drawRect(x, y + thick, thick, h - 2.0f * thick, col);
    drawRect(x + w - thick, y + thick, thick, h - 2.0f * thick, col);
}

void UiRenderer::drawTriangle(const Vec2& a, const Vec2& b, const Vec2& c, const Vec4& col) {
    pushTri(a, b, c, col);
}

float UiRenderer::measureText(const char* text, float scale) const {
    if (!text || !text[0]) return 0.0f;
    size_t len = std::strlen(text);
    return static_cast<float>(len) * 6.0f * scale - 1.0f * scale;
}

void UiRenderer::drawText(const char* text, float x, float y, float scale, const Vec4& col, bool centered, bool shadow) {
    if (!text || !text[0]) return;
    float startX = centered ? (x - measureText(text, scale) * 0.5f) : x;

    auto emit = [&](float ox, float oy, const Vec4& c) {
        float cx = startX + ox;
        for (const char* p = text; *p; ++p) {
            const Glyph5x7* g = findGlyph(*p);
            for (int row = 0; row < 7; ++row) {
                uint8_t bits = g->rows[row];
                if (!bits) continue;
                for (int colBit = 0; colBit < 5; ++colBit) {
                    if (bits & (1u << (4 - colBit))) {
                        drawRect(cx + colBit * scale, y + oy + row * scale, scale * 0.96f, scale * 0.96f, c);
                    }
                }
            }
            cx += 6.0f * scale;
        }
    };

    if (shadow) {
        emit(scale * 0.55f, scale * 0.55f, {0.0f, 0.0f, 0.0f, col.w * 0.70f});
    }
    emit(0.0f, 0.0f, col);
}

void UiRenderer::end() {
    if (verts_.empty() || !prog_) return;

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glViewport(0, 0, screenW_, screenH_);
    glUseProgram(prog_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);

    if (verts_.size() > vboCap_) {
        vboCap_ = verts_.size() * 2;
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vboCap_ * sizeof(UiVertex)), nullptr, GL_DYNAMIC_DRAW);
    }
    glBufferSubData(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(verts_.size() * sizeof(UiVertex)), verts_.data());
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(verts_.size()));

    glBindVertexArray(0);
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
}

} // namespace sp
