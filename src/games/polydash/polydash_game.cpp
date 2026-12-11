// PocketGames — Poly Dash UI. Hold anywhere to jump. Copyright (c) 2026 MatyanKass. Apache-2.0.
#include "../../core/game.h"
#include "polydash_sim.h"
#include <cstdio>

namespace pg::dash {
namespace {

class PolyDash : public Game {
    enum Screen { Menu, Play } screen_ = Menu;
    int level_ = 0, attempts_ = 0;
    int best_[8] = {};
    Runner r_;
    float acc_ = 0, deadT_ = 0, time_ = 0;
    bool holding_ = false;
    int holdId_ = -1;
    Rect backR_, levelR_[8];
    std::vector<Vec2> trail_;

    const Level& L() const { return levels()[size_t(level_)]; }
    void restart() { r_ = Runner(); acc_ = 0; deadT_ = 0; ++attempts_; trail_.clear(); }
    int percent() const { return clampv(int(r_.x / float(L().width - 14) * 100.f), 0, 100); }

public:
    void start(const std::vector<uint8_t>* save) override {
        if (!save) return;
        Reader rd(save->data(), save->size());
        if (rd.u8() != 1) return;
        for (int& b : best_) b = clampv(int(rd.u8()), 0, 100);
    }
    void serialize(Writer& w) override { w.u8(1); for (int b : best_) w.u8(uint8_t(b)); }
    void pause() override { holding_ = false; }

    void update(float dt) override {
        time_ += dt;
        if (screen_ != Play) return;
        if (r_.dead || r_.finished) {
            deadT_ += dt;
            if (r_.dead && deadT_ > 0.6f) restart();
            return;
        }
        acc_ += dt;
        while (acc_ >= kStep) {
            r_.step(L(), holding_);
            acc_ -= kStep;
            if (r_.dead || r_.finished) {
                best_[level_] = std::max(best_[level_], r_.finished ? 100 : percent());
                break;
            }
        }
        trail_.push_back({r_.x + 0.5f, r_.y + 0.5f});
        if (trail_.size() > 16) trail_.erase(trail_.begin());
    }

