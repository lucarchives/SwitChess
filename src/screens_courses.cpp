// Leçons : le sommaire, et une leçon illustrée avec ses exercices.
#include "board_view.hpp"
#include "courses.hpp"
#include "screens.hpp"
#include "widgets.hpp"

#include <algorithm>
#include <sstream>

namespace {

using chess::Color;

SDL_Color levelInk(const Theme& theme, const Course& course) {
    return inkOf(theme, course.level[0] == 'F' ? Good : course.level[0] == 'M' ? Gold : Danger);
}

std::vector<std::string> words(const char* text) {
    std::vector<std::string> result;
    std::istringstream stream(text == nullptr ? "" : text);
    for (std::string word; stream >> word;) result.push_back(word);
    return result;
}

int squareOf(const std::string& name) { return name[0] - 'a' + (name[1] - '1') * 8; }

const Course* courseAt(int index) {
    const auto& groups = courseGroups();
    const int group = index / CoursesPerGroup;
    return index < 0 || group >= static_cast<int>(groups.size()) ? nullptr : &groups[group].courses[index % CoursesPerGroup];
}

int indexOf(const Course& course) {
    int index = 0;
    while (courseAt(index) != &course) ++index;
    return index;
}

class CoursesScreen : public Screen {
public:
    void update(App& app, const Input& input) override {
        if (input.action == Action::Back) return app.pop();
        if (first_) {  // reprendre à la première leçon qui reste à faire
            first_ = false;
            for (int i = 0; courseAt(i) != nullptr; ++i) {
                if (app.settings.coursesDone.count(courseAt(i)->key) > 0) continue;
                focus_.id = i;
                break;
            }
        }
        const int chosen = focus_.update(app, input);
        if (input.action == Action::X || chosen == LichessId) return app.push(makeStudiesScreen());
        if (input.action == Action::Y || chosen == FamousId) return app.push(makeFamousGamesScreen());
        if (const Course* course = courseAt(chosen)) app.push(makeCourseScreen(*course));
    }

    void draw(App& app) override {
        const Theme& t = app.theme();
        const auto& groups = courseGroups();
        std::size_t done = 0;
        for (int i = 0; courseAt(i) != nullptr; ++i) done += app.settings.coursesDone.count(courseAt(i)->key);
        header(app, "Leçons", say("{0} sur {1}", {plural(done, "leçon terminée", "leçons terminées"), std::to_string(groups.size() * CoursesPerGroup)}));
        for (int i = 0; courseAt(i) != nullptr; ++i) {
            const int column = i / CoursesPerGroup, row = i % CoursesPerGroup;
            const Course& course = *courseAt(i);
            const SDL_Rect rect{40 + column * 201, 138 + row * 122, 195, 114};
            if (row == 0) {
                static const char* icons[6] = {"bases", "tactique", "mats", "strategie", "finales", "methode"};
                int size = 20;
                while (size > 13 && 44 + app.gfx.textWidth(groups[column].name, size, true) > rect.w) --size;
                const int x = rect.x + (rect.w - 44 - app.gfx.textWidth(groups[column].name, size, true)) / 2;
                app.gfx.image(std::string("lecons/") + icons[column], {x, 97, 34, 34});
                app.gfx.text(groups[column].name, x + 44, 114 - size * 5 / 8, size, t.muted, Align::Left, true);
            }
            card(app, rect, focus_.id == i, 18);
            app.gfx.paragraph(course.name, rect.x + 16, rect.y + 14, rect.w - 28, 20, t.text);
            app.gfx.text(course.level, rect.x + 16, rect.y + 84, 16, levelInk(t, course), Align::Left, true);
            if (app.settings.coursesDone.count(course.key) > 0) app.gfx.image("badges/meilleur", {rect.x + rect.w - 40, rect.y + 78, 28, 28});
            app.zone(rect, i);
        }
        if (const Course* course = courseAt(focus_.id)) app.gfx.text(course->summary, 42, 632, 19, t.muted, Align::Left, true);
        const SDL_Rect more{940, 34, 300, 50};
        button(app, more, "Exercices de Lichess", focus_.id == LichessId);
        app.zone(more, LichessId);
        const SDL_Rect famous{628, 34, 300, 50};
        button(app, famous, "Parties célèbres", focus_.id == FamousId);
        app.zone(famous, FamousId);
        footer(app, {{Action::Confirm, "Commencer"}, {Action::Y, "Parties célèbres"}, {Action::X, "Lichess"}, {Action::Back, "Retour"}});
    }

private:
    static constexpr int LichessId = 300, FamousId = 301;
    Focus focus_;
    bool first_ = true;
};

class CourseScreen : public Screen {
public:
    explicit CourseScreen(const Course& course) : course_(course), solved_(course.steps.size(), false) { open(0); }

