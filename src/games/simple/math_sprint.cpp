// PocketGames — "Быстрый счёт": solve as many examples as you can in 60 seconds. Copyright (c) 2026 MatyanKass. Apache-2.0.
#include "../../core/game.h"
#include <cstdio>

namespace pg {
namespace {

class MathSprint : public Game {
    enum State { Ready, Run, Over } st_ = Ready;
    int a_ = 0, b_ = 0, op_ = 0, answer_ = 0, opts_[4] = {};
    int score_ = 0, best_ = 0, streak_ = 0;
    float timeLeft_ = 60, flash_ = 0, lockout_ = 0; bool lastOk_ = true;
    Rng rng_{0x5EED};
    Rect backR_, startR_, optR_[4];

    void next() {
        int lvl = std::min(10, score_ / 5);
        op_ = rng_.range(lvl < 2 ? 2 : (lvl < 5 ? 3 : 4));
        int hi = 10 + lvl * 8;
        if (op_ == 0) { a_ = 1 + rng_.range(hi); b_ = 1 + rng_.range(hi); answer_ = a_ + b_; }
        else if (op_ == 1) { a_ = 1 + rng_.range(hi); b_ = 1 + rng_.range(a_); answer_ = a_ - b_; }
        else if (op_ == 2) { a_ = 2 + rng_.range(4 + lvl); b_ = 2 + rng_.range(8); answer_ = a_ * b_; }
        else { b_ = 2 + rng_.range(8); answer_ = 2 + rng_.range(4 + lvl); a_ = answer_ * b_; }
        int right = rng_.range(4);
        for (int i = 0; i < 4; ++i) {
            if (i == right) { opts_[i] = answer_; continue; }
            int v;
            bool dup;
            do {
                v = answer_ + (rng_.range(2) ? 1 : -1) * (1 + rng_.range(op_ >= 2 ? 12 : 6));
                dup = v < 0 || v == answer_;
                for (int k = 0; k < i; ++k) dup = dup || opts_[k] == v;
            } while (dup);
            opts_[i] = v;
        }
    }

public:
    void start(const std::vector<uint8_t>* save) override {
        if (save) { Reader r(save->data(), save->size()); if (r.u8() == 1) best_ = std::max(0, r.i32()); }
    }
    void serialize(Writer& w) override { w.u8(1); w.i32(best_); }
    void update(float dt) override {
        flash_ = std::max(0.f, flash_ - dt * 3);
        lockout_ = std::max(0.f, lockout_ - dt);
        if (st_ != Run) return;
        timeLeft_ -= dt;
        if (timeLeft_ <= 0) { timeLeft_ = 0; st_ = Over; best_ = std::max(best_, score_); lockout_ = 0.8f; }
    }
    void render(DrawList& d) override {
        float u = ui;
        d.clear(pal::bg);
        char buf[64];
        std::snprintf(buf, sizeof buf, "Рекорд %d", best_);
        drawTopBar(d, u, "Быстрый счёт", buf);
        backR_ = backButtonRect(u);
        float cx = d.width / 2;
        if (st_ != Run) {
            d.text(st_ == Over ? "Время вышло" : "60 секунд, сколько успеешь?", cx, d.height * 0.3f, 20 * u, pal::ink, Align::Center);
            if (st_ == Over) { std::snprintf(buf, sizeof buf, "Решено: %d", score_); d.text(buf, cx, d.height * 0.3f + 36 * u, 16 * u, pal::inkSoft, Align::Center); }
            startR_ = {cx - 110 * u, d.height * 0.55f, 220 * u, 52 * u};
            drawButton(d, startR_, st_ == Over ? "Ещё раз" : "Старт", u, pal::blue, rgb(0xFFFFFF));
            return;
        }
        // timer bar
        d.rect(0, 56 * u, d.width, 6 * u, pal::line);
        d.rect(0, 56 * u, d.width * timeLeft_ / 60.f, 6 * u, timeLeft_ > 10 ? pal::green : pal::red);
        const char* ops[4] = {"+", "−", "×", ":"};
        std::snprintf(buf, sizeof buf, "%d %s %d = ?", a_, op_ == 1 ? "-" : ops[op_], b_);
        Color qc = flash_ > 0 ? mix(pal::ink, lastOk_ ? pal::green : pal::red, flash_) : pal::ink;
        d.text(buf, cx, d.height * 0.22f, 40 * u, qc, Align::Center);
        std::snprintf(buf, sizeof buf, "Решено %d · серия %d", score_, streak_);
        d.text(buf, cx, d.height * 0.22f + 56 * u, 14 * u, pal::inkSoft, Align::Center);
        float bw = std::min(170 * u, (d.width - 60 * u) / 2), bh = 64 * u, gy = d.height * 0.52f;
        for (int i = 0; i < 4; ++i) {
            optR_[i] = {cx - bw - 8 * u + (i % 2) * (bw + 16 * u), gy + (i / 2) * (bh + 14 * u), bw, bh};
            drawButton(d, optR_[i], std::to_string(opts_[i]), u, pal::panel, pal::ink);
        }
    }
    void input(const InputEvent& e) override {
        if (e.type != InputEvent::Up) return;
        if (backR_.contains(e.x, e.y)) { wantsExit = true; return; }
        if (st_ != Run) {
            if (lockout_ <= 0 && startR_.contains(e.x, e.y)) { st_ = Run; score_ = 0; streak_ = 0; timeLeft_ = 60; next(); }
            return;
        }
        for (int i = 0; i < 4; ++i)
            if (optR_[i].contains(e.x, e.y)) {
                lastOk_ = opts_[i] == answer_; flash_ = 1;
                if (lastOk_) { ++score_; ++streak_; if (streak_ % 5 == 0) timeLeft_ = std::min(60.f, timeLeft_ + 3); }
                else { streak_ = 0; timeLeft_ -= 3; }
                next();
                return;
            }
    }
};

PG_REGISTER_GAME(regMath, "math", "Быстрый счёт", "примеры на время", Tier::Simple, pal::blue,
                 [] { return std::unique_ptr<Game>(new MathSprint()); }, false, 1);

} // namespace
} // namespace pg
