// Exercices de Lichess : un objectif à atteindre contre Stockfish.
#include "board_view.hpp"
#include "live_review.hpp"
#include "practice.hpp"
#include "screens.hpp"
#include "widgets.hpp"

#include <algorithm>

namespace {

using chess::Color;

std::string doneKey(const std::string& study, const std::string& chapter) { return "li-" + study + "-" + chapter; }

class StudiesScreen : public Screen {
public:
    void update(App& app, const Input& input) override {
        if (input.action == Action::Back) return app.pop();
        const int chosen = focus_.update(app, input);
        if (chosen >= 0) app.push(makePracticeScreen(practiceStudies()[chosen]));
    }

    void draw(App& app) override {
        const Theme& t = app.theme();
        header(app, "Exercices de Lichess", "En ligne, sans compte. Atteignez l'objectif contre Stockfish");
        const auto& studies = practiceStudies();
        for (int i = 0; i < static_cast<int>(studies.size()); ++i) {
            const SDL_Rect rect{40 + i % 5 * 241, 106 + i / 5 * 92, 233, 84};
            card(app, rect, focus_.id == i, 16);
            app.gfx.text(studies[i].name, rect.x + 18, rect.y + 14, 20, t.text, Align::Left, true, rect.w - 30);
            const std::string prefix = doneKey(studies[i].id, "");
            const auto first = app.settings.coursesDone.lower_bound(prefix);
            const auto done = std::count_if(first, app.settings.coursesDone.end(), [&](const std::string& key) { return key.rfind(prefix, 0) == 0; });
            app.gfx.text(done == 0 ? studies[i].group : plural(static_cast<std::size_t>(done), "réussi", "réussis"),
                         rect.x + 18, rect.y + 48, 16, done == 0 ? t.muted : t.accent, Align::Left, done > 0);
            app.zone(rect, i);
        }
        footer(app, {{Action::Confirm, "Ouvrir"}, {Action::Back, "Retour"}});
    }

private:
    Focus focus_;
};

class PracticeScreen : public Screen {
public:
    explicit PracticeScreen(const PracticeStudy& study) : study_(study) {}

    const GameRecord* record() const override { return &record_; }

    void update(App& app, const Input& input) override {
        if (!requested_) {
            requested_ = true;
            app.library.requestStudy(study_.id);
        }
        if (chapters_.empty()) {
            chapters_ = app.library.takeStudy();
            if (!chapters_.empty()) {
                // Reprendre au premier exercice qui reste à faire.
                std::size_t first = 0;
                while (first < chapters_.size() && done(app, first)) ++first;
                open(first == chapters_.size() ? 0 : first);
            }
            if (input.action == Action::Back) {
                app.library.cancel();
                app.pop();
            } else if (input.action == Action::Confirm && !app.library.loading()) {
                requested_ = false;
            }
            return;
        }
        if (input.action == Action::Back) {
            if (!board_.cancel()) app.pop();
            return;
        }
        if (input.action == Action::L && index_ > 0) return open(index_ - 1);
        if (input.action == Action::R && index_ + 1 < chapters_.size()) return open(index_ + 1);
        if (input.action == Action::X) return open(index_);
        if (input.action == Action::Y) advice_ = !advice_;
        const bool touched = input.tapped && app.hit(input.x, input.y) == NextZone;
        if (result_ != PracticeResult::Ongoing) {
            if (touched || input.action == Action::Confirm) {
                if (result_ == PracticeResult::Failure) return open(index_);
                if (index_ + 1 < chapters_.size()) return open(index_ + 1);
                app.toast("Série terminée !");
                return app.pop();
            }
            return board_.show(app, record_);
        }
        live_.update(record_, app.openings, false);
        const bool mine = record_.size() % 2 == 0;
        const Evaluation* now = live_.position(record_.size());
        if (const auto move = board_.update(app, input, mine)) {
            record_.play(*move);
            turnAt_ = app.now();
        } else if (!mine && now != nullptr && now->best && app.now() - turnAt_ > 500) {
            record_.play(*now->best);
        }
        board_.show(app, record_);
        board_.arrow.reset();
        const Evaluation* last = live_.position(record_.size());
        if (advice_ && last != nullptr && record_.size() % 2 == 0) board_.arrow = last->best;
        result_ = judgeGoal(chapters_[index_].goal, record_, last == nullptr ? std::nullopt : std::optional(last->score));
        if (result_ == PracticeResult::Ongoing) return;
        board_.arrow.reset();
        app.audio.play(AudioCue::Notify);
        if (result_ == PracticeResult::Success) {
            app.settings.coursesDone.insert(doneKey(study_.id, chapters_[index_].id));
            app.settings.save();
        }
    }