    const GameRecord* record() const override { return &record_; }

    void update(App& app, const Input& input) override {
        if (input.action == Action::Back) {
            if (!board_.cancel()) app.pop();
            return;
        }
        if (input.action == Action::L && step_ > 0) return open(step_ - 1);
        if (input.action == Action::R && step_ + 1 < course_.steps.size()) return open(step_ + 1);
        if (input.action == Action::Y) board_.flipped = !board_.flipped;
        const bool touched = input.tapped && app.hit(input.x, input.y) == NextZone;
        if (finished()) {
            if (touched || input.action == Action::Confirm) return next(app);
        } else {
            if (input.action == Action::X) help();
            exercise(app, input);
        }
        board_.show(app, record_);
    }

    void draw(App& app) override {
        const Theme& t = app.theme();
        const CourseStep& step = course_.steps[step_];
        board_.draw(app, !finished());
        const SDL_Rect head{SidePanel.x, 32, SidePanel.w, 82};
        app.gfx.round(head, 18, t.card);
        app.gfx.text(course_.name, head.x + 22, head.y + 11, 25, t.text, Align::Left, true, 370);
        app.gfx.text(course_.level, head.x + head.w - 22, head.y + 16, 18, levelInk(t, course_), Align::Right, true);
        app.gfx.text(course_.summary, head.x + 22, head.y + 45, 17, t.muted, Align::Left, false, 370);
        const std::size_t total = course_.steps.size();
        app.gfx.text(say("{0} sur {1}", {std::to_string(step_ + 1), std::to_string(total)}), head.x + head.w - 22, head.y + 45, 17, t.muted, Align::Right);
        const int part = (head.w - 44) / static_cast<int>(total);
        for (std::size_t i = 0; i < total; ++i) {
            app.gfx.round({head.x + 22 + static_cast<int>(i) * part, head.y + 72, part - 5, 4}, 2, i <= step_ ? t.accent : t.raised);
        }

        const SDL_Rect box{SidePanel.x, 124, SidePanel.w, 236};
        app.gfx.shadow(box);
        app.gfx.ring(box, 20, 1, mix(t.card, t.muted, 0.3F), t.card);
        app.gfx.text(step.solution == nullptr ? "À retenir" : "À vous", box.x + 24, box.y + 16, 18, t.accent, Align::Left, true);
        app.gfx.paragraph(step.text, box.x + 24, box.y + 46, box.w - 48, 21, t.text);

        if (step.solution != nullptr) {
            const SDL_Rect feedback{SidePanel.x, 370, SidePanel.w, 126};
            app.gfx.round(feedback, 18, t.card);
            const char* badge = finished() ? "badges/meilleur" : wrong_ ? "badges/erreur" : "badges/tres-bon";
            app.gfx.image(badge, {feedback.x + 20, feedback.y + 18, 40, 40});
            const std::string side = record_.at(0).sideToMove == Color::White ? "Les Blancs jouent" : "Les Noirs jouent";
            app.gfx.text(finished() ? "Bravo !" : wrong_ ? "Pas tout à fait" : side, feedback.x + 74, feedback.y + 24, 23, t.text, Align::Left, true);
            app.gfx.paragraph(finished() ? step.success : wrong_ ? "Ce n'est pas l'idée de la leçon. Réessayez, ou demandez un indice." :
                                  played_ > 0 ? "Très bien. Continuez !" : "Trouvez le coup sur l'échiquier.",
                              feedback.x + 24, feedback.y + 66, feedback.w - 48, 18, t.muted);
        }
        if (finished()) {
            const SDL_Rect go{SidePanel.x, 508, SidePanel.w, 60};
            button(app, go, step_ + 1 == total ? "Terminer la leçon" : "Continuer", true, true);
            app.zone(go, NextZone);
        }
        std::vector<Hint> commands{{Action::L, "Précédent"}, {Action::R, "Suivant"}, {Action::Y, "Retourner"}, {Action::Back, "Quitter"}};
        if (!finished()) commands.insert(commands.begin(), {Action::X, board_.hint >= 0 ? "Montrer le coup" : "Indice"});
        hints(app, {SidePanel.x, 610, SidePanel.w, 78}, commands);
    }

private:
    static constexpr int NextZone = 700;

