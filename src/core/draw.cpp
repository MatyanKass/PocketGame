// PocketGames. Copyright (c) 2026 MatyanKass. Apache-2.0.
#include "draw.h"
#include <unordered_map>
#include <zlib.h>

namespace pg {

#include "font_data.inc"

namespace {
constexpr float kPi = 3.14159265358979f;

struct GlyphTable {
    std::unordered_map<uint32_t, int> map;
    GlyphTable() {
        int n = int(sizeof(kGlyphs) / sizeof(kGlyphs[0]));
        for (int i = 0; i < n; ++i) map[uint32_t(kGlyphs[i][0])] = i;
    }
    const int* find(uint32_t cp) const {
        auto it = map.find(cp);
        if (it == map.end()) { it = map.find('?'); if (it == map.end()) return nullptr; }
        return kGlyphs[it->second];
    }
};
const GlyphTable& glyphs() { static GlyphTable t; return t; }

uint32_t nextCp(const std::string& s, size_t& i) {
    unsigned char c = (unsigned char)s[i++];
    if (c < 0x80) return c;
    int extra = (c >= 0xF0) ? 3 : (c >= 0xE0) ? 2 : 1;
    uint32_t cp = c & (0x3F >> extra);
    for (int k = 0; k < extra && i < s.size(); ++k) cp = (cp << 6) | ((unsigned char)s[i++] & 0x3F);
    return cp;
}
const float kWu = 1.5f / kAtlasW, kWv = 1.5f / kAtlasH; // white texel
}

const FontAtlas& FontAtlas::get() {
    static FontAtlas a = [] {
        FontAtlas f; f.w = kAtlasW; f.h = kAtlasH; f.alpha.resize(kAtlasRawSize);
        uLongf n = kAtlasRawSize;
        uncompress(f.alpha.data(), &n, kAtlasZ, kAtlasZSize);
        return f;
    }();
    return a;
}

DrawCmd& DrawList::trisCmd() {
    if (cmds.empty() || cmds.back().kind != DrawCmd::Tris) {
        DrawCmd c; c.kind = DrawCmd::Tris; c.first = uint32_t(verts.size()); c.count = 0;
        cmds.push_back(c);
    }
    return cmds.back();
}

void DrawList::push(Vec2 p, float u, float v, Color c) {
    DrawCmd& cmd = trisCmd(); // must exist before the vertex is added (cmd.first = index of this vertex)
    verts.push_back({p.x, p.y, u, v, c});
    cmd.count++;
}

int DrawList::segsFor(float r) const {
    float pr = r * ts;
    return clampv(int(pr * 0.9f) + 8, 10, 96);
}

void DrawList::triangle(Vec2 a, Vec2 b, Vec2 c, Color col) {
    if ((col >> 24) == 0) return;
    push(T(a.x, a.y), kWu, kWv, col); push(T(b.x, b.y), kWu, kWv, col); push(T(c.x, c.y), kWu, kWv, col);
}

void DrawList::rect(float x, float y, float w, float h, Color c) {
    if (w <= 0 || h <= 0) return;
    triangle({x, y}, {x + w, y}, {x + w, y + h}, c);
    triangle({x, y}, {x + w, y + h}, {x, y + h}, c);
}

void DrawList::rectOutline(float x, float y, float w, float h, float t, Color c) {
    rect(x, y, w, t, c); rect(x, y + h - t, w, t, c);
    rect(x, y + t, t, h - 2 * t, c); rect(x + w - t, y + t, t, h - 2 * t, c);
}

void DrawList::convexPoly(const Vec2* p, int n, Color c) {
    for (int i = 1; i + 1 < n; ++i) triangle(p[0], p[i], p[i + 1], c);
}

void DrawList::roundRect(float x, float y, float w, float h, float r, Color c) {
    r = std::min(r, std::min(w, h) * 0.5f);
    if (r <= 0.5f) { rect(x, y, w, h, c); return; }
    int seg = std::max(3, segsFor(r) / 4);
    std::vector<Vec2> pts;
    // corners in clockwise screen order: TR (-90..0), BR (0..90), BL (90..180), TL (180..270)
    const float cxs[4] = {x + w - r, x + w - r, x + r, x + r};
    const float cys[4] = {y + r, y + h - r, y + h - r, y + r};
    for (int k = 0; k < 4; ++k) {
        float a0 = -kPi / 2 + k * kPi / 2;
        for (int i = 0; i <= seg; ++i) {
            float a = a0 + (kPi / 2) * (float(i) / seg);
            pts.push_back({cxs[k] + std::cos(a) * r, cys[k] + std::sin(a) * r});
        }
    }
    convexPoly(pts.data(), int(pts.size()), c);
}

void DrawList::roundRectOutline(float x, float y, float w, float h, float r, float t, Color c) {
    r = std::min(r, std::min(w, h) * 0.5f);
    rect(x + r, y, w - 2 * r, t, c); rect(x + r, y + h - t, w - 2 * r, t, c);
    rect(x, y + r, t, h - 2 * r, c); rect(x + w - t, y + r, t, h - 2 * r, c);
    arc(x + w - r, y + r, r - t / 2, t, -kPi / 2, 0, c);
    arc(x + r, y + r, r - t / 2, t, kPi, 1.5f * kPi, c);
    arc(x + r, y + h - r, r - t / 2, t, kPi / 2, kPi, c);
    arc(x + w - r, y + h - r, r - t / 2, t, 0, kPi / 2, c);
}

void DrawList::circle(float cx, float cy, float r, Color c) {
    int n = segsFor(r);
    Vec2 prev{cx + r, cy};
    for (int i = 1; i <= n; ++i) {
        float a = 2 * kPi * float(i) / n;
        Vec2 p{cx + std::cos(a) * r, cy + std::sin(a) * r};
        triangle({cx, cy}, prev, p, c);
        prev = p;
    }
}

void DrawList::arc(float cx, float cy, float r, float t, float a0, float a1, Color c) {
    int n = std::max(3, int(segsFor(r) * std::fabs(a1 - a0) / (2 * kPi)) + 1);
    float ri = r - t / 2, ro = r + t / 2;
    for (int i = 0; i < n; ++i) {
        float b0 = a0 + (a1 - a0) * float(i) / n, b1 = a0 + (a1 - a0) * float(i + 1) / n;
        Vec2 p0{cx + std::cos(b0) * ri, cy + std::sin(b0) * ri}, p1{cx + std::cos(b0) * ro, cy + std::sin(b0) * ro};
        Vec2 p2{cx + std::cos(b1) * ro, cy + std::sin(b1) * ro}, p3{cx + std::cos(b1) * ri, cy + std::sin(b1) * ri};
        triangle(p0, p1, p2, c); triangle(p0, p2, p3, c);
    }
}

void DrawList::ring(float cx, float cy, float r, float t, Color c) { arc(cx, cy, r, t, 0, 2 * kPi, c); }

void DrawList::line(float x0, float y0, float x1, float y1, float t, Color c) {
    float dx = x1 - x0, dy = y1 - y0, l = std::sqrt(dx * dx + dy * dy);
    if (l < 1e-4f) return;
    float nx = -dy / l * t / 2, ny = dx / l * t / 2;
    Vec2 p[4] = {{x0 + nx, y0 + ny}, {x1 + nx, y1 + ny}, {x1 - nx, y1 - ny}, {x0 - nx, y0 - ny}};
    convexPoly(p, 4, c);
}

void DrawList::regularPoly(float cx, float cy, float r, int sides, float rot, Color c) {
    std::vector<Vec2> p;
    for (int i = 0; i < sides; ++i) {
        float a = rot + 2 * kPi * float(i) / sides;
        p.push_back({cx + std::cos(a) * r, cy + std::sin(a) * r});
    }
    convexPoly(p.data(), sides, c);
}

void DrawList::blit(const Image& img, float x, float y, float w, float h) {
    DrawCmd c; c.kind = DrawCmd::Blit; c.img = &img;
    Vec2 a = T(x, y); c.dst = {a.x, a.y, w * ts, h * ts};
    cmds.push_back(c);
}

float DrawList::lineHeight(float size) { return float(kFontAscent + kFontDescent) * size / kFontPx; }

float DrawList::measure(const std::string& s, float size) {
    float sc = size / kFontPx, w = 0;
    for (size_t i = 0; i < s.size();) {
        const int* g = glyphs().find(nextCp(s, i));
        if (g) w += g[7] / 64.f * sc;
    }
    return w;
}

float DrawList::text(const std::string& s, float x, float y, float size, Color c, Align a) {
    float w = measure(s, size);
    if (a == Align::Center) x -= w / 2; else if (a == Align::Right) x -= w;
    float sc = size / kFontPx;
    float pen = x;
    for (size_t i = 0; i < s.size();) {
        const int* g = glyphs().find(nextCp(s, i));
        if (!g) continue;
        if (g[3] > 0 && g[4] > 0) {
            float gx = pen + g[5] * sc, gy = y + g[6] * sc, gw = g[3] * sc, gh = g[4] * sc;
            float u0 = float(g[1]) / kAtlasW, v0 = float(g[2]) / kAtlasH;
            float u1 = float(g[1] + g[3]) / kAtlasW, v1 = float(g[2] + g[4]) / kAtlasH;
            push(T(gx, gy), u0, v0, c); push(T(gx + gw, gy), u1, v0, c); push(T(gx + gw, gy + gh), u1, v1, c);
            push(T(gx, gy), u0, v0, c); push(T(gx + gw, gy + gh), u1, v1, c); push(T(gx, gy + gh), u0, v1, c);
        }
        pen += g[7] / 64.f * sc;
    }
    return w;
}

} // namespace pg
