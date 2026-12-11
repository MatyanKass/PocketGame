// PocketGames tests: Tower Defense maps, balance and saves.
#include "test.h"
#include "games/td/td_sim.h"
#include "games/td/td_autoplay.h"

using namespace pg;
using namespace pg::td;

TEST(td_maps_have_valid_roads) {
    for (int m = 0; m < int(maps().size()); ++m) {
        Sim s; s.load(m);
        CHECK(s.path.size() > 10);
        Vec2 end = s.path.back();
        CHECK(s.grid[int(end.y)][int(end.x)] == 'E');
        for (int y = 0; y < kMapH; ++y) CHECK(int(s.grid[y].size()) == kMapW);
        // every road cell is on the path (no dead branches)
        int roads = 0;
        for (auto& r : s.grid) for (char c : r) roads += (c == '#' || c == 'S' || c == 'E');
        CHECK(roads == int(s.path.size()));
    }
}

TEST(td_upgrades_are_more_efficient_than_new_towers) {
    for (int k = 0; k < kTowerKinds; ++k) {
        float base = towerDef(k).damage * std::max(0.5f, towerDef(k).rate);
        float perCoin1 = base / towerDef(k).cost;
        const LevelMul& m5 = levelMul(5);
        float perCoin5 = base * m5.dmg * m5.rate / investedCost(k, 5);
        CHECK(perCoin5 > perCoin1 * 1.1f);
    }
}

TEST(td_save_roundtrip_mid_wave) {
    Sim a; a.load(1);
    a.build(Gunner, 3, 1); a.build(Cannon, 6, 3);
    a.startWave();
    for (int i = 0; i < 200; ++i) a.tick();
    Writer w; a.serialize(w);
    Sim b; Reader r(w.buf.data(), w.buf.size());
    CHECK(b.deserialize(r));
    CHECK(b.money == a.money && b.lives == a.lives && b.wave == a.wave);
    CHECK(b.enemies.size() == a.enemies.size());
    CHECK(b.towers.size() == a.towers.size());
    // both continue identically (determinism; projectiles in flight are not saved, so allow small drift)
    for (int i = 0; i < 300; ++i) { a.tick(); b.tick(); }
    CHECK(std::abs(a.money - b.money) < 60);
}

TEST(td_every_map_is_winnable_by_simple_autoplayer) {
    for (int m = 0; m < int(maps().size()); ++m) {
        Sim s; s.load(m);
        AutoPlayer ap;
        int guard = 0;
        while (!s.won && !s.lost && guard++ < 30 * 60 * 60) {
            ap.step(s);
            s.tick();
        }
        std::printf("    map %d %-12s: %s wave %d/%d lives %d money %d towers %zu\n", m, maps()[m].name,
                    s.won ? "WON " : "LOST", s.wave, s.totalWaves, s.lives, s.money, s.towers.size());
        CHECK(s.won);
    }
}

TEST(td_corrupt_save_is_rejected) {
    std::vector<uint8_t> junk = {2, 99, 0, 0, 0, 1, 2, 3};
    Sim s; Reader r(junk.data(), junk.size());
    CHECK(!s.deserialize(r));
}

TEST(td_continuous_damage_not_crushed_by_armor) {
    // a heavily armored enemy next to a laser: armor must apply per second, not per 1/30 s tick
    Sim s; s.load(0);
    s.money = 100000;
    CHECK(s.build(Laser, 3, 2));
    Enemy e; e.def = enemyIndex("hexa", 3); e.id = 999; e.dist = 2.f;
    e.hp = e.maxHp = 1e6f;
    Vec2 p = s.posAt(e.dist, &e.angle); e.x = p.x; e.y = p.y;
    s.enemies.push_back(e);
    for (int i = 0; i < 60; ++i) s.tick();
    float lost = 1e6f - s.enemies[0].hp;
    std::printf("    laser vs armor %.0f: %.0f damage in 2 s\n", enemyDefs()[e.def].armor, lost);
    CHECK(lost > 30);
}

TEST(td_rejects_out_of_range_wave_in_save) {
    Sim a; a.load(0);
    Writer w; a.serialize(w);
    // wave is the 4th i32 after schema byte: offset 1 + 4*3
    w.buf[13] = 0xFF; w.buf[14] = 0xFF; w.buf[15] = 0xFF; w.buf[16] = 0xFF;
    Sim b; Reader r(w.buf.data(), w.buf.size());
    CHECK(!b.deserialize(r));
}
