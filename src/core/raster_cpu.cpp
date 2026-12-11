// PocketGames. Copyright (c) 2026 MatyanKass. Apache-2.0.
#include "raster_cpu.h"
#include <cstdio>
#include <vector>
#include <zlib.h>

namespace pg {
namespace {

struct Fb {
    int w, h;
    std::vector<float> r, g, b;
    Fb(int W, int H, uint32_t clear) : w(W), h(H), r(size_t(W) * H), g(size_t(W) * H), b(size_t(W) * H) {
        std::fill(r.begin(), r.end(), float(clear & 0xFF) / 255.f);
        std::fill(g.begin(), g.end(), float((clear >> 8) & 0xFF) / 255.f);
        std::fill(b.begin(), b.end(), float((clear >> 16) & 0xFF) / 255.f);
    }
    void blend(int i, float cr, float cg, float cb, float a) {
        r[i] += (cr - r[i]) * a; g[i] += (cg - g[i]) * a; b[i] += (cb - b[i]) * a;
    }
};

float sampleAtlas(const FontAtlas& A, float u, float v) {
    float x = u * A.w - 0.5f, y = v * A.h - 0.5f;
    int x0 = int(std::floor(x)), y0 = int(std::floor(y));
    float fx = x - x0, fy = y - y0;
    auto at = [&](int xx, int yy) -> float {
        xx = clampv(xx, 0, A.w - 1); yy = clampv(yy, 0, A.h - 1);
        return A.alpha[size_t(yy) * A.w + xx] / 255.f;
    };
    float a = at(x0, y0) + (at(x0 + 1, y0) - at(x0, y0)) * fx;
    float b = at(x0, y0 + 1) + (at(x0 + 1, y0 + 1) - at(x0, y0 + 1)) * fx;
    return a + (b - a) * fy;
}

void drawTri(Fb& fb, const FontAtlas& A, const Vertex& v0, const Vertex& v1, const Vertex& v2, float s) {
    float x0 = v0.x * s, y0 = v0.y * s, x1 = v1.x * s, y1 = v1.y * s, x2 = v2.x * s, y2 = v2.y * s;
    float area = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0);
    if (std::fabs(area) < 1e-6f) return;
    int minx = std::max(0, int(std::floor(std::min({x0, x1, x2}))));
    int maxx = std::min(fb.w - 1, int(std::ceil(std::max({x0, x1, x2}))));
    int miny = std::max(0, int(std::floor(std::min({y0, y1, y2}))));
    int maxy = std::min(fb.h - 1, int(std::ceil(std::max({y0, y1, y2}))));
    Color c = v0.c;
    float cr = (c & 0xFF) / 255.f, cg = ((c >> 8) & 0xFF) / 255.f, cb = ((c >> 16) & 0xFF) / 255.f, ca = (c >> 24) / 255.f;
    // is this a solid triangle (white texel)? then skip texture sampling
    bool solid = (v0.u == v1.u && v1.u == v2.u && v0.v == v1.v && v1.v == v2.v);
    float inv = 1.f / area;
    for (int py = miny; py <= maxy; ++py) {
        float fy = py + 0.5f;
        for (int px = minx; px <= maxx; ++px) {
            float fx = px + 0.5f;
            float w0 = ((x1 - fx) * (y2 - fy) - (x2 - fx) * (y1 - fy)) * inv;
            float w1 = ((x2 - fx) * (y0 - fy) - (x0 - fx) * (y2 - fy)) * inv;
            float w2 = 1.f - w0 - w1;
            if (w0 < 0 || w1 < 0 || w2 < 0) continue;
            float a = ca;
            if (!solid) a *= sampleAtlas(A, w0 * v0.u + w1 * v1.u + w2 * v2.u, w0 * v0.v + w1 * v1.v + w2 * v2.v);
            if (a <= 0.001f) continue;
            fb.blend(py * fb.w + px, cr, cg, cb, a);
        }
    }
}

void drawBlit(Fb& fb, const Image& img, Rect d, float s) {
    int x0 = int(d.x * s), y0 = int(d.y * s), x1 = int((d.x + d.w) * s), y1 = int((d.y + d.h) * s);
    for (int y = std::max(0, y0); y < std::min(fb.h, y1); ++y) {
        int sy = clampv(int(float(y - y0) / (y1 - y0) * img.h), 0, img.h - 1);
        for (int x = std::max(0, x0); x < std::min(fb.w, x1); ++x) {
            int sx = clampv(int(float(x - x0) / (x1 - x0) * img.w), 0, img.w - 1);
            uint32_t c = img.px[size_t(sy) * img.w + sx];
            float a = (c >> 24) / 255.f;
            if (a <= 0) continue;
            fb.blend(y * fb.w + x, (c & 0xFF) / 255.f, ((c >> 8) & 0xFF) / 255.f, ((c >> 16) & 0xFF) / 255.f, a);
        }
    }
}

void put32(std::vector<uint8_t>& v, uint32_t x) { for (int i = 3; i >= 0; --i) v.push_back(uint8_t(x >> (i * 8))); }
void chunk(FILE* f, const char* type, const std::vector<uint8_t>& data) {
    std::vector<uint8_t> buf; put32(buf, uint32_t(data.size()));
    std::vector<uint8_t> td(type, type + 4); td.insert(td.end(), data.begin(), data.end());
    buf.insert(buf.end(), td.begin(), td.end());
    put32(buf, uint32_t(crc32(0, td.data(), uInt(td.size()))));
    fwrite(buf.data(), 1, buf.size(), f);
}
} // namespace

