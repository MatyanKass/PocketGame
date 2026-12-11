// PocketGames — Tower Defense simulation (no rendering). Copyright (c) 2026 MatyanKass. Apache-2.0.
// Fixed 30 Hz tick, deterministic: the same map + the same player actions give the same result.
#pragma once
#include "../../core/base.h"
#include "../../core/save.h"
#include <string>
#include <vector>

namespace pg::td {

constexpr float kTick = 1.f / 30.f;
constexpr int kMaxLevel = 5;

enum TowerKind { Gunner, Cannon, Frost, Sniper, Laser, Rocket, Tesla, Flamer, kTowerKinds };

struct TowerDef {
    const char* name;
    const char* role;
    Color color;
    int cost;
    float range;       // in cells
    float damage;      // per hit (or per second for beam/flame)
    float rate;        // shots per second (0 = continuous)
    float splash;      // radius in cells, 0 = single target
    float slow;        // 0..1 speed reduction
    int chain;         // extra targets for tesla
    bool hitsAir;
    bool pierceArmor;
    float projSpeed;   // cells/s, 0 = instant
    int unlockLevel;   // campaign level index where it becomes available
};
const TowerDef& towerDef(int kind);

// Upgrades are deliberately a bit more cost-efficient than building a new tower:
// damage-per-coin of a fully upgraded tower is ~20% higher than of a fresh one.
struct LevelMul { float dmg, rate, range; float costFrac; };
const LevelMul& levelMul(int level); // level 1..5; costFrac = cost of reaching this level / base cost
int upgradeCost(int kind, int toLevel);
int investedCost(int kind, int level);

enum EnemyFlag : uint32_t { FFlying = 1, FRegen = 2, FSplit = 4, FShield = 8, FStealth = 16, FBoss = 32, FSmall = 64 };

struct EnemyDef {
    std::string name;
    int sides;          // 0 = circle, 3 = triangle ...
    float hp, speed, armor;
    int reward;
    uint32_t flags;
    float size;         // radius in cells
    Color color;
    int tier;
    int leak;           // lives lost when it reaches the base
};
const std::vector<EnemyDef>& enemyDefs();
int enemyIndex(const char* archetype, int tier);

struct MapDef {
    const char* name;
    int waves;
    int startMoney;
    const char* rows[9]; // 16 x 9: S start, E base, # road, . free, x rock, ~ water, t tree
};
constexpr int kMapW = 16, kMapH = 9;
const std::vector<MapDef>& maps();

struct Enemy {
    int def = 0;
    uint32_t id = 0;
    float dist = 0;      // distance travelled along the path (cells)
    float hp = 0, maxHp = 0, shield = 0;
    float slowT = 0, slowF = 0, burnT = 0, burnDps = 0;
    float x = 0, y = 0, angle = 0; // derived, in cell units
    bool alive = true;
};

struct Tower {
    int kind = 0, cx = 0, cy = 0, level = 1;
    float angle = -1.5708f;  // barrel direction
    float cooldown = 0;
    uint32_t target = 0;
    float beamHeat = 0;      // laser ramp-up
    float dealt = 0;         // total damage, shown in the info panel
    int priority = 0;        // 0 first, 1 strongest, 2 closest
    float recoil = 0;        // visual only
};

struct Projectile {
    int kind; uint32_t target; float x, y, tx, ty, dmg, splash, speed; bool pierce, air; float slow; int ox, oy; // owner cell
};

// Short-lived visual events produced by the sim (renderer reads, sim clears each tick)
struct Fx { enum Kind { Shot, Beam, Bolt, Boom, Pop, Flame, Leak } kind; float x0, y0, x1, y1, t, life; Color c; float size; };

class Sim {
public:
    void load(int mapIndex);
    void tick();                       // one fixed step
    bool canBuild(int cx, int cy) const;
    bool build(int kind, int cx, int cy);
    bool upgrade(int towerIdx);
    void sell(int towerIdx);
    int towerAt(int cx, int cy) const;
    void startWave();
    bool waveActive() const { return spawning_ || aliveCount() > 0; }
    int aliveCount() const;
    void serialize(Writer& w) const;
    bool deserialize(Reader& r);

    // state
    int map = 0;
    std::vector<std::string> grid;      // kMapH rows
    std::vector<Vec2> path;             // cell-centre polyline from S to E
    std::vector<float> pathLen;         // cumulative
    std::vector<Enemy> enemies;
    std::vector<Tower> towers;
    std::vector<Projectile> shots;
    std::vector<Fx> fx;
    int money = 0, lives = 20, wave = 0, totalWaves = 0;
    bool won = false, lost = false;
    uint64_t ticks = 0;
    int kills = 0;

    Vec2 posAt(float dist, float* angle = nullptr) const;
    float totalPath() const { return pathLen.empty() ? 0 : pathLen.back(); }

private:
    struct Spawn { int def; float at; float hpScale; };
    std::vector<Spawn> queue_;
    bool spawning_ = false;
    int paidWave_ = 0;
    struct Pending { int def; float dist; float hpScale; };
    std::vector<Pending> pending_; // spawns requested during iteration (splits), applied at end of tick
    float waveClock_ = 0;
    uint32_t nextId_ = 1;
    Rng rng_{12345};

    void buildWave(int w);
    void spawn(int def, float dist, float hpScale = 1.f);
    Enemy* find(uint32_t id);
    // armorScale: armor is per hit; continuous damage (beam/flame) passes kTick so armor applies per second
    void damage(Enemy& e, float dmg, bool pierce, int towerIdx, float armorScale = 1.f);
    void kill(Enemy& e);
    int pickTarget(const Tower& t, float range) const;
    void fire(int towerIdx, Enemy& target);
    bool canHit(const Tower& t, const Enemy& e) const;
};

} // namespace pg::td
