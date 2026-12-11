// PocketGames — Tower Defense game (UI, input, three visual styles). Copyright (c) 2026 MatyanKass. Apache-2.0.
#pragma once
#include "../../core/game.h"
#include "td_sim.h"

namespace pg::td {

enum class Style { FlatLight, FlatDark, Iso, kCount };
const char* styleName(Style s);

class TdGame : public Game {
public:
    void start(const std::vector<uint8_t>* save) override;
    void update(float dt) override;
    void render(DrawList& d) override;
    void input(const InputEvent& e) override;
    void serialize(Writer& w) override;
    void pause() override { paused_ = true; }

    // used by the PC screenshot tool
    Sim& sim() { return sim_; }
    void setStyle(Style s) { style_ = s; }
    void startMap(int m);
    void selectTower(int idx) { selTower_ = idx; selCell_ = false; }
    void selectCell(int x, int y) { selCell_ = true; selX_ = x; selY_ = y; selTower_ = -1; }
    enum class Screen { Menu, Play } screen = Screen::Menu;

private:
    struct Layout { float W, H, hud, panelX, panelW, ox, oy, cs, k; };
    Layout layout(const DrawList& d) const;
    Vec2 proj(const Layout& L, float gx, float gy, float h = 0) const;
    bool cellAt(const Layout& L, float x, float y, int& cx, int& cy) const;

    void renderMenu(DrawList& d);
    void renderPlay(DrawList& d);
    void renderBoard(DrawList& d, const Layout& L);
    void renderTower(DrawList& d, const Layout& L, const Tower& t, bool selected);
    void renderEnemy(DrawList& d, const Layout& L, const Enemy& e);
    void renderFx(DrawList& d, const Layout& L);
    void renderHud(DrawList& d, const Layout& L);
    void renderPanel(DrawList& d, const Layout& L);
    void playInput(const InputEvent& e, const Layout& L);
    void menuInput(const InputEvent& e);
    void finishRun();

    Sim sim_;
    bool runActive_ = false;
    Style style_ = Style::FlatLight;
    int unlocked_ = 1;
    int stars_[16] = {};
    int speed_ = 1;
    bool paused_ = false;
    float acc_ = 0, time_ = 0;
    bool selCell_ = false; int selX_ = 0, selY_ = 0; int selTower_ = -1;
    bool resultShown_ = false;
    // hit areas rebuilt every frame
    struct Hit { Rect r; int action; int arg; };
    std::vector<Hit> hits_;
    float lastW_ = 0, lastH_ = 0;
};

} // namespace pg::td