void rasterize(const DrawList& dl, Image& out, int ss) {
    int W = int(dl.width), H = int(dl.height);
    Fb fb(W * ss, H * ss, pal::bg);
    const FontAtlas& A = FontAtlas::get();
    for (const DrawCmd& c : dl.cmds) {
        if (c.kind == DrawCmd::Blit) { if (c.img) drawBlit(fb, *c.img, c.dst, float(ss)); continue; }
        for (uint32_t i = c.first; i + 2 < c.first + c.count; i += 3)
            drawTri(fb, A, dl.verts[i], dl.verts[i + 1], dl.verts[i + 2], float(ss));
    }
    out.resize(W, H);
    float n = float(ss * ss);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            float r = 0, g = 0, b = 0;
            for (int j = 0; j < ss; ++j)
                for (int i = 0; i < ss; ++i) {
                    size_t k = size_t(y * ss + j) * fb.w + (x * ss + i);
                    r += fb.r[k]; g += fb.g[k]; b += fb.b[k];
                }
            auto q = [&](float v) { return uint32_t(clampv(v / n, 0.f, 1.f) * 255.f + 0.5f); };
            out.px[size_t(y) * W + x] = q(r) | (q(g) << 8) | (q(b) << 16) | 0xFF000000u;
        }
}

bool writePng(const std::string& path, const Image& img) {
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) return false;
    const uint8_t sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    fwrite(sig, 1, 8, f);
    std::vector<uint8_t> ihdr; put32(ihdr, uint32_t(img.w)); put32(ihdr, uint32_t(img.h));
    ihdr.insert(ihdr.end(), {8, 6, 0, 0, 0});
    chunk(f, "IHDR", ihdr);
    std::vector<uint8_t> raw;
    raw.reserve(size_t(img.h) * (img.w * 4 + 1));
    for (int y = 0; y < img.h; ++y) {
        raw.push_back(0);
        for (int x = 0; x < img.w; ++x) {
            uint32_t c = img.px[size_t(y) * img.w + x];
            raw.push_back(uint8_t(c)); raw.push_back(uint8_t(c >> 8)); raw.push_back(uint8_t(c >> 16)); raw.push_back(uint8_t(c >> 24));
        }
    }
    uLongf zn = compressBound(uLong(raw.size()));
    std::vector<uint8_t> z(zn);
    compress2(z.data(), &zn, raw.data(), uLong(raw.size()), 6);
    z.resize(zn);
    chunk(f, "IDAT", z);
    chunk(f, "IEND", {});
    fclose(f);
    return true;
}

} // namespace pg
