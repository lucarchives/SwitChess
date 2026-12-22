// Problèmes contre la montre : 3 minutes, 5 minutes, ou sans pendule. Trois erreurs arrêtent la série.
#include "board_view.hpp"
#include "online.hpp"
#include "screens.hpp"
#include "widgets.hpp"

#include <algorithm>
#include <cmath>

namespace {

using chess::Color;

constexpr int Lives = 3;
struct RushMode {
    const char* name;
    const char* detail;
    int seconds;  // 0 : sans pendule
};
constexpr RushMode Modes[3] = {
    {"3 minutes", "Le plus possible en trois minutes. Trois erreurs, et c'est fini.", 180},
    {"5 minutes", "Un peu plus de temps pour réfléchir. Toujours trois erreurs au maximum.", 300},
    {"Survie", "Sans pendule : allez le plus loin possible avant la troisième erreur.", 0},
};

class RushGameScreen : public Screen {
public:
    explicit RushGameScreen(int mode) : mode_(mode), left_(Modes[mode].seconds * 1000L) {}

    const GameRecord* record() const override { return &record_; }

    void update(App& app, const Input& input) override {
        if (!started_) {
            started_ = true;
            seen_ = app.settings.solvedIds;
            app.audio.play(AudioCue::GameStart);
            next(app);
        }
        if (over_) return finished(app, input);
        if (input.action == Action::Back) {
            if (board_.cancel()) return;
            return app.ask("Arrêter la série ?", "Votre score actuel sera gardé.", {"Continuer", "Arrêter"},
                           [this, &app](int choice) { if (choice == 1) stop(app); });
        }
        clock(app);
        if (over_) return;
        const bool myTurn = (record_.size() % 2 == 1) == puzzle_.opponentFirst;
        if (failedAt_ != 0) {
            // La bonne réponse reste affichée un instant.
            if (app.now() - failedAt_ > 1100) {
                if (static_cast<int>(missed_.size()) >= Lives) stop(app);
                else next(app);
            }
        } else if (record_.size() == puzzle_.moves.size()) {
            if (app.now() - turnAt_ > 260) next(app);
        } else if (myTurn) {
            if (const auto move = board_.update(app, input, true)) answer(app, *move);
        } else if (app.now() - turnAt_ > (record_.size() == 0 ? 350U : 260U)) {
            advance(app);
        }
        board_.show(app, record_);
    }

