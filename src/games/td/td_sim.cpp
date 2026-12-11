// PocketGames — Tower Defense simulation. Copyright (c) 2026 MatyanKass. Apache-2.0.
#include "td_sim.h"

namespace pg::td {

namespace {
constexpr float kPi = 3.14159265f;
float angDiff(float a, float b) {
    float d = std::fmod(b - a + kPi, 2 * kPi);
    if (d < 0) d += 2 * kPi;
    return d - kPi;
}
bool isRoad(char c) { return c == '#' || c == 'E' || c == 'S'; }
}

void Sim::load(int mapIndex) {
    *this = Sim();
    map = clampv(mapIndex, 0, int(maps().size()) - 1);
    const MapDef& m = maps()[map];
    grid.assign(m.rows, m.rows + kMapH);
    money = m.startMoney; totalWaves = m.waves; lives = 20;
    rng_ = Rng(0xC0FFEEull + uint64_t(map) * 7919);
    // follow the road from S to E
    int sx = 0, sy = 0;
    for (int y = 0; y < kMapH; ++y)
        for (int x = 0; x < kMapW; ++x)
            if (grid[y][x] == 'S') { sx = x; sy = y; }
    std::vector<std::vector<char>> seen(kMapH, std::vector<char>(kMapW, 0));
    int x = sx, y = sy;
    path.push_back({x + 0.5f, y + 0.5f});
    seen[y][x] = 1;
    while (grid[y][x] != 'E') {
        const int dx[4] = {1, -1, 0, 0}, dy[4] = {0, 0, 1, -1};
        int nx = -1, ny = -1;
        for (int k = 0; k < 4; ++k) {
            int ax = x + dx[k], ay = y + dy[k];
            if (ax < 0 || ay < 0 || ax >= kMapW || ay >= kMapH || seen[ay][ax] || !isRoad(grid[ay][ax])) continue;
            nx = ax; ny = ay; break;
        }
        if (nx < 0) break; // broken map: tests catch this
        x = nx; y = ny; seen[y][x] = 1;
        path.push_back({x + 0.5f, y + 0.5f});
    }
    pathLen.assign(path.size(), 0.f);
    for (size_t i = 1; i < path.size(); ++i) pathLen[i] = pathLen[i - 1] + (path[i] - path[i - 1]).len();
}

Vec2 Sim::posAt(float d, float* angle) const {
    if (path.size() < 2) return path.empty() ? Vec2{} : path[0];
    d = clampv(d, 0.f, totalPath());
    size_t i = 1;
    while (i + 1 < path.size() && pathLen[i] < d) ++i;
    float seg = pathLen[i] - pathLen[i - 1];
    float t = seg > 0 ? (d - pathLen[i - 1]) / seg : 0;
    Vec2 a = path[i - 1], b = path[i];
    if (angle) *angle = std::atan2(b.y - a.y, b.x - a.x);
    return a + (b - a) * t;
}

bool Sim::canBuild(int cx, int cy) const {
    if (cx < 0 || cy < 0 || cx >= kMapW || cy >= kMapH) return false;
    return grid[cy][cx] == '.' && towerAt(cx, cy) < 0;
}

int Sim::towerAt(int cx, int cy) const {
    for (size_t i = 0; i < towers.size(); ++i) if (towers[i].cx == cx && towers[i].cy == cy) return int(i);
    return -1;
}

bool Sim::build(int kind, int cx, int cy) {
    if (kind < 0 || kind >= kTowerKinds || !canBuild(cx, cy) || money < towerDef(kind).cost) return false;
    money -= towerDef(kind).cost;
    Tower t; t.kind = kind; t.cx = cx; t.cy = cy;
    towers.push_back(t);
    return true;
}

bool Sim::upgrade(int i) {
    if (i < 0 || i >= int(towers.size())) return false;
    Tower& t = towers[i];
    if (t.level >= kMaxLevel) return false;
    int c = upgradeCost(t.kind, t.level + 1);
    if (money < c) return false;
    money -= c; t.level++;
    return true;
}

void Sim::sell(int i) {
    if (i < 0 || i >= int(towers.size())) return;
    money += int(investedCost(towers[i].kind, towers[i].level) * 0.7f);
    towers.erase(towers.begin() + i);
}

int Sim::aliveCount() const {
    int n = 0;
    for (const auto& e : enemies) n += e.alive;
    return n;
}

void Sim::startWave() {
    if (waveActive() || won || lost || wave >= totalWaves) return;
    ++wave;
    buildWave(wave);
    spawning_ = true;
    waveClock_ = 0;
}

void Sim::buildWave(int w) {
    struct Unlock { const char* key; int wave; };
    static const Unlock kUnlocks[] = {{"square", 1}, {"tri", 3}, {"circle", 5}, {"diamond", 6}, {"penta", 8},
                                      {"hexa", 11}, {"octa", 13}, {"shield", 15}, {"ghost", 17}};
    std::vector<const char*> avail;
    for (const auto& u : kUnlocks) if (w >= u.wave) avail.push_back(u.key);
    float hpScale = (1.f + 0.08f * (w - 1)) * std::pow(1.012f, float(w - 1)) * (1.f + 0.08f * map);
    int tier = std::min(3, (w - 1) / 9);
    int count = std::min(45, 6 + int(w * 1.3f));
    float spacing = std::max(0.35f, 1.0f - w * 0.02f);
    queue_.clear();
    float at = 0.5f;
    while (count > 0) {
        // newer archetypes show up more often
        int pick = int(avail.size()) - 1 - std::min(int(avail.size()) - 1, rng_.range(int(avail.size())) / (rng_.chance(0.5f) ? 1 : 2));
        int group = std::min(count, 3 + rng_.range(6));
        int t = (tier > 0 && rng_.chance(0.3f)) ? tier - 1 : tier;
        int def = enemyIndex(avail[pick], t);
        for (int i = 0; i < group; ++i) { queue_.push_back({def, at, hpScale}); at += spacing; }
        at += spacing * 2;
        count -= group;
    }
    if (w % 10 == 0) {
        int bt = std::min(3, w / 10 - 1);
        queue_.push_back({enemyIndex("boss", bt), at + 1.f, 1.f + 0.1f * map});
    }
}

void Sim::spawn(int def, float dist, float hpScale) {
    const EnemyDef& d = enemyDefs()[def];
    Enemy e; e.def = def; e.id = nextId_++; e.dist = dist;
    e.maxHp = e.hp = d.hp * hpScale;
    e.shield = (d.flags & FShield) ? e.maxHp * 1.0f : 0;
    Vec2 p = posAt(dist, &e.angle); e.x = p.x; e.y = p.y;
    enemies.push_back(e);
}

Enemy* Sim::find(uint32_t id) {
    if (!id) return nullptr;
    for (auto& e : enemies) if (e.id == id && e.alive) return &e;
    return nullptr;
}

bool Sim::canHit(const Tower& t, const Enemy& e) const {
    const EnemyDef& d = enemyDefs()[e.def];
    if ((d.flags & FFlying) && !towerDef(t.kind).hitsAir) return false;
    if ((d.flags & FStealth) && !(t.kind == Sniper || t.kind == Tesla || t.level >= 3)) return false;
    return true;
}

int Sim::pickTarget(const Tower& t, float range) const {
    int best = -1; float bestScore = -1e9f;
    float tx = t.cx + 0.5f, ty = t.cy + 0.5f;
    for (size_t i = 0; i < enemies.size(); ++i) {
        const Enemy& e = enemies[i];
        if (!e.alive || !canHit(t, e)) continue;
        float dx = e.x - tx, dy = e.y - ty, d2 = dx * dx + dy * dy;
        if (d2 > range * range) continue;
        float s = t.priority == 0 ? e.dist : (t.priority == 1 ? e.hp + e.shield : -d2);
        if (s > bestScore) { bestScore = s; best = int(i); }
    }
    return best;
}

void Sim::damage(Enemy& e, float dmg, bool pierce, int towerIdx, float armorScale) {
    if (!e.alive) return;
    if (e.shield > 0) {
        float a = std::min(e.shield, dmg);
        e.shield -= a; dmg -= a;
        if (towerIdx >= 0) towers[towerIdx].dealt += a;
    }
    if (dmg <= 0) return;
    float armor = enemyDefs()[e.def].armor;
    if (!pierce) dmg = std::max(dmg * 0.2f, dmg - armor * armorScale);
    e.hp -= dmg;
    if (towerIdx >= 0 && towerIdx < int(towers.size())) towers[towerIdx].dealt += dmg;
    if (e.hp <= 0) kill(e);
}

void Sim::kill(Enemy& e) {
    e.alive = false;
    const EnemyDef& d = enemyDefs()[e.def];
    money += d.reward;
    ++kills;
    fx.push_back({Fx::Pop, e.x, e.y, 0, 0, 0, 0.35f, d.color, d.size});
    if (d.flags & FSplit) {
        float dist = e.dist; int tier = d.tier;
        float hpScale = e.maxHp / d.hp;
        // never append to `enemies` while callers iterate it: queue and apply at the end of tick()
        pending_.push_back({enemyIndex("shard", tier), std::max(0.f, dist - 0.2f), hpScale});
        pending_.push_back({enemyIndex("shard", tier), dist + 0.2f, hpScale});
    }
}

void Sim::fire(int ti, Enemy& target) {
    Tower& t = towers[ti];
    const TowerDef& d = towerDef(t.kind);
    const LevelMul& m = levelMul(t.level);
    float tx = t.cx + 0.5f, ty = t.cy + 0.5f;
    float dmg = d.damage * m.dmg;
    t.recoil = 1.f;
    if (t.kind == Sniper) {
        fx.push_back({Fx::Shot, tx, ty, target.x, target.y, 0, 0.18f, d.color, 2.f});
        damage(target, dmg, true, ti);
    } else if (t.kind == Tesla) {
        std::vector<uint32_t> hit{target.id};
        float px = tx, py = ty;
        Enemy* cur = &target;
        for (int k = 0; k <= d.chain && cur; ++k) {
            fx.push_back({Fx::Bolt, px, py, cur->x, cur->y, 0, 0.2f, d.color, 2.f});
            px = cur->x; py = cur->y;
            float falloff = 1.f - 0.15f * k;
            damage(*cur, dmg * falloff, false, ti);
            // next: closest not-yet-hit enemy within 1.6 cells of the last one
            Enemy* next = nullptr; float bd = 1.6f * 1.6f;
            for (auto& e : enemies) {
                if (!e.alive || !canHit(t, e) || std::find(hit.begin(), hit.end(), e.id) != hit.end()) continue;
                float dx = e.x - px, dy = e.y - py, d2 = dx * dx + dy * dy;
                if (d2 < bd) { bd = d2; next = &e; }
            }
            cur = next;
            if (cur) hit.push_back(cur->id);
        }
    } else {
        Projectile p{t.kind, target.id, tx + std::cos(t.angle) * 0.35f, ty + std::sin(t.angle) * 0.35f, target.x, target.y,
                     dmg, d.splash, d.projSpeed, d.pierceArmor, d.hitsAir,
                     d.slow > 0 ? std::min(0.6f, d.slow + 0.04f * (t.level - 1)) : 0.f, t.cx, t.cy};
        shots.push_back(p);
    }
    t.cooldown = 1.f / (d.rate * m.rate);
}

void Sim::tick() {
    if (won || lost) return;
    ++ticks;
    // spawn
    if (spawning_) {
        waveClock_ += kTick;
        size_t i = 0;
        while (i < queue_.size() && queue_[i].at <= waveClock_) { spawn(queue_[i].def, 0.f, queue_[i].hpScale); ++i; }
        queue_.erase(queue_.begin(), queue_.begin() + i);
        if (queue_.empty()) spawning_ = false;
    }
    // move enemies
    const float total = totalPath();
    for (size_t i = 0; i < enemies.size(); ++i) {
        Enemy& e = enemies[i];
        if (!e.alive) continue;
        const EnemyDef& d = enemyDefs()[e.def];
        float speed = d.speed;
        if (e.slowT > 0) { e.slowT -= kTick; speed *= 1.f - e.slowF; }
        if (d.flags & FRegen) e.hp = std::min(e.maxHp, e.hp + e.maxHp * 0.03f * kTick);
        if (e.burnT > 0) {
            e.burnT -= kTick;
            if (e.burnT <= 0) e.burnDps = 0;
            damage(e, e.burnDps * kTick, true, -1);
            if (!e.alive) continue;
        }
        e.dist += speed * kTick;
        if (e.dist >= total) {
            e.alive = false;
            lives -= d.leak;
            fx.push_back({Fx::Leak, e.x, e.y, 0, 0, 0, 0.5f, pal::red, d.size});
            continue;
        }
        Vec2 p = posAt(e.dist, &e.angle); e.x = p.x; e.y = p.y;
    }
    // towers
    for (size_t ti = 0; ti < towers.size(); ++ti) {
        Tower& t = towers[ti];
        const TowerDef& d = towerDef(t.kind);
        const LevelMul& m = levelMul(t.level);
        float range = d.range * m.range;
        t.cooldown -= kTick;
        t.recoil = std::max(0.f, t.recoil - kTick * 6);
        Enemy* tgt = find(t.target);
        float tx = t.cx + 0.5f, ty = t.cy + 0.5f;
        bool keep = tgt && canHit(t, *tgt) && ((tgt->x - tx) * (tgt->x - tx) + (tgt->y - ty) * (tgt->y - ty) <= range * range);
        if (!keep || t.kind != Laser) { // re-pick every tick so "first" really follows the leading enemy
            int bi = pickTarget(t, range);
            Enemy* nt = bi >= 0 ? &enemies[bi] : nullptr;
            if (nt != tgt) t.beamHeat = 0;
            tgt = nt;
            t.target = tgt ? tgt->id : 0;
        }
        if (!tgt) { t.beamHeat = std::max(0.f, t.beamHeat - kTick); continue; }
        float want = std::atan2(tgt->y - ty, tgt->x - tx);
        float diff = angDiff(t.angle, want);
        float turn = 9.f * kTick;
        t.angle += clampv(diff, -turn, turn);
        bool aimed = std::fabs(angDiff(t.angle, want)) < 0.3f;
        if (t.kind == Laser) {
            if (!aimed) continue;
            t.beamHeat = std::min(1.f, t.beamHeat + kTick / 2.f);
            fx.push_back({Fx::Beam, tx, ty, tgt->x, tgt->y, 0, kTick * 1.5f, d.color, 1.5f + 2.f * t.beamHeat});
            damage(*tgt, d.damage * m.dmg * m.rate * (1.f + 2.f * t.beamHeat) * kTick, false, int(ti), kTick);
        } else if (t.kind == Flamer) {
            if (!aimed) continue;
            fx.push_back({Fx::Flame, tx, ty, tx + std::cos(t.angle) * range, ty + std::sin(t.angle) * range, 0, kTick * 2, d.color, range});
            for (auto& e : enemies) {
                if (!e.alive || !canHit(t, e)) continue;
                float dx = e.x - tx, dy = e.y - ty;
                if (dx * dx + dy * dy > range * range) continue;
                if (std::fabs(angDiff(t.angle, std::atan2(dy, dx))) > 0.5f) continue;
                e.burnT = 2.f; e.burnDps = std::max(e.burnDps, 8.f * m.dmg);
                damage(e, d.damage * m.dmg * m.rate * kTick, false, int(ti), kTick);
            }
        } else if (t.cooldown <= 0 && aimed) {
            fire(int(ti), *tgt);
        }
    }
    // projectiles
    for (size_t i = 0; i < shots.size();) {
        Projectile& p = shots[i];
        if (Enemy* e = find(p.target)) { p.tx = e->x; p.ty = e->y; }
        float dx = p.tx - p.x, dy = p.ty - p.y, dist = std::sqrt(dx * dx + dy * dy), step = p.speed * kTick;
        if (dist > step + 0.05f) { p.x += dx / dist * step; p.y += dy / dist * step; ++i; continue; }
        int owner = towerAt(p.ox, p.oy);
        if (owner >= 0 && towers[owner].kind != p.kind) owner = -1; // tower was sold/replaced meanwhile
        if (p.splash > 0) {
            fx.push_back({Fx::Boom, p.tx, p.ty, 0, 0, 0, 0.3f, towerDef(p.kind).color, p.splash});
            for (auto& e : enemies) {
                if (!e.alive) continue;
                if ((enemyDefs()[e.def].flags & FFlying) && !p.air) continue;
                float ex = e.x - p.tx, ey = e.y - p.ty;
                if (ex * ex + ey * ey > p.splash * p.splash) continue;
                if (p.slow > 0) {
                    float sl = p.slow * ((enemyDefs()[e.def].flags & FBoss) ? 0.5f : 1.f); // bosses resist slowing
                    e.slowF = std::max(e.slowT > 0 ? e.slowF : 0.f, sl); e.slowT = 1.5f;
                }
                damage(e, p.dmg, p.pierce, owner);
            }
        } else if (Enemy* e = find(p.target)) {
            damage(*e, p.dmg, p.pierce, owner);
        }
        shots[i] = shots.back(); shots.pop_back();
    }
    // deferred spawns (splits), then cleanup
    for (const auto& ps : pending_) spawn(ps.def, ps.dist, ps.hpScale);
    pending_.clear();
    enemies.erase(std::remove_if(enemies.begin(), enemies.end(), [](const Enemy& e) { return !e.alive; }), enemies.end());
    for (auto& f : fx) f.t += kTick;
    fx.erase(std::remove_if(fx.begin(), fx.end(), [](const Fx& f) { return f.t > f.life; }), fx.end());
    // wave end
    if (!spawning_ && enemies.empty() && wave > paidWave_) {
        paidWave_ = wave;
        money += 25 + 5 * wave; // wave clear bonus
    }
    if (lives <= 0) { lives = 0; lost = true; }
    else if (wave >= totalWaves && !spawning_ && enemies.empty()) won = true;
}

void Sim::serialize(Writer& w) const {
    w.u8(3); // td sim schema
    w.i32(map); w.i32(money); w.i32(lives); w.i32(wave); w.i32(kills);
    w.u8(won); w.u8(lost); w.u32(nextId_); w.u32(uint32_t(rng_.s)); w.u32(uint32_t(rng_.s >> 32));
    w.u32(uint32_t(ticks));
    w.u32(uint32_t(towers.size()));
    for (const auto& t : towers) { w.u8(uint8_t(t.kind)); w.u8(uint8_t(t.cx)); w.u8(uint8_t(t.cy)); w.u8(uint8_t(t.level)); w.u8(uint8_t(t.priority)); w.f32(t.angle); w.f32(t.dealt); w.f32(t.cooldown); w.f32(t.beamHeat); }
    w.u32(uint32_t(enemies.size()));
    for (const auto& e : enemies) { w.u16(uint16_t(e.def)); w.u32(e.id); w.f32(e.dist); w.f32(e.hp); w.f32(e.maxHp); w.f32(e.shield); w.f32(e.slowT); w.f32(e.slowF); w.f32(e.burnT); w.f32(e.burnDps); }
    w.u8(spawning_); w.f32(waveClock_); w.i32(paidWave_);
    w.u32(uint32_t(queue_.size()));
    for (const auto& s : queue_) { w.u16(uint16_t(s.def)); w.f32(s.at); w.f32(s.hpScale); }
}

bool Sim::deserialize(Reader& r) {
    if (r.u8() != 3) return false;
    int m = r.i32();
    if (m < 0 || m >= int(maps().size())) return false;
    load(m);
    money = r.i32(); lives = r.i32(); wave = r.i32(); kills = r.i32();
    won = r.u8(); lost = r.u8(); nextId_ = r.u32();
    uint64_t lo = r.u32(), hi = r.u32(); rng_.s = lo | (hi << 32); if (!rng_.s) rng_.s = 1;
    ticks = r.u32();
    uint32_t nt = r.u32();
    if (nt > 200) return false;
    for (uint32_t i = 0; i < nt; ++i) {
        Tower t; t.kind = clampv(int(r.u8()), 0, kTowerKinds - 1); t.cx = r.u8(); t.cy = r.u8(); t.level = clampv(int(r.u8()), 1, kMaxLevel);
        t.priority = r.u8() % 3; t.angle = r.f32(); t.dealt = r.f32(); t.cooldown = r.f32(); t.beamHeat = r.f32();
        if (t.cx >= kMapW || t.cy >= kMapH || grid[t.cy][t.cx] != '.' || towerAt(t.cx, t.cy) >= 0) return false;
        if (!std::isfinite(t.angle) || !std::isfinite(t.dealt) || !std::isfinite(t.cooldown) || !std::isfinite(t.beamHeat)) return false;
        towers.push_back(t);
    }
    uint32_t ne = r.u32();
    if (ne > 5000) return false;
    const int nDefs = int(enemyDefs().size());
    for (uint32_t i = 0; i < ne; ++i) {
        Enemy e; e.def = r.u16(); e.id = r.u32(); e.dist = r.f32(); e.hp = r.f32(); e.maxHp = r.f32(); e.shield = r.f32();
        e.slowT = r.f32(); e.slowF = r.f32(); e.burnT = r.f32(); e.burnDps = r.f32();
        if (e.def >= nDefs) return false;
        if (!std::isfinite(e.dist) || !std::isfinite(e.hp) || !std::isfinite(e.maxHp) || !(e.maxHp > 0) || !std::isfinite(e.shield) ||
            !std::isfinite(e.slowT) || !std::isfinite(e.slowF) || !std::isfinite(e.burnT) || !std::isfinite(e.burnDps)) return false;
        Vec2 p = posAt(e.dist, &e.angle); e.x = p.x; e.y = p.y;
        enemies.push_back(e);
    }
    spawning_ = r.u8(); waveClock_ = r.f32(); paidWave_ = r.i32();
    uint32_t nq = r.u32();
    if (nq > 5000) return false;
    for (uint32_t i = 0; i < nq; ++i) {
        Spawn s; s.def = r.u16(); s.at = r.f32(); s.hpScale = r.f32();
        if (s.def >= nDefs || !std::isfinite(s.at) || !std::isfinite(s.hpScale)) return false;
        queue_.push_back(s);
    }
    if (wave < 0 || wave > totalWaves || paidWave_ < 0 || paidWave_ > wave || money < 0 || lives < 0 || !std::isfinite(waveClock_)) return false;
    return r.ok();
}

} // namespace pg::td
