// PocketGames — a simple TD bot. Used by balance tests ("is every map winnable?") and demo screenshots.
#pragma once
#include "td_sim.h"

namespace pg::td {

inline bool towerUnlocked(int kind, int mapIndex) { return towerDef(kind).unlockLevel <= mapIndex; }

struct AutoPlayer {
    int built = 0;

    static int coverage(const Sim& s, int cx, int cy, float range) {
        int n = 0;
        for (float d = 0; d < s.totalPath(); d += 0.5f) {
            Vec2 p = s.posAt(d);
            float dx = p.x - (cx + 0.5f), dy = p.y - (cy + 0.5f);
            n += dx * dx + dy * dy <= range * range;
        }
        return n;
    }

    bool buildBest(Sim& s, int kind) {
        int best = -1, bx = 0, by = 0;
        for (int y = 0; y < kMapH; ++y)
            for (int x = 0; x < kMapW; ++x) {
                if (!s.canBuild(x, y)) continue;
                int c = coverage(s, x, y, towerDef(kind).range);
                if (c > best) { best = c; bx = x; by = y; }
            }
        return best > 0 && s.build(kind, bx, by);
    }

    void spend(Sim& s) {
        static const int order[] = {Gunner, Cannon, Gunner, Frost, Sniper, Laser, Rocket, Tesla, Flamer, Cannon};
        for (int guard = 0; guard < 20; ++guard) {
            // prefer upgrades once we have a few towers (they are more efficient per coin)
            int cheapest = -1, cheapestCost = 1 << 30;
            for (size_t i = 0; i < s.towers.size(); ++i) {
                const Tower& t = s.towers[i];
                if (t.level >= kMaxLevel) continue;
                int c = upgradeCost(t.kind, t.level + 1);
                if (c < cheapestCost) { cheapestCost = c; cheapest = int(i); }
            }
            int kind = order[built % 10];
            while (!towerUnlocked(kind, s.map)) kind = (kind + kTowerKinds - 1) % kTowerKinds;
            bool wantNew = s.towers.size() < 3 || (cheapest < 0) || (built % 3 == 0 && s.towers.size() < 16);
            if (wantNew && s.money >= towerDef(kind).cost) { if (buildBest(s, kind)) { ++built; continue; } }
            if (cheapest >= 0 && s.money >= cheapestCost) { s.upgrade(cheapest); if (!wantNew) ++built; continue; }
            break;
        }
    }

    void step(Sim& s) {
        if (!s.waveActive()) { spend(s); s.startWave(); }
        else if (s.ticks % 60 == 0) spend(s);
    }
};

} // namespace pg::td