    void draw(App& app) override {
        const Theme& t = app.theme();
        board_.draw(app, !over_);
        const SDL_Rect head{SidePanel.x, 32, SidePanel.w, 150};
        app.gfx.round(head, 20, t.card);
        app.gfx.text(Modes[mode_].name, head.x + 24, head.y + 16, 20, t.accent, Align::Left, true, 250);
        app.gfx.text(std::to_string(solved_), head.x + 24, head.y + 42, 70, t.text, Align::Left, true);
        if (Modes[mode_].seconds > 0) {
            const bool hurry = left_ < 20000;
            app.gfx.text(clockText(left_), head.x + head.w - 24, head.y + 20, 48, hurry ? inkOf(t, Danger) : t.text, Align::Right, true);
        }
        for (int i = 0; i < Lives; ++i) {
            const bool lost = i < static_cast<int>(missed_.size());
            app.gfx.image(lost ? "badges/gaffe" : "badges/bon", {head.x + head.w - 24 - (Lives - i) * 44 + 6, head.y + 96, 38, 38}, lost ? 255 : 70);
        }

        const SDL_Rect strip{SidePanel.x, 192, SidePanel.w, 82};
        SDL_Color fill = t.card, ink = t.text, soft = t.muted;
        std::string line1, line2;
        const Color side = mySide();
        if (over_) {
            fill = t.accent;
            ink = soft = t.onAccent;
            line1 = record_broken_ ? "Nouveau record !" : "Série terminée !";
            line2 = say("Votre record : {0}", {std::to_string(app.settings.rushBest[mode_])});
        } else if (failedAt_ != 0) {
            fill = Danger;
            ink = soft = {255, 255, 255, 255};
            line1 = "Raté";
            line2 = say("Il fallait jouer {0}", {app.san(record_.sans().empty() ? "" : record_.sans().back())});
        } else {
            line1 = side == Color::White ? "Trait aux Blancs" : "Trait aux Noirs";
            line2 = say("Difficulté {0}", {std::to_string(puzzle_.rating)});
        }
        app.gfx.round(strip, 16, fill);
        app.gfx.text(line1, strip.x + 22, strip.y + 13, 24, ink, Align::Left, true, strip.w - 44);
        app.gfx.text(line2, strip.x + 22, strip.y + 47, 18, soft, Align::Left, false, strip.w - 44);

        // La série : un point par problème.
        const SDL_Rect trail{SidePanel.x, 284, SidePanel.w, over_ ? 124 : 300};
        app.gfx.round(trail, 18, t.card);
        app.gfx.text("La série", trail.x + 22, trail.y + 14, 17, t.muted, Align::Left, true);
        const int columns = 14, rows = (trail.h - 58) / 34;
        const int first = std::max(0, (static_cast<int>(trail_.size()) - columns * rows + columns - 1) / columns * columns);
        for (int i = first; i < static_cast<int>(trail_.size()); ++i) {
            const int k = i - first;
            app.gfx.circle(trail.x + 38 + k % columns * 35, trail.y + 58 + k / columns * 34, 12, trail_[i] ? Good : Danger);
        }
        if (over_) {
            const std::pair<const char*, std::string> facts[3] = {
                {"Résolus", std::to_string(solved_)}, {"Difficulté atteinte", hardest_ == 0 ? "-" : std::to_string(hardest_)}, {"Ratés", std::to_string(missed_.size())}};
            const int width = (SidePanel.w - 20) / 3;
            for (int i = 0; i < 3; ++i) {
                const SDL_Rect rect{SidePanel.x + i * (width + 10), 418, width, 84};
                app.gfx.round(rect, 16, t.card);
                app.gfx.text(facts[i].second, rect.x + width / 2, rect.y + 11, 29, t.text, Align::Center, true);
                app.gfx.text(facts[i].first, rect.x + width / 2, rect.y + 52, 16, t.muted, Align::Center, false, width - 12);
            }
            const SDL_Rect again{SidePanel.x, 516, SidePanel.w, 60};
            button(app, again, "Rejouer", true, true);
            app.zone(again, AgainZone);
        }
        std::vector<Hint> commands;
        if (over_) {
            commands.push_back({Action::Confirm, "Rejouer"});
            if (!missed_.empty()) commands.push_back({Action::X, "Revoir les ratés"});
        }
        commands.push_back({Action::Back, over_ ? "Retour" : "Arrêter"});
        hints(app, {SidePanel.x, 610, SidePanel.w, 78}, commands);
    }

private:
    static constexpr int AgainZone = 700;

    Color mySide() const {
        const Color first = puzzle_.start.sideToMove;
        return !puzzle_.opponentFirst ? first : first == Color::White ? Color::Black : Color::White;
    }

    void clock(App& app) {
        const Uint32 elapsed = lastAt_ == 0 ? 0 : app.now() - lastAt_;
        lastAt_ = app.now();
        // Un long trou, c'est un dialogue ou la console en veille.
        if (Modes[mode_].seconds == 0 || elapsed > 1000) return;
        left_ = std::max(0L, left_ - static_cast<long>(elapsed));
        if (left_ == 0) stop(app);
    }

    void next(App& app) {
        // De plus en plus dur : on part bien en dessous de tout le monde.
        const int target = std::min(2600, 500 + solved_ * 32);
        if (!app.puzzles.pick({}, target, seen_, app.random, puzzle_)) return stop(app);
        seen_.insert(puzzle_.id);
        record_ = GameRecord(puzzle_.start);
        board_.reset();
        board_.flipped = mySide() == Color::Black;
        board_.hint = board_.wrong = -1;
        failedAt_ = 0;
        turnAt_ = app.now();
    }

