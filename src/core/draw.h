// PocketGames. Copyright (c) 2026 MatyanKass. Apache-2.0.
// DrawList: every shape is tessellated into colored, textured triangles.
// The same list is consumed by the GLES backend (phone) and the CPU rasterizer (PC tests/screenshots),
// so what you see in a PC screenshot is what the phone draws.
#pragma once
#include "base.h"
#include <vector>
#include <string>

namespace pg {

struct Vertex { float x, y, u, v; Color c; };

// A CPU-side RGBA image (used for the sandbox grid, screenshots, etc.)
inline uint64_t nextImageUid() { static uint64_t n = 0; return ++n; }
struct Image {
    uint64_t uid = nextImageUid(); // backends key GPU textures by this (never by address)
    int w = 0, h = 0;
    std::vector<uint32_t> px; // packed like Color
    uint32_t version = 0;     // bump when pixels change -> backend re-uploads
    void resize(int W, int H) { w = W; h = H; px.assign(size_t(W) * H, 0); ++version; }
    Image() = default;
    Image(const Image& o) : w(o.w), h(o.h), px(o.px), version(o.version) {}            // a copy is a new texture
    Image& operator=(const Image& o) { if (this != &o) { w = o.w; h = o.h; px = o.px; ++version; uid = nextImageUid(); } return *this; }
};

struct DrawCmd {
    enum Kind { Tris, Blit } kind = Tris;
    uint32_t first = 0, count = 0; // vertex range for Tris
    const Image* img = nullptr;    // for Blit (nearest-neighbour scaled)
    Rect dst;
};

enum class Align { Left, Center, Right };

class DrawList {
public:
    std::vector<Vertex> verts;
    std::vector<DrawCmd> cmds;
    float width = 0, height = 0; // logical screen size in pixels

    void begin(float w, float h) { verts.clear(); cmds.clear(); width = w; height = h; tx = 0; ty = 0; ts = 1; }

    // simple transform: p' = p*s + t
    void setTransform(float ox, float oy, float s) { tx = ox; ty = oy; ts = s; }
    void resetTransform() { tx = 0; ty = 0; ts = 1; }
    float scale() const { return ts; }

    void clear(Color c) { rect(-tx / ts, -ty / ts, width / ts, height / ts, c); }
    void rect(float x, float y, float w, float h, Color c);
    void rectOutline(float x, float y, float w, float h, float t, Color c);
    void roundRect(float x, float y, float w, float h, float r, Color c);
    void roundRectOutline(float x, float y, float w, float h, float r, float t, Color c);
    void circle(float cx, float cy, float r, Color c);
    void ring(float cx, float cy, float r, float t, Color c);
    void arc(float cx, float cy, float r, float t, float a0, float a1, Color c);
    void line(float x0, float y0, float x1, float y1, float t, Color c);
    void triangle(Vec2 a, Vec2 b, Vec2 c, Color col);
    void convexPoly(const Vec2* p, int n, Color c);
    void regularPoly(float cx, float cy, float r, int sides, float rot, Color c);
    void blit(const Image& img, float x, float y, float w, float h);

    // UTF-8 text. size = cap-to-baseline-ish pixel size. y = top of the line box.
    float text(const std::string& s, float x, float y, float size, Color c, Align a = Align::Left);
    static float measure(const std::string& s, float size);
    static float lineHeight(float size);

private:
    float tx = 0, ty = 0, ts = 1;
    Vec2 T(float x, float y) const { return {x * ts + tx, y * ts + ty}; }
    void push(Vec2 p, float u, float v, Color c);
    DrawCmd& trisCmd();
    int segsFor(float r) const;
};

// Font atlas access (shared by backends)
struct FontAtlas {
    int w = 0, h = 0;
    std::vector<uint8_t> alpha;
    static const FontAtlas& get();
};

} // namespace pg
