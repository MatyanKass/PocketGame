// PocketGames — sandbox UI. Copyright (c) 2026 MatyanKass. Apache-2.0.
#include "sandbox_game.h"
#include <cstdio>

namespace pg::sandbox {

namespace {
constexpr int kGridW = 320, kGridH = 180;
enum Action { ABack, APause, AStep, ASpeed, AView, AClear, ATab, AMat, ATool, ASizeDown, ASizeUp };
const char* kTabs[6] = {"Сыпучие", "Жидкие", "Газы", "Твёрдые", "Энергия", "Инстр."};
const char* kToolNames[5] = {"", "Ластик", "Нагрев", "Холод", "Искра"};

Color heatColor(float t) {
    // blue (cold) -> dark (ambient) -> red -> yellow -> white
    if (t < kAmbient) return mix(rgb(0x1E2A38), rgb(0x5FB8FF), clampv((kAmbient - t) / 120.f, 0.f, 1.f));
    float k = (t - kAmbient) / 1500.f;
    if (k < 0.33f) return mix(rgb(0x1E2A38), rgb(0xD9342B), k / 0.33f);
    if (k < 0.66f) return mix(rgb(0xD9342B), rgb(0xFFD23F), (k - 0.33f) / 0.33f);
    return mix(rgb(0xFFD23F), rgb(0xFFFFFF), clampv((k - 0.66f) / 0.34f, 0.f, 1.f));
}
}

void SandboxGame::start(const std::vector<uint8_t>* save) {
    sim_.resize(kGridW, kGridH);
    if (save) {
        Reader r(save->data(), save->size());
        if (r.u8() == 1) {
            brush_ = Mat(clampv(int(r.u8()), 0, int(kMatCount) - 1));
            radius_ = clampv(int(r.u8()), 1, 12);
            Sim tmp;
            if (tmp.deserialize(r)) { sim_ = std::move(tmp); return; }
        }
        sim_.resize(kGridW, kGridH);
    }
    loadDemo(0);
}

void SandboxGame::serialize(Writer& w) {
    w.u8(1); w.u8(brush_); w.u8(uint8_t(radius_));
    sim_.serialize(w);
}

void SandboxGame::loadDemo(int n) {
    Sim& s = sim_;
    s.resize(kGridW, kGridH);
    auto fill = [&](int x0, int y0, int x1, int y1, Mat m) {
        for (int y = y0; y <= y1; ++y) for (int x = x0; x <= x1; ++x) s.set(x, y, m);
    };
    fill(0, kGridH - 6, kGridW - 1, kGridH - 1, Wall);
    if (n == 0) { // volcano by the lake
        for (int x = 20; x < 180; ++x) { int top = kGridH - 7 - std::max(0, 70 - std::abs(x - 100)); fill(x, top, x, kGridH - 7, Stone); }
        fill(96, 60, 104, kGridH - 30, Lava);
        fill(180, kGridH - 40, 300, kGridH - 7, Water);
        fill(178, kGridH - 46, 179, kGridH - 7, Stone);
        fill(301, kGridH - 46, 302, kGridH - 7, Stone);
        for (int x = 60; x < 140; ++x) for (int y = 20; y < 40; ++y) if ((x * 7 + y * 13) % 5 == 0) s.set(x, y, Sand);
        fill(220, 30, 260, 34, Ice);
        fill(240, kGridH - 60, 250, kGridH - 50, Snow);
    } else if (n == 1) { // circuit: battery -> wire -> lamp, heater under an ice block, x-ray lamp
        fill(20, 40, 24, 44, Battery);
        fill(25, 42, 120, 42, Metal);
        fill(121, 38, 127, 46, Lamp);
        fill(60, 43, 60, 90, Metal);
        fill(55, 91, 66, 94, Heater);
        fill(50, 70, 70, 89, Ice);
        fill(100, 43, 100, 60, Metal);
        fill(96, 61, 104, 64, Xray);
        fill(85, 110, 115, 120, Metal); fill(80, 130, 120, 140, Wood); fill(90, 150, 110, 160, Water);
        fill(160, 100, 300, 101, Glass); fill(200, 60, 260, 99, Sand);
        fill(170, 120, 290, 168, Water); fill(230, 110, 240, 119, Salt);
    } else { // chemistry: acid on metal, burning oil, gunpowder, uranium
        fill(20, 120, 90, 168, Metal); fill(30, 60, 80, 110, Acid);
        fill(110, 140, 190, 168, Oil); fill(140, 130, 150, 139, Fire);
        fill(210, 150, 250, 168, Powder); fill(205, 120, 255, 125, Wood);
        fill(270, 150, 300, 168, Uranium);
        fill(110, 30, 200, 34, Cloth); fill(120, 60, 180, 70, Methane);
        fill(10, 10, 60, 20, LiquidN2);
    }
    // settle a bit so demos look natural
    for (int i = 0; i < 30; ++i) s.step();
}

void SandboxGame::update(float dt) {
    if (paused_) return;
    acc_ += dt;
    int steps = 0;
    while (acc_ >= 1.f / 60.f && steps < 4) { for (int k = 0; k < speed_; ++k) sim_.step(); acc_ -= 1.f / 60.f; ++steps; }
    if (steps == 4) acc_ = 0;
}

void SandboxGame::buildImage() {
    if (img_.w != sim_.w || img_.h != sim_.h) img_.resize(sim_.w, sim_.h);
    const Color bg = view_ == 1 ? rgb(0x1E2A38) : rgb(0x1B1E23);
    for (int i = 0; i < sim_.w * sim_.h; ++i) {
        Mat m = Mat(sim_.mat[i]);
        float t = sim_.temp[i];
        Color c;
        if (view_ == 1) c = (m == Empty && std::fabs(t - kAmbient) < 3) ? bg : heatColor(t);
        else if (m == Empty) c = bg;
        else {
            const MatDef& d = def(m);
            c = d.color | 0xFF000000u;
            float v = (float(sim_.var[i]) / 255.f - 0.5f) * d.colorVar / 255.f * 2.f;
            c = v > 0 ? mix(c, rgb(0xFFFFFF), v) : mix(c, rgb(0x000000), -v);
            if (m == Fire) c = mix(rgb(0xFF5A1F), rgb(0xFFE07A), float(sim_.var[i] ^ (sim_.frame * 37)) / 255.f);
            if (t > 450 && def(m).kind != KFire) c = mix(c, t > 1100 ? rgb(0xFFF1B8) : rgb(0xFF7A2E), clampv((t - 450) / 900.f, 0.f, 0.8f));
            if (d.conductive) {
                if (sim_.charge[i] == 1) c = rgb(0xBFE8FF);
                else if (sim_.charge[i] == 2) c = rgb(0x4C8BD6);
            }
            if (m == Lamp && sim_.lit[i]) c = rgb(0xFFE36E);
            if (def(m).kind == KGas) c = mix(bg, c, 0.7f);
        }
        img_.px[i] = c;
    }
    // light: lamps brighten nearby empty space; x-ray lamps cast a beam downward that fades by density
    if (view_ == 0) {
        for (int y = 0; y < sim_.h; ++y)
            for (int x = 0; x < sim_.w; ++x) {
                int i = sim_.idx(x, y);
                if (!sim_.lit[i]) continue;
                if (sim_.mat[i] == Lamp) {
                    for (int yy = -8; yy <= 8; ++yy)
                        for (int xx = -8; xx <= 8; ++xx) {
                            if (!sim_.in(x + xx, y + yy)) continue;
                            int j = sim_.idx(x + xx, y + yy);
                            if (sim_.mat[j] != Empty) continue;
                            float k = 1.f - std::sqrt(float(xx * xx + yy * yy)) / 9.f;
                            if (k > 0) img_.px[j] = mix(img_.px[j], rgb(0xFFE9A0), k * 0.08f);
                        }
                } else if (sim_.mat[i] == Xray && (y + 1 >= sim_.h || sim_.mat[sim_.idx(x, y + 1)] != Xray)) {
                    float intensity = 1.f;
                    for (int yy = y + 1; yy < sim_.h && intensity > 0.03f; ++yy) {
                        int j = sim_.idx(x, yy);
                        Mat m = Mat(sim_.mat[j]);
                        img_.px[j] = mix(img_.px[j], rgb(0xC9F2FF), intensity * 0.45f);
                        if (m != Empty) intensity *= 1.f - clampv(def(m).density / 70.f, 0.01f, 0.95f) * 0.25f;
                    }
                }
            }
    }
    ++img_.version;
}

void SandboxGame::render(DrawList& d) {
    float u = ui;
    hits_.clear();
    d.clear(pal::dark);
    float top = 52 * u;
    const bool side = d.width > d.height;            // landscape: palette on the right
    float panelW = side ? clampv(d.width * 0.3f, 220 * u, 320 * u) : d.width;
    float paletteH = side ? d.height - top : 128 * u;
    float areaX = 8 * u, areaY = top + 6 * u;
    float aw = (side ? d.width - panelW : d.width) - 16 * u, ah = (side ? d.height - top : d.height - top - paletteH) - 12 * u;
    float sc = std::min(aw / sim_.w, ah / sim_.h);
    canvas_ = {areaX + (aw - sim_.w * sc) / 2, areaY + (ah - sim_.h * sc) / 2, sim_.w * sc, sim_.h * sc};
    buildImage();
    d.blit(img_, canvas_.x, canvas_.y, canvas_.w, canvas_.h);
    // top bar (dark)
    d.rect(0, 0, d.width, top, rgb(0x262A31));
    Rect b = backButtonRect(u); b.y = 6 * u; b.h = 40 * u;
    d.roundRect(b.x, b.y, b.w, b.h, 10 * u, rgb(0x343A43));
    float cx = b.x + b.w / 2, cy = b.y + b.h / 2;
    d.line(cx + 6 * u, cy, cx - 6 * u, cy, 2.5f * u, rgb(0xE8EAED));
    d.line(cx - 6 * u, cy, cx - 1 * u, cy - 5 * u, 2.5f * u, rgb(0xE8EAED));
    d.line(cx - 6 * u, cy, cx - 1 * u, cy + 5 * u, 2.5f * u, rgb(0xE8EAED));
    hits_.push_back({b, ABack, 0});
    if (d.width > 900 * u) d.text("Песочница", b.x + b.w + 12 * u, (top - DrawList::lineHeight(18 * u)) / 2, 18 * u, rgb(0xE8EAED));
    const Color btn = rgb(0x343A43), fg = rgb(0xE8EAED);
    float x = d.width - 12 * u;
    auto topBtn = [&](const std::string& label, float w, int action) {
        Rect r{x - w, 6 * u, w, 40 * u}; x -= w + 8 * u;
        drawButton(d, r, label, u, btn, fg);
        hits_.push_back({r, action, 0});
    };
    topBtn("+", 40 * u, ASizeUp);
    {
        Rect r{x - 64 * u, 6 * u, 64 * u, 40 * u}; x -= 64 * u + 8 * u;
        d.text("Кисть " + std::to_string(radius_), r.x + r.w / 2, r.y + 11 * u, 13 * u, rgb(0x9AA3AF), Align::Center);
    }
    topBtn("-", 40 * u, ASizeDown);
    topBtn("Очистить", 100 * u, AClear);
    topBtn(view_ == 0 ? "Обычный" : "Тепло", 96 * u, AView);
    topBtn("x" + std::to_string(speed_), 48 * u, ASpeed);
    topBtn("Шаг", 60 * u, AStep);
    topBtn(paused_ ? "▶" : "II", 48 * u, APause);
    // palette
    float px0 = side ? d.width - panelW : 0, py = side ? top : d.height - paletteH;
    d.rect(px0, py, panelW, paletteH, rgb(0x262A31));
    if (side) d.rect(px0, py, u, paletteH, rgb(0x343A43));
    float tabW = (panelW - 24 * u - (side ? 2 : 5) * 6 * u) / (side ? 3 : 6);
    for (int t = 0; t < 6; ++t) {
        int col = side ? t % 3 : t, row = side ? t / 3 : 0;
        Rect r{px0 + 12 * u + col * (tabW + 6 * u), py + 8 * u + row * 36 * u, tabW, 30 * u};
        d.roundRect(r.x, r.y, r.w, r.h, 8 * u, t == tab_ ? rgb(0x4A5260) : rgb(0x30353D));
        float fs = std::min(13 * u, 13 * u * (r.w - 8 * u) / std::max(1.f, DrawList::measure(kTabs[t], 13 * u)));
        d.text(kTabs[t], r.x + r.w / 2, r.y + (r.h - DrawList::lineHeight(fs)) / 2, fs, t == tab_ ? fg : rgb(0x9AA3AF), Align::Center);
        hits_.push_back({r, ATab, t});
    }
    float bx0 = px0 + 12 * u;
    float bw = side ? (panelW - 30 * u) / 2 : 112 * u, bh = 34 * u;
    float bx = bx0, by = py + (side ? 88 * u : 48 * u);
    float rowEnd = px0 + panelW - 8 * u;
    auto item = [&](const std::string& name, Color sw, bool sel, int action, int arg) {
        if (bx + bw > rowEnd + 1) { bx = bx0; by += bh + 6 * u; }
        Rect r{bx, by, bw, bh};
        d.roundRect(r.x, r.y, r.w, r.h, 8 * u, sel ? rgb(0x4A5260) : rgb(0x30353D));
        if (sel) d.roundRectOutline(r.x, r.y, r.w, r.h, 8 * u, 2 * u, rgb(0xE8EAED));
        d.roundRect(r.x + 6 * u, r.y + 7 * u, 18 * u, 18 * u, 5 * u, sw | 0xFF000000u);
        d.text(name, r.x + 30 * u, r.y + 8 * u, 12 * u, fg);
        hits_.push_back({r, action, arg});
        bx += bw + 6 * u;
    };
    if (tab_ < 5) {
        for (int m = 1; m < kMatCount; ++m)
            if (def(Mat(m)).category == tab_) item(def(Mat(m)).name, def(Mat(m)).color, tool_ == TMat && brush_ == m, AMat, m);
    } else {
        const Color sw[5] = {0, rgb(0x1B1E23), rgb(0xFF6A3D), rgb(0x5FB8FF), rgb(0xBFE8FF)};
        for (int t = 1; t < 5; ++t) item(kToolNames[t], sw[t], tool_ == t, ATool, t);
    }
}

bool SandboxGame::toGrid(float x, float y, int& gx, int& gy) const {
    if (!canvas_.contains(x, y)) return false;
    gx = int((x - canvas_.x) / canvas_.w * sim_.w);
    gy = int((y - canvas_.y) / canvas_.h * sim_.h);
    return true;
}

void SandboxGame::applyAt(int gx, int gy) {
    switch (tool_) {
        case TMat: sim_.paint(gx, gy, radius_, brush_); break;
        case TErase: sim_.paint(gx, gy, radius_, Empty); break;
        case THeat: sim_.heat(gx, gy, radius_, 40.f); break;
        case TCool: sim_.heat(gx, gy, radius_, -40.f); break;
        case TSpark: sim_.spark(gx, gy, radius_); break;
    }
}

void SandboxGame::input(const InputEvent& e) {
    int gx, gy;
    if (e.type == InputEvent::Cancel) { painting_ = false; return; }
    if (e.type == InputEvent::Down) {
        for (const Hit& h : hits_) if (h.r.contains(e.x, e.y)) return; // buttons react on release
        if (toGrid(e.x, e.y, gx, gy)) { painting_ = true; lastGx_ = gx; lastGy_ = gy; applyAt(gx, gy); }
        return;
    }
    if (e.type == InputEvent::Move && painting_) {
        if (!toGrid(e.x, e.y, gx, gy)) return;
        // draw a continuous stroke between the last and current cell
        int steps = std::max(std::abs(gx - lastGx_), std::abs(gy - lastGy_));
        for (int s = 1; s <= steps; ++s) applyAt(lastGx_ + (gx - lastGx_) * s / steps, lastGy_ + (gy - lastGy_) * s / steps);
        lastGx_ = gx; lastGy_ = gy;
        return;
    }
    if (e.type != InputEvent::Up) return;
    if (painting_) { painting_ = false; return; }
    for (const Hit& h : hits_) {
        if (!h.r.contains(e.x, e.y)) continue;
        switch (h.action) {
            case ABack: wantsExit = true; break;
            case APause: paused_ = !paused_; break;
            case AStep: paused_ = true; sim_.step(); break;
            case ASpeed: speed_ = speed_ % 3 + 1; break;
            case AView: view_ = (view_ + 1) % 2; break;
            case AClear: sim_.clear(); { for (int x = 0; x < sim_.w; ++x) for (int y = sim_.h - 4; y < sim_.h; ++y) sim_.set(x, y, Wall); } break;
            case ATab: tab_ = h.arg; break;
            case AMat: brush_ = Mat(h.arg); tool_ = TMat; break;
            case ATool: tool_ = Tool(h.arg); break;
            case ASizeDown: radius_ = std::max(1, radius_ - 1); break;
            case ASizeUp: radius_ = std::min(12, radius_ + 1); break;
        }
        return;
    }
}

PG_REGISTER_GAME(regSandbox, "sandbox", "Песочница", "rea-box lite", Tier::Flagship, pal::teal,
                 [] { return std::unique_ptr<Game>(new SandboxGame()); }, false, 1);

} // namespace pg::sandbox
