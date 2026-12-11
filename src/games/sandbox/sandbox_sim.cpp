// PocketGames — sandbox simulation. Copyright (c) 2026 MatyanKass. Apache-2.0.
#include "sandbox_sim.h"
#include <zlib.h>

namespace pg::sandbox {

// categories: 0 powders, 1 liquids, 2 gases, 3 solids, 4 energy
//                 name            kind     color          var dens   cond  spawnT  hot    hotTo     cold   coldTo  ignite expl  cond   life cat
static const MatDef kDefs[kMatCount] = {
    {"Пусто",        KEmpty,  rgb(0x000000, 0), 0,  0.0f, 0.02f,  20,   9999, Empty,   -9999, Empty,   0, false, false, 0, 3},
    {"Стена",        KStatic, rgb(0x5B6470),  6,  99.f, 0.05f,  20,   9999, Empty,   -9999, Empty,   0, false, false, 0, 3},
    {"Камень",       KStatic, rgb(0x8C8F94), 14, 30.f, 0.20f,  20,   1100, Lava,    -9999, Empty,   0, false, false, 0, 3},
    {"Песок",        KPowder, rgb(0xE2C27A), 18, 15.f, 0.15f,  20,   1600, Glass,   -9999, Empty,   0, false, false, 0, 0},
    {"Гравий",       KPowder, rgb(0x9A9389), 22, 17.f, 0.15f,  20,   1200, Lava,    -9999, Empty,   0, false, false, 0, 0},
    {"Грунт",        KPowder, rgb(0x7B5A3C), 16, 14.f, 0.12f,  20,   1300, Lava,    -9999, Empty,   0, false, false, 0, 0},
    {"Снег",         KPowder, rgb(0xEEF4F8),  6,  4.f, 0.10f,  -5,      1, Water,   -9999, Empty,   0, false, false, 0, 0},
    {"Соль",         KPowder, rgb(0xF2F0EA), 10, 13.f, 0.20f,  20,    800, Lava,    -9999, Empty,   0, false, false, 0, 0},
    {"Порох",        KPowder, rgb(0x3C3A3A), 12, 12.f, 0.10f,  20,   9999, Empty,   -9999, Empty, 170, true,  false, 0, 0},
    {"Пепел",        KPowder, rgb(0xB5B0A8), 14,  5.f, 0.05f,  20,   9999, Empty,   -9999, Empty,   0, false, false, 0, 0},
    {"Уран",         KPowder, rgb(0x6FD34F), 20, 25.f, 0.40f,  40,   1900, Lava,    -9999, Empty,   0, false, false, 0, 4},
    {"Вода",         KLiquid, rgb(0x3E8EDE), 8,  10.f, 0.30f,  20,    100, Steam,       0, Ice,     0, false, false, 0, 1},
    {"Солёная вода", KLiquid, rgb(0x5AA0D8), 8,  10.5f,0.32f,  20,    104, Steam,     -10, Ice,     0, false, false, 0, 1},
    {"Нефть",        KLiquid, rgb(0x3A2E25), 6,   8.f, 0.10f,  20,   9999, Empty,   -9999, Empty, 230, false, false, 0, 1},
    {"Лава",         KLiquid, rgb(0xF25C1F), 30, 20.f, 0.35f, 1200,  9999, Empty,     700, Stone,   0, false, false, 0, 1},
    {"Кислота",      KLiquid, rgb(0x9BE35A), 10,  9.5f,0.25f,  20,    120, Smoke,   -9999, Empty,   0, false, false, 0, 1},
    {"Жидкий азот",  KLiquid, rgb(0xCFE9F7), 6,   7.f, 0.40f, -196,  -195, Nitrogen,-9999, Empty,   0, false, false, 0, 1},
    {"Пар",          KGas,    rgb(0xD8E3EA), 10,  0.4f,0.10f, 110,   9999, Empty,      95, Water,   0, false, false, 0, 2},
    {"Дым",          KGas,    rgb(0x6E6A66), 14,  0.5f,0.05f,  60,   9999, Empty,   -9999, Empty,   0, false, false, 220, 2},
    {"Водород",      KGas,    rgb(0xF4D6E8), 6,   0.1f,0.15f,  20,   9999, Empty,   -9999, Empty, 400, true,  false, 0, 2},
    {"Метан",        KGas,    rgb(0xC9E7C9), 6,   0.3f,0.10f,  20,   9999, Empty,   -9999, Empty, 450, false, false, 0, 2},
    {"Азот",         KGas,    rgb(0xE6F2FA), 4,   0.6f,0.10f, -150,  9999, Empty,   -9999, Empty,   0, false, false, 200, 2},
    {"Огонь",        KFire,   rgb(0xFFA235), 40,  0.2f,0.30f, 900,   9999, Empty,   -9999, Empty,   0, false, false, 60, 4},
    {"Дерево",       KStatic, rgb(0x8B5E34), 14, 50.f, 0.08f,  20,   9999, Empty,   -9999, Empty, 300, false, false, 0, 3},
    {"Металл",       KStatic, rgb(0xA7B0BA),  8, 60.f, 0.90f,  20,   1500, Lava,    -9999, Empty,   0, false, true,  0, 3},
    {"Стекло",       KStatic, rgb(0xBFE6EE),  6, 40.f, 0.25f,  20,   1750, Lava,    -9999, Empty,   0, false, false, 0, 3},
    {"Лёд",          KStatic, rgb(0xA9DDF3),  8, 40.f, 0.40f, -10,      0, Water,   -9999, Empty,   0, false, false, 0, 3},
    {"Ткань",        KStatic, rgb(0xE7D7C4), 10, 45.f, 0.05f,  20,   9999, Empty,   -9999, Empty, 200, false, false, 0, 3},
    {"Батарея",      KStatic, rgb(0x3DAA5C),  4, 99.f, 0.30f,  20,   9999, Empty,   -9999, Empty,   0, false, true,  0, 4},
    {"Лампа",        KStatic, rgb(0x6B6A52),  4, 99.f, 0.30f,  20,   9999, Empty,   -9999, Empty,   0, false, true,  0, 4},
    {"Нагреватель",  KStatic, rgb(0x9C4A3C),  4, 99.f, 0.60f,  20,   9999, Empty,   -9999, Empty,   0, false, true,  0, 4},
    {"Рентген",      KStatic, rgb(0x5E5A8C),  4, 99.f, 0.30f,  20,   9999, Empty,   -9999, Empty,   0, false, true,  0, 4},
};

const MatDef& def(Mat m) { return kDefs[m < kMatCount ? m : 0]; }

void Sim::resize(int W, int H) {
    w = W; h = H;
    size_t n = size_t(W) * H;
    mat.assign(n, Empty); var.assign(n, 0); life.assign(n, 0); charge.assign(n, 0); stamp.assign(n, 0u); lit.assign(n, 0);
    temp.assign(n, kAmbient);
}

void Sim::clear() { resize(w, h); }

int Sim::count(Mat m) const {
    int n = 0;
    for (uint8_t v : mat) n += v == m;
    return n;
}

void Sim::set(int x, int y, Mat m) {
    if (!in(x, y)) return;
    int i = idx(x, y);
    mat[i] = m;
    var[i] = uint8_t(rng.next());
    life[i] = def(m).life ? uint8_t(def(m).life / 2 + rng.range(def(m).life / 2 + 1)) : 0;
    temp[i] = def(m).spawnTemp;
    charge[i] = 0;
}

void Sim::paint(int cx, int cy, int r, Mat m) {
    for (int y = cy - r; y <= cy + r; ++y)
        for (int x = cx - r; x <= cx + r; ++x) {
            if (!in(x, y) || (x - cx) * (x - cx) + (y - cy) * (y - cy) > r * r) continue;
            int i = idx(x, y);
            if (m == Empty) { set(x, y, Empty); continue; }
            // powders/liquids/gases are sprinkled, solids are filled; don't overwrite other stuff
            if (mat[i] != Empty) continue;
            Kind k = def(m).kind;
            if ((k == KPowder || k == KLiquid || k == KGas || k == KFire) && rng.chance(0.55f)) continue;
            set(x, y, m);
        }
}

void Sim::heat(int cx, int cy, int r, float delta) {
    for (int y = cy - r; y <= cy + r; ++y)
        for (int x = cx - r; x <= cx + r; ++x)
            if (in(x, y) && (x - cx) * (x - cx) + (y - cy) * (y - cy) <= r * r) {
                float& t = temp[idx(x, y)];
                t = clampv(t + delta, -273.f, 5000.f);
            }
}

void Sim::spark(int cx, int cy, int r) {
    for (int y = cy - r; y <= cy + r; ++y)
        for (int x = cx - r; x <= cx + r; ++x)
            if (in(x, y) && def(Mat(mat[idx(x, y)])).conductive && charge[idx(x, y)] == 0) charge[idx(x, y)] = 1;
}

void Sim::swapCells(int a, int b) {
    std::swap(mat[a], mat[b]); std::swap(var[a], var[b]); std::swap(life[a], life[b]);
    std::swap(temp[a], temp[b]); std::swap(charge[a], charge[b]);
    stamp[a] = stamp[b] = frame;
}

// move cell (x,y) into (nx,ny) if that cell is empty or a lighter fluid
bool Sim::tryMove(int i, int x, int y, int nx, int ny) {
    if (!in(nx, ny)) return false;
    int j = idx(nx, ny);
    Mat a = Mat(mat[i]), b = Mat(mat[j]);
    if (b == Empty) { swapCells(i, j); return true; }
    Kind kb = def(b).kind;
    if (kb == KStatic || kb == KPowder) return false;
    bool down = ny > y, up = ny < y;
    if (down && def(a).density > def(b).density) { swapCells(i, j); return true; }
    if (up && def(a).density < def(b).density && kb != KStatic) { swapCells(i, j); return true; }
    return false;
}

void Sim::updatePowder(int x, int y) {
    int i = idx(x, y);
    if (tryMove(i, x, y, x, y + 1)) return;
    int d = rng.chance(0.5f) ? 1 : -1;
    if (tryMove(i, x, y, x + d, y + 1)) return;
    tryMove(i, x, y, x - d, y + 1);
}

void Sim::updateLiquid(int x, int y, int disp) {
    int i = idx(x, y);
    if (tryMove(i, x, y, x, y + 1)) return;
    int d = rng.chance(0.5f) ? 1 : -1;
    if (tryMove(i, x, y, x + d, y + 1)) return;
    if (tryMove(i, x, y, x - d, y + 1)) return;
    // spread sideways
    int cx = x;
    for (int k = 0; k < disp; ++k) {
        int nx = cx + d;
        if (!in(nx, y) || mat[idx(nx, y)] != Empty) break;
        cx = nx;
        if (in(cx, y + 1) && mat[idx(cx, y + 1)] == Empty) break; // found a drop
    }
    if (cx != x) swapCells(i, idx(cx, y));
}

void Sim::updateGas(int x, int y) {
    int i = idx(x, y);
    int d = rng.chance(0.5f) ? 1 : -1;
    if (rng.chance(0.75f) && tryMove(i, x, y, x + (rng.chance(0.3f) ? d : 0), y - 1)) return;
    if (tryMove(i, x, y, x + d, y - 1)) return;
    int nx = x + d;
    if (in(nx, y) && mat[idx(nx, y)] == Empty) swapCells(i, idx(nx, y));
}

void Sim::updateFire(int x, int y) {
    int i = idx(x, y);
    temp[i] = std::max(temp[i], 800.f);
    if (life[i] == 0 || --life[i] == 0) { // burnt out
        if (rng.chance(0.3f)) { set(x, y, Smoke); temp[i] = 300; }
        else { set(x, y, Empty); temp[i] = 200; }
        return;
    }
    // fire flickers upward
    int d = rng.range(3) - 1;
    if (rng.chance(0.6f) && in(x + d, y - 1) && mat[idx(x + d, y - 1)] == Empty) swapCells(i, idx(x + d, y - 1));
}

void Sim::explode(int cx, int cy, int r) {
    for (int y = cy - r; y <= cy + r; ++y)
        for (int x = cx - r; x <= cx + r; ++x) {
            if (!in(x, y)) continue;
            int d2 = (x - cx) * (x - cx) + (y - cy) * (y - cy);
            if (d2 > r * r) continue;
            int i = idx(x, y);
            Mat m = Mat(mat[i]);
            if (m == Wall || m == Metal || m == Battery) { temp[i] += 300; continue; }
            if (def(m).kind == KStatic && rng.chance(0.5f)) { temp[i] += 500; continue; }
            set(x, y, rng.chance(0.6f) ? Fire : Smoke);
            temp[i] = 1500;
        }
}

// pairwise reactions with a neighbour
void Sim::reactions(int x, int y) {
    int i = idx(x, y);
    Mat a = Mat(mat[i]);
    if (a == Empty || a == Wall) return;
    const int dx[4] = {1, -1, 0, 0}, dy[4] = {0, 0, 1, -1};
    int k = rng.range(4);
    int nx = x + dx[k], ny = y + dy[k];
    if (!in(nx, ny)) return;
    int j = idx(nx, ny);
    Mat b = Mat(mat[j]);
    auto is = [&](Mat p, Mat q) { return (a == p && b == q); };
    if (is(Water, Lava) || is(Lava, Water)) {
        int wi = a == Water ? i : j, li = a == Water ? j : i;
        set(wi % w, wi / w, Steam); set(li % w, li / w, Stone);
    } else if (is(Water, Salt) && rng.chance(0.05f)) {
        set(x, y, SaltWater); set(nx, ny, Empty);
    } else if (a == Acid && b != Empty && b != Acid && b != Wall && b != Glass && def(b).kind != KGas && def(b).kind != KFire) {
        if (rng.chance(0.08f)) {
            Mat product = (b == Metal) ? Hydrogen : Smoke;
            set(nx, ny, product);
            if (rng.chance(0.4f)) set(x, y, Empty);
        }
    } else if (a == Uranium) {
        temp[i] = std::min(temp[i] + 0.6f, 2500.f);
    } else if (a == LiquidN2 || a == Nitrogen) {
        if (temp[j] > temp[i]) temp[j] = std::max({temp[i], temp[j] - 8.f, -273.f}); // never colder than the nitrogen itself
    }
}

// heat diffusion between neighbours (conserving), plus slow return of air to ambient
void Sim::thermal() {
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            int i = idx(x, y);
            float ci = def(Mat(mat[i])).conduct;
            if (x + 1 < w) {
                int j = i + 1;
                float k = std::min(ci, def(Mat(mat[j])).conduct) * 0.25f;
                float f = (temp[i] - temp[j]) * k;
                temp[i] -= f; temp[j] += f;
            }
            if (y + 1 < h) {
                int j = i + w;
                float k = std::min(ci, def(Mat(mat[j])).conduct) * 0.25f;
                float f = (temp[i] - temp[j]) * k;
                temp[i] -= f; temp[j] += f;
            }
            if (mat[i] == Empty) temp[i] += (kAmbient - temp[i]) * 0.02f;
            else temp[i] += (kAmbient - temp[i]) * 0.0005f;
        }
}

