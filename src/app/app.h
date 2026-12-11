// PocketGames. Copyright (c) 2026 MatyanKass. Apache-2.0.
// App = launcher + at most one running game. Platform layers (Android, desktop) only talk to this class.
#pragma once
#include "../core/game.h"

namespace pg {

class App {
public:
    void init(const std::string& saveDirectory);
    void resize(float w, float h);
    void input(const InputEvent& e);
    void update(float dt);
    void render(DrawList& d);
    void pause();                 // app goes to background: save everything
    bool onBack();                // returns false if the app should close
    void launch(const std::string& id, bool fresh = false);
    Game* current() { return game_.get(); }

private:
    void closeGame();
    void renderLauncher(DrawList& d);
    void launcherInput(const InputEvent& e);
    struct Card { Rect r; int index; };

    float w_ = 360, h_ = 640, ui_ = 1;
    std::unique_ptr<Game> game_;
    std::string gameId_;
    float scroll_ = 0, maxScroll_ = 0;
    bool dragging_ = false; int dragId_ = -1; float downX_ = 0, downY_ = 0, lastY_ = 0; bool moved_ = false;
    std::vector<Card> cards_;
    float autosave_ = 0;
};

} // namespace pg
