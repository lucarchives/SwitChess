// Choix d'une ouverture et explorateur de variantes.
#include "board_view.hpp"
#include "screens.hpp"
#include "widgets.hpp"

#include <algorithm>

namespace {

using chess::Color;

SDL_Color levelColor(const Theme& theme, const Lesson& lesson) {
    return inkOf(theme, lesson.level[0] == 'F' ? Good : lesson.level[0] == 'M' ? Gold : Danger);
}

class OpeningsScreen : public Screen {
public:
    void update(App& app, const Input& input) override {
        if (input.action == Action::Back) return app.pop();
        const int chosen = focus_.update(app, input);
        if (chosen == 1000 || input.action == Action::X) return app.push(makeExplorerScreen(nullptr));
        if (chosen < 0) return;
        const Lesson& lesson = openingLessons()[chosen];
        app.ask(lesson.name, lesson.idea, {"Apprendre pas à pas", "S'entraîner de mémoire"},
                [&app, &lesson](int choice) {
                    app.push(choice == 0 ? makeGuideScreen(lesson) : makeLessonScreen(lesson));
                });
    }

    void draw(App& app) override {
        const Theme& t = app.theme();
        header(app, "Ouvertures", "Chaque leçon explique tous les coups, le plan et le piège à éviter");
        const auto& lessons = openingLessons();
        int row[2] = {0, 0};
        for (int side = 0; side < 2; ++side) {
            const int x = 40 + side * 608;
            app.gfx.circle(x + 12, 118, 10, t.muted);
            app.gfx.circle(x + 12, 118, 8, side == 0 ? SDL_Color{250, 250, 250, 255} : SDL_Color{25, 25, 28, 255});
            app.gfx.text(side == 0 ? "Avec les Blancs" : "Avec les Noirs", x + 32, 104, 22, t.muted, Align::Left, true);
        }
        for (int i = 0; i < static_cast<int>(lessons.size()); ++i) {
            const int side = lessons[i].side == Color::White ? 0 : 1;
            const int n = row[side]++;
            const SDL_Rect rect{40 + side * 608 + n % 2 * 298, 140 + n / 2 * 70, 288, 62};
            card(app, rect, focus_.id == i, 15);
            app.gfx.text(lessons[i].name, rect.x + 18, rect.y + 8, 20, t.text, Align::Left, true, 254);
            app.gfx.text(lessons[i].eco, rect.x + 18, rect.y + 34, 16, t.accent, Align::Left, true);
            app.gfx.text(app.san(firstMoves(lessons[i])), rect.x + 60, rect.y + 34, 16, t.muted, Align::Left, false, 140);
            app.gfx.text(lessons[i].level, rect.x + rect.w - 16, rect.y + 34, 16, levelColor(t, lessons[i]), Align::Right, true);
            app.zone(rect, i);
        }
        const SDL_Rect explorer{40, 572, 1192, 80};
        card(app, explorer, focus_.id == 1000, 18);
        app.gfx.text("Explorateur libre", explorer.x + 26, explorer.y + 13, 24, t.text, Align::Left, true);
        app.gfx.text(say("Jouez les coups de votre choix : l'application vous dit le nom de l'ouverture et les réponses connues ({0} variantes)",
                         {std::to_string(app.openings.size())}),
                     explorer.x + 26, explorer.y + 45, 18, t.muted);
        app.zone(explorer, 1000);
        footer(app, {{Action::Confirm, "Ouvrir"}, {Action::X, "Explorateur"}, {Action::Back, "Retour"}});
    }

private:
    static std::string firstMoves(const Lesson& lesson) {
        const std::string line = lesson.line;
        std::size_t at = 0;
        for (int i = 0; i < 5 && at != std::string::npos; ++i) at = line.find(' ', at + 1);
        return line.substr(0, at);
    }

    Focus focus_;
};

// Visite guidée : un coup, une explication.
class GuideScreen : public Screen {
public:
    explicit GuideScreen(const Lesson& lesson) : lesson_(lesson) {
        for (const chess::Move& move : chess::parsePgn(lesson.line).moves) record_.play(move);
        record_.goTo(0);
        board_.flipped = lesson.side == Color::Black;
    }

    void update(App& app, const Input& input) override {
        if (input.action == Action::Back) return app.pop();
        if (input.action == Action::X) return app.push(makeExplorerScreen(&lesson_, record_.view()));
        if (input.action == Action::Minus) return app.replace(makeLessonScreen(lesson_));
        if (input.action == Action::Y) board_.flipped = !board_.flipped;
        const bool next = input.action == Action::Confirm || (input.tapped && app.hit(input.x, input.y) == NextZone);
        if (next && record_.atEnd()) return app.replace(makeLessonScreen(lesson_));
        if (next) record_.next();
        else if (browse(record_, input.action)) {}
        else if (const auto ply = moves_.update(app, input, record_)) record_.goTo(*ply);
        board_.show(app, record_);
    }