    bool finished() const { return played_ == line_.size(); }

    void open(std::size_t step) {
        step_ = step;
        const CourseStep& now = course_.steps[step];
        record_ = GameRecord(now.fen == nullptr ? chess::initialPosition() : chess::positionFromFen(now.fen));
        line_ = words(now.solution);
        played_ = 0;
        wrong_ = false;
        board_ = BoardView();
        board_.flipped = now.solution != nullptr && record_.last().sideToMove == Color::Black;
        board_.cursor = board_.flipped ? 52 : 12;
        board_.dots = true;
        for (const std::string& square : words(now.squares)) board_.marked.push_back(squareOf(square));
        for (const std::string& arrow : words(now.arrows)) {
            board_.arrows.push_back({squareOf(arrow), squareOf(arrow.substr(2)), chess::PieceType::Empty});
        }
    }

    // Coups acceptés à ce point de la ligne ; le premier est celui de la leçon.
    std::vector<chess::Move> expected() const {
        std::vector<chess::Move> moves;
        std::istringstream choices(line_[played_]);
        for (std::string san; std::getline(choices, san, '|');) {
            if (const auto move = chess::parseSan(record_.last(), san)) moves.push_back(*move);
        }
        return moves;
    }

    void help() {
        if (played_ % 2 == 1) return;
        const chess::Move move = expected().front();
        if (board_.hint >= 0) board_.arrow = move;
        board_.hint = move.from;
    }

    void play(App& app, const chess::Move& move) {
        record_.play(move);
        ++played_;
        turnAt_ = app.now();
        board_.arrow.reset();
        board_.arrows.clear();
        board_.marked.clear();
        board_.wrong = -1;
        wrong_ = false;
        if (finished()) solved_[step_] = true;
    }

    void exercise(App& app, const Input& input) {
        if (board_.wrong >= 0 && app.now() - turnAt_ > 700) board_.wrong = -1;
        if (played_ % 2 == 1) {
            if (app.now() - turnAt_ > 650) play(app, expected().front());
            return;
        }
        const auto move = board_.update(app, input, true);
        if (!move) return;
        const std::vector<chess::Move> good = expected();
        if (std::find(good.begin(), good.end(), *move) != good.end()) return play(app, *move);
        // Un autre mat vaut toujours la solution.
        GameRecord other(record_.last());
        other.play(*move);
        if (other.status().reason == chess::EndReason::Checkmate) {
            line_.resize(played_ + 1);
            return play(app, *move);
        }
        wrong_ = true;
        turnAt_ = app.now();
        board_.reject(move->to);
        app.audio.play(AudioCue::Notify);
    }

    void next(App& app) {
        if (step_ + 1 < course_.steps.size()) return open(step_ + 1);
        for (std::size_t i = 0; i < solved_.size(); ++i) {
            if (course_.steps[i].solution == nullptr || solved_[i]) continue;
            app.toast("Il reste un exercice à réussir");
            return open(i);
        }
        app.settings.coursesDone.insert(course_.key);
        app.settings.save();
        const Course* following = courseAt(indexOf(course_) + 1);
        if (following == nullptr) {
            app.toast("Leçon terminée. C'était la dernière !");
            return app.pop();
        }
        app.ask("Leçon terminée", say("Leçon suivante : {0}.", {following->name}), {"Continuer", "Sommaire"},
                [&app, following](int choice) {
                    if (choice == 0) app.replace(makeCourseScreen(*following));
                    else app.pop();
                });
    }

    const Course& course_;
    std::vector<bool> solved_;
    std::size_t step_ = 0, played_ = 0;
    GameRecord record_;
    std::vector<std::string> line_;
    BoardView board_;
    Uint32 turnAt_ = 0;
    bool wrong_ = false;
};

}  // namespace

std::unique_ptr<Screen> makeCoursesScreen() { return std::make_unique<CoursesScreen>(); }
std::unique_ptr<Screen> makeCourseScreen(const Course& course) { return std::make_unique<CourseScreen>(course); }
