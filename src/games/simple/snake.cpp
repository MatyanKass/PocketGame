// PocketGames — Snake. Swipe to turn. Copyright (c) 2026 MatyanKass. Apache-2.0.
#include "../../core/game.h"
#include <deque>

namespace pg {
namespace {

class Snake : public Game {
    static constexpr int W = 24, H = 14;
    std::deque<std::pair<int, int>> body_;
    int dir_ = 0, nextDir_ = 0; // 0 right 1 down 2 left 3 up
    std::deque<int> turns_;      // queued swipes (so two quick swipes both count)
    int fx_ = 0, fy_ = 0, score_ = 0, best_ = 0;
    float acc_ = 0; bool dead_ = false, started_ = false;
    Rng rng_{0x5A4E};
    float downX_ = 0, downY_ = 0; bool down_ = false;
    Rect backR_;

    void reset() {
        body_.clear();
        for (int i = 0; i < 4; ++i) body_.push_front({4 + i, H / 2});
        dir_ = nextDir_ = 0; turns_.clear(); score_ = 0; dead_ = false; started_ = false; acc_ = 0;
        food();
    }
    void food() {
        for (int tries = 0; tries < 1000; ++tries) {
            fx_ = rng_.range(W); fy_ = rng_.range(H);
            bool hit = false;
            for (auto& p : body_) hit = hit || (p.first == fx_ && p.second == fy_);
            if (!hit) return;
        }
    }
    void stepSnake() {
        while (!turns_.empty()) { int t = turns_.front(); turns_.pop_front(); if (t != dir_ && (t + 2) % 4 != dir_) { dir_ = t; break; } }
        const int dx[4] = {1, 0, -1, 0}, dy[4] = {0, 1, 0, -1};
        int nx = body_.front().first + dx[dir_], ny = body_.front().second + dy[dir_];
        bool grow = nx == fx_ && ny == fy_;
        if (nx < 0 || ny < 0 || nx >= W || ny >= H) { dead_ = true; return; }
        for (size_t i = 0; i + (grow ? 0 : 1) < body_.size(); ++i)
            if (body_[i].first == nx && body_[i].second == ny) { dead_ = true; return; }
        body_.push_front({nx, ny});
        if (grow) { ++score_; best_ = std::max(best_, score_); food(); }
        else body_.pop_back();
    }

public:
    void start(const std::vector<uint8_t>* save) override {
        reset();
        if (save) { Reader r(save->data(), save->size()); if (r.u8() == 1) best_ = std::max(0, r.i32()); }
    }
    void serialize(Writer& w) override { w.u8(1); w.i32(best_); }
    void update(float dt) override {
        if (dead_ || !started_) return;
        acc_ += dt;
        float period = std::max(0.06f, 0.16f - score_ * 0.003f);
        while (acc_ >= period && !dead_) { acc_ -= period; stepSnake(); }
    }
    void render(DrawList& d) override {
        float u = ui;
        d.clear(pal::bg);
        drawTopBar(d, u, "Змейка", "Счёт " + std::to_string(score_) + " · рекорд " + std::to_string(best_));
        backR_ = backButtonRect(u);
        float top = 64 * u, cs = std::min((d.width - 24 * u) / W, (d.height - top - 12 * u) / H);
        float ox = (d.width - cs * W) / 2, oy = top + (d.height - top - 12 * u - cs * H) / 2;
        d.roundRect(ox - 4 * u, oy - 4 * u, cs * W + 8 * u, cs * H + 8 * u, 10 * u, pal::line);
        d.rect(ox, oy, cs * W, cs * H, pal::panel);
        d.circle(ox + (fx_ + 0.5f) * cs, oy + (fy_ + 0.5f) * cs, cs * 0.36f, pal::red);
        for (size_t i = 0; i < body_.size(); ++i) {
            float k = float(i) / std::max<size_t>(1, body_.size());
            Color c = mix(pal::green, rgb(0x2E7D4F), k);
            d.roundRect(ox + body_[i].first * cs + cs * 0.06f, oy + body_[i].second * cs + cs * 0.06f, cs * 0.88f, cs * 0.88f, cs * 0.25f, c);
        }
        if (!started_ || dead_)
            d.text(dead_ ? "Конец. Нажми, чтобы начать заново" : "Проведи пальцем, чтобы начать", d.width / 2, oy + cs * H / 2 - 10 * u,
                   16 * u, pal::ink, Align::Center);
    }
    void input(const InputEvent& e) override {
        if (e.type == InputEvent::Down) { down_ = true; downX_ = e.x; downY_ = e.y; return; }
        if (e.type != InputEvent::Up || !down_) return;
        down_ = false;
        if (backR_.contains(e.x, e.y)) { wantsExit = true; return; }
        float dx = e.x - downX_, dy = e.y - downY_;
        if (dead_) { reset(); return; }
        if (std::fabs(dx) < 20 * ui && std::fabs(dy) < 20 * ui) return;
        nextDir_ = std::fabs(dx) > std::fabs(dy) ? (dx > 0 ? 0 : 2) : (dy > 0 ? 1 : 3);
        if (turns_.size() < 2) turns_.push_back(nextDir_);
        started_ = true;
    }
};

PG_REGISTER_GAME(regSnake, "snake", "Змейка", "классика", Tier::Simple, pal::green,
                 [] { return std::unique_ptr<Game>(new Snake()); }, false, 2);

} // namespace
} // namespace pg