    void draw(App& app) override {
        const Theme& t = app.theme();
        board_.draw(app, false);
        const std::size_t ply = record_.view(), total = record_.moves().size();
        const SDL_Rect head{SidePanel.x, 32, SidePanel.w, 82};
        app.gfx.round(head, 18, t.card);
        app.gfx.text(lesson_.name, head.x + 22, head.y + 11, 26, t.text, Align::Left, true, 370);
        app.gfx.text(lesson_.level, head.x + head.w - 22, head.y + 16, 18, levelColor(t, lesson_), Align::Right, true);
        app.gfx.text(lesson_.side == Color::White ? "Vous jouez les Blancs" : "Vous jouez les Noirs", head.x + 22, head.y + 46, 17, t.muted);
        app.gfx.text(ply == 0 ? "Introduction" : say("Coup {0} sur {1}", {std::to_string(ply), std::to_string(total)}),
                     head.x + head.w - 22, head.y + 46, 17, t.muted, Align::Right);
        app.gfx.round({head.x + 22, head.y + 72, head.w - 44, 4}, 2, t.raised);
        if (ply > 0) app.gfx.round({head.x + 22, head.y + 72, static_cast<int>((head.w - 44) * ply / total), 4}, 2, t.accent);

        // L'explication : le cœur de l'écran.
        const SDL_Rect box{SidePanel.x, 124, SidePanel.w, ply == total ? 346 : 196};
        app.gfx.shadow(box);
        app.gfx.ring(box, 20, 1, mix(t.card, t.muted, 0.3F), t.card);
        int y = box.y + 18;
        const auto section = [&](const std::string& title, const std::string& text, SDL_Color ink) {
            app.gfx.text(title, box.x + 24, y, 18, ink, Align::Left, true);
            y += 26;
            y += app.gfx.paragraph(text, box.x + 24, y, box.w - 48, 19, t.text) + 8;
        };
        if (ply == 0) {
            section("L'idée", lesson_.idea, t.accent);
            app.gfx.paragraph("Appuyez sur A pour jouer le premier coup. Chaque coup sera expliqué.", box.x + 24, y, box.w - 48, 17, t.muted);
        } else {
            const bool white = ply % 2 == 1;
            const bool mine = white == (lesson_.side == Color::White);
            app.gfx.circle(box.x + 38, y + 17, 13, t.muted);
            app.gfx.circle(box.x + 38, y + 17, 11, white ? SDL_Color{250, 250, 250, 255} : SDL_Color{25, 25, 28, 255});
            app.gfx.text(std::to_string((ply + 1) / 2) + (white ? ". " : "... ") + app.san(record_.sans()[ply - 1]), box.x + 62, y, 28, t.text, Align::Left, true);
            app.gfx.text(mine ? "Votre coup" : "L'adversaire", box.x + box.w - 24, y + 8, 17, mine ? t.accent : t.muted, Align::Right, true);
            y += 46;
            y += app.gfx.paragraph(lesson_.notes[ply - 1], box.x + 24, y, box.w - 48, 21, t.text) + 14;
            if (ply == total) {
                section("Et ensuite ?", lesson_.plan, t.accent);
                section("Piège à éviter", lesson_.trap, inkOf(t, Danger));
            }
        }
        const SDL_Rect next{SidePanel.x, box.y + box.h + 10, SidePanel.w, 54};
        button(app, next, ply == 0 ? "Commencer" : ply == total ? "À vous : jouez-la de mémoire" : "Coup suivant", true, true);
        app.zone(next, NextZone);
        moves_.view = {SidePanel.x, next.y + 64, SidePanel.w, 596 - next.y - 64};
        moves_.draw(app, record_);
        hints(app, {SidePanel.x, 610, SidePanel.w, 78},
              {{Action::L, "Reculer"}, {Action::R, "Avancer"}, {Action::X, "Explorer d'ici"}, {Action::Minus, "S'entraîner"},
               {Action::Y, "Retourner"}, {Action::Back, "Retour"}});
    }

private:
    static constexpr int NextZone = 700;
    const Lesson& lesson_;
    GameRecord record_;
    BoardView board_;
    MoveList moves_;
};

class ExplorerScreen : public Screen {
public:
    ExplorerScreen(const Lesson* lesson, std::size_t ply) : lesson_(lesson) {
        if (lesson_ == nullptr) return;
        for (const chess::Move& move : chess::parsePgn(lesson_->line).moves) record_.play(move);
        record_.goTo(ply);
        board_.flipped = lesson_->side == Color::Black;
    }

    void update(App& app, const Input& input) override {
        if (input.action == Action::Back) {
            if (!board_.cancel()) app.pop();
            return;
        }
        if (browse(record_, input.action)) return board_.show(app, record_);
        if (input.action == Action::Y) board_.flipped = !board_.flipped;
        if (input.action == Action::Minus) onBoard_ = !onBoard_;
        if (input.action == Action::X) {
            record_ = GameRecord();
            lesson_ = nullptr;
            list_.reset();
        }
        if (const auto ply = moves_.update(app, input, record_)) record_.goTo(*ply);
        refresh(app);
        const int chosen = list_.update(app, input, static_cast<int>(options_.size()), !onBoard_);
        if (chosen >= 0) play(options_[chosen].move);
        else if (const auto move = board_.update(app, input, true, onBoard_)) play(*move);
        board_.show(app, record_);
        refresh(app);
    }

