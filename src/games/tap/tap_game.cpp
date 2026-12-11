// PocketGames — "Хитрые вопросы": a tricky tap-puzzle. Each level is a question + a scene of flat shapes;
// the answer is often not the obvious one. Copyright (c) 2026 MatyanKass. Apache-2.0.
#include "../../core/game.h"
#include <cstdio>
#include <functional>

namespace pg {
namespace {

// Scene space is 800 x 450 virtual units, scaled to fit the screen.
struct Obj {
    std::string id;
    Rect r;                 // hit box (scene units)
    bool draggable = false;
};

enum class Answer { TapObject, TapQuestionLetter, Choice, DragOnto };

struct Level {
    std::string question;
    std::string hint;
    std::string explain;    // shown after solving
    Answer kind;
    std::string target;     // object id (tap / drag source)
    std::string onto;       // DragOnto target object id
    int letter = -1;        // TapQuestionLetter: index of the UTF-8 character in `question`
    std::vector<std::string> choices; int correct = 0;
    std::vector<Obj> objs;
    std::function<void(DrawList&, const std::function<Vec2(float, float)>&, float, const std::vector<Vec2>&)> draw;
};

// helpers used by scene painters (P maps scene units -> screen, s = scale)
using Pf = std::function<Vec2(float, float)>;
void box(DrawList& d, const Pf& P, float s, float x, float y, float w, float h, float r, Color c) { Vec2 a = P(x, y); d.roundRect(a.x, a.y, w * s, h * s, r * s, c); }
void disc(DrawList& d, const Pf& P, float s, float x, float y, float r, Color c) { Vec2 a = P(x, y); d.circle(a.x, a.y, r * s, c); }
void tri(DrawList& d, const Pf& P, Vec2 a, Vec2 b, Vec2 c, Color col) { d.triangle(P(a.x, a.y), P(b.x, b.y), P(c.x, c.y), col); }
void person(DrawList& d, const Pf& P, float s, float x, float y, Color shirt) { // simple capsule figure, feet at (x,y)
    box(d, P, s, x - 18, y - 70, 36, 62, 16, shirt);
    disc(d, P, s, x, y - 88, 17, rgb(0xF0C9A0));
    box(d, P, s, x - 15, y - 10, 10, 10, 3, pal::dark); box(d, P, s, x + 5, y - 10, 10, 10, 3, pal::dark);
}

std::vector<Level> buildLevels() {
    std::vector<Level> L;
    { // 1
        Level l; l.question = "Нажми на самый большой круг"; l.kind = Answer::TapObject; l.target = "sun";
        l.hint = "Посмотри на всё небо"; l.explain = "Солнце — тоже круг, и оно самое большое.";
        l.objs = {{"sun", {640, -120, 320, 320}}, {"c1", {140, 200, 120, 120}}, {"c2", {340, 240, 90, 90}}, {"c3", {470, 280, 60, 60}}};
        l.draw = [](DrawList& d, const Pf& P, float s, const std::vector<Vec2>&) {
            disc(d, P, s, 800, 40, 160, pal::yellow);
            disc(d, P, s, 200, 260, 60, pal::blue); disc(d, P, s, 385, 285, 45, pal::green); disc(d, P, s, 500, 310, 30, pal::red);
        };
        L.push_back(l);
    }
    { // 2
        Level l; l.question = "Сколько здесь треугольников?"; l.kind = Answer::Choice; l.choices = {"4", "5", "6", "7"}; l.correct = 2;
        l.hint = "Большой треугольник тоже считается"; l.explain = "4 маленьких + 1 большой + 1 перевёрнутый в центре = 6.";
        l.draw = [](DrawList& d, const Pf& P, float s, const std::vector<Vec2>&) {
            Vec2 A{400, 40}, B{220, 380}, C{580, 380}, ab{310, 210}, bc{400, 380}, ca{490, 210};
            tri(d, P, A, ab, ca, pal::orange); tri(d, P, ab, B, bc, pal::orange); tri(d, P, ca, bc, C, pal::orange);
            tri(d, P, ab, bc, ca, rgb(0xF6C89A));
            auto ln = [&](Vec2 a, Vec2 b) { Vec2 p = P(a.x, a.y), q = P(b.x, b.y); d.line(p.x, p.y, q.x, q.y, 4 * s, pal::ink); };
            ln(A, B); ln(B, C); ln(C, A); ln(ab, bc); ln(bc, ca); ln(ca, ab);
        };
        L.push_back(l);
    }
    { // 3 (the user's example)
        Level l; l.question = "На чём готовит человек?"; l.kind = Answer::TapObject; l.target = "floor";
        l.hint = "Где стоит сам человек?"; l.explain = "Плита выключена, а человек стоит на полу — значит, на полу.";
        l.objs = {{"floor", {0, 360, 800, 90}}, {"stove", {430, 230, 170, 130}}, {"pot", {470, 180, 90, 50}}, {"man", {250, 190, 70, 170}}};
        l.draw = [](DrawList& d, const Pf& P, float s, const std::vector<Vec2>&) {
            box(d, P, s, 0, 360, 800, 90, 0, rgb(0xC9B79C));
            for (int i = 0; i < 8; ++i) box(d, P, s, i * 100.f + 4, 364, 92, 4, 2, rgb(0xB8A588));
            box(d, P, s, 430, 230, 170, 130, 10, rgb(0xDCDCDC));
            box(d, P, s, 445, 245, 140, 20, 4, rgb(0x2B2F36));
            disc(d, P, s, 465, 300, 10, rgb(0x9AA0A6)); disc(d, P, s, 500, 300, 10, rgb(0x9AA0A6));
            box(d, P, s, 470, 180, 90, 52, 10, rgb(0x8C96A0)); box(d, P, s, 460, 175, 110, 10, 5, rgb(0x6B7580));
            person(d, P, s, 285, 360, pal::blue);
            box(d, P, s, 267, 258, 36, 14, 6, rgb(0xFFFFFF)); // chef hat
        };
        L.push_back(l);
    }
    { // 4
        Level l; l.question = "Нажми на кнопку"; l.kind = Answer::TapQuestionLetter; l.letter = -2; // any letter of the word "кнопку"
        l.hint = "Кнопка нарисована... а слово тоже есть"; l.explain = "Настоящая «кнопку» — в самом вопросе.";
        l.objs = {{"fake", {300, 170, 200, 110}}};
        l.draw = [](DrawList& d, const Pf& P, float s, const std::vector<Vec2>&) {
            box(d, P, s, 300, 180, 200, 100, 20, rgb(0xB23A33));
            box(d, P, s, 300, 170, 200, 100, 20, pal::red);
            Vec2 c = P(400, 200); d.text("ЖМИ", c.x, c.y, 30 * s, rgb(0xFFFFFF), Align::Center);
        };
        L.push_back(l);
    }
    { // 5
        Level l; l.question = "Найди морковку для кролика"; l.kind = Answer::TapObject; l.target = "carrot";
        l.hint = "Кусты можно двигать"; l.explain = "Морковка пряталась за кустом.";
        l.objs = {{"bush", {470, 230, 200, 140}, true}, {"carrot", {530, 290, 70, 70}}};
        l.draw = [](DrawList& d, const Pf& P, float s, const std::vector<Vec2>& off) {
            box(d, P, s, 0, 360, 800, 90, 0, rgb(0x8CC77A));
            // carrot (under the bush)
            tri(d, P, {545, 300}, {585, 300}, {565, 360}, pal::orange);
            tri(d, P, {555, 300}, {565, 275}, {570, 300}, pal::green);
            // rabbit
            disc(d, P, s, 200, 320, 45, rgb(0xEDEDED)); disc(d, P, s, 230, 270, 28, rgb(0xEDEDED));
            box(d, P, s, 214, 200, 12, 55, 6, rgb(0xEDEDED)); box(d, P, s, 234, 205, 12, 50, 6, rgb(0xEDEDED));
            disc(d, P, s, 240, 265, 4, pal::dark);
            // bush (draggable, offset off[0])
            float bx = off[0].x, by = off[0].y;
            disc(d, P, s, 520 + bx, 320 + by, 55, rgb(0x4E9A4B)); disc(d, P, s, 600 + bx, 310 + by, 65, rgb(0x5BAA57));
            disc(d, P, s, 560 + bx, 270 + by, 50, rgb(0x66B562));
        };
        L.push_back(l);
    }
    { // 6
        Level l; l.question = "Сколько будет 2 + 2 × 2?"; l.kind = Answer::Choice; l.choices = {"8", "6", "4", "10"}; l.correct = 1;
        l.hint = "Сначала умножение"; l.explain = "2 × 2 = 4, потом 2 + 4 = 6.";
        l.draw = [](DrawList& d, const Pf& P, float s, const std::vector<Vec2>&) {
            Vec2 c = P(400, 150); d.text("2 + 2 × 2", c.x, c.y, 64 * s, pal::ink, Align::Center);
        };
        L.push_back(l);
    }
    { // 7
        Level l; l.question = "Какой квадрат отличается?"; l.kind = Answer::TapObject; l.target = "odd";
        l.hint = "Присмотрись к оттенку"; l.explain = "У одного квадрата цвет чуть светлее.";
        for (int i = 0; i < 12; ++i) l.objs.push_back({i == 7 ? "odd" : "sq" + std::to_string(i), {130.f + (i % 6) * 95, 110.f + (i / 6) * 115, 85, 85}});
        l.draw = [](DrawList& d, const Pf& P, float s, const std::vector<Vec2>&) {
            for (int i = 0; i < 12; ++i) box(d, P, s, 130.f + (i % 6) * 95, 110.f + (i / 6) * 115, 85, 85, 12, i == 7 ? rgb(0x4A8BE6) : rgb(0x3B7DDD));
        };
        L.push_back(l);
    }
    { // 8
        Level l; l.question = "Положи яблоко в корзину"; l.kind = Answer::DragOnto; l.target = "apple"; l.onto = "basket";
        l.hint = "Перетащи пальцем"; l.explain = "Готово — яблоко в корзине.";
        l.objs = {{"apple", {150, 140, 80, 80}, true}, {"basket", {480, 250, 200, 110}}};
        l.draw = [](DrawList& d, const Pf& P, float s, const std::vector<Vec2>& off) {
            box(d, P, s, 480, 260, 200, 100, 16, rgb(0xB07A45));
            for (int i = 0; i < 5; ++i) box(d, P, s, 490.f + i * 38, 270, 6, 80, 3, rgb(0x96643A));
            box(d, P, s, 470, 250, 220, 18, 9, rgb(0x96643A));
            disc(d, P, s, 190 + off[0].x, 185 + off[0].y, 38, pal::red);
            box(d, P, s, 186 + off[0].x, 136 + off[0].y, 8, 18, 3, rgb(0x6B4A2B));
            disc(d, P, s, 206 + off[0].x, 148 + off[0].y, 10, pal::green);
        };
        L.push_back(l);
    }
    { // 9
        Level l; l.question = "Нажми на третью букву этого вопроса"; l.kind = Answer::TapQuestionLetter; l.letter = 2;
        l.hint = "Считай буквы в первом слове"; l.explain = "Н-а-ж: третья буква «ж».";
        l.draw = [](DrawList& d, const Pf& P, float s, const std::vector<Vec2>&) {
            const char* w[3] = {"А", "Б", "В"};
            for (int i = 0; i < 3; ++i) { box(d, P, s, 220.f + i * 130, 170, 100, 100, 16, pal::panel); Vec2 c = P(270.f + i * 130, 195); d.text(w[i], c.x, c.y, 44 * s, pal::ink, Align::Center); }
        };
        l.objs = {{"a", {220, 170, 100, 100}}, {"b", {350, 170, 100, 100}}, {"c", {480, 170, 100, 100}}};
        L.push_back(l);
    }
    { // 10
        Level l; l.question = "Разбуди кота"; l.kind = Answer::DragOnto; l.target = "clock"; l.onto = "cat";
        l.hint = "Будильник громкий"; l.explain = "Будильник у уха — и кот проснулся.";
        l.objs = {{"clock", {600, 120, 100, 100}, true}, {"cat", {220, 230, 240, 130}}};
        l.draw = [](DrawList& d, const Pf& P, float s, const std::vector<Vec2>& off) {
            box(d, P, s, 0, 360, 800, 90, 0, rgb(0xD8CCB8));
            box(d, P, s, 220, 280, 240, 80, 40, rgb(0xE8A15A)); disc(d, P, s, 260, 280, 48, rgb(0xE8A15A));
            tri(d, P, {222, 250}, {236, 212}, {254, 240}, rgb(0xE8A15A)); tri(d, P, {268, 238}, {288, 210}, {298, 248}, rgb(0xE8A15A));
            box(d, P, s, 238, 280, 18, 4, 2, pal::dark); box(d, P, s, 268, 280, 18, 4, 2, pal::dark);
            Vec2 z = P(330, 200); d.text("z z z", z.x, z.y, 26 * s, pal::inkSoft);
            float cx = 650 + off[0].x, cy = 170 + off[0].y;
            disc(d, P, s, cx - 30, cy - 42, 14, pal::red); disc(d, P, s, cx + 30, cy - 42, 14, pal::red);
            disc(d, P, s, cx, cy, 46, pal::red); disc(d, P, s, cx, cy, 36, rgb(0xFFFFFF));
            Vec2 c = P(cx, cy), h1 = P(cx, cy - 26), h2 = P(cx + 18, cy);
            d.line(c.x, c.y, h1.x, h1.y, 4 * s, pal::ink); d.line(c.x, c.y, h2.x, h2.y, 4 * s, pal::ink);
        };
        L.push_back(l);
    }
    { // 11
        Level l; l.question = "Что тяжелее: килограмм ваты или килограмм железа?"; l.kind = Answer::Choice;
        l.choices = {"Вата", "Железо", "Одинаково", "Не знаю"}; l.correct = 2;
        l.hint = "Прочитай вопрос ещё раз"; l.explain = "Килограмм — это килограмм.";
        l.draw = [](DrawList& d, const Pf& P, float s, const std::vector<Vec2>&) {
            disc(d, P, s, 260, 200, 60, rgb(0xF4F4F4)); disc(d, P, s, 220, 220, 45, rgb(0xEDEDED)); disc(d, P, s, 300, 225, 45, rgb(0xEDEDED));
            box(d, P, s, 470, 160, 140, 100, 8, rgb(0x8C96A0)); box(d, P, s, 470, 160, 140, 16, 8, rgb(0xA7B0BA));
        };
        L.push_back(l);
    }
    { // 12
        Level l; l.question = "Сколько месяцев имеют 28 дней?"; l.kind = Answer::Choice; l.choices = {"1", "2", "6", "12"}; l.correct = 3;
        l.hint = "Не «ровно 28», а «имеют 28»"; l.explain = "28 дней есть в каждом месяце.";
        l.draw = [](DrawList& d, const Pf& P, float s, const std::vector<Vec2>&) {
            box(d, P, s, 290, 90, 220, 230, 14, pal::panel); box(d, P, s, 290, 90, 220, 50, 14, pal::red);
            Vec2 c = P(400, 160); d.text("28", c.x, c.y, 90 * s, pal::ink, Align::Center);
        };
        L.push_back(l);
    }
    return L;
}

const std::vector<Level>& levels() { static std::vector<Level> l = buildLevels(); return l; }

class TapGame : public Game {
    int level_ = 0, maxLevel_ = 0;
    bool solved_ = false;
    float skipCd_ = 0, hintCd_ = 0, wrongT_ = 0, okT_ = 0;
    bool showHint_ = false;
    Vec2 wrongAt_;
    std::vector<Vec2> off_;   // drag offsets per object (scene units)
    int dragging_ = -1; Vec2 dragStart_, dragOff0_;
    // layout (screen)
    float sx_ = 0, sy_ = 0, sc_ = 1, qy_ = 0, qSize_ = 20;
    Rect backR_, hintR_, skipR_, nextR_, choiceR_[4], qRect_;
    std::vector<float> letterX_; // x of each character boundary of the question (screen)