    void render(DrawList& d) override {
        float u = ui;
        if (screen_ == Menu) {
            d.clear(pal::bg);
            drawTopBar(d, u, "Poly Dash", "держи палец — прыжок");
            backR_ = backButtonRect(u);
            float w = std::min(300 * u, (d.width - 64 * u) / 3), h = 150 * u, y = 110 * u;
            for (int i = 0; i < int(levels().size()); ++i) {
                levelR_[i] = {(d.width - (w * 3 + 32 * u)) / 2 + i * (w + 16 * u), y, w, h};
                Rect r = levelR_[i];
                d.roundRect(r.x, r.y + 3 * u, r.w, r.h, 16 * u, mix(levels()[i].color, pal::ink, 0.3f));
                d.roundRect(r.x, r.y, r.w, r.h, 16 * u, levels()[i].color);
                d.roundRect(r.x + 18 * u, r.y + 18 * u, 34 * u, 34 * u, 6 * u, rgb(0xFFFFFF, 230));
                d.text(levels()[i].name, r.x + 18 * u, r.y + 66 * u, 20 * u, rgb(0xFFFFFF));
                char buf[32]; std::snprintf(buf, sizeof buf, "Лучший: %d%%", best_[i]);
                d.text(buf, r.x + 18 * u, r.y + 96 * u, 13 * u, rgb(0xFFFFFF, 220));
                d.rect(r.x + 18 * u, r.y + 124 * u, r.w - 36 * u, 6 * u, rgb(0x000000, 60));
                d.rect(r.x + 18 * u, r.y + 124 * u, (r.w - 36 * u) * best_[i] / 100.f, 6 * u, rgb(0xFFFFFF));
            }
            return;
        }
        const Color base = L().color;
        Color sky = mix(base, rgb(0x0E1116), 0.55f), skyDeep = mix(base, rgb(0x0E1116), 0.8f);
        d.clear(skyDeep);
        float bs = d.height / 11.f;                 // block size on screen
        float camX = r_.x - 5.f;                    // cube sits ~5 blocks from the left edge
        float groundY = d.height - bs * 1.6f;       // screen y of row 0's bottom
        auto SX = [&](float wx) { return (wx - camX) * bs; };
        auto SY = [&](float wy) { return groundY - wy * bs; };
        // parallax background squares
        for (int i = 0; i < 14; ++i) {
            float px = std::fmod(i * 173.f - camX * bs * 0.25f, d.width + 200 * u);
            if (px < -100 * u) px += d.width + 200 * u;
            float sz = (40 + (i * 37) % 60) * u;
            d.rect(px - 100 * u, groundY - (60 + (i * 53) % 220) * u - sz, sz, sz, mix(sky, skyDeep, 0.5f));
        }
        d.rect(0, 0, d.width, groundY * 0.35f, withAlpha(sky, 0.4f));
        // ground
        d.rect(0, groundY, d.width, d.height - groundY, mix(base, rgb(0x0E1116), 0.35f));
        d.rect(0, groundY, d.width, 3 * u, rgb(0xFFFFFF, 200));
        // level cells
        int c0 = std::max(0, int(camX) - 1), c1 = std::min(L().width - 1, int(camX + d.width / bs) + 1);
        for (int c = c0; c <= c1; ++c)
            for (int y = 0; y < kRows; ++y) {
                char ch = L().at(c, y);
                float x0 = SX(float(c)), y0 = SY(float(y + 1));
                if (ch == CBlock) {
                    d.rect(x0, y0, bs, bs, rgb(0x0E1116));
                    d.rectOutline(x0, y0, bs, bs, 2.5f * u, rgb(0xFFFFFF, 230));
                    d.rect(x0 + bs * 0.3f, y0 + bs * 0.3f, bs * 0.4f, bs * 0.4f, withAlpha(base, 0.6f));
                } else if (ch == CSpike) {
                    Vec2 a{x0 + bs * 0.08f, y0 + bs}, b{x0 + bs * 0.92f, y0 + bs}, t{x0 + bs * 0.5f, y0 + bs * 0.08f};
                    d.triangle(a, b, t, rgb(0xFFFFFF, 235));
                    d.triangle({a.x + bs * 0.14f, a.y - bs * 0.08f}, {b.x - bs * 0.14f, b.y - bs * 0.08f}, {t.x, t.y + bs * 0.2f}, rgb(0x0E1116));
                } else if (ch == CPad) {
                    d.roundRect(x0 + bs * 0.1f, y0 + bs * 0.75f, bs * 0.8f, bs * 0.25f, bs * 0.1f, pal::yellow);
                } else if (ch == CEnd) {
                    d.rect(x0, SY(float(kRows)), bs * 0.3f, SY(0) - SY(float(kRows)), withAlpha(rgb(0xFFFFFF), 0.5f + 0.3f * std::sin(time_ * 6)));
                }
            }
        // trail + cube
        for (size_t i = 0; i < trail_.size(); ++i) {
            float k = float(i) / trail_.size();
            d.rect(SX(trail_[i].x) - bs * 0.15f * k, SY(trail_[i].y) - bs * 0.15f * k, bs * 0.3f * k, bs * 0.3f * k, withAlpha(rgb(0xFFFFFF), 0.4f * k));
        }
        if (!(r_.dead && deadT_ > 0.05f)) {
            float cx = SX(r_.x + 0.5f), cy = SY(r_.y + 0.5f);
            Vec2 sq[4];
            for (int i = 0; i < 4; ++i) {
                float a = r_.angle + 0.785398f + i * 1.5707963f;
                sq[i] = {cx + std::cos(a) * bs * 0.707f, cy + std::sin(a) * bs * 0.707f};
            }
            d.convexPoly(sq, 4, rgb(0xFFFFFF));
            Vec2 in[4];
            for (int i = 0; i < 4; ++i) in[i] = {cx + (sq[i].x - cx) * 0.62f, cy + (sq[i].y - cy) * 0.62f};
            d.convexPoly(in, 4, pal::yellow);
        } else {
            float k = std::min(1.f, deadT_ / 0.5f);
            for (int i = 0; i < 8; ++i) {
                float a = i * 0.785f;
                d.rect(SX(r_.x + 0.5f) + std::cos(a) * k * bs * 2 - bs * 0.1f, SY(r_.y + 0.5f) + std::sin(a) * k * bs * 2 - bs * 0.1f, bs * 0.2f, bs * 0.2f, withAlpha(pal::yellow, 1 - k));
            }
        }
        // HUD: progress bar + back
        float pw = d.width * 0.4f;
        d.rect((d.width - pw) / 2, 18 * u, pw, 8 * u, rgb(0xFFFFFF, 60));
        d.rect((d.width - pw) / 2, 18 * u, pw * percent() / 100.f, 8 * u, rgb(0xFFFFFF));
        char buf[128]; std::snprintf(buf, sizeof buf, "%d%%  ·  попытка %d", percent(), attempts_);
        d.text(buf, d.width / 2, 32 * u, 13 * u, rgb(0xFFFFFF, 220), Align::Center);
        backR_ = backButtonRect(u);
        d.roundRect(backR_.x, backR_.y, backR_.w, backR_.h, 10 * u, rgb(0x000000, 80));
        float bx = backR_.x + backR_.w / 2, by = backR_.y + backR_.h / 2;
        d.line(bx + 6 * u, by, bx - 6 * u, by, 2.5f * u, rgb(0xFFFFFF));
        d.line(bx - 6 * u, by, bx - 1 * u, by - 5 * u, 2.5f * u, rgb(0xFFFFFF));
        d.line(bx - 6 * u, by, bx - 1 * u, by + 5 * u, 2.5f * u, rgb(0xFFFFFF));
        if (r_.finished) {
            d.rect(0, 0, d.width, d.height, rgb(0x000000, 120));
            d.text("Уровень пройден!", d.width / 2, d.height * 0.38f, 30 * u, rgb(0xFFFFFF), Align::Center);
            std::snprintf(buf, sizeof buf, "Попыток: %d. Нажми, чтобы вернуться", attempts_);
            d.text(buf, d.width / 2, d.height * 0.38f + 48 * u, 15 * u, rgb(0xFFFFFF, 210), Align::Center);
        }
    }