    void advance(App& app) {
        record_.play(puzzle_.moves[record_.size()]);
        turnAt_ = app.now();
    }

    void answer(App& app, const chess::Move& move) {
        if (!(move == puzzle_.moves[record_.size()])) {
            // Un autre mat vaut la solution.
            chess::Position after = record_.last();
            chess::Undo undo;
            chess::makeMove(after, move, undo);
            if (!chess::isInCheck(after, after.sideToMove) || !chess::legalMoves(after).empty()) {
                missed_.push_back(puzzle_);
                trail_.push_back(false);
                board_.cancel();
                advance(app);
                failedAt_ = std::max<Uint32>(1, app.now());
                app.audio.play(AudioCue::Notify);
                return;
            }
            puzzle_.moves.resize(record_.size());
            puzzle_.moves.push_back(move);
        }
        advance(app);
        if (record_.size() < puzzle_.moves.size()) return;
        ++solved_;
        hardest_ = std::max(hardest_, puzzle_.rating);
        trail_.push_back(true);
    }

    void stop(App& app) {
        if (over_) return;
        over_ = true;
        board_.cancel();
        int& best = app.settings.rushBest[mode_];
        record_broken_ = solved_ > best;
        if (record_broken_) {
            best = solved_;
            app.settings.save();
        }
        app.audio.play(AudioCue::GameEnd);
    }

    void finished(App& app, const Input& input) {
        if (input.action == Action::Back) return app.pop();
        if (input.action == Action::X && !missed_.empty()) return app.push(makePuzzlesScreen(missed_));
        if (input.action == Action::Confirm || (input.tapped && app.hit(input.x, input.y) == AgainZone)) {
            return app.replace(std::make_unique<RushGameScreen>(mode_));
        }
        board_.show(app, record_);
    }

    int mode_;
    long left_;
    Puzzle puzzle_;
    GameRecord record_;
    BoardView board_;
    std::unordered_set<std::string> seen_;
    std::vector<Puzzle> missed_;
    std::vector<bool> trail_;
    int solved_ = 0, hardest_ = 0;
    bool started_ = false, over_ = false, record_broken_ = false;
    Uint32 turnAt_ = 0, failedAt_ = 0, lastAt_ = 0;
};

class RushScreen : public Screen {
public:
    void update(App& app, const Input& input) override {
        if (input.action == Action::Back) return app.pop();
        const int chosen = focus_.update(app, input);
        if (chosen >= 0) app.push(std::make_unique<RushGameScreen>(chosen));
    }

    void draw(App& app) override {
        const Theme& t = app.theme();
        header(app, "Contre la montre", "Des problèmes de plus en plus durs, à la suite");
        static const char* icons[3] = {"progres/chrono", "progres/chrono-5", "progres/survie"};
        for (int i = 0; i < 3; ++i) {
            const SDL_Rect rect{40 + i * 404, 120, 392, 420};
            card(app, rect, focus_.id == i, 26);
            app.gfx.image(icons[i], {rect.x + 126, rect.y + 34, 140, 140});
            app.gfx.text(Modes[i].name, rect.x + 196, rect.y + 192, 32, t.text, Align::Center, true, 340);
            app.gfx.paragraph(Modes[i].detail, rect.x + 34, rect.y + 246, 324, 19, t.muted, 80);
            app.gfx.round({rect.x + 34, rect.y + 340, 324, 52}, 14, focus_.id == i ? t.card : t.raised);
            app.gfx.text("Record", rect.x + 54, rect.y + 354, 19, t.muted);
            app.gfx.text(std::to_string(app.settings.rushBest[i]), rect.x + 338, rect.y + 348, 28, t.accent, Align::Right, true);
            app.zone(rect, i);
        }
        app.gfx.text("Votre niveau tactique ne change pas dans ce mode.", 640, 572, 18, t.muted, Align::Center);
        footer(app, {{Action::Confirm, "Commencer"}, {Action::Back, "Retour"}});
    }

private:
    Focus focus_;
};

}  // namespace

std::unique_ptr<Screen> makeRushScreen() { return std::make_unique<RushScreen>(); }
