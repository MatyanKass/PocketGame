// PocketGames — sandbox UI. Copyright (c) 2026 MatyanKass. Apache-2.0.
#pragma once
#include "../../core/game.h"
#include "sandbox_sim.h"

namespace pg::sandbox {

enum Tool { TMat, TErase, THeat, TCool, TSpark };

class SandboxGame : public Game {
public:
    void start(const std::vector<uint8_t>* save) override;
    void update(float dt) override;
    void render(DrawList& d) override;
    void input(const InputEvent& e) override;
    void serialize(Writer& w) override;
    void loadDemo(int n);
    Sim& sim() { return sim_; }

private:
    struct Hit { Rect r; int action; int arg; };
    void buildImage();
    void applyAt(int gx, int gy);
    bool toGrid(float x, float y, int& gx, int& gy) const;

    Sim sim_;
    Image img_;
    bool paused_ = false;
    int speed_ = 1;      // steps per frame
    int view_ = 0;       // 0 normal, 1 heat
    int tab_ = 0;        // palette tab (0..4 materials, 5 tools)
    Mat brush_ = Sand;
    Tool tool_ = TMat;
    int radius_ = 3;
    float acc_ = 0;
    bool painting_ = false; int lastGx_ = -1, lastGy_ = -1;
    Rect canvas_;
    std::vector<Hit> hits_;
};

} // namespace pg::sandbox
