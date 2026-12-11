// PocketGames — Poly Dash physics and levels. Copyright (c) 2026 MatyanKass. Apache-2.0.
#include "polydash_sim.h"
#include <set>
#include <tuple>

namespace pg::dash {

namespace {
// Level builder: a sequence of small hand-made "pieces" separated by runs of flat ground.
struct Builder {
    std::vector<std::string> rows = std::vector<std::string>(kRows);
    void flat(int n) { for (auto& r : rows) r.append(size_t(n), CEmpty); }
    // a piece is given top row first, like it looks on screen
    void piece(std::initializer_list<const char*> topToBottom) {
        std::vector<std::string> p(topToBottom.begin(), topToBottom.end());
        size_t w = p[0].size();
        for (int y = 0; y < kRows; ++y) {
            int pi = int(p.size()) - 1 - y;
            rows[y] += (pi >= 0) ? p[pi] : std::string(w, CEmpty);
        }
    }
    Level done(const char* name, Color c) {
        flat(6);
        for (auto& r : rows) r += CEnd;
        flat(8);
        Level L; L.name = name; L.color = c; L.rows = rows; L.width = int(rows[0].size());
        return L;
    }
};

std::vector<Level> build() {
    std::vector<Level> out;
    { // 1: spikes and steps
        Builder b; b.flat(14);
        b.piece({"^"}); b.flat(10);
        b.piece({"^^"}); b.flat(10);
        b.piece({"#"}); b.flat(4); b.piece({"#"}); b.flat(8);
        b.piece({".##", "###"}); b.flat(8);
        b.piece({"^"}); b.flat(6); b.piece({"^"}); b.flat(10);
        b.piece({"......#", "...####", "#######"}); b.flat(8);
        b.piece({"^^"}); b.flat(9); b.piece({"^^^"}); b.flat(10);
        b.piece({"o"}); b.flat(1); b.piece({"...", "...", "###"}); b.flat(10);
        b.piece({"^"}); b.flat(5); b.piece({"^"}); b.flat(5); b.piece({"^^"}); b.flat(10);
        out.push_back(b.done("Начало", pal::blue));
    }
    { // 2: platforms over spikes
        Builder b; b.flat(14);
        b.piece({"....", "....", "###.", "^^^^"}); b.flat(10);
        b.piece({".....###", ".....###", "###.....", "........"}); b.flat(8);
        b.piece({"^^^"}); b.flat(10);
        b.piece({"#..#..#"}); b.flat(8);
        b.piece({"........###", "....###....", "###........", "^^^^^^^^^^^"}); b.flat(9);
        b.piece({"o..^^^^..."}); b.flat(10);
        b.piece({"^.^.^"}); b.flat(10);
        b.piece({"##", "##"}); b.flat(6); b.piece({"^^"}); b.flat(10);
        out.push_back(b.done("Платформы", pal::violet));
    }
    { // 3: faster rhythm
        Builder b; b.flat(14);
        for (int i = 0; i < 4; ++i) { b.piece({"^"}); b.flat(6); }
        b.flat(4);
        b.piece({".....#", "...###", ".#####", "######"}); b.flat(8);
        b.piece({"^^^"}); b.flat(8); b.piece({"^^^"}); b.flat(10);
        b.piece({"o..", "^^^"}); b.flat(1); b.piece({"..", "..", "##"}); b.flat(9);
        b.piece({"....###....", "...........", "###.....###", "^^^^^^^^^^^"}); b.flat(9);
        for (int i = 0; i < 3; ++i) { b.piece({"##"}); b.flat(5); }
        b.flat(4);
        b.piece({"^^"}); b.flat(7); b.piece({"^"}); b.flat(4); b.piece({"^^"}); b.flat(10);
        out.push_back(b.done("Ритм", pal::red));
    }
    return out;
}

bool solidAt(const Level& L, int x, int y) { return y < 0 || L.at(x, y) == CBlock; }
}

const std::vector<Level>& levels() { static std::vector<Level> l = build(); return l; }

void Runner::step(const Level& L, bool hold) {
    if (dead || finished) return;
    if (onGround && hold) { vy = kJump; onGround = false; }
    // horizontal move + side collision with blocks
    float nx = x + kSpeed * kStep;
    int frontCol = int(std::floor(nx + 0.999f));
    int y0 = int(std::floor(y + 0.02f)), y1 = int(std::floor(y + 0.98f));
    for (int yy = y0; yy <= y1; ++yy)
        if (L.at(frontCol, yy) == CBlock) { dead = true; return; }
    x = nx;
    // vertical
    vy -= kGravity * kStep;
    float ny = y + vy * kStep;
    int c0 = int(std::floor(x + 0.02f)), c1 = int(std::floor(x + 0.98f));
    onGround = false;
    if (vy <= 0) {
        int below = int(std::floor(ny));
        bool hit = false;
        for (int c = c0; c <= c1; ++c) hit = hit || solidAt(L, c, below);
        if (hit && below + 1 <= y + 0.35f) { ny = float(below + 1); vy = 0; onGround = true; }
    } else {
        int above = int(std::floor(ny + 1.f));
        for (int c = c0; c <= c1; ++c) if (solidAt(L, c, above) && above < kRows) { dead = true; return; } // bonk
    }
    y = ny;
    // spikes (smaller hit box) and pads
    for (int c = c0; c <= c1; ++c) {
        for (int yy = int(std::floor(y)) - 1; yy <= int(std::floor(y)) + 1; ++yy) {
            char ch = L.at(c, yy);
            if (ch == CSpike) {
                float sx = c + 0.3f, sw = 0.4f, sy = float(yy), sh = 0.55f;
                if (x + 0.85f > sx && x + 0.15f < sx + sw && y + 0.85f > sy && y + 0.1f < sy + sh) { dead = true; return; }
            } else if (ch == CPad && onGround && int(std::floor(y + 0.01f)) == yy) {
                vy = kPadJump; onGround = false;
            }
        }
        if (L.at(c, 0) == CEnd) finished = true;
    }
    if (onGround) {
        float target = std::round(angle / 1.5707963f) * 1.5707963f;
        angle += (target - angle) * 0.4f;
    } else {
        angle -= 7.2f * kStep;
    }
    if (y < -2) dead = true;
}

// Depth-first search over "jump now / don't jump" decisions, taken only while on the ground.
// States are memoized by (tick, y) so the search stays small.
bool solvable(const Level& L, int* bestColumn) {
    struct S { Runner r; int tick; };
    std::vector<S> stack{{Runner{}, 0}};
    std::set<std::pair<int, int>> seen;
    int best = 0;
    while (!stack.empty()) {
        S s = stack.back(); stack.pop_back();
        // run until the next decision point
        while (!s.r.dead && !s.r.finished && !s.r.onGround) { s.r.step(L, false); ++s.tick; }
        best = std::max(best, int(s.r.x));
        if (s.r.finished) { if (bestColumn) *bestColumn = best; return true; }
        if (s.r.dead) continue;
        auto key = std::make_pair(s.tick, int(s.r.y * 8));
        if (!seen.insert(key).second) continue;
        S a = s; a.r.step(L, true); ++a.tick;      // jump
        S b = s; b.r.step(L, false); ++b.tick;     // keep running
        stack.push_back(a); stack.push_back(b);
    }
    if (bestColumn) *bestColumn = best;
    return false;
}

} // namespace pg::dash
