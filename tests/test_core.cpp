// PocketGames tests: saves, drawing, sandbox, launcher.
#include "test.h"
#include "app/app.h"
#include "core/raster_cpu.h"
#include "core/save.h"
#include "games/sandbox/sandbox_sim.h"
#include <cstdio>

using namespace pg;

TEST(save_roundtrip_and_backup_fallback) {
    std::vector<uint8_t> a = {1, 2, 3, 4, 5}, b = {9, 9, 9};
    CHECK(saveFile("t/x.sav", 3, a));
    CHECK(saveFile("t/x.sav", 4, b)); // a becomes .bak
    std::vector<uint8_t> out; uint16_t sc = 0;
    CHECK(loadFile("t/x.sav", out, &sc) && out == b && sc == 4);
    // corrupt the main file: loader must fall back to the previous good version
    std::string p = saveDir() + "/t/x.sav";
    FILE* f = std::fopen(p.c_str(), "r+b"); std::fseek(f, 12, SEEK_SET); std::fputc(0x77, f); std::fclose(f);
    CHECK(loadFile("t/x.sav", out, &sc) && out == a && sc == 3);
    removeFile("t/x.sav");
    CHECK(!loadFile("t/x.sav", out));
}

TEST(reader_rejects_truncated_data) {
    Writer w; w.str("hello"); w.u32(7);
    Reader r(w.buf.data(), 6);
    std::string s = r.str();
    CHECK(!r.ok());
}

TEST(drawlist_rect_rasterizes_fully) {
    DrawList d; d.begin(20, 20); d.rect(0, 0, 20, 20, rgb(0xFF0000));
    Image img; rasterize(d, img, 1);
    int red = 0;
    for (auto p : img.px) red += (p & 0xFF) > 200 && ((p >> 8) & 0xFF) < 50;
    CHECK(red == 400);
}

TEST(sandbox_powders_are_conserved) {
    using namespace pg::sandbox;
    Sim s; s.resize(80, 60);
    for (int x = 0; x < 80; ++x) for (int y = 55; y < 60; ++y) s.set(x, y, Wall);
    for (int x = 20; x < 60; ++x) for (int y = 5; y < 25; ++y) s.set(x, y, (x + y) % 3 ? Sand : Gravel);
    for (int x = 5; x < 15; ++x) for (int y = 10; y < 40; ++y) s.set(x, y, Water);
    int sand = s.count(Sand), gravel = s.count(Gravel), water = s.count(Water), wall = s.count(Wall);
    for (int i = 0; i < 600; ++i) s.step();
    CHECK(s.count(Sand) == sand);
    CHECK(s.count(Gravel) == gravel);
    CHECK(s.count(Water) == water);
    CHECK(s.count(Wall) == wall);
    for (float t : s.temp) CHECK(std::isfinite(t));
}

TEST(sandbox_lava_meets_water_makes_stone_and_steam) {
    using namespace pg::sandbox;
    Sim s; s.resize(40, 40);
    for (int x = 0; x < 40; ++x) s.set(x, 39, Wall);
    for (int x = 10; x < 30; ++x) for (int y = 30; y < 39; ++y) s.set(x, y, Water);
    for (int x = 15; x < 25; ++x) for (int y = 20; y < 24; ++y) s.set(x, y, Lava);
    for (int i = 0; i < 300; ++i) s.step();
    CHECK(s.count(Stone) > 0);
    CHECK(s.count(Steam) + s.count(Water) > 0);
}

TEST(sandbox_circuit_lights_lamp) {
    using namespace pg::sandbox;
    Sim s; s.resize(40, 20);
    for (int x = 2; x < 5; ++x) for (int y = 8; y < 11; ++y) s.set(x, y, Battery);
    for (int x = 5; x < 30; ++x) s.set(x, 9, Metal);
    for (int x = 30; x < 33; ++x) for (int y = 8; y < 11; ++y) s.set(x, y, Lamp);
    bool lit = false;
    for (int i = 0; i < 120 && !lit; ++i) { s.step(); lit = s.lit[s.idx(31, 9)] > 0; }
    CHECK(lit);
}

TEST(sandbox_save_roundtrip) {
    using namespace pg::sandbox;
    Sim s; s.resize(64, 48);
    for (int i = 0; i < 64; ++i) s.set(i, 40, Stone), s.set(i, 10, Sand);
    Writer w; s.serialize(w);
    Sim t; Reader r(w.buf.data(), w.buf.size());
    CHECK(t.deserialize(r));
    CHECK(t.count(Stone) == 64 && t.count(Sand) == 64);
}

TEST(launcher_opens_and_closes_every_game) {
    App app; app.init("/tmp/pg_test_saves"); app.resize(1280, 720);
    for (auto& g : catalog()) {
        if (g.comingSoon) continue;
        app.launch(g.id, true);
        CHECK(app.current() != nullptr);
        DrawList dl;
        for (int i = 0; i < 30; ++i) { app.update(1 / 30.f); app.render(dl); }
        InputEvent e; e.type = InputEvent::Up; e.x = 640; e.y = 400; app.input(e);
        app.render(dl);
        CHECK(app.onBack());
        CHECK(app.current() == nullptr);
        app.launch(g.id); // restore from the save just written
        CHECK(app.current() != nullptr);
        app.render(dl);
        app.onBack();
    }
}
