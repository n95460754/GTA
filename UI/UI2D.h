// Immediate-mode 2D drawing into a triangle list (rendered by any Renderer backend).
#pragma once
#include "../Engine/Render/Renderer.h"
#include "../Engine/Render/Font5x7.h"
#include <string>
#include <vector>

namespace tw {

struct UI2D {
    std::vector<Vert2D> tris;
    float su = 0, sv = 0;
    UI2D() { solidUV(su, sv); }
    void clear() { tris.clear(); }

    void quad(float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3, const Vec4& c,
              float u0 = -1, float v0 = 0, float u1 = 0, float v1 = 0) {
        float ua = su, va = sv, ub = su, vb = sv;
        bool tex = u0 >= 0;
        if (tex) { ua = u0; va = v0; ub = u1; vb = v1; }
        Vert2D a{x0, y0, ua, va, c.x, c.y, c.z, c.w}, b{x1, y1, tex ? ub : su, tex ? va : sv, c.x, c.y, c.z, c.w};
        Vert2D cc{x2, y2, ub, vb, c.x, c.y, c.z, c.w}, d{x3, y3, tex ? ua : su, tex ? vb : sv, c.x, c.y, c.z, c.w};
        tris.push_back(a); tris.push_back(b); tris.push_back(cc);
        tris.push_back(a); tris.push_back(cc); tris.push_back(d);
    }
    void rect(float x, float y, float w, float h, const Vec4& c) { quad(x, y, x + w, y, x + w, y + h, x, y + h, c); }
    void frame(float x, float y, float w, float h, float t, const Vec4& c) {
        rect(x, y, w, t, c); rect(x, y + h - t, w, t, c); rect(x, y, t, h, c); rect(x + w - t, y, t, h, c);
    }
    void line(float x0, float y0, float x1, float y1, float thick, const Vec4& c) {
        float dx = x1 - x0, dy = y1 - y0, l = std::sqrt(dx * dx + dy * dy);
        if (l < 1e-3f) return;
        float nx = -dy / l * thick * 0.5f, ny = dx / l * thick * 0.5f;
        quad(x0 + nx, y0 + ny, x1 + nx, y1 + ny, x1 - nx, y1 - ny, x0 - nx, y0 - ny, c);
    }
    void tri(float x0, float y0, float x1, float y1, float x2, float y2, const Vec4& c) {
        tris.push_back({x0, y0, su, sv, c.x, c.y, c.z, c.w});
        tris.push_back({x1, y1, su, sv, c.x, c.y, c.z, c.w});
        tris.push_back({x2, y2, su, sv, c.x, c.y, c.z, c.w});
    }
    void disc(float cx, float cy, float r, const Vec4& c, int seg = 16) {
        for (int i = 0; i < seg; i++) {
            float a0 = i * TAU / seg, a1 = (i + 1) * TAU / seg;
            tri(cx, cy, cx + std::cos(a0) * r, cy + std::sin(a0) * r, cx + std::cos(a1) * r, cy + std::sin(a1) * r, c);
        }
    }
    void ring(float cx, float cy, float r, float t, const Vec4& c, int seg = 32) {
        for (int i = 0; i < seg; i++) {
            float a0 = i * TAU / seg, a1 = (i + 1) * TAU / seg;
            line(cx + std::cos(a0) * r, cy + std::sin(a0) * r, cx + std::cos(a1) * r, cy + std::sin(a1) * r, t, c);
        }
    }
    static float textWidth(const std::string& s, float scale) { return s.empty() ? 0 : (s.size() * 6.f - 1.f) * scale; }
    // align: 0 left, 1 center, 2 right
    void text(float x, float y, const std::string& s, float scale, const Vec4& c, int align = 0, bool shadow = true) {
        float w = textWidth(s, scale);
        if (align == 1) x -= w * 0.5f; else if (align == 2) x -= w;
        if (shadow) drawText(x + scale, y + scale, s, scale, Vec4(0, 0, 0, c.w * 0.75f));
        drawText(x, y, s, scale, c);
    }

private:
    void drawText(float x, float y, const std::string& s, float scale, const Vec4& c) {
        for (char ch : s) {
            if (ch != ' ') {
                float u0, v0, u1, v1;
                glyphUV(ch, u0, v0, u1, v1);
                float w = 5 * scale, h = 7 * scale;
                quad(x, y, x + w, y, x + w, y + h, x, y + h, c, u0, v0, u1, v1);
            }
            x += 6 * scale;
        }
    }
};

}  // namespace tw
