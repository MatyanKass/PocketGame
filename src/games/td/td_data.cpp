// PocketGames — Tower Defense data: towers, levels, enemies, maps. Copyright (c) 2026 MatyanKass. Apache-2.0.
// All balance lives here as plain tables.
#include "td_sim.h"

namespace pg::td {

//                name        role                         color            cost range dmg  rate splash slow chain air  pierce proj unlock
static const TowerDef kTowers[kTowerKinds] = {
    {"Стрелок",  "Быстрые выстрелы по одной цели", rgb(0x3B7DDD), 100, 2.6f,  4.f, 2.5f, 0.f,  0.f,  0, true,  false, 14.f, 0},
    {"Пушка",    "Снаряд с уроном по площади",     rgb(0x4B5563), 200, 2.8f, 14.f, 0.7f, 0.9f, 0.f,  0, false, false,  8.f, 0},
    {"Мороз",    "Замедляет группу врагов",        rgb(0x2AA3A3), 160, 2.3f,  2.f, 1.2f, 0.7f, 0.45f,0, true,  false, 10.f, 1},
    {"Снайпер",  "Далеко, сильно, сквозь броню",   rgb(0x3FA66B), 300, 6.0f, 40.f, 0.5f, 0.f,  0.f,  0, true,  true,   0.f, 2},
    {"Лазер",    "Луч, урон растёт на одной цели", rgb(0xD9534F), 380, 3.0f, 18.f, 0.f,  0.f,  0.f,  0, true,  false,  0.f, 3},
    {"Ракеты",   "Самонаводящиеся, по площади",    rgb(0xE8893A), 450, 3.8f, 30.f, 0.6f, 1.1f, 0.f,  0, true,  false,  6.f, 4},
    {"Тесла",    "Молния по цепочке целей",        rgb(0x7E62D6), 520, 2.6f, 22.f, 0.8f, 0.f,  0.f,  4, true,  false,  0.f, 5},
    {"Огнемёт",  "Конус огня и горение",           rgb(0xE9B949), 340, 1.8f, 30.f, 0.f,  0.f,  0.f,  0, false, false,  0.f, 6},
};
const TowerDef& towerDef(int k) { return kTowers[clampv(k, 0, kTowerKinds - 1)]; }

// dps multiplier = dmg*rate: L2 1.78x for 1.70x cost, L3 2.99x for 2.70x, L4 4.93x for 4.20x, L5 8.0x for 6.40x
static const LevelMul kLevels[kMaxLevel + 1] = {
    {1, 1, 1, 0}, {1.00f, 1.00f, 1.00f, 1.0f}, {1.55f, 1.15f, 1.08f, 0.7f},
    {2.30f, 1.30f, 1.15f, 1.0f}, {3.40f, 1.45f, 1.22f, 1.5f}, {5.00f, 1.60f, 1.30f, 2.2f},
};
const LevelMul& levelMul(int l) { return kLevels[clampv(l, 1, kMaxLevel)]; }
int upgradeCost(int kind, int toLevel) { return int(towerDef(kind).cost * levelMul(toLevel).costFrac + 0.5f); }
int investedCost(int kind, int level) {
    int s = towerDef(kind).cost;
    for (int l = 2; l <= level; ++l) s += upgradeCost(kind, l);
    return s;
}

namespace {
struct Archetype { const char* key; const char* name; int sides; float hp, speed, armor; int reward; uint32_t flags; float size; };
const Archetype kArch[] = {
    {"square",  "Квадрат",        4, 20, 1.00f, 0, 6,  0,        0.28f},
    {"tri",     "Треугольник",    3, 12, 1.90f, 0, 5,  0,        0.24f},
    {"circle",  "Круг",           0, 35, 1.00f, 0, 10, FRegen,   0.30f},
    {"diamond", "Ромб",           4, 18, 1.30f, 0, 9,  FFlying,  0.26f},
    {"penta",   "Пятиугольник",   5, 70, 0.65f, 2, 14, 0,        0.36f},
    {"hexa",    "Шестиугольник",  6, 40, 0.85f, 6, 12, 0,        0.32f},
    {"octa",    "Делитель",       8, 30, 0.90f, 0, 8,  FSplit,   0.32f},
    {"shield",  "Щитоносец",      7, 30, 0.90f, 0, 12, FShield,  0.32f},
    {"ghost",   "Призрак",        3, 16, 1.40f, 0, 9,  FStealth, 0.25f},
};
const char* kTierName[4] = {"", " II", " III", " IV"};
const Color kTierColor[4] = {rgb(0x4CAF7A), rgb(0x3B7DDD), rgb(0x8A5CD6), rgb(0xD9534F)};
const float kTierHp[4] = {1, 2.4f, 5.f, 10.f}, kTierSpeed[4] = {1, 1.05f, 1.1f, 1.15f}, kTierArmor[4] = {0, 1, 3, 6}, kTierReward[4] = {1, 1.9f, 3.4f, 6.f};

std::vector<EnemyDef> buildDefs() {
    std::vector<EnemyDef> v;
    for (int t = 0; t < 4; ++t)
        for (const auto& a : kArch) {
            EnemyDef d;
            d.name = std::string(a.name) + kTierName[t];
            d.sides = a.sides; d.hp = a.hp * kTierHp[t]; d.speed = a.speed * kTierSpeed[t];
            d.armor = a.armor + kTierArmor[t]; d.reward = int(a.reward * kTierReward[t] + 0.5f);
            d.flags = a.flags; d.size = a.size; d.color = kTierColor[t]; d.tier = t; d.leak = 1 + t / 2;
            v.push_back(d);
        }
    // small triangles that "Делитель" splits into
    for (int t = 0; t < 4; ++t) {
        EnemyDef d{std::string("Осколок") + kTierName[t], 3, 8 * kTierHp[t], 1.5f, kTierArmor[t], int(2 * kTierReward[t]), FSmall, 0.18f, kTierColor[t], t, 1};
        v.push_back(d);
    }
    const char* bossNames[4] = {"Страж", "Колосс", "Титан", "Монолит"};
    const float bossHp[4] = {1000, 4500, 14000, 40000};
    for (int t = 0; t < 4; ++t) {
        EnemyDef d{bossNames[t], 6, bossHp[t], 0.45f, 4.f + kTierArmor[t] * 2, 150 * (t + 1), FBoss, 0.48f, rgb(0x2B2F36), t, 10};
        v.push_back(d);
    }
    return v;
}
}

const std::vector<EnemyDef>& enemyDefs() { static std::vector<EnemyDef> d = buildDefs(); return d; }

int enemyIndex(const char* key, int tier) {
    tier = clampv(tier, 0, 3);
    const int nArch = int(sizeof(kArch) / sizeof(kArch[0]));
    std::string k = key;
    if (k == "shard") return nArch * 4 + tier;
    if (k == "boss") return nArch * 4 + 4 + tier;
    for (int i = 0; i < nArch; ++i) if (k == kArch[i].key) return tier * nArch + i;
    return 0;
}

static const std::vector<MapDef> kMaps = {
    {"Луг", 15, 300, {
        "................",
        "S######.........",
        ".x....#..t......",
        "......#.........",
        "..t...#######...",
        "............#.x.",
        "...x........#...",
        "....#########...",
        "....E..........."}},
    {"Серпантин", 20, 320, {
        "S#############..",
        ".x...t.......#..",
        "..############..",
        "..#...x....t....",
        "..############..",
        ".t...x.......#..",
        "..############..",
        "..#......x...t..",
        "..E............."}},
    {"Река", 20, 340, {
        "..t.....~~......",
        "S#######~~..x...",
        ".......#~~......",
        ".x.....#~~...t..",
        ".......#~~......",
        ".......#~.......",
        "...t...#######..",
        ".............#..",
        ".............E.."}},
    {"Две петли", 25, 360, {
        "....t...........",
        "S#########......",
        ".........#....t.",
        ".x.......#...x..",
        "...#######......",
        "...#.......~~...",
        "...###########..",
        "..t..........#..",
        ".............##E"}},
    {"Гребёнка", 25, 400, {
        "S#.###.###.E....",
        ".#.#.#.#.#.#..t.",
        ".#.#.#.#.#.#....",
        ".#.#.#.#.#.#.x..",
        ".#.#.#.#.#.#....",
        ".#.#.#.#.#.#..~~",
        ".#.#.#.#.#.#..~~",
        ".#.#.#.#.#.#....",
        ".###.###.###..t."}},
    {"Финал", 30, 520, {
        "..x.......t.....",
        "S######.........",
        "......#...x.....",
        ".t....#.........",
        "......#######...",
        "..~~........#...",
        "..~~...x....#.t.",
        "............####",
        "...............E"}},
};
const std::vector<MapDef>& maps() { return kMaps; }

} // namespace pg::td
