// PocketGames. Copyright (c) 2026 MatyanKass. Apache-2.0.
// The contract every game implements, and the catalog every game registers in.
#pragma once
#include "draw.h"
#include "save.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace pg {

struct InputEvent {
    enum Type { Down, Move, Up, Back, Cancel } type = Down; // Cancel = finger released without a click (system gesture)
    int id = 0;      // pointer id (multitouch)
    float x = 0, y = 0;
};

class Game {
public:
    virtual ~Game() = default;
    // save == nullptr -> new session; otherwise restore from what serialize() wrote.
    virtual void start(const std::vector<uint8_t>* save) = 0;
    virtual void update(float dt) = 0;
    virtual void render(DrawList& d) = 0;          // d.width/d.height = screen size in px
    virtual void input(const InputEvent& e) = 0;
    virtual void serialize(Writer& w) = 0;
    virtual void pause() {}
    // game asks the app to go back to the launcher (e.g. its own back button)
    bool wantsExit = false;
    // UI scale (1.0 ~ 360dp-wide phone in portrait). Set by the app.
    float ui = 1.f;
};

enum class Tier { Flagship, Polished, Simple, Duo };

struct GameInfo {
    std::string id, title, subtitle;
    Tier tier;
    Color accent;
    std::function<std::unique_ptr<Game>()> make;
    bool comingSoon = false;
    int order = 100;          // position inside its tier (smaller = higher)
};

std::vector<GameInfo>& catalog();

struct Registrar {
    explicit Registrar(GameInfo g) { catalog().push_back(std::move(g)); }
};

// ---- tiny immediate-mode UI helpers shared by games ----
struct Button {
    Rect r;
    bool hit(float x, float y) const { return r.contains(x, y); }
};
void drawButton(DrawList& d, const Rect& r, const std::string& label, float ui, Color bg, Color fg, bool enabled = true);
void drawTopBar(DrawList& d, float ui, const std::string& title, const std::string& right = "");
Rect backButtonRect(float ui);

} // namespace pg

// Static registration — the linker must keep the object files (see CMake: games are an OBJECT library).
#define PG_REGISTER_GAME(VAR, ...) static ::pg::Registrar VAR{::pg::GameInfo{__VA_ARGS__}}