// Wireworld: head(1) -> tail(2) -> conductor(0); conductor becomes head with 1-2 head neighbours.
// Batteries become heads on their own whenever they are idle, so a powered circuit pulses forever.
void Sim::electricity() {
    static std::vector<uint8_t> next;
    next = charge;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            int i = idx(x, y);
            Mat m = Mat(mat[i]);
            if (!def(m).conductive) { next[i] = 0; continue; }
            uint8_t c = charge[i];
            if (c == 1) next[i] = 2;
            else if (c == 2) next[i] = 0;
            else {
                if (m == Battery) { next[i] = (frame % 6 == 0) ? 1 : 0; continue; }
                int heads = 0;
                for (int yy = -1; yy <= 1; ++yy)
                    for (int xx = -1; xx <= 1; ++xx)
                        if ((xx || yy) && in(x + xx, y + yy) && charge[idx(x + xx, y + yy)] == 1) ++heads;
                next[i] = heads >= 1 ? 1 : 0; // any head nearby (works for thick wires too; tails stop back-flow)
            }
        }
    charge.swap(next);
    for (size_t i = 0; i < mat.size(); ++i) {
        if (charge[i]) {
            if (mat[i] == Heater) temp[i] = std::min(temp[i] + 60.f, 1500.f);
            if (mat[i] == Metal) temp[i] += 0.5f;
            lit[i] = 20;
        } else if (lit[i]) --lit[i];
    }
}