    const Level& L() const { return levels()[size_t(level_)]; }
    Vec2 toScene(float x, float y) const { return {(x - sx_) / sc_, (y - sy_) / sc_}; }
    void enter(int i) {
        level_ = clampv(i, 0, int(levels().size()) - 1);
        solved_ = false; showHint_ = false; wrongT_ = 0; dragging_ = -1;
        off_.assign(std::max<size_t>(1, L().objs.size()), Vec2{});
    }
    void win() { solved_ = true; okT_ = 0; maxLevel_ = std::max(maxLevel_, level_ + 1); }
    void wrong(float x, float y) { wrongT_ = 0.6f; wrongAt_ = {x, y}; }
    int objAt(Vec2 p) const {
        for (int i = int(L().objs.size()) - 1; i >= 0; --i) {
            Rect r = L().objs[i].r; r.x += off_[i].x; r.y += off_[i].y;
            if (r.contains(p.x, p.y)) return i;
        }
        return -1;
    }

public:
    void start(const std::vector<uint8_t>* save) override {
        int lv = 0;
        if (save) { Reader r(save->data(), save->size()); if (r.u8() == 1) { lv = r.i32(); maxLevel_ = r.i32(); } }
        maxLevel_ = clampv(maxLevel_, 0, int(levels().size()));
        enter(clampv(lv, 0, int(levels().size()) - 1));
    }
    void serialize(Writer& w) override { w.u8(1); w.i32(level_); w.i32(maxLevel_); }
    void update(float dt) override {
        skipCd_ = std::max(0.f, skipCd_ - dt); hintCd_ = std::max(0.f, hintCd_ - dt);
        wrongT_ = std::max(0.f, wrongT_ - dt); okT_ += dt;
    }
    void render(DrawList& d) override {
        float u = ui;
        d.clear(pal::bg);
        char buf[64]; std::snprintf(buf, sizeof buf, "Уровень %d из %d", level_ + 1, int(levels().size()));
        drawTopBar(d, u, "Хитрые вопросы", buf);
        backR_ = backButtonRect(u);
        // question
        qSize_ = 22 * u;
        float maxW = d.width - 40 * u;
        while (DrawList::measure(L().question, qSize_) > maxW && qSize_ > 12 * u) qSize_ -= 1;
        qy_ = 68 * u;
        float qw = DrawList::measure(L().question, qSize_), qx = (d.width - qw) / 2;
        qRect_ = {qx - 6 * u, qy_ - 4 * u, qw + 12 * u, DrawList::lineHeight(qSize_) + 8 * u};
        d.text(L().question, qx, qy_, qSize_, pal::ink);
        // character boundaries for "tap a letter of the question" levels
        letterX_.clear(); letterX_.push_back(qx);
        std::string pre;
        for (size_t i = 0; i < L().question.size();) {
            size_t j = i + 1; while (j < L().question.size() && (L().question[j] & 0xC0) == 0x80) ++j;
            pre += L().question.substr(i, j - i);
            letterX_.push_back(qx + DrawList::measure(pre, qSize_));
            i = j;
        }
        // scene area
        float top = qy_ + DrawList::lineHeight(qSize_) + 12 * u, bottom = d.height - 70 * u;
        bool choice = L().kind == Answer::Choice;
        if (choice) bottom -= 70 * u;
        sc_ = std::min((d.width - 32 * u) / 800.f, (bottom - top) / 450.f);
        sx_ = (d.width - 800 * sc_) / 2; sy_ = top + (bottom - top - 450 * sc_) / 2;
        d.roundRect(sx_, sy_, 800 * sc_, 450 * sc_, 16 * u, rgb(0xEAF4F8));
        auto P = [this](float x, float y) { return Vec2{sx_ + x * sc_, sy_ + y * sc_}; };
        if (L().draw) L().draw(d, P, sc_, off_);
        // cover anything drawn outside the scene box (e.g. the big sun) with the background frame
        d.rect(0, top - 12 * u, d.width, std::max(0.f, sy_ - top + 12 * u), pal::bg);
        d.text(L().question, qx, qy_, qSize_, pal::ink);
        d.rect(0, sy_ + 450 * sc_, d.width, d.height - sy_ - 450 * sc_, pal::bg);
        d.rect(0, sy_, sx_, 450 * sc_, pal::bg); d.rect(sx_ + 800 * sc_, sy_, d.width, 450 * sc_, pal::bg);
        if (choice) {
            float bw = std::min(150 * u, (d.width - 80 * u) / 4), gx = (d.width - (bw * 4 + 24 * u)) / 2;
            for (int i = 0; i < 4 && i < int(L().choices.size()); ++i) {
                choiceR_[i] = {gx + i * (bw + 8 * u), sy_ + 450 * sc_ + 14 * u, bw, 52 * u};
                drawButton(d, choiceR_[i], L().choices[i], u, pal::panel, pal::ink);
            }
        }
        // bottom bar: hint + skip with cooldowns
        float by = d.height - 60 * u;
        hintR_ = {16 * u, by, 180 * u, 46 * u};
        skipR_ = {d.width - 196 * u, by, 180 * u, 46 * u};
        std::snprintf(buf, sizeof buf, hintCd_ > 0 ? "Подсказка %d" : "Подсказка", int(std::ceil(hintCd_)));
        drawButton(d, hintR_, buf, u, pal::panel, pal::ink, hintCd_ <= 0);
        std::snprintf(buf, sizeof buf, skipCd_ > 0 ? "Пропуск %d" : "Пропустить", int(std::ceil(skipCd_)));
        drawButton(d, skipR_, buf, u, pal::panel, pal::ink, skipCd_ <= 0);
        if (showHint_) d.text(L().hint, d.width / 2, by + 12 * u, 15 * u, pal::violet, Align::Center);
        if (wrongT_ > 0) {
            float a = wrongT_ / 0.6f, r = 16 * u;
            d.line(wrongAt_.x - r, wrongAt_.y - r, wrongAt_.x + r, wrongAt_.y + r, 6 * u, withAlpha(pal::red, a));
            d.line(wrongAt_.x - r, wrongAt_.y + r, wrongAt_.x + r, wrongAt_.y - r, 6 * u, withAlpha(pal::red, a));
        }
        if (solved_) {
            d.rect(0, 0, d.width, d.height, rgb(0x000000, 90));
            float w = std::min(520 * u, d.width - 40 * u), h = 200 * u, x = (d.width - w) / 2, y = (d.height - h) / 2;
            d.roundRect(x, y, w, h, 18 * u, pal::panel);
            d.circle(x + w / 2, y + 40 * u, 22 * u, pal::green);
            d.line(x + w / 2 - 10 * u, y + 40 * u, x + w / 2 - 2 * u, y + 48 * u, 5 * u, rgb(0xFFFFFF));
            d.line(x + w / 2 - 2 * u, y + 48 * u, x + w / 2 + 12 * u, y + 32 * u, 5 * u, rgb(0xFFFFFF));
            d.text("Верно!", x + w / 2, y + 70 * u, 22 * u, pal::ink, Align::Center);
            float es = 14 * u; while (DrawList::measure(L().explain, es) > w - 30 * u && es > 9 * u) es -= 0.5f;
            d.text(L().explain, x + w / 2, y + 104 * u, es, pal::inkSoft, Align::Center);
            bool last = level_ + 1 >= int(levels().size());
            nextR_ = {x + w / 2 - 90 * u, y + h - 60 * u, 180 * u, 46 * u};
            drawButton(d, nextR_, last ? "Сначала" : "Дальше", u, pal::blue, rgb(0xFFFFFF));
        }
    }
    void input(const InputEvent& e) override {
        Vec2 sp = toScene(e.x, e.y);
        if (e.type == InputEvent::Cancel) { dragging_ = -1; return; }
        if (e.type == InputEvent::Down && !solved_) {
            int o = objAt(sp);
            if (o >= 0 && L().objs[o].draggable) { dragging_ = o; dragStart_ = sp; dragOff0_ = off_[o]; }
            return;
        }
        if (e.type == InputEvent::Move && dragging_ >= 0) {
            off_[dragging_] = dragOff0_ + (sp - dragStart_);
            return;
        }
        if (e.type != InputEvent::Up) return;
        if (backR_.contains(e.x, e.y)) { wantsExit = true; return; }
        if (solved_) {
            if (nextR_.contains(e.x, e.y)) enter(level_ + 1 >= int(levels().size()) ? 0 : level_ + 1);
            return;
        }
        if (dragging_ >= 0) {
            int was = dragging_; dragging_ = -1;
            float moved = (off_[was] - dragOff0_).len();
            if (L().kind == Answer::DragOnto && L().objs[was].id == L().target) {
                Rect src = L().objs[was].r; src.x += off_[was].x; src.y += off_[was].y;
                for (size_t i = 0; i < L().objs.size(); ++i)
                    if (L().objs[i].id == L().onto && L().objs[i].r.contains(src.x + src.w / 2, src.y + src.h / 2)) { win(); return; }
                if (moved > 10) return;
            }
            if (moved > 10) return; // it was a drag, not a tap
        }
        if (hintR_.contains(e.x, e.y)) { if (hintCd_ <= 0) { showHint_ = true; hintCd_ = 15; } return; }
        if (skipR_.contains(e.x, e.y)) { if (skipCd_ <= 0) { skipCd_ = 30; enter(level_ + 1 >= int(levels().size()) ? 0 : level_ + 1); } return; }
        if (L().kind == Answer::Choice) {
            for (int i = 0; i < int(L().choices.size()) && i < 4; ++i)
                if (choiceR_[i].contains(e.x, e.y)) { if (i == L().correct) win(); else wrong(e.x, e.y); return; }
        }
        if (qRect_.contains(e.x, e.y)) {
            if (L().kind == Answer::TapQuestionLetter) {
                int idx = -1;
                for (size_t i = 0; i + 1 < letterX_.size(); ++i) if (e.x >= letterX_[i] && e.x < letterX_[i + 1]) idx = int(i);
                // letter == -2: any letter of the last word
                int lastSpace = 0, n = 0;
                for (size_t i = 0; i < L().question.size(); ++i) if ((L().question[i] & 0xC0) != 0x80) { if (L().question[i] == ' ') lastSpace = n + 1; ++n; }
                bool ok = L().letter == -2 ? idx >= lastSpace : idx == L().letter;
                if (ok) win(); else wrong(e.x, e.y);
                return;
            }
            wrong(e.x, e.y);
            return;
        }
        if (sp.x < 0 || sp.y < 0 || sp.x > 800 || sp.y > 450) return;
        int o = objAt(sp);
        if (L().kind == Answer::TapObject && o >= 0 && L().objs[o].id == L().target) { win(); return; }
        wrong(e.x, e.y);
    }
};

PG_REGISTER_GAME(regTap, "tap", "Хитрые вопросы", "тап-головоломка", Tier::Flagship, pal::violet,
                 [] { return std::unique_ptr<Game>(new TapGame()); }, false, 3);

} // namespace
} // namespace pg