    void input(const InputEvent& e) override {
        if (screen_ == Menu) {
            if (e.type != InputEvent::Up) return;
            if (backR_.contains(e.x, e.y)) { wantsExit = true; return; }
            for (int i = 0; i < int(levels().size()); ++i)
                if (levelR_[i].contains(e.x, e.y)) { level_ = i; attempts_ = 0; restart(); screen_ = Play; holding_ = false; }
            return;
        }
        if (e.type == InputEvent::Down) {
            if (backR_.contains(e.x, e.y)) return;
            if (r_.finished) { screen_ = Menu; return; }
            holding_ = true; holdId_ = e.id;
        } else if ((e.type == InputEvent::Up || e.type == InputEvent::Cancel) && e.id == holdId_) {
            holding_ = false; holdId_ = -1;
            if (e.type == InputEvent::Up && backR_.contains(e.x, e.y)) screen_ = Menu;
        } else if (e.type == InputEvent::Up && backR_.contains(e.x, e.y)) {
            screen_ = Menu;
        }
    }
};

PG_REGISTER_GAME(regDash, "polydash", "Poly Dash", "раннер в один тап", Tier::Flagship, pal::red,
                 [] { return std::unique_ptr<Game>(new PolyDash()); }, false, 4);

} // namespace
} // namespace pg::dash
