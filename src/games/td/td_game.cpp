// PocketGames — Tower Defense game. Copyright (c) 2026 MatyanKass. Apache-2.0.
#include "td_game.h"
#include <cstdio>

namespace pg::td {

namespace {
constexpr float kPi = 3.14159265f;

enum Action { ABuild, AUpgrade, ASell, APriority, AWave, ASpeed, APause, ABack, AMap, AStyle, AContinue,
              AResMenu, AResRetry, AResNext, ADeselect };

struct Theme {
    Color bg, cell, cellLine, road, roadEdge, rock, water, tree, panel, panelLine, ink, inkSoft, hud, start, base, shadow;
    bool dark;
};
const Theme& theme(Style s) {
    static const Theme light{rgb(0xEDEAE3), rgb(0xF8F6F1), rgb(0xE4E0D6), rgb(0xD9CDB4), rgb(0xCBBE9F), rgb(0xBDB8AE),
                             rgb(0x9FCBE6), rgb(0x86B97E), rgb(0xFFFFFF), rgb(0xE2DED5), rgb(0x1F2329), rgb(0x6B7280),
                             rgb(0xFFFFFF), rgb(0x3FA66B), rgb(0xD9534F), rgb(0x000000, 40), false};
    static const Theme dark{rgb(0x16191E), rgb(0x20252C), rgb(0x2A3038), rgb(0x313844), rgb(0x3D4552), rgb(0x3A3F47),
                            rgb(0x1E3A52), rgb(0x2F5E44), rgb(0x1C2026), rgb(0x2C323B), rgb(0xE8EAED), rgb(0x8B93A0),
                            rgb(0x1C2026), rgb(0x4CD38A), rgb(0xFF6B6B), rgb(0x000000, 90), true};
    static const Theme iso{rgb(0xBFE3F0), rgb(0x8CC77A), rgb(0x7DB86B), rgb(0xE6CF97), rgb(0xD2B97E), rgb(0x9DA3AB),
                           rgb(0x5BB2E0), rgb(0x4E9A4B), rgb(0xFFFFFF), rgb(0xE2DED5), rgb(0x1F2329), rgb(0x6B7280),
                           rgb(0xFFFFFF), rgb(0x3FA66B), rgb(0xD9534F), rgb(0x000000, 55), false};
    return s == Style::FlatDark ? dark : (s == Style::Iso ? iso : light);
}

Color darken(Color c, float t) { return mix(c, rgb(0x000000, uint8_t(c >> 24)), t); }
Color lighten(Color c, float t) { return mix(c, rgb(0xFFFFFF, uint8_t(c >> 24)), t); }

std::vector<Vec2> polyPts(float cx, float cy, float r, int sides, float rot, float sy = 1.f) {
    std::vector<Vec2> p;
    int n = sides > 0 ? sides : 20;
    for (int i = 0; i < n; ++i) {
        float a = rot + 2 * kPi * float(i) / n;
        p.push_back({cx + std::cos(a) * r, cy + std::sin(a) * r * sy});
    }
    return p;
}

std::string fmtInt(int v) { char b[32]; std::snprintf(b, sizeof b, "%d", v); return b; }
}

const char* styleName(Style s) {
    switch (s) {
        case Style::FlatLight: return "Плоский светлый";
        case Style::FlatDark: return "Плоский тёмный";
        case Style::Iso: return "Псевдо-3D";
        default: return "";
    }
}

// ------------------------------------------------------------ lifecycle

void TdGame::start(const std::vector<uint8_t>* save) {
    screen = Screen::Menu;
    if (!save) return;
    Reader r(save->data(), save->size());
    if (r.u8() != 1) return;
    style_ = Style(clampv(int(r.u8()), 0, int(Style::kCount) - 1));
    unlocked_ = clampv(int(r.u8()), 1, int(maps().size()));
    for (int i = 0; i < 16; ++i) stars_[i] = clampv(int(r.u8()), 0, 3);
    runActive_ = r.u8() != 0;
    if (runActive_) {
        auto blob = r.bytes();
        Reader rr(blob.data(), blob.size());
        Sim tmp;
        if (r.ok() && tmp.deserialize(rr)) { sim_ = std::move(tmp); screen = Screen::Play; paused_ = true; }
        else runActive_ = false;
    }
}

void TdGame::serialize(Writer& w) {
    w.u8(1);
    w.u8(uint8_t(style_)); w.u8(uint8_t(unlocked_));
    for (int i = 0; i < 16; ++i) w.u8(uint8_t(stars_[i]));
    bool active = runActive_ && !sim_.won && !sim_.lost;
    w.u8(active);
    if (active) { Writer s; sim_.serialize(s); w.bytes(s.buf.data(), s.buf.size()); }
}

void TdGame::startMap(int m) {
    sim_.load(m);
    runActive_ = true; resultShown_ = false; paused_ = false; speed_ = 1;
    selCell_ = false; selTower_ = -1;
    screen = Screen::Play;
}

void TdGame::finishRun() {
    if (resultShown_) return;
    resultShown_ = true;
    if (sim_.won) {
        int st = sim_.lives >= 20 ? 3 : (sim_.lives >= 10 ? 2 : 1);
        stars_[sim_.map] = std::max(stars_[sim_.map], st);
        unlocked_ = std::max(unlocked_, std::min(int(maps().size()), sim_.map + 2));
    }
    runActive_ = false;
}

void TdGame::update(float dt) {
    time_ += dt;
    if (screen != Screen::Play || paused_) return;
    acc_ += dt * speed_;
    int steps = 0;
    while (acc_ >= kTick && steps < 12) { sim_.tick(); acc_ -= kTick; ++steps; }
    if (steps == 12) acc_ = 0;
    if (selTower_ >= int(sim_.towers.size())) selTower_ = -1;
    if (sim_.won || sim_.lost) finishRun();
}

// ------------------------------------------------------------ layout & projection

TdGame::Layout TdGame::layout(const DrawList& d) const {
    Layout L;
    L.W = d.width; L.H = d.height;
    L.hud = 52 * ui;
    L.panelW = clampv(L.W * 0.27f, 180 * ui, 270 * ui);
    L.panelX = L.W - L.panelW;
    bool iso = style_ == Style::Iso;
    L.k = iso ? 0.78f : 1.f;
    float areaW = L.panelX - 16 * ui, areaH = L.H - L.hud - 16 * ui;
    float extraTop = iso ? 0.7f : 0.f, extraBottom = iso ? 0.35f : 0.f;
    L.cs = std::min(areaW / kMapW, areaH / (kMapH * L.k + extraTop + extraBottom));
    L.ox = 8 * ui + (areaW - L.cs * kMapW) / 2;
    float used = L.cs * (kMapH * L.k + extraTop + extraBottom);
    L.oy = L.hud + 8 * ui + (areaH - used) / 2 + extraTop * L.cs;
    return L;
}

Vec2 TdGame::proj(const Layout& L, float gx, float gy, float h) const {
    return {L.ox + gx * L.cs, L.oy + gy * L.cs * L.k - h * L.cs};
}

bool TdGame::cellAt(const Layout& L, float x, float y, int& cx, int& cy) const {
    float hgt = style_ == Style::Iso ? 0.12f : 0.f;
    float gx = (x - L.ox) / L.cs, gy = (y - L.oy + hgt * L.cs) / (L.cs * L.k);
    if (gx < 0 || gy < 0 || gx >= kMapW || gy >= kMapH) return false;
    cx = int(gx); cy = int(gy);
    return true;
}

// ------------------------------------------------------------ rendering

void TdGame::render(DrawList& d) {
    hits_.clear();
    lastW_ = d.width; lastH_ = d.height;
    if (screen == Screen::Menu) renderMenu(d); else renderPlay(d);
}

void TdGame::renderMenu(DrawList& d) {
    float u = ui;
    d.clear(pal::bg);
    drawTopBar(d, u, "Башни", "TD");
    hits_.push_back({backButtonRect(u), ABack, 0});
    float pad = 16 * u, y = 72 * u;
    // style switch + continue
    Rect sr{pad, y, 260 * u, 44 * u};
    drawButton(d, sr, std::string("Стиль: ") + styleName(style_), u, pal::panel, pal::ink);
    hits_.push_back({sr, AStyle, 0});
    if (runActive_) {
        Rect cr{sr.x + sr.w + 12 * u, y, 200 * u, 44 * u};
        drawButton(d, cr, "Продолжить", u, pal::blue, rgb(0xFFFFFF));
        hits_.push_back({cr, AContinue, 0});
    }
    y += 64 * u;
    int n = int(maps().size());
    int cols = d.width > d.height ? 3 : 2;
    float cw = (d.width - pad * (cols + 1)) / cols, ch = 96 * u;
    for (int i = 0; i < n; ++i) {
        int c = i % cols, row = i / cols;
        Rect r{pad + c * (cw + pad), y + row * (ch + pad), cw, ch};
        bool open = i < unlocked_;
        d.roundRect(r.x, r.y + 2 * u, r.w, r.h, 14 * u, pal::line);
        d.roundRect(r.x, r.y, r.w, r.h, 14 * u, open ? pal::panel : mix(pal::panel, pal::bg, 0.6f));
        // tiny preview of the road (paths cached: loading a map every frame is wasteful)
        static std::vector<Sim> previews;
        if (previews.size() != maps().size()) { previews.resize(maps().size()); for (size_t k = 0; k < maps().size(); ++k) previews[k].load(int(k)); }
        const Sim& s = previews[i];
        float pw = 16 * 4.5f * u, ph = 9 * 4.5f * u, px = r.x + r.w - pw - 14 * u, py = r.y + (r.h - ph) / 2;
        d.roundRect(px - 4 * u, py - 4 * u, pw + 8 * u, ph + 8 * u, 6 * u, pal::bg);
        for (size_t k = 1; k < s.path.size(); ++k)
            d.line(px + s.path[k - 1].x * 4.5f * u, py + s.path[k - 1].y * 4.5f * u, px + s.path[k].x * 4.5f * u,
                   py + s.path[k].y * 4.5f * u, 2.5f * u, open ? pal::orange : pal::line);
        d.text(fmtInt(i + 1) + ". " + maps()[i].name, r.x + 14 * u, r.y + 14 * u, 16 * u, open ? pal::ink : pal::inkSoft);
        d.text(open ? fmtInt(maps()[i].waves) + " волн" : "закрыто", r.x + 14 * u, r.y + 40 * u, 12 * u, pal::inkSoft);
        for (int k = 0; k < 3; ++k)
            d.regularPoly(r.x + 22 * u + k * 20 * u, r.y + 72 * u, 7 * u, 5, -kPi / 2, k < stars_[i] ? pal::yellow : pal::line);
        if (open) hits_.push_back({r, AMap, i});
    }
}

void TdGame::renderPlay(DrawList& d) {
    const Theme& T = theme(style_);
    Layout L = layout(d);
    d.clear(T.bg);
    renderBoard(d, L);
    renderHud(d, L);
    renderPanel(d, L);
    if (sim_.won || sim_.lost) {
        float u = ui;
        d.rect(0, 0, d.width, d.height, rgb(0x000000, 110));
        float w = 320 * u, h = 190 * u, x = (d.width - w) / 2, y = (d.height - h) / 2;
        d.roundRect(x, y, w, h, 18 * u, pal::panel);
        d.text(sim_.won ? "Победа" : "Поражение", x + w / 2, y + 22 * u, 24 * u, pal::ink, Align::Center);
        if (sim_.won) {
            int st = stars_[sim_.map];
            for (int k = 0; k < 3; ++k) d.regularPoly(x + w / 2 - 30 * u + k * 30 * u, y + 76 * u, 11 * u, 5, -kPi / 2, k < st ? pal::yellow : pal::line);
        } else {
            d.text("Волна " + fmtInt(sim_.wave) + " из " + fmtInt(sim_.totalWaves), x + w / 2, y + 64 * u, 14 * u, pal::inkSoft, Align::Center);
        }
        float bw = (w - 48 * u) / 2;
        Rect a{x + 16 * u, y + h - 60 * u, bw, 44 * u}, b{x + 32 * u + bw, y + h - 60 * u, bw, 44 * u};
        drawButton(d, a, "В меню", u, pal::bg, pal::ink);
        hits_.push_back({a, AResMenu, 0});
        bool next = sim_.won && sim_.map + 1 < int(maps().size());
        drawButton(d, b, next ? "Дальше" : "Заново", u, pal::blue, rgb(0xFFFFFF));
        hits_.push_back({b, next ? AResNext : AResRetry, 0});
    }
}

void TdGame::renderBoard(DrawList& d, const Layout& L) {
    const Theme& T = theme(style_);
    const bool iso = style_ == Style::Iso;
    const float cs = L.cs;
    auto heightOf = [&](int gx, int gy) -> float {
        if (gy >= kMapH) return -0.45f;
        char c = sim_.grid[gy][gx];
        if (c == '#' || c == 'S' || c == 'E') return 0.f;
        if (c == '~') return -0.08f;
        return 0.12f;
    };
    // ---- ground
    if (!iso) {
        d.roundRect(L.ox - 6 * ui, L.oy - 6 * ui, cs * kMapW + 12 * ui, cs * kMapH + 12 * ui, 10 * ui, T.cellLine);
    }
    for (int gy = 0; gy < kMapH; ++gy) {
        for (int gx = 0; gx < kMapW; ++gx) {
            char c = sim_.grid[gy][gx];
            bool road = c == '#' || c == 'S' || c == 'E';
            Color top = road ? T.road : (c == '~' ? T.water : T.cell);
            if (!iso) {
                Vec2 p = proj(L, float(gx), float(gy));
                float g = std::max(1.f, cs * 0.04f);
                if (road) d.rect(p.x, p.y, cs, cs, T.road);
                else {
                    d.rect(p.x, p.y, cs, cs, T.cellLine);
                    d.rect(p.x + g / 2, p.y + g / 2, cs - g, cs - g, top);
                }
                if (c == 'x') { // forbidden: hatched rock tile
                    d.roundRect(p.x + cs * 0.12f, p.y + cs * 0.12f, cs * 0.76f, cs * 0.76f, cs * 0.12f, T.rock);
                    for (int k = 0; k < 3; ++k) {
                        float o = cs * (0.25f + 0.25f * k);
                        d.line(p.x + o - cs * 0.12f, p.y + cs * 0.78f, p.x + o + cs * 0.12f, p.y + cs * 0.22f, std::max(1.f, cs * 0.05f), darken(T.rock, 0.15f));
                    }
                } else if (c == 't') { // fir tree: two stacked triangles (enemies are never this shape+color)
                    Color tc = T.dark ? T.tree : mix(T.tree, T.cell, 0.25f);
                    d.rect(p.x + cs * 0.46f, p.y + cs * 0.66f, cs * 0.08f, cs * 0.16f, T.dark ? rgb(0x3A3F47) : rgb(0xA08466));
                    d.triangle({p.x + cs * 0.5f, p.y + cs * 0.14f}, {p.x + cs * 0.78f, p.y + cs * 0.5f}, {p.x + cs * 0.22f, p.y + cs * 0.5f}, tc);
                    d.triangle({p.x + cs * 0.5f, p.y + cs * 0.3f}, {p.x + cs * 0.84f, p.y + cs * 0.7f}, {p.x + cs * 0.16f, p.y + cs * 0.7f}, tc);
                } else if (c == '~') {
                    d.line(p.x + cs * 0.2f, p.y + cs * 0.45f, p.x + cs * 0.5f, p.y + cs * 0.45f, std::max(1.f, cs * 0.05f), lighten(T.water, 0.35f));
                }
            } else {
                float h = heightOf(gx, gy);
                Vec2 a = proj(L, float(gx), float(gy), h);
                // checker tint on grass for texture
                Color t2 = (!road && c != '~' && ((gx + gy) & 1)) ? darken(top, 0.04f) : top;
                d.rect(a.x, a.y, cs, cs * L.k, t2);
                if (road && ((gx * 7 + gy * 3) % 5 == 0)) d.circle(a.x + cs * 0.3f, a.y + cs * 0.5f * L.k, cs * 0.05f, darken(T.road, 0.12f));
                float hb = heightOf(gx, gy + 1);
                if (hb < h) { // front face
                    Vec2 f0 = proj(L, float(gx), float(gy + 1), h), f1 = proj(L, float(gx), float(gy + 1), hb);
                    Color side = road ? darken(T.road, 0.25f) : (c == '~' ? darken(T.water, 0.2f) : rgb(0x8A6B4A));
                    if (gy + 1 >= kMapH) side = rgb(0x7A5C3E);
                    d.rect(f0.x, f0.y, cs, f1.y - f0.y, side);
                    if (!road && c != '~') d.rect(f0.x, f0.y, cs, std::min(f1.y - f0.y, cs * 0.06f), darken(T.cell, 0.12f));
                }
            }
        }
    }
    // start / base markers
    {
        Vec2 s = sim_.path.front(), e = sim_.path.back();
        Vec2 ps = proj(L, s.x, s.y), pe = proj(L, e.x, e.y);
        d.ring(ps.x, ps.y, cs * 0.3f, cs * 0.08f, T.start);
        if (!iso) {
            d.roundRect(pe.x - cs * 0.36f, pe.y - cs * 0.36f, cs * 0.72f, cs * 0.72f, cs * 0.12f, T.base);
            d.roundRect(pe.x - cs * 0.18f, pe.y - cs * 0.18f, cs * 0.36f, cs * 0.36f, cs * 0.06f, lighten(T.base, 0.5f));
        }
    }
    // selection / range
    auto rangeShape = [&](float cx, float cy, float r, Color fill, Color edge) {
        auto pts = polyPts(cx, cy, r * cs, 48, 0, L.k);
        d.convexPoly(pts.data(), int(pts.size()), fill);
        for (size_t i = 0; i < pts.size(); ++i) {
            Vec2 a = pts[i], b = pts[(i + 1) % pts.size()];
            d.line(a.x, a.y, b.x, b.y, std::max(1.5f, 2 * ui), edge);
        }
    };
    if (selCell_) {
        Vec2 p = proj(L, float(selX_), float(selY_), iso ? 0.12f : 0.f);
        d.rect(p.x, p.y, cs, cs * L.k, withAlpha(pal::blue, 0.25f));
        d.rectOutline(p.x, p.y, cs, cs * L.k, std::max(2.f, 2 * ui), pal::blue);
    }
    if (selTower_ >= 0 && selTower_ < int(sim_.towers.size())) {
        const Tower& t = sim_.towers[selTower_];
        Vec2 c = proj(L, t.cx + 0.5f, t.cy + 0.5f, iso ? 0.12f : 0.f);
        float r = towerDef(t.kind).range * levelMul(t.level).range;
        rangeShape(c.x, c.y, r, withAlpha(towerDef(t.kind).color, 0.12f), withAlpha(towerDef(t.kind).color, 0.6f));
    }
    // ---- objects, back to front
    struct Obj { float y; int kind; int idx; };
    std::vector<Obj> objs;
    for (size_t i = 0; i < sim_.towers.size(); ++i) objs.push_back({sim_.towers[i].cy + 0.6f, 0, int(i)});
    for (size_t i = 0; i < sim_.enemies.size(); ++i) objs.push_back({sim_.enemies[i].y, 1, int(i)});
    if (iso)
        for (int gy = 0; gy < kMapH; ++gy)
            for (int gx = 0; gx < kMapW; ++gx) {
                char c = sim_.grid[gy][gx];
                if (c == 'x' || c == 't') objs.push_back({gy + 0.55f, c == 'x' ? 2 : 3, gy * kMapW + gx});
            }
    std::stable_sort(objs.begin(), objs.end(), [](const Obj& a, const Obj& b) { return a.y < b.y; });
    for (const Obj& o : objs) {
        if (o.kind == 0) renderTower(d, L, sim_.towers[o.idx], o.idx == selTower_);
        else if (o.kind == 1) renderEnemy(d, L, sim_.enemies[o.idx]);
        else {
            int gx = o.idx % kMapW, gy = o.idx / kMapW;
            float cx = gx + 0.5f, cy = gy + 0.5f;
            if (o.kind == 2) { // rock: hex prism
                auto base = polyPts(cx, cy, 0.34f, 6, 0.3f);
                float h0 = 0.12f, h1 = 0.5f;
                for (size_t i = 0; i < base.size(); ++i) {
                    Vec2 a = base[i], b = base[(i + 1) % base.size()];
                    if ((b.x - a.x) >= 0) continue; // points run clockwise on screen: south faces walk right->left
                    Vec2 pa0 = proj(L, a.x, a.y, h0), pb0 = proj(L, b.x, b.y, h0), pb1 = proj(L, b.x, b.y, h1), pa1 = proj(L, a.x, a.y, h1);
                    Vec2 q[4] = {pa1, pb1, pb0, pa0};
                    d.convexPoly(q, 4, darken(T.rock, 0.25f));
                }
                std::vector<Vec2> top;
                for (auto& p : base) top.push_back(proj(L, p.x, p.y, h1));
                d.convexPoly(top.data(), int(top.size()), T.rock);
            } else { // tree: trunk + two blobs
                Vec2 g = proj(L, cx, cy, 0.12f);
                auto sh = polyPts(g.x, g.y, cs * 0.3f, 24, 0, 0.5f * L.k);
                d.convexPoly(sh.data(), int(sh.size()), T.shadow);
                Vec2 t1 = proj(L, cx, cy, 0.45f);
                d.rect(g.x - cs * 0.05f, t1.y, cs * 0.1f, g.y - t1.y, rgb(0x7A5536));
                Vec2 b1 = proj(L, cx, cy, 0.62f), b2 = proj(L, cx, cy, 0.88f);
                d.circle(b1.x, b1.y, cs * 0.3f, T.tree);
                d.circle(b2.x, b2.y, cs * 0.21f, lighten(T.tree, 0.15f));
                d.circle(b2.x - cs * 0.06f, b2.y - cs * 0.06f, cs * 0.07f, lighten(T.tree, 0.35f));
            }
        }
    }
    if (iso) { // base as a little castle block, drawn last-ish
        Vec2 e = sim_.path.back();
        auto base = polyPts(e.x, e.y, 0.42f, 4, kPi / 4);
        float h0 = 0, h1 = 0.55f;
        for (size_t i = 0; i < base.size(); ++i) {
            Vec2 a = base[i], b = base[(i + 1) % base.size()];
            if ((b.x - a.x) >= 0) continue;
            Vec2 q[4] = {proj(L, a.x, a.y, h1), proj(L, b.x, b.y, h1), proj(L, b.x, b.y, h0), proj(L, a.x, a.y, h0)};
            d.convexPoly(q, 4, darken(T.base, 0.25f));
        }
        std::vector<Vec2> top; for (auto& p : base) top.push_back(proj(L, p.x, p.y, h1));
        d.convexPoly(top.data(), int(top.size()), T.base);
        Vec2 f = proj(L, e.x, e.y, h1);
        d.rect(f.x - cs * 0.02f, f.y - cs * 0.45f, cs * 0.04f, cs * 0.45f, rgb(0x5A4636));
        Vec2 fl[3] = {{f.x + cs * 0.02f, f.y - cs * 0.45f}, {f.x + cs * 0.26f, f.y - cs * 0.36f}, {f.x + cs * 0.02f, f.y - cs * 0.27f}};
        d.convexPoly(fl, 3, pal::yellow);
    }
    // projectiles
    for (const auto& p : sim_.shots) {
        Vec2 s = proj(L, p.x, p.y, iso ? 0.45f : 0.f);
        Color c = towerDef(p.kind).color;
        float r = (p.splash > 0 ? 0.09f : 0.06f) * cs;
        d.circle(s.x, s.y, r * 1.35f, T.dark ? lighten(c, 0.3f) : darken(c, 0.3f));
        d.circle(s.x, s.y, r, T.dark ? lighten(c, 0.6f) : c);
    }
    renderFx(d, L);
}

void TdGame::renderTower(DrawList& d, const Layout& L, const Tower& t, bool selected) {
    const Theme& T = theme(style_);
    const TowerDef& def = towerDef(t.kind);
    const bool iso = style_ == Style::Iso;
    const float cs = L.cs;
    float cx = t.cx + 0.5f, cy = t.cy + 0.5f;
    Color col = def.color;
    if (T.dark) col = lighten(col, 0.15f);
    float baseH = iso ? 0.12f : 0;
    float topH = iso ? 0.5f : 0;
    float rec = t.recoil * 0.08f;
    if (!iso) {
        Vec2 c = proj(L, cx, cy);
        float s = cs * 0.84f;
        d.roundRect(c.x - s / 2, c.y - s / 2 + cs * 0.04f, s, s, cs * 0.16f, T.dark ? rgb(0x0B0D10) : darken(T.cellLine, 0.12f));
        d.roundRect(c.x - s / 2, c.y - s / 2, s, s, cs * 0.16f, T.dark ? rgb(0x2B313A) : lighten(col, 0.82f));
        if (selected) d.roundRectOutline(c.x - s / 2, c.y - s / 2, s, s, cs * 0.16f, std::max(2.f, 2 * ui), col);
    } else {
        auto base = polyPts(cx, cy, 0.58f, 4, kPi / 4);
        for (size_t i = 0; i < base.size(); ++i) {
            Vec2 a = base[i], b = base[(i + 1) % base.size()];
            if ((b.x - a.x) >= 0) continue;
            Vec2 q[4] = {proj(L, a.x, a.y, topH), proj(L, b.x, b.y, topH), proj(L, b.x, b.y, baseH), proj(L, a.x, a.y, baseH)};
            d.convexPoly(q, 4, darken(col, 0.45f));
        }
        std::vector<Vec2> top; for (auto& p : base) top.push_back(proj(L, p.x, p.y, topH));
        d.convexPoly(top.data(), int(top.size()), selected ? lighten(col, 0.75f) : lighten(col, 0.55f));
    }
    Vec2 c = proj(L, cx, cy, topH);
    float ca = std::cos(t.angle), sa = std::sin(t.angle) * L.k;
    auto barrel = [&](float len, float width, float side, Color bc) {
        float px = -sa, py = ca; // perpendicular (screen)
        float bx = c.x + px * side * cs, by = c.y + py * side * cs;
        float l = (len - rec) * cs;
        d.line(bx, by - (iso ? cs * 0.08f : 0), bx + ca * l, by + sa * l - (iso ? cs * 0.08f : 0), width * cs, bc);
    };
    Color dark = T.dark ? lighten(col, 0.5f) : darken(col, 0.35f);
    float lift = iso ? cs * 0.08f : 0;
    auto body = [&](int sides, float r, float rot, Color bc) {
        if (iso) r *= 1.05f;
        if (iso) { // short cylinder side
            auto p0 = polyPts(c.x, c.y, r * cs, sides, rot, L.k);
            d.convexPoly(p0.data(), int(p0.size()), darken(bc, 0.3f));
        }
        auto p = polyPts(c.x, c.y - lift, r * cs, sides, rot, iso ? L.k : 1.f);
        d.convexPoly(p.data(), int(p.size()), bc);
    };
    switch (t.kind) {
        case Gunner: body(0, 0.24f, 0, col); barrel(0.42f, 0.07f, -0.06f, dark); barrel(0.42f, 0.07f, 0.06f, dark); break;
        case Cannon: body(8, 0.28f, kPi / 8, col); barrel(0.40f, 0.16f, 0, dark); break;
        case Frost:
            body(6, 0.26f, 0, col);
            for (int k = 0; k < 3; ++k) {
                float a = t.angle + k * kPi / 3;
                d.line(c.x - std::cos(a) * cs * 0.2f, c.y - lift - std::sin(a) * cs * 0.2f * L.k, c.x + std::cos(a) * cs * 0.2f,
                       c.y - lift + std::sin(a) * cs * 0.2f * L.k, cs * 0.05f, lighten(col, 0.7f));
            }
            break;
        case Sniper: body(3, 0.25f, t.angle, col); barrel(0.55f, 0.05f, 0, dark); break;
        case Laser: body(4, 0.25f, t.angle, col); d.circle(c.x + ca * cs * 0.12f, c.y - lift + sa * cs * 0.12f, cs * 0.07f, lighten(col, 0.7f)); break;
        case Rocket: body(4, 0.27f, t.angle + kPi / 4, col); barrel(0.3f, 0.1f, -0.1f, dark); barrel(0.3f, 0.1f, 0.1f, dark); break;
        case Tesla:
            body(0, 0.2f, 0, col);
            d.ring(c.x, c.y - lift, cs * 0.28f, cs * 0.05f, dark);
            d.circle(c.x, c.y - lift, cs * 0.08f, lighten(col, 0.75f));
            break;
        case Flamer: body(0, 0.25f, 0, col); barrel(0.36f, 0.14f, 0, dark); d.circle(c.x, c.y - lift, cs * 0.08f, pal::orange); break;
    }
    // level pips
    for (int k = 0; k < t.level; ++k) {
        Vec2 p = proj(L, t.cx + 0.2f + k * 0.15f, t.cy + 0.86f, iso ? topH : 0);
        d.circle(p.x, p.y - (iso ? cs * 0.02f : 0), cs * 0.045f, T.dark ? lighten(col, 0.3f) : darken(col, 0.2f));
    }
}

void TdGame::renderEnemy(DrawList& d, const Layout& L, const Enemy& e) {
    const Theme& T = theme(style_);
    const EnemyDef& def = enemyDefs()[e.def];
    const bool iso = style_ == Style::Iso;
    const float cs = L.cs;
    bool flying = def.flags & FFlying;
    float h0 = iso ? (flying ? 0.45f : 0.02f) : 0;
    float hgt = def.size * 0.9f;
    Color col = def.color;
    if (T.dark) col = lighten(col, 0.1f);
    float alpha = (def.flags & FStealth) ? 0.45f : 1.f;
    int sides = def.sides;
    float rot = e.angle + ((sides == 4 && !flying) ? kPi / 4 : 0) + ((def.flags & FBoss) ? time_ * 0.6f : 0);
    if (sides == 3) rot = e.angle;
    if (iso) {
        Vec2 g = proj(L, e.x, e.y, 0);
        auto sh = polyPts(g.x, g.y + (flying ? cs * 0.1f : 0), def.size * cs, 20, 0, 0.5f);
        d.convexPoly(sh.data(), int(sh.size()), T.shadow);
        auto base = polyPts(e.x, e.y, def.size, sides, rot);
        for (size_t i = 0; i < base.size(); ++i) {
            Vec2 a = base[i], b = base[(i + 1) % base.size()];
            if ((b.x - a.x) >= 0) continue;
            Vec2 q[4] = {proj(L, a.x, a.y, h0 + hgt), proj(L, b.x, b.y, h0 + hgt), proj(L, b.x, b.y, h0), proj(L, a.x, a.y, h0)};
            d.convexPoly(q, 4, withAlpha(darken(col, 0.3f), alpha));
        }
        std::vector<Vec2> top; for (auto& p : base) top.push_back(proj(L, p.x, p.y, h0 + hgt));
        d.convexPoly(top.data(), int(top.size()), withAlpha(col, alpha));
        if (def.flags & FBoss) {
            auto in = polyPts(e.x, e.y, def.size * 0.5f, 6, -rot, 1);
            std::vector<Vec2> tp; for (auto& p : in) tp.push_back(proj(L, p.x, p.y, h0 + hgt));
            d.convexPoly(tp.data(), int(tp.size()), pal::red);
        }
    } else {
        Vec2 c = proj(L, e.x, e.y);
        if (flying) {
            auto sh = polyPts(c.x + cs * 0.08f, c.y + cs * 0.12f, def.size * cs, sides, rot);
            d.convexPoly(sh.data(), int(sh.size()), T.shadow);
        }
        auto outer = polyPts(c.x, c.y, def.size * cs * 1.18f, sides, rot);
        d.convexPoly(outer.data(), int(outer.size()), withAlpha(T.dark ? lighten(col, 0.45f) : darken(col, 0.35f), alpha));
        auto p = polyPts(c.x, c.y, def.size * cs, sides, rot);
        d.convexPoly(p.data(), int(p.size()), withAlpha(col, alpha));
        if (def.flags & FBoss) {
            auto in = polyPts(c.x, c.y, def.size * cs * 0.5f, 6, -rot, 1);
            d.convexPoly(in.data(), int(in.size()), pal::red);
        }
        if (def.flags & FRegen) d.circle(c.x, c.y, def.size * cs * 0.35f, withAlpha(lighten(col, 0.6f), alpha));
    }
    Vec2 top = proj(L, e.x, e.y, iso ? h0 + hgt : 0);
    if (e.shield > 0) d.ring(top.x, top.y - (iso ? 0 : 0), def.size * cs * 1.45f, std::max(1.5f, cs * 0.05f), withAlpha(pal::teal, 0.85f));
    if (e.slowT > 0) d.ring(top.x, top.y, def.size * cs * 1.25f, std::max(1.f, cs * 0.03f), withAlpha(rgb(0xBDEBFF), 0.9f));
    if (e.hp < e.maxHp) {
        float w = std::max(0.5f, def.size * 2.2f) * cs, hb = std::max(3.f, cs * 0.07f);
        float x = top.x - w / 2, y = top.y - def.size * cs - cs * (iso ? 0.12f : 0.18f);
        d.rect(x, y, w, hb, T.dark ? rgb(0x000000, 160) : rgb(0x1F2329, 120));
        d.rect(x, y, w * clampv(e.hp / e.maxHp, 0.f, 1.f), hb, e.hp / e.maxHp > 0.4f ? pal::green : pal::red);
    }
}

void TdGame::renderFx(DrawList& d, const Layout& L) {
    const Theme& T = theme(style_);
    const bool iso = style_ == Style::Iso;
    const float cs = L.cs;
    float hh = iso ? 0.45f : 0;
    for (const Fx& f : sim_.fx) {
        float k = 1.f - f.t / f.life;
        Vec2 a = proj(L, f.x0, f.y0, hh), b = proj(L, f.x1, f.y1, hh);
        Color c = T.dark ? lighten(f.c, 0.35f) : f.c;
        switch (f.kind) {
            case Fx::Shot: d.line(a.x, a.y, b.x, b.y, std::max(1.f, cs * 0.04f), withAlpha(c, k)); break;
            case Fx::Beam:
                d.line(a.x, a.y, b.x, b.y, cs * 0.03f * f.size, withAlpha(c, 0.55f));
                d.line(a.x, a.y, b.x, b.y, cs * 0.012f * f.size, withAlpha(rgb(0xFFFFFF), 0.9f));
                break;
            case Fx::Bolt: {
                Vec2 prev = a;
                for (int i = 1; i <= 5; ++i) {
                    float t = i / 5.f;
                    float j = (i < 5) ? (std::sin((f.x0 + f.y1) * 13.7f + i * 2.3f + f.t * 40.f) * cs * 0.12f) : 0;
                    Vec2 p{a.x + (b.x - a.x) * t + j, a.y + (b.y - a.y) * t - j};
                    d.line(prev.x, prev.y, p.x, p.y, std::max(1.5f, cs * 0.045f), withAlpha(c, k));
                    prev = p;
                }
                break;
            }
            case Fx::Boom: {
                float r = f.size * cs * (0.4f + 0.6f * (1 - k));
                auto pts = polyPts(a.x, a.y + (iso ? hh * cs : 0), r, 32, 0, L.k);
                d.convexPoly(pts.data(), int(pts.size()), withAlpha(c, 0.25f * k));
                break;
            }
            case Fx::Pop: {
                float r = f.size * cs * (1.f + 1.2f * (1 - k));
                d.ring(a.x, a.y, r, std::max(1.5f, cs * 0.05f * k), withAlpha(c, k));
                for (int i = 0; i < 4; ++i) {
                    float an = i * kPi / 2 + f.x0;
                    d.regularPoly(a.x + std::cos(an) * r, a.y + std::sin(an) * r, cs * 0.05f, 3, an, withAlpha(c, k));
                }
                break;
            }
            case Fx::Flame: {
                float r = f.size * cs;
                float ang = std::atan2((f.y1 - f.y0) * L.k, f.x1 - f.x0);
                std::vector<Vec2> cone{a};
                for (int i = 0; i <= 8; ++i) {
                    float an = ang - 0.5f + i / 8.f;
                    cone.push_back({a.x + std::cos(an) * r, a.y + std::sin(an) * r * L.k});
                }
                d.convexPoly(cone.data(), int(cone.size()), withAlpha(pal::orange, 0.16f));
                break;
            }
            case Fx::Leak: d.ring(a.x, a.y, cs * 0.5f * (2 - k), cs * 0.06f, withAlpha(pal::red, k)); break;
        }
    }
}

void TdGame::renderHud(DrawList& d, const Layout& L) {
    const Theme& T = theme(style_);
    float u = ui;
    d.rect(0, 0, L.W, L.hud, T.hud);
    d.rect(0, L.hud - u, L.W, u, T.panelLine);
    Rect b = backButtonRect(u); b.y = 6 * u; b.h = 40 * u;
    d.roundRect(b.x, b.y, b.w, b.h, 10 * u, T.dark ? rgb(0x2B313A) : pal::bg);
    float cx = b.x + b.w / 2, cy = b.y + b.h / 2;
    d.line(cx + 6 * u, cy, cx - 6 * u, cy, 2.5f * u, T.ink);
    d.line(cx - 6 * u, cy, cx - 1 * u, cy - 5 * u, 2.5f * u, T.ink);
    d.line(cx - 6 * u, cy, cx - 1 * u, cy + 5 * u, 2.5f * u, T.ink);
    hits_.push_back({b, ABack, 0});
    float x = b.x + b.w + 16 * u, ty = (L.hud - DrawList::lineHeight(16 * u)) / 2;
    // lives: heart-ish (two circles + triangle)
    float hy = L.hud / 2;
    d.circle(x + 5 * u, hy - 3 * u, 5 * u, pal::red); d.circle(x + 13 * u, hy - 3 * u, 5 * u, pal::red);
    Vec2 tri[3] = {{x, hy - 1 * u}, {x + 18 * u, hy - 1 * u}, {x + 9 * u, hy + 9 * u}};
    d.convexPoly(tri, 3, pal::red);
    x += 24 * u;
    x += d.text(fmtInt(sim_.lives), x, ty, 16 * u, T.ink) + 18 * u;
    d.circle(x + 8 * u, hy, 8 * u, pal::yellow); d.circle(x + 8 * u, hy, 4.5f * u, darken(pal::yellow, 0.2f));
    x += 22 * u;
    x += d.text(fmtInt(sim_.money), x, ty, 16 * u, T.ink) + 18 * u;
    d.text("Волна " + fmtInt(sim_.wave) + "/" + fmtInt(sim_.totalWaves), x, ty, 16 * u, T.inkSoft);
    // right side controls
    float bx = L.W - 12 * u;
    Rect pauseR{bx - 44 * u, 6 * u, 44 * u, 40 * u};
    drawButton(d, pauseR, paused_ ? "▶" : "II", u, T.dark ? rgb(0x2B313A) : pal::bg, T.ink);
    hits_.push_back({pauseR, APause, 0});
    Rect speedR{pauseR.x - 64 * u, 6 * u, 56 * u, 40 * u};
    drawButton(d, speedR, "x" + fmtInt(speed_), u, T.dark ? rgb(0x2B313A) : pal::bg, T.ink);
    hits_.push_back({speedR, ASpeed, 0});
    if (!sim_.waveActive() && sim_.wave < sim_.totalWaves && !sim_.won && !sim_.lost) {
        Rect wr{speedR.x - 150 * u, 6 * u, 142 * u, 40 * u};
        drawButton(d, wr, "Волна " + fmtInt(sim_.wave + 1) + " ▶", u, pal::green, rgb(0xFFFFFF));
        hits_.push_back({wr, AWave, 0});
    }
}

void TdGame::renderPanel(DrawList& d, const Layout& L) {
    const Theme& T = theme(style_);
    float u = ui, x = L.panelX, w = L.panelW, y = L.hud;
    d.rect(x, y, w, L.H - y, T.panel);
    d.rect(x, y, u, L.H - y, T.panelLine);
    float pad = 12 * u;
    y += pad;
    Color btnBg = T.dark ? rgb(0x2B313A) : pal::bg;
    if (selTower_ >= 0 && selTower_ < int(sim_.towers.size())) {
        const Tower& t = sim_.towers[selTower_];
        const TowerDef& def = towerDef(t.kind);
        const LevelMul& m = levelMul(t.level);
        d.roundRect(x + pad, y, 36 * u, 36 * u, 9 * u, def.color);
        d.text(def.name, x + pad + 46 * u, y + 2 * u, 16 * u, T.ink);
        d.text("Уровень " + fmtInt(t.level) + " из " + fmtInt(kMaxLevel), x + pad + 46 * u, y + 22 * u, 12 * u, T.inkSoft);
        y += 50 * u;
        char buf[96];
        float dps = def.rate > 0 ? def.damage * m.dmg * def.rate * m.rate : def.damage * m.dmg * m.rate;
        std::snprintf(buf, sizeof buf, "Урон/с %.0f · дальность %.1f", dps, def.range * m.range);
        d.text(buf, x + pad, y, 12 * u, T.inkSoft); y += 20 * u;
        std::snprintf(buf, sizeof buf, "Нанесено урона: %.0f", t.dealt);
        d.text(buf, x + pad, y, 12 * u, T.inkSoft); y += 28 * u;
        float bw = w - 2 * pad;
        if (t.level < kMaxLevel) {
            int c = upgradeCost(t.kind, t.level + 1);
            const LevelMul& n = levelMul(t.level + 1);
            float gain = (n.dmg * n.rate) / (m.dmg * m.rate) - 1.f;
            std::snprintf(buf, sizeof buf, "Улучшить  %d  (+%d%%)", c, int(gain * 100 + 0.5f));
            Rect r{x + pad, y, bw, 46 * u};
            drawButton(d, r, buf, u, pal::green, rgb(0xFFFFFF), sim_.money >= c);
            hits_.push_back({r, AUpgrade, 0});
        } else {
            d.text("Максимальный уровень", x + pad, y + 12 * u, 13 * u, T.inkSoft);
        }
        y += 56 * u;
        const char* prio[3] = {"Цель: первый", "Цель: сильный", "Цель: ближний"};
        Rect pr{x + pad, y, bw, 40 * u};
        drawButton(d, pr, prio[t.priority], u, btnBg, T.ink);
        hits_.push_back({pr, APriority, 0});
        y += 50 * u;
        std::snprintf(buf, sizeof buf, "Продать  +%d", int(investedCost(t.kind, t.level) * 0.7f));
        Rect sr{x + pad, y, bw, 40 * u};
        drawButton(d, sr, buf, u, btnBg, pal::red);
        hits_.push_back({sr, ASell, 0});
        return;
    }
    d.text(selCell_ ? "Построить" : "Башни", x + pad, y, 15 * u, T.ink);
    y += 26 * u;
    if (!selCell_) {
        d.text("Нажми на свободную клетку", x + pad, y, 11.5f * u, T.inkSoft);
        y += 22 * u;
    }
    // 2 columns if all 8 fit vertically, otherwise 3 (short landscape screens)
    int cols = (y + 4 * (58 * u + 8 * u) <= L.H - 8 * u) ? 2 : 3;
    float bw = (w - (cols + 1) * pad) / cols;
    float bh = std::min(58 * u, (L.H - 8 * u - y) / ((kTowerKinds + cols - 1) / cols) - 8 * u);
    int shown = 0;
    for (int k = 0; k < kTowerKinds; ++k) {
        const TowerDef& def = towerDef(k);
        bool unlocked = def.unlockLevel <= std::max(sim_.map, unlocked_ - 1);
        float bx = x + pad + (shown % cols) * (bw + pad), by = y + (shown / cols) * (bh + 8 * u);
        bool afford = sim_.money >= def.cost && unlocked;
        Rect r{bx, by, bw, bh};
        d.roundRect(r.x, r.y, r.w, r.h, 10 * u, btnBg);
        d.roundRect(r.x + 8 * u, r.y + 8 * u, 18 * u, 18 * u, 5 * u, unlocked ? (afford ? def.color : mix(def.color, btnBg, 0.6f)) : T.panelLine);
        d.text(unlocked ? def.name : "закрыто", r.x + 32 * u, r.y + 9 * u, 12 * u, afford ? T.ink : T.inkSoft);
        float ns = std::min(12 * u, 12 * u * (r.w - 40 * u) / std::max(1.f, DrawList::measure(def.name, 12 * u)));
        (void)ns;
        d.text(unlocked ? fmtInt(def.cost) : "", r.x + 8 * u, r.y + std::min(34 * u, r.h - 20 * u), 13 * u, afford ? darken(pal::yellow, 0.25f) : T.inkSoft);
        if (selCell_ && unlocked) hits_.push_back({r, ABuild, k});
        ++shown;
    }
}

// ------------------------------------------------------------ input

void TdGame::input(const InputEvent& e) {
    if (e.type != InputEvent::Up) return; // tap = release
    if (screen == Screen::Menu) { menuInput(e); return; }
    DrawList dummy; dummy.width = lastW_; dummy.height = lastH_;
    playInput(e, layout(dummy));
}

void TdGame::menuInput(const InputEvent& e) {
    for (const Hit& h : hits_) {
        if (!h.r.contains(e.x, e.y)) continue;
        if (h.action == ABack) wantsExit = true;
        else if (h.action == AStyle) style_ = Style((int(style_) + 1) % int(Style::kCount));
        else if (h.action == AContinue) { screen = Screen::Play; paused_ = true; hits_.clear(); }
        else if (h.action == AMap) { startMap(h.arg); hits_.clear(); }
        return;
    }
}

void TdGame::playInput(const InputEvent& e, const Layout& L) {
    // buttons first (iterate in reverse: overlays are added last)
    for (int i = int(hits_.size()) - 1; i >= 0; --i) {
        const Hit& h = hits_[i];
        if (!h.r.contains(e.x, e.y)) continue;
        if ((sim_.won || sim_.lost) && h.action != AResMenu && h.action != AResRetry && h.action != AResNext) continue;
        switch (h.action) {
            case ABack: screen = Screen::Menu; paused_ = true; hits_.clear(); return;
            case APause: paused_ = !paused_; return;
            case ASpeed: speed_ = speed_ % 3 + 1; return;
            case AWave: sim_.startWave(); paused_ = false; return;
            case ABuild:
                if (selCell_ && sim_.build(h.arg, selX_, selY_)) { selTower_ = int(sim_.towers.size()) - 1; selCell_ = false; }
                return;
            case AUpgrade: sim_.upgrade(selTower_); return;
            case ASell: sim_.sell(selTower_); selTower_ = -1; return;
            case APriority: if (selTower_ >= 0) sim_.towers[selTower_].priority = (sim_.towers[selTower_].priority + 1) % 3; return;
            case AResMenu: screen = Screen::Menu; hits_.clear(); return;
            case AResRetry: startMap(sim_.map); return;
            case AResNext: startMap(sim_.map + 1); return;
            default: return;
        }
    }
    if (sim_.won || sim_.lost) return;
    if (e.x >= L.panelX || e.y < L.hud) return;
    int cx, cy;
    if (!cellAt(L, e.x, e.y, cx, cy)) { selCell_ = false; selTower_ = -1; return; }
    int ti = sim_.towerAt(cx, cy);
    if (ti >= 0) { selTower_ = ti; selCell_ = false; }
    else if (sim_.canBuild(cx, cy)) { selCell_ = true; selX_ = cx; selY_ = cy; selTower_ = -1; }
    else { selCell_ = false; selTower_ = -1; }
}

// ------------------------------------------------------------ registration

PG_REGISTER_GAME(regTd, "td", "Башни", "Tower Defense", Tier::Flagship, pal::orange,
                 [] { return std::unique_ptr<Game>(new TdGame()); }, false, 2);

} // namespace pg::td