void Sim::step() {
    ++frame;
    const uint32_t st = frame;
    bool ltr = frame & 1;
    for (int y = h - 1; y >= 0; --y) {
        for (int k = 0; k < w; ++k) {
            int x = ltr ? k : w - 1 - k;
            int i = idx(x, y);
            Mat m = Mat(mat[i]);
            if (m == Empty || stamp[i] == st) continue;
            const MatDef& d = def(m);
            // phase changes & burning
            float t = temp[i];
            if (d.ignite > 0 && t > d.ignite) {
                if (d.explosive) { explode(x, y, m == Powder ? 4 : 3); continue; }
                Mat after = (m == Wood || m == Cloth) && rng.chance(0.15f) ? Ash : Fire;
                if (rng.chance(m == Wood ? 0.05f : 0.3f)) { set(x, y, after); temp[i] = std::max(t, 600.f); continue; }
            }
            if (t > d.hot && d.hotTo != Empty && rng.chance(0.2f)) {
                float keep = t; set(x, y, d.hotTo); temp[i] = keep;
                if (m == SaltWater && rng.chance(0.5f) && in(x, y + 1) && mat[idx(x, y + 1)] == Empty) set(x, y + 1, Salt);
                continue;
            }
            if (t < d.cold && d.coldTo != Empty && rng.chance(0.2f)) { float keep = t; set(x, y, d.coldTo); temp[i] = keep; continue; }
            if (d.kind == KGas && d.life && (life[i] == 0 || --life[i] == 0)) { set(x, y, Empty); continue; }
            reactions(x, y);
            if (Mat(mat[i]) != m) continue;
            // fire spreads to flammables next to it
            if (m == Fire) {
                for (int dy = -1; dy <= 1; ++dy)
                    for (int dx = -1; dx <= 1; ++dx)
                        if (in(x + dx, y + dy)) temp[idx(x + dx, y + dy)] += 25.f;
                updateFire(x, y);
                continue;
            }
            switch (d.kind) {
                case KPowder: updatePowder(x, y); break;
                case KLiquid: updateLiquid(x, y, m == Oil ? 3 : (m == Lava ? 1 : 5)); break;
                case KGas: updateGas(x, y); break;
                default: break;
            }
        }
    }
    thermal();
    electricity();
}