    void draw(App& app) override {
        const Theme& t = app.theme();
        const bool ready = !chapters_.empty();
        board_.draw(app, ready && result_ == PracticeResult::Ongoing);
        const SDL_Rect head{SidePanel.x, 32, SidePanel.w, 104};
        app.gfx.round(head, 18, t.card);
        app.gfx.text(study_.name, head.x + 22, head.y + 12, 26, t.text, Align::Left, true, 350);
        app.gfx.text(std::string("lichess.org/study/") + study_.id, head.x + 22, head.y + 72, 16, t.muted);
        if (!ready) {
            const bool failed = !app.library.loading() && !app.library.error().empty();
            app.gfx.text(failed ? app.library.error() : "Chargement des exercices...", head.x + 22, head.y + 46, 18, failed ? inkOf(t, Danger) : t.muted, Align::Left, true, head.w - 44);
            std::vector<Hint> commands{{Action::Back, "Retour"}};
            if (failed) commands.insert(commands.begin(), {Action::Confirm, "Réessayer"});
            return hints(app, {SidePanel.x, 610, SidePanel.w, 78}, commands);
        }
        const PracticeChapter& chapter = chapters_[index_];
        app.gfx.text(say("{0} sur {1}", {std::to_string(index_ + 1), std::to_string(chapters_.size())}), head.x + head.w - 22, head.y + 18, 18, t.accent, Align::Right, true);
        app.gfx.text(chapter.name, head.x + 22, head.y + 46, 17, t.muted, Align::Left, false, head.w - 44);  // en anglais, tel que publié
        if (done(app, index_)) app.gfx.image("badges/meilleur", {head.x + head.w - 48, head.y + 68, 26, 26});

        const SDL_Rect box{SidePanel.x, 146, SidePanel.w, 118};
        app.gfx.shadow(box);
        app.gfx.ring(box, 20, 1, mix(t.card, t.muted, 0.3F), t.card);
        app.gfx.text("Objectif", box.x + 24, box.y + 16, 18, t.accent, Align::Left, true);
        app.gfx.text(record_.at(0).sideToMove == Color::White ? "Vous avez les Blancs" : "Vous avez les Noirs", box.x + box.w - 24, box.y + 17, 17, t.muted, Align::Right);
        app.gfx.paragraph(goalText(chapter.goal), box.x + 24, box.y + 48, box.w - 48, 23, t.text);

        const SDL_Rect strip{SidePanel.x, 274, SidePanel.w, 56};
        const bool success = result_ == PracticeResult::Success, failure = result_ == PracticeResult::Failure;
        app.gfx.round(strip, 16, success ? Good : failure ? Danger : t.card);
        const bool mine = record_.size() % 2 == 0;
        std::string text = success ? "Objectif atteint !" : failure ? "Objectif manqué. Réessayez !" : mine ? "À vous de jouer" : "Stockfish réfléchit...";
        if (!success && !failure && mine && chapter.goal.moves > 0) {
            text = say("{0}, coup {1} sur {2}", {text, std::to_string(record_.size() / 2 + 1), std::to_string(chapter.goal.moves)});
        }
        app.gfx.text(text, strip.x + 22, strip.y + 15, 21, success || failure ? SDL_Color{255, 255, 255, 255} : t.text, Align::Left, true, strip.w - 44);
        int bottom = 596;
        if (result_ != PracticeResult::Ongoing) {
            const SDL_Rect go{SidePanel.x, 536, SidePanel.w, 60};
            button(app, go, failure ? "Recommencer" : index_ + 1 < chapters_.size() ? "Exercice suivant" : "Terminer", true, true);
            app.zone(go, NextZone);
            bottom = 526;
        }
        moves_.view = {SidePanel.x, 340, SidePanel.w, bottom - 340};
        moves_.draw(app, record_);
        hints(app, {SidePanel.x, 610, SidePanel.w, 78},
              {{Action::X, "Recommencer"}, {Action::Y, advice_ ? "Masquer l'aide" : "Aide"}, {Action::L, "Précédent"}, {Action::R, "Suivant"}, {Action::Back, "Retour"}});
    }

private:
    static constexpr int NextZone = 700;

    bool done(const App& app, std::size_t index) const { return app.settings.coursesDone.count(doneKey(study_.id, chapters_[index].id)) > 0; }

    void open(std::size_t index) {
        index_ = index;
        record_ = GameRecord(chapters_[index].start);
        board_ = BoardView();
        board_.flipped = record_.last().sideToMove == Color::Black;
        board_.cursor = board_.flipped ? 52 : 12;
        moves_ = MoveList{};
        result_ = PracticeResult::Ongoing;
        advice_ = false;
    }

    const PracticeStudy& study_;
    std::vector<PracticeChapter> chapters_;
    std::size_t index_ = 0;
    GameRecord record_;
    LiveReview live_;
    BoardView board_;
    MoveList moves_;
    PracticeResult result_ = PracticeResult::Ongoing;
    Uint32 turnAt_ = 0;
    bool requested_ = false, advice_ = false;
};

}  // namespace

std::unique_ptr<Screen> makeStudiesScreen() { return std::make_unique<StudiesScreen>(); }
std::unique_ptr<Screen> makePracticeScreen(const PracticeStudy& study) { return std::make_unique<PracticeScreen>(study); }
