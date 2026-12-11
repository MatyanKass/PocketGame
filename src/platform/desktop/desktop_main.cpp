// PocketGames — PC runner: renders scenes to PNG with the software rasterizer (no GPU, no window).
// Usage:
//   pg_desktop launcher OUT.png [W H]
//   pg_desktop td STYLE(0..2) MAP SECONDS OUT.png [W H]     (a bot plays for SECONDS of game time)
//   pg_desktop tdmenu OUT.png [W H]
//   pg_desktop sandbox SCENE SECONDS OUT.png [W H]
//   pg_desktop game ID SECONDS OUT.png [W H]
#include "app/app.h"
#include "core/raster_cpu.h"
#include "games/td/td_game.h"
#include "games/td/td_autoplay.h"
#include "games/sandbox/sandbox_game.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace pg;

static int shot(App& app, const char* out, float W, float H) {
    DrawList dl;
    app.render(dl);
    Image img;
    rasterize(dl, img, 2);
    if (!writePng(out, img)) { std::fprintf(stderr, "cannot write %s\n", out); return 1; }
    std::printf("wrote %s (%dx%d, %zu verts)\n", out, img.w, img.h, dl.verts.size());
    return 0;
}

int main(int argc, char** argv) {
    if (argc < 3) { std::fprintf(stderr, "see usage in desktop_main.cpp\n"); return 2; }
    std::string mode = argv[1];
    App app;
    app.init("/tmp/pg_desktop_saves");
    auto dims = [&](int i, float& W, float& H) { W = argc > i ? float(std::atof(argv[i])) : 1280; H = argc > i + 1 ? float(std::atof(argv[i + 1])) : 720; };
    float W, H;
    if (mode == "launcher") {
        dims(3, W, H); app.resize(W, H);
        return shot(app, argv[2], W, H);
    }
    if (mode == "tdmenu") {
        dims(3, W, H); app.resize(W, H);
        app.launch("td", true);
        return shot(app, argv[2], W, H);
    }
    if (mode == "td" && argc >= 6) {
        dims(6, W, H); app.resize(W, H);
        app.launch("td", true);
        auto* g = dynamic_cast<td::TdGame*>(app.current());
        g->setStyle(td::Style(std::atoi(argv[2])));
        g->startMap(std::atoi(argv[3]));
        float secs = float(std::atof(argv[4]));
        td::AutoPlayer bot;
        int ticks = int(secs * 30);
        for (int i = 0; i < ticks && !g->sim().won && !g->sim().lost; ++i) { bot.step(g->sim()); g->sim().tick(); }
        if (!g->sim().towers.empty()) g->selectTower(int(g->sim().towers.size()) / 2);
        return shot(app, argv[5], W, H);
    }
    if (mode == "sandbox" && argc >= 5) {
        dims(5, W, H); app.resize(W, H);
        app.launch("sandbox", true);
        auto* g = dynamic_cast<sandbox::SandboxGame*>(app.current());
        g->loadDemo(std::atoi(argv[2]));
        float secs = float(std::atof(argv[3]));
        for (int i = 0; i < int(secs * 60); ++i) app.update(1.f / 60.f);
        return shot(app, argv[4], W, H);
    }
    if (mode == "tap" && argc >= 4) { // tap LEVEL OUT [W H]: open the tap-puzzle at a level (via its save)
        dims(4, W, H); app.resize(W, H);
        Writer w; w.u8(1); w.i32(std::atoi(argv[2])); w.i32(std::atoi(argv[2]));
        saveFile("games/tap.sav", 1, w.buf);
        app.launch("tap");
        return shot(app, argv[3], W, H);
    }
    if (mode == "game" && argc >= 5) {
        dims(5, W, H); app.resize(W, H);
        app.launch(argv[2], true);
        // optional tap: PG_TAP=x,y (fractions of the screen), done after one rendered frame
        if (const char* t = std::getenv("PG_TAP")) {
            float fx = 0, fy = 0; std::sscanf(t, "%f,%f", &fx, &fy);
            DrawList tmp; app.render(tmp);
            InputEvent e; e.x = fx * W; e.y = fy * H;
            e.type = InputEvent::Down; app.input(e); e.type = InputEvent::Up; app.input(e);
        }
        float secs = float(std::atof(argv[3]));
        for (int i = 0; i < int(secs * 60); ++i) app.update(1.f / 60.f);
        return shot(app, argv[4], W, H);
    }
    std::fprintf(stderr, "unknown mode\n");
    return 2;
}