void Sim::serialize(Writer& wr) const {
    wr.u8(1);
    wr.u16(uint16_t(w)); wr.u16(uint16_t(h));
    std::vector<uint8_t> raw;
    raw.reserve(mat.size() * 4);
    for (size_t i = 0; i < mat.size(); ++i) {
        raw.push_back(mat[i]); raw.push_back(var[i]);
        int16_t t = int16_t(clampv(temp[i], -273.f, 5000.f));
        raw.push_back(uint8_t(t)); raw.push_back(uint8_t(uint16_t(t) >> 8));
    }
    uLongf zn = compressBound(uLong(raw.size()));
    std::vector<uint8_t> z(zn);
    compress2(z.data(), &zn, raw.data(), uLong(raw.size()), 6);
    z.resize(zn);
    wr.u32(uint32_t(raw.size()));
    wr.bytes(z.data(), z.size());
}

bool Sim::deserialize(Reader& rd) {
    if (rd.u8() != 1) return false;
    int W = rd.u16(), H = rd.u16();
    uint32_t rawSize = rd.u32();
    auto z = rd.bytes();
    if (!rd.ok() || W <= 0 || H <= 0 || W > 2048 || H > 2048 || rawSize != uint32_t(W) * H * 4) return false;
    std::vector<uint8_t> raw(rawSize);
    uLongf n = rawSize;
    if (uncompress(raw.data(), &n, z.data(), uLong(z.size())) != Z_OK || n != rawSize) return false;
    resize(W, H);
    for (size_t i = 0; i < mat.size(); ++i) {
        mat[i] = raw[i * 4] < kMatCount ? raw[i * 4] : uint8_t(Empty);
        var[i] = raw[i * 4 + 1];
        temp[i] = float(int16_t(uint16_t(raw[i * 4 + 2] | (raw[i * 4 + 3] << 8))));
        life[i] = def(Mat(mat[i])).life;
    }
    return true;
}

} // namespace pg::sandbox
