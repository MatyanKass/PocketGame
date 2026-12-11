// PocketGames. Copyright (c) 2026 MatyanKass. Apache-2.0.
#include "game.h"

namespace pg {

std::vector<GameInfo>& catalog() {
    static std::vector<GameInfo> c;
    return c;
}

void drawButton(DrawList& d, const Rect& r, const std::string& label, float ui, Color bg, Color fg, bool enabled) {
    Color b = enabled ? bg : mix(bg, pal::bg, 0.6f);
    Color f = enabled ? fg : mix(fg, pal::bg, 0.5f);
    d.roundRect(r.x, r.y + 2 * ui, r.w, r.h, 10 * ui, mix(b, pal::ink, 0.25f)); // flat "lip"
    d.roundRect(r.x, r.y, r.w, r.h, 10 * ui, b);
    float sz = std::min(16.f * ui, r.h * 0.42f);
    float tw = DrawList::measure(label, sz);
    if (tw > r.w - 16 * ui) sz *= (r.w - 16 * ui) / tw; // shrink long labels to fit
    d.text(label, r.x + r.w / 2, r.y + (r.h - DrawList::lineHeight(sz)) / 2, sz, f, Align::Center);
}

Rect backButtonRect(float ui) { return {8 * ui, 8 * ui, 44 * ui, 40 * ui}; }

void drawTopBar(DrawList& d, float ui, const std::string& title, const std::string& right) {
    float h = 56 * ui;
    d.rect(0, 0, d.width, h, pal::panel);
    d.rect(0, h - 1 * ui, d.width, 1 * ui, pal::line);
    Rect b = backButtonRect(ui);
    d.roundRect(b.x, b.y, b.w, b.h, 10 * ui, pal::bg);
    // back arrow drawn from lines (no icon files)
    float cx = b.x + b.w / 2, cy = b.y + b.h / 2;
    d.line(cx + 6 * ui, cy, cx - 6 * ui, cy, 2.5f * ui, pal::ink);
    d.line(cx - 6 * ui, cy, cx - 1 * ui, cy - 5 * ui, 2.5f * ui, pal::ink);
    d.line(cx - 6 * ui, cy, cx - 1 * ui, cy + 5 * ui, 2.5f * ui, pal::ink);
    float sz = 18 * ui;
    d.text(title, b.x + b.w + 12 * ui, (h - DrawList::lineHeight(sz)) / 2, sz, pal::ink);
    if (!right.empty()) d.text(right, d.width - 14 * ui, (h - DrawList::lineHeight(15 * ui)) / 2, 15 * ui, pal::inkSoft, Align::Right);
}

} // namespace pg