    void draw(App& app) override {
        const Theme& t = app.theme();
        refresh(app);
        board_.draw(app, onBoard_);
        const SDL_Rect head{SidePanel.x, 32, SidePanel.w, 104};
        app.gfx.round(head, 18, t.card);
        const Opening* opening = openingOf(app, record_);
        const std::string name = opening == nullptr ? "Position de départ" : openingName(opening->name);
        app.gfx.text(opening == nullptr ? lesson_ != nullptr ? lesson_->name : "Explorateur" : opening->eco,
                     head.x + 22, head.y + 13, 18, t.accent, Align::Left, true);
        app.gfx.text(name, head.x + 22, head.y + 38, 25, t.text, Align::Left, true, head.w - 44);
        app.gfx.text(options_.empty() ? "Fin des coups connus : à vous d'inventer la suite"
                                      : say("{0}. Le nombre à droite : ses variantes", {plural(options_.size(), "réponse connue", "réponses connues")}),
                     head.x + 22, head.y + 72, 17, t.muted);
        int top = 146;
        if (lesson_ != nullptr) {
            const SDL_Rect idea{SidePanel.x, top, SidePanel.w, 72};
            app.gfx.round(idea, 16, t.raised);
            app.gfx.paragraph(lesson_->idea, idea.x + 22, idea.y + 12, idea.w - 44, 18, t.text);
            top += 82;
        }
        list_.view = {SidePanel.x, top, SidePanel.w - 14, 424 - top};
        list_.itemHeight = 54;
        app.gfx.clip(&list_.view);
        for (int i = 0; i < static_cast<int>(options_.size()); ++i) {
            if (!list_.visible(i)) continue;
            const SDL_Rect rect = list_.item(i);
            const bool focused = !onBoard_ && i == list_.focus;
            app.gfx.round(rect, 12, focused ? t.accent : t.card);
            const SDL_Color ink = focused ? t.onAccent : t.text;
            const SDL_Color soft = focused ? t.onAccent : t.muted;
            app.gfx.text(app.san(chess::toSan(record_.shown(), options_[i].move)), rect.x + 18, rect.y + 10, 21, ink, Align::Left, true);
            const Opening* named = options_[i].opening;
            app.gfx.text(named == nullptr ? "Vers d'autres variantes" : openingName(named->name),
                         rect.x + 96, rect.y + 13, 17, soft, Align::Left, false, rect.w - 220);
            app.gfx.text(plural(options_[i].lines, "variante", "variantes"),
                         rect.x + rect.w - 16, rect.y + 13, 17, soft, Align::Right, true);
        }
        app.gfx.clip(nullptr);
        list_.drawBar(app, static_cast<int>(options_.size()));
        if (options_.empty()) {
            app.gfx.text("Aucun coup connu à partir d'ici", SidePanel.x + SidePanel.w / 2, top + 30, 19, t.muted, Align::Center);
        }
        moves_.view = {SidePanel.x, 434, SidePanel.w, 162};
        moves_.draw(app, record_);
        hints(app, {SidePanel.x, 610, SidePanel.w, 78},
              {{Action::L, "Reculer"}, {Action::R, "Avancer"}, {Action::Minus, onBoard_ ? "Liste" : "Plateau"},
               {Action::X, "Départ"}, {Action::Y, "Retourner"}, {Action::Back, "Retour"}});
    }

private:
    void play(const chess::Move& move) {
        if (!record_.atEnd() && record_.moves()[record_.view()] == move) {
            record_.next();
            return;
        }
        record_.truncateToView();
        record_.play(move);
    }

    void refresh(const App& app) {
        const std::string& key = record_.keyAt(record_.view());
        if (key == key_) return;
        key_ = key;
        options_ = app.openings.continuations(record_.shown());
        list_.reset();
        // Dans une leçon, la suite de la variante est présélectionnée.
        for (int i = 0; !record_.atEnd() && i < static_cast<int>(options_.size()); ++i) {
            if (options_[i].move == record_.moves()[record_.view()]) list_.focus = i;
        }
        if (!options_.empty() && list_.view.h > 0) list_.ensureVisible(static_cast<int>(options_.size()));
    }

    const Lesson* lesson_;
    GameRecord record_;
    BoardView board_;
    MoveList moves_;
    ScrollList list_;
    std::vector<Continuation> options_;
    std::string key_;
    bool onBoard_ = false;
};

}  // namespace

std::unique_ptr<Screen> makeOpeningsScreen() { return std::make_unique<OpeningsScreen>(); }
std::unique_ptr<Screen> makeGuideScreen(const Lesson& lesson) { return std::make_unique<GuideScreen>(lesson); }
std::unique_ptr<Screen> makeExplorerScreen(const Lesson* lesson, std::size_t ply) {
    return std::make_unique<ExplorerScreen>(lesson, ply);
}
