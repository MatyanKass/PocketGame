// PocketGames — "rea-box lite" sandbox simulation. Copyright (c) 2026 MatyanKass. Apache-2.0.
// A falling-sand cellular automaton: powders, liquids, gases, fire, temperature with phase changes,
// table-driven reactions, and Wireworld-style electricity on conductive cells.
#pragma once
#include "../../core/base.h"
#include "../../core/save.h"
#include <vector>

namespace pg::sandbox {

enum Mat : uint8_t {
    Empty, Wall, Stone, Sand, Gravel, Dirt, Snow, Salt, Powder, Ash, Uranium,
    Water, SaltWater, Oil, Lava, Acid, LiquidN2,
    Steam, Smoke, Hydrogen, Methane, Nitrogen,
    Fire,
    Wood, Metal, Glass, Ice, Cloth, Battery, Lamp, Heater, Xray,
    kMatCount
};

enum Kind : uint8_t { KEmpty, KStatic, KPowder, KLiquid, KGas, KFire };

struct MatDef {
    const char* name;
    Kind kind;
    Color color;
    uint8_t colorVar;     // random brightness variation
    float density;        // heavier sinks through lighter fluids
    float conduct;        // heat conductivity 0..1
    float spawnTemp;      // temperature when painted (°C)
    // phase changes: above `hot` -> hotTo, below `cold` -> coldTo (Empty means "none")
    float hot; Mat hotTo;
    float cold; Mat coldTo;
    float ignite;         // >0: burns when hotter than this
    bool explosive;
    bool conductive;      // electricity
    uint8_t life;         // ticks for fire/smoke/steam-like (0 = infinite)
    int category;         // palette tab
};
const MatDef& def(Mat m);

constexpr float kAmbient = 20.f;

class Sim {
public:
    int w = 0, h = 0;
    std::vector<uint8_t> mat, var, life, charge, lit;
    std::vector<uint32_t> stamp; // frame number of the last move: a cell moves at most once per step
    std::vector<float> temp;
    Rng rng{777};
    uint32_t frame = 0;

    void resize(int W, int H);
    void clear();
    int idx(int x, int y) const { return y * w + x; }
    bool in(int x, int y) const { return x >= 0 && y >= 0 && x < w && y < h; }
    void set(int x, int y, Mat m);
    void paint(int cx, int cy, int r, Mat m);
    void heat(int cx, int cy, int r, float dt);
    void spark(int cx, int cy, int r);
    void step();
    int count(Mat m) const;

    void serialize(Writer& wr) const;
    bool deserialize(Reader& rd);

private:
    void swapCells(int a, int b);
    bool tryMove(int i, int x, int y, int nx, int ny);
    void updatePowder(int x, int y);
    void updateLiquid(int x, int y, int disp);
    void updateGas(int x, int y);
    void updateFire(int x, int y);
    void reactions(int x, int y);
    void thermal();
    void electricity();
    void explode(int cx, int cy, int r);
};

} // namespace pg::sandbox
