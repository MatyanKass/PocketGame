// PocketGames — Poly Dash: a one-button auto-runner (jump over spikes, land on blocks).
// Copyright (c) 2026 MatyanKass. Apache-2.0.
#pragma once
#include "../../core/base.h"
#include <string>
#include <vector>

namespace pg::dash {

constexpr float kStep = 1.f / 120.f;   // fixed physics step
constexpr float kSpeed = 8.4f;          // blocks per second
constexpr float kGravity = 78.f;
constexpr float kJump = 21.f;           // ~2.8 blocks high, ~0.54 s in the air
constexpr float kPadJump = 30.f;        // yellow pad: higher jump
constexpr int kRows = 9;                // level height in blocks (row 0 = just above the ground)

enum Cell : char { CEmpty = '.', CBlock = '#', CSpike = '^', CPad = 'o', CEnd = '|' };

struct Level {
    std::string name;
    Color color;
    int width = 0;
    std::vector<std::string> rows; // rows[0] is the bottom row; each row has `width` chars
    char at(int x, int y) const { return (x < 0 || y < 0 || x >= width || y >= kRows) ? char(CEmpty) : rows[y][x]; }
};
const std::vector<Level>& levels();

struct Runner {
    float x = 0, y = 0, vy = 0;   // x,y = bottom-left corner of the 1x1 cube
    bool onGround = true, dead = false, finished = false;
    float angle = 0;
    void step(const Level& L, bool holdJump);
};

// For tests: can a perfect player finish the level? (search over jump timings)
bool solvable(const Level& L, int* bestColumn = nullptr);

} // namespace pg::dash
