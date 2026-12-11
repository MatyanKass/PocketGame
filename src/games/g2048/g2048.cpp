// PocketGames — 2048 (sliding tiles). Copyright (c) 2026 MatyanKass. Apache-2.0.
#include "../../core/game.h"

namespace pg {
namespace {

class G2048 : public Game {
    int b_[4][4] = {}, undo_[4][4] = {};
    int score_ = 0, undoScore_ = 0, best_ = 0;
    bool canUndo_ = false, over_ = false;
    Rng rng_{uint64_t(0x2048)};
    float downX_ = 0, downY_ = 0; bool down_ = false;
    Rect backR_, newR_, undoR_;
    float anim_ = 1;

    void addTile() {
        int empty[16][2], n = 0;
        for (int y = 0; y < 4; ++y) for (int x = 0; x < 4; ++x) if (!b_[y][x]) { empty[n][0] = x; empty[n][1] = y; ++n; }
        if (!n) return;
        int k = rng_.range(n);
        b_[empty[k][1]][empty[k][0]] = rng_.chance(0.9f) ? 2 : 4;
    }
    bool movesLeft() const {
        for (int y = 0; y < 4; ++y) for (int x = 0; x < 4; ++x) {
            if (!b_[y][x]) return true;
            if (x < 3 && b_[y][x] == b_[y][x + 1]) return true;
            if (y < 3 && b_[y][x] == b_[y + 1][x]) return true;
        }
        return false;
    }
    // dir: 0 left 1 right 2 up 3 down
    bool slide(int dir) {
        int prev[4][4]; std::memcpy(prev, b_, sizeof b_);
        int ps = score_;
        bool moved = false;
        for (int line = 0; line < 4; ++line) {
            int v[4], n = 0;
            for (int i = 0; i < 4; ++i) {
                int x, y; cell(dir, line, i, x, y);
                if (b_[y][x]) v[n++] = b_[y][x];
            }
            int out[4] = {0, 0, 0, 0}, m = 0;
            for (int i = 0; i < n; ++i) {
                if (i + 1 < n && v[i] == v[i + 1]) { out[m++] = v[i] * 2; score_ += v[i] * 2; ++i; }
                else out[m++] = v[i];
            }
            for (int i = 0; i < 4; ++i) {
                int x, y; cell(dir, line, i, x, y);
                if (b_[y][x] != out[i]) moved = true;
                b_[y][x] = out[i];
            }
        }
        if (moved) { std::memcpy(undo_, prev, sizeof b_); undoScore_ = ps; canUndo_ = true; addTile(); anim_ = 0; }
        best_ = std::max(best_, score_);
        over_ = !movesLeft();
        return moved;
    }
    static void cell(int dir, int line, int i, int& x, int& y) {
        switch (dir) {
            case 0: x = i; y = line; break;
            case 1: x = 3 - i; y = line; break;
            case 2: x = line; y = i; break;
            default: x = line; y = 3 - i; break;
        }
    }
    void reset() { std::memset(b_, 0, sizeof b_); score_ = 0; over_ = false; canUndo_ = false; addTile(); addTile(); }
    static Color tileColor(int v) {
        static const Color c[] = {rgb(0xEEE7DA), rgb(0xEDE0C8), rgb(0xF2B179), rgb(0xF59563), rgb(0xF67C5F), rgb(0xF65E3B),
                                  rgb(0xEDCF72), rgb(0xEDCC61), rgb(0xEDC850), rgb(0xEDC53F), rgb(0xEDC22E), rgb(0x3C3A32)};
        int k = 0; while (v > 2 && k < 11) { v >>= 1; ++k; }
        return c[k];
    }

public:
    void start(const std::vector<uint8_t>* save) override {
        reset();
        if (!save) return;
        Reader r(save->data(), save->size());
        if (r.u8() != 1) return;
        best_ = r.i32(); score_ = r.i32();
        for (auto& row : b_) for (int& v : row) { v = r.i32(); if (v < 0 || v > (1 << 20)) v = 0; }
        if (!r.ok()) reset();
        over_ = !movesLeft();
    }
    void serialize(Writer& w) override {
        w.u8(1); w.i32(best_); w.i32(score_);
        for (auto& row : b_) for (int v : row) w.i32(v);
    }
    void update(float dt) override { anim_ = std::min(1.f, anim_ + dt * 8); }
    void render(DrawList& d) override {
        float u = ui;
        d.clear(pal::bg);
        drawTopBar(d, u, "2048", "Рекорд " + std::to_string(best_));
        backR_ = backButtonRect(u);
        float top = 64 * u, avail = std::min(d.width - 32 * u, d.height - top - 72 * u);
        float size = avail, gap = size * 0.03f, cs = (size - gap * 5) / 4;
        float ox = (d.width - size) / 2, oy = top + 56 * u;
        if (d.width > d.height) { ox = d.width / 2 - size / 2; oy = top + 8 * u; size = std::min(size, d.height - oy - 12 * u); cs = (size - gap * 5) / 4; }
        // score + buttons
        float sx = 16 * u, sy = top;
        if (d.width > d.height) { sx = 24 * u; sy = top + 16 * u; }
        d.text("Счёт", sx, sy, 13 * u, pal::inkSoft);
        d.text(std::to_string(score_), sx, sy + 18 * u, 26 * u, pal::ink);
        newR_ = {d.width > d.height ? sx : d.width - 232 * u, d.width > d.height ? sy + 70 * u : top, 104 * u, 40 * u};
        undoR_ = {d.width > d.height ? sx : d.width - 120 * u, d.width > d.height ? sy + 120 * u : top, 104 * u, 40 * u};
        drawButton(d, newR_, "Заново", u, pal::panel, pal::ink);
        drawButton(d, undoR_, "Отмена", u, pal::panel, pal::ink, canUndo_);
        d.roundRect(ox, oy, size, size, 12 * u, rgb(0xBBADA0));
        for (int y = 0; y < 4; ++y) for (int x = 0; x < 4; ++x) {
            float tx = ox + gap + x * (cs + gap), ty = oy + gap + y * (cs + gap);
            int v = b_[y][x];
            d.roundRect(tx, ty, cs, cs, 8 * u, v ? tileColor(v) : rgb(0xCDC1B4));
            if (v) {
                std::string s = std::to_string(v);
                float fs = cs * (s.size() <= 2 ? 0.42f : s.size() == 3 ? 0.34f : 0.27f);
                d.text(s, tx + cs / 2, ty + (cs - DrawList::lineHeight(fs)) / 2, fs, v <= 4 ? rgb(0x776E65) : rgb(0xFFFFFF), Align::Center);
            }
        }
        if (over_) {
            d.roundRect(ox, oy, size, size, 12 * u, rgb(0xFFFFFF, 170));
            d.text("Ходов нет", ox + size / 2, oy + size / 2 - 20 * u, 26 * u, pal::ink, Align::Center);
        }
    }
    void input(const InputEvent& e) override {
        if (e.type == InputEvent::Down) { down_ = true; downX_ = e.x; downY_ = e.y; return; }
        if (e.type != InputEvent::Up || !down_) return;
        down_ = false;
        float dx = e.x - downX_, dy = e.y - downY_;
        if (std::fabs(dx) < 24 * ui && std::fabs(dy) < 24 * ui) {
            if (backR_.contains(e.x, e.y)) wantsExit = true;
            else if (newR_.contains(e.x, e.y)) reset();
            else if (undoR_.contains(e.x, e.y) && canUndo_) { std::memcpy(b_, undo_, sizeof b_); score_ = undoScore_; canUndo_ = false; over_ = false; }
            return;
        }
        if (std::fabs(dx) > std::fabs(dy)) slide(dx < 0 ? 0 : 1); else slide(dy < 0 ? 2 : 3);
    }
};

PG_REGISTER_GAME(reg2048, "2048", "2048", "складывай плитки", Tier::Polished, rgb(0xEDC850),
                 [] { return std::unique_ptr<Game>(new G2048()); }, false, 1);

} // namespace
} // namespace pg
