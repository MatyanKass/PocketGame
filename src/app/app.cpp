// PocketGames. Copyright (c) 2026 MatyanKass. Apache-2.0.
#include "app.h"

namespace pg {

static std::string savePath(const std::string& id) { return "games/" + id + ".sav"; }
static const uint16_t kSchema = 1;

void App::init(const std::string& dir) { setSaveDir(dir); }

void App::resize(float w, float h) {
    w_ = w; h_ = h;
    ui_ = std::max(0.75f, std::min(w, h) / 360.f);
    if (game_) game_->ui = ui_;
}

void App::launch(const std::string& id, bool fresh) {
    for (auto& g : catalog()) {
        if (g.id != id || g.comingSoon) continue;
        closeGame();
        game_ = g.make();
        game_->ui = ui_;
        gameId_ = id;
        std::vector<uint8_t> data;
        uint16_t schema = 0;
        if (!fresh && loadFile(savePath(id), data, &schema) && schema == kSchema) game_->start(&data);
        else game_->start(nullptr);
        return;
    }
}

void App::closeGame() {
    if (!game_) return;
    Writer w; game_->serialize(w);
    saveFile(savePath(gameId_), kSchema, w.buf);
    game_.reset();
    gameId_.clear();
}

void App::pause() {
    if (game_) { game_->pause(); Writer w; game_->serialize(w); saveFile(savePath(gameId_), kSchema, w.buf); }
}

bool App::onBack() {
    if (game_) { closeGame(); return true; }
    return false;
}

void App::input(const InputEvent& e) {
    if (e.type == InputEvent::Back) { onBack(); return; }
    if (game_) { game_->input(e); return; }
    launcherInput(e);
}

void App::update(float dt) {
    dt = std::min(dt, 0.1f);
    if (game_) {
        game_->update(dt);
        autosave_ += dt;
        if (autosave_ > 30.f) { autosave_ = 0; Writer w; game_->serialize(w); saveFile(savePath(gameId_), kSchema, w.buf); }
        if (game_->wantsExit) closeGame();
    }
}

void App::render(DrawList& d) {
    d.begin(w_, h_);
    if (game_) game_->render(d);
    else renderLauncher(d);
}

// ---------------- launcher ----------------

// Simple flat icon per game, drawn with shapes (no image files).
static void drawIcon(DrawList& d, const std::string& id, float x, float y, float s, Color bg) {
    const Color w = withAlpha(pal::panel, 0.95f);
    d.roundRect(x, y, s, s, s * 0.25f, bg);
    float cx = x + s / 2, cy = y + s / 2;
    if (id == "sandbox") {
        for (int i = 0; i < 9; ++i) d.rect(x + s * (0.2f + 0.2f * (i % 3)), y + s * (0.55f + 0.12f * (i / 3)) - s * 0.06f * (i % 3 == 1), s * 0.14f, s * 0.1f, w);
        d.circle(cx, y + s * 0.3f, s * 0.08f, w);
    } else if (id == "td") {
        d.rect(cx - s * 0.18f, cy - s * 0.05f, s * 0.36f, s * 0.32f, w);
        d.rect(cx - s * 0.24f, cy - s * 0.2f, s * 0.48f, s * 0.12f, w);
        d.line(cx, cy - s * 0.14f, cx + s * 0.26f, cy - s * 0.34f, s * 0.08f, w);
    } else if (id == "tap") {
        d.text("?", cx, y + s * 0.12f, s * 0.7f, w, Align::Center);
    } else if (id == "2048") {
        d.text("2048", cx, cy - s * 0.15f, s * 0.26f, pal::ink, Align::Center);
    } else if (id == "math") {
        d.rect(cx - s * 0.25f, cy - s * 0.05f, s * 0.5f, s * 0.1f, w); d.rect(cx - s * 0.05f, cy - s * 0.25f, s * 0.1f, s * 0.5f, w);
    } else if (id == "snake") {
        for (int i = 0; i < 4; ++i) d.roundRect(x + s * (0.15f + 0.18f * i), cy - s * 0.08f + (i % 2) * s * 0.12f, s * 0.16f, s * 0.16f, s * 0.05f, w);
    } else if (id == "polydash") {
        d.roundRect(cx - s * 0.18f, cy - s * 0.18f, s * 0.36f, s * 0.36f, s * 0.05f, w);
    } else if (id == "fluxrun") {
        d.line(cx - s * 0.25f, cy, cx + s * 0.2f, cy, s * 0.1f, w);
        d.triangle({cx + s * 0.28f, cy}, {cx + s * 0.08f, cy - s * 0.18f}, {cx + s * 0.08f, cy + s * 0.18f}, w);
    } else {
        d.regularPoly(cx, cy, s * 0.26f, 3, -1.5708f, w);
    }
}

static const char* tierTitle(Tier t) {
    switch (t) {
        case Tier::Flagship: return "Главное";
        case Tier::Polished: return "Проработанные";
        case Tier::Simple: return "Простые";
        case Tier::Duo: return "Вдвоём";
    }
    return "";
}

void App::renderLauncher(DrawList& d) {
    float u = ui_;
    d.clear(pal::bg);
    cards_.clear();
    float pad = 16 * u, y = 72 * u - scroll_;
    int cols = w_ > h_ ? 4 : 2;
    float cw = (w_ - pad * (cols + 1)) / cols, ch = 112 * u;
    const Tier order[] = {Tier::Flagship, Tier::Polished, Tier::Simple, Tier::Duo};
    for (Tier t : order) {
        std::vector<int> idx;
        for (int i = 0; i < int(catalog().size()); ++i) if (catalog()[i].tier == t) idx.push_back(i);
        std::stable_sort(idx.begin(), idx.end(), [](int a, int b) { return catalog()[a].order < catalog()[b].order; });
        if (idx.empty()) continue;
        d.text(tierTitle(t), pad, y, 15 * u, pal::inkSoft);
        y += 28 * u;
        for (size_t k = 0; k < idx.size(); ++k) {
            const GameInfo& g = catalog()[idx[k]];
            int c = int(k % cols);
            float x = pad + c * (cw + pad);
            Rect r{x, y, cw, ch};
            Color body = g.comingSoon ? mix(pal::panel, pal::bg, 0.5f) : pal::panel;
            d.roundRect(r.x, r.y + 2 * u, r.w, r.h, 14 * u, pal::line);
            d.roundRect(r.x, r.y, r.w, r.h, 14 * u, body);
            // icon: accent tile with a simple shape
            Color acc = g.comingSoon ? mix(g.accent, pal::bg, 0.6f) : g.accent;
            drawIcon(d, g.id, r.x + 12 * u, r.y + 12 * u, 40 * u, acc);
            float ts = 15 * u, tw = DrawList::measure(g.title, ts);
            if (tw > r.w - 24 * u) ts *= (r.w - 24 * u) / tw;
            d.text(g.title, r.x + 12 * u, r.y + 62 * u, ts, g.comingSoon ? pal::inkSoft : pal::ink);
            d.text(g.comingSoon ? "скоро" : g.subtitle, r.x + 12 * u, r.y + 84 * u, 11.5f * u, pal::inkSoft);
            if (!g.comingSoon) cards_.push_back({r, idx[k]});
            if (c == cols - 1 || k + 1 == idx.size()) y += ch + pad;
        }
        y += 8 * u;
    }
    maxScroll_ = std::max(0.f, y + scroll_ - h_ + pad);
    // header on top of scrolled content
    d.rect(0, 0, w_, 60 * u, pal::bg);
    d.text("PocketGames", pad, 16 * u, 22 * u, pal::ink);
    d.text("офлайн", w_ - pad, 22 * u, 13 * u, pal::inkSoft, Align::Right);
}

void App::launcherInput(const InputEvent& e) {
    if (e.type == InputEvent::Down) {
        if (dragging_) return; // ignore extra fingers
        dragging_ = true; dragId_ = e.id; downX_ = e.x; downY_ = lastY_ = e.y; moved_ = false;
        return;
    }
    if (e.id != dragId_) return;
    if (e.type == InputEvent::Cancel) { dragging_ = false; return; }
    if (e.type == InputEvent::Move && dragging_) {
        if (std::fabs(e.y - downY_) > 8 * ui_) moved_ = true;
        scroll_ = clampv(scroll_ - (e.y - lastY_), 0.f, maxScroll_);
        lastY_ = e.y;
    } else if (e.type == InputEvent::Up && dragging_) {
        dragging_ = false;
        if (!moved_)
            for (auto& c : cards_)
                if (c.r.contains(e.x, e.y)) { launch(catalog()[c.index].id); break; }
    }
}

} // namespace pg
