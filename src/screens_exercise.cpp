// Problèmes (base locale, Lichess et chess.com) et entraînement aux ouvertures.
#include "board_view.hpp"
#include "puzzle_path.hpp"
#include "screens.hpp"
#include "widgets.hpp"

#include <algorithm>

namespace {

using chess::Color;

class PuzzlesScreen : public Screen {
public:
    void update(App& app, const Input& input) override {
        if (input.action == Action::Back) return app.pop();
        if (input.action == Action::X) {  // le même thème, puisé en ligne
            const bool theme = focus_.id >= 0 && focus_.id < static_cast<int>(puzzleThemes().size());
            return app.push(makePuzzleScreen(PuzzleSource::Lichess, theme ? puzzleThemes()[focus_.id].key : ""));
        }
        const int chosen = focus_.update(app, input);
        if (chosen < 0) return;
        if (chosen == PathId) app.push(makePathScreen());
        else if (chosen == RushId) app.push(makeRushScreen());
        else if (chosen == MistakesId) app.push(makeMistakesScreen());
        else if (chosen == 100) app.push(makePuzzleScreen(PuzzleSource::ChessComDaily, {}));
        else if (chosen == 101) app.push(makePuzzleScreen(PuzzleSource::ChessComRandom, {}));
        else if (chosen == 102) app.push(makePuzzleScreen(PuzzleSource::LichessDaily, {}));
        else if (chosen == 103) app.push(makePuzzleScreen(PuzzleSource::Lichess, {}));
        else app.push(makePuzzleScreen(PuzzleSource::Local, puzzleThemes()[chosen].key));
    }

    void draw(App& app) override {
        const Theme& t = app.theme();
        const Settings& s = app.settings;
        header(app, "Problèmes", say("{0} positions disponibles hors ligne", {std::to_string(app.puzzles.size())}));
        // Le parcours d'abord : c'est la porte d'entrée.
        const int level = currentLevel(s), rank = level / LevelsPerRank;
        const SDL_Rect path{40, 104, 320, 196};
        card(app, path, focus_.id == PathId, 20);
        medal(app, rank, path.x + 62, path.y + 62, 38, true);
        app.gfx.text("Parcours", path.x + 118, path.y + 24, 16, t.accent, Align::Left, true);
        app.gfx.text(ranks()[rank].name, path.x + 118, path.y + 44, 30, t.text, Align::Left, true, 190);
        app.gfx.text(say("Niveau {0} sur {1}", {std::to_string(level % LevelsPerRank + 1), std::to_string(LevelsPerRank)}), path.x + 118, path.y + 82, 17, t.muted);
        for (int i = 0; i < LevelsPerRank; ++i) {
            app.gfx.round({path.x + 24 + i * 27, path.y + 120, 22, 8}, 4,
                          s.levelStars(rank * LevelsPerRank + i) > 0 ? ranks()[rank].color : mix(t.raised, t.muted, 0.25F));
        }
        app.gfx.image("badges/etoile", {path.x + 24, path.y + 146, 28, 28});
        app.gfx.text(std::to_string(totalStars(s)) + " / " + std::to_string(LevelCount * 3), path.x + 60, path.y + 147, 20, t.text, Align::Left, true);
        app.gfx.text("Continuer", path.x + path.w - 24, path.y + 147, 20, t.accent, Align::Right, true);
        app.zone(path, PathId);

        const SDL_Rect stats{40, 308, 320, 64};
        app.gfx.round(stats, 18, t.card);
        app.gfx.text(std::to_string(s.puzzleRating), stats.x + 24, stats.y + 9, 36, t.text, Align::Left, true);
        app.gfx.text("Votre niveau", stats.x + 296, stats.y + 9, 15, t.muted, Align::Right);
        app.gfx.text(levelText(s.puzzleRating), stats.x + 296, stats.y + 29, 19, t.accent, Align::Right, true);
        const std::size_t due = app.revisions.dueMistakes(today()).size();
        const struct { int id; const char* icon; const char* name; std::string detail; bool lit; } extras[2] = {
            {RushId, "progres/chrono", "Chrono", say("Record : {0}", {std::to_string(*std::max_element(s.rushBest.begin(), s.rushBest.end()))}), false},
            {MistakesId, "progres/erreurs", "Mes erreurs", due == 0 ? tr("À jour") : say("{0} à revoir", {std::to_string(due)}), due > 0}};
        for (int i = 0; i < 2; ++i) {
            const SDL_Rect rect{40 + i * 164, 380, 156, 84};
            card(app, rect, focus_.id == extras[i].id, 18);
            app.gfx.image(extras[i].icon, {rect.x + 12, rect.y + 10, 34, 34});
            app.gfx.text(extras[i].name, rect.x + 54, rect.y + 16, 18, t.text, Align::Left, true, 94);
            app.gfx.text(extras[i].detail, rect.x + 14, rect.y + 53, 15, extras[i].lit ? t.accent : t.muted, Align::Left, extras[i].lit, 132);
            app.zone(rect, extras[i].id);
        }

        const char* titles[4] = {"Du jour", "Surprise", "Du jour", "Sans limite"};
        for (int i = 0; i < 4; ++i) {
            const SDL_Rect rect{40 + i % 2 * 164, 472 + i / 2 * 92, 156, 84};
            card(app, rect, focus_.id == 100 + i, 18);
            app.gfx.text(i < 2 ? "CHESS.COM" : "LICHESS", rect.x + 18, rect.y + 14, 14, t.accent, Align::Left, true);
            app.gfx.text(titles[i], rect.x + 18, rect.y + 36, 22, t.text, Align::Left, true, 130);
            app.zone(rect, 100 + i);
        }
        const auto& themes = puzzleThemes();
        for (int i = 0; i < static_cast<int>(themes.size()); ++i) {
            const SDL_Rect rect{380 + i % 2 * 436, 104 + i / 2 * 68, 424, 60};
            card(app, rect, focus_.id == i, 15);
            app.gfx.image(std::string("themes/") + (i == 0 ? "adapte" : themes[i].key), {rect.x + 9, rect.y + 8, 44, 44});
            app.gfx.text(themes[i].name, rect.x + 66, rect.y + 7, 21, i == 0 ? t.accent : t.text, Align::Left, true);
            app.gfx.text(themes[i].description, rect.x + 66, rect.y + 34, 16, t.muted, Align::Left, false, 346);
            app.zone(rect, i);
        }
        footer(app, {{Action::Confirm, "Commencer"}, {Action::X, "Ce thème sur Lichess"}, {Action::Back, "Retour"}});
    }

private:
    static constexpr int PathId = 200, RushId = 201, MistakesId = 202;
    Focus focus_{PathId};
};

// Une suite de coups à retrouver : problème tactique ou variante d'ouverture.
class ExerciseScreen : public Screen {
public:
    ExerciseScreen(PuzzleSource source, std::string theme) : source_(source), theme_(std::move(theme)) {}

    explicit ExerciseScreen(int level) : level_(level) {}

    explicit ExerciseScreen(std::vector<Puzzle> queue) : queue_(std::move(queue)) {}

    ExerciseScreen(const Lesson& lesson, bool revision) : lesson_(&lesson), revision_(revision) {
        Puzzle puzzle;
        puzzle.start = chess::initialPosition();
        puzzle.moves = chess::parsePgn(lesson.line).moves;
        puzzle.title = lesson.name;
        puzzle.opponentFirst = lesson.side == Color::Black;
        begin(puzzle);
    }

    void update(App& app, const Input& input) override {
        if (!requested_ && lesson_ == nullptr) next(app);
        if (loading_) {
            if (auto puzzle = fromLichess() ? app.library.takePuzzle() : app.chesscom.takePuzzle()) begin(*puzzle);
            else if (!(fromLichess() ? app.library.loading() : app.chesscom.loading())) failed_ = true;
        }
        if (input.action == Action::Back) {
            if (board_.cancel()) return;
            if (loading_ && fromLichess()) app.library.cancel();
            else if (loading_) app.chesscom.cancelPuzzle();
            if (level_ >= 0 && !results_.empty()) {
                return app.ask("Quitter le niveau ?", "Il faudra recommencer ses cinq problèmes.", {"Continuer", "Quitter"},
                               [&app](int choice) { if (choice == 1) app.pop(); });
            }
            return app.pop();
        }
        if (loading_) {
            if (failed_ && input.action == Action::Confirm) next(app);
            return;
        }
        if (browse(record_, input.action)) return board_.show(app, record_);
        if (const auto ply = moves_.update(app, input, record_)) record_.goTo(*ply);
        const bool myTurn = !done() && record_.atEnd() && (record_.size() % 2 == 1) == puzzle_.opponentFirst;
        if (done()) {
            if (input.action == Action::Confirm) return levelDone() ? finishLevel(app) : revision_ ? nextRevision(app) : next(app);
            if (input.action == Action::X && lesson_ != nullptr) {
                return app.replace(makeExplorerScreen(lesson_, puzzle_.moves.size()));
            }
            if (input.action == Action::X) begin(puzzle_, true);
        } else if (myTurn) {
            if (board_.wrong >= 0 && app.now() - wrongAt_ > 700) board_.wrong = -1;
            if (input.action == Action::X) return help(app);
            if (input.action == Action::Y) return reveal(app);
            if (const auto move = board_.update(app, input, true)) answer(app, *move);
        } else if (record_.atEnd() && app.now() - turnAt_ > (record_.size() == 0 ? 700U : 420U)) {
            advance(app);
        }
        board_.show(app, record_);
    }

    void draw(App& app) override {
        const Theme& t = app.theme();
        board_.draw(app, !loading_);
        const SDL_Rect head{SidePanel.x, 32, SidePanel.w, 126};
        app.gfx.round(head, 18, t.card);
        std::string title = puzzle_.title, detail;
        if (loading_) title = failed_ ? "Problème indisponible" : "Chargement...";
        else if (lesson_ != nullptr) detail = std::string(lesson_->eco) + "  " + tr(revision_ ? "Révision, sans aide" : "Entraînement de mémoire");
        else if (level_ >= 0) {
            title = levelName(level_);
            detail = say("Problème {0} sur {1}, difficulté {2}",
                         {std::to_string(std::min<std::size_t>(PuzzlesPerLevel, results_.size() + (done() ? 0 : 1))),
                          std::to_string(PuzzlesPerLevel), std::to_string(puzzle_.rating)});
        } else if (fromLichess()) {
            for (const PuzzleTheme& theme : puzzleThemes()) if (!theme_.empty() && theme_ == theme.key) title = theme.name;
            detail = say("Problème Lichess, difficulté {0}", {std::to_string(puzzle_.rating)});
            if (done() && theme_.empty() && !themeNames().empty()) detail += "  " + themeNames();
        } else if (source_ != PuzzleSource::Local) detail = "Problème chess.com, non classé";
        else {
            for (const PuzzleTheme& theme : puzzleThemes()) {
                if (theme_ == theme.key) title = theme.name;
            }
            if (!queue_.empty()) title = say("Raté {0} sur {1}", {std::to_string(queued_), std::to_string(queue_.size())});
            // Le thème exact n'est révélé qu'à la fin : ce serait un indice.
            detail = say("Difficulté {0}", {std::to_string(puzzle_.rating)});
            if (done()) detail += "  " + themeNames();
        }
        app.gfx.text(title, head.x + 22, head.y + 16, 28, t.text, Align::Left, true, head.w - 44);
        app.gfx.text(detail, head.x + 22, head.y + 53, 18, t.muted, Align::Left, false, head.w - 44);
        const bool white = mySide() == Color::White;
        app.gfx.circle(head.x + 33, head.y + 97, 11, t.muted);
        app.gfx.circle(head.x + 33, head.y + 97, 9, white ? SDL_Color{250, 250, 250, 255} : SDL_Color{25, 25, 28, 255});
        app.gfx.text(white ? "Vous avez les Blancs" : "Vous avez les Noirs", head.x + 54, head.y + 85, 19, t.text);
        if (level_ >= 0) {
            for (int i = 0; i < PuzzlesPerLevel; ++i) {
                const int x = head.x + head.w - 34 - (PuzzlesPerLevel - 1 - i) * 30;
                const bool known = i < static_cast<int>(results_.size());
                app.gfx.circle(x, head.y + 97, 11, !known ? t.raised : results_[i] ? Good : Danger);
            }
        } else if (lesson_ == nullptr && rated()) {
            app.gfx.text(say("Niveau {0}", {std::to_string(app.settings.puzzleRating)}), head.x + head.w - 22, head.y + 85,
                         19, t.accent, Align::Right, true);
        }

        const SDL_Rect strip{SidePanel.x, 168, SidePanel.w, lesson_ != nullptr ? 184 : 82};
        SDL_Color fill = t.card, ink = t.text, soft = t.muted;
        std::string line1, line2;
        if (loading_) {
            line1 = failed_ ? (fromLichess() ? app.library.error() : app.chesscom.error())
                            : say("Récupération du problème sur {0}", {fromLichess() ? "Lichess" : "chess.com"});
            line2 = failed_ ? "A pour réessayer" : "Un instant";
        } else if (done()) {
            fill = revealed_ ? t.raised : Good;
            if (!revealed_) ink = soft = {255, 255, 255, 255};
            line1 = revealed_ ? "Voici la solution" : lesson_ != nullptr ? "Variante maîtrisée !"
                : mistakes_ > 0 || helped_ ? "Résolu, avec un coup de pouce" : "Bravo, problème résolu !";
            line2 = revealed_ && !record_.atEnd() ? "R pour dérouler les coups"
                : revision_ ? nextReview(app) + ". " + tr("A pour la suivante")
                : lesson_ != nullptr ? "A pour recommencer, X pour explorer la suite"
                : levelDone() ? "A pour voir votre résultat"
                : ratingDelta_ == 0 ? "A pour continuer"
                : say("Niveau {0}. A pour continuer", {(ratingDelta_ > 0 ? "+" : "") + std::to_string(ratingDelta_)});
        } else if (board_.wrong >= 0 || feedbackWrong_) {
            fill = Danger;
            ink = soft = {255, 255, 255, 255};
            line1 = lesson_ != nullptr ? "Ce n'est pas le coup de la variante" : "Ce n'est pas le bon coup";
            line2 = "Réessayez, ou X pour un indice";
        } else {
            line1 = record_.size() <= (puzzle_.opponentFirst ? 1U : 0U)
                ? lesson_ != nullptr ? "Jouez la variante de mémoire" : "Trouvez le meilleur coup"
                : "Bien vu, continuez";
            line2 = say("Coup {0} sur {1}", {std::to_string(record_.size() / 2 + 1), std::to_string((puzzle_.moves.size() + 1) / 2)});
            if (board_.hint >= 0) line2 = "Jouez la pièce en bleu, ou X pour voir le coup";
        }
        app.gfx.round(strip, 16, fill);
        app.gfx.text(line1, strip.x + 22, strip.y + 13, 24, ink, Align::Left, true, strip.w - 44);
        app.gfx.text(line2, strip.x + 22, strip.y + 47, 18, soft, Align::Left, false, strip.w - 44);
        if (lesson_ != nullptr && (!revision_ || done())) app.gfx.paragraph(lessonText(), strip.x + 22, strip.y + 80, strip.w - 44, 18, soft);

        const int top = strip.y + strip.h + 10;
        moves_.view = {SidePanel.x, top, SidePanel.w, 596 - top};
        moves_.draw(app, record_);
        std::vector<Hint> commands;
        if (loading_) commands = {{Action::Back, "Retour"}};
        else if (done()) {
            commands = {{Action::Confirm, lesson_ != nullptr && !revision_ ? "Recommencer" : "Suivant"},
                        {Action::X, lesson_ != nullptr ? "Explorer" : "Rejouer"}};
        } else {
            commands = {{Action::X, "Indice"}, {Action::Y, "Solution"}};
        }
        if (!loading_) {
            commands.insert(commands.end(), {{Action::L, "Reculer"}, {Action::R, "Avancer"}, {Action::Back, "Retour"}});
        }
        hints(app, {SidePanel.x, 610, SidePanel.w, 78}, commands);
    }

private:
    // --- Révision des ouvertures
    std::string nextReview(const App& app) const {
        const auto card = app.revisions.openings().find(lesson_->name);
        const int days = card == app.revisions.openings().end() ? 1 : std::max(1, card->second.due - today());
        return say("À revoir dans {0}", {plural(static_cast<std::size_t>(days), "jour", "jours")});
    }

    void nextRevision(App& app) {
        if (const Lesson* lesson = lessonToRevise(app)) return app.replace(makeLessonScreen(*lesson, true));
        app.toast("Révision terminée, à demain !");
        app.pop();
    }

    bool fromLichess() const { return source_ == PuzzleSource::Lichess || source_ == PuzzleSource::LichessDaily; }
    bool rated() const { return queue_.empty() && (source_ == PuzzleSource::Local || fromLichess()); }

    // Avant le premier coup l'idée, ensuite le sens du dernier coup ; un indice explique le coup cherché.
    std::string lessonText() const {
        const std::size_t ply = record_.view();
        if (done() && record_.atEnd()) return say("Et ensuite ? {0}", {lesson_->plan});
        if (board_.hint >= 0 && record_.atEnd()) return say("Le but du coup : {0}", {lesson_->notes[ply]});
        return ply == 0 ? lesson_->idea : lesson_->notes[ply - 1];
    }

    bool done() const { return record_.size() == puzzle_.moves.size(); }

    Color mySide() const {
        const Color first = puzzle_.start.sideToMove;
        return !puzzle_.opponentFirst ? first : first == Color::White ? Color::Black : Color::White;
    }

    std::string themeNames() const {
        std::string names;
        for (const PuzzleTheme& theme : puzzleThemes()) {
            if (theme.key[0] == 0 || !puzzle_.hasTheme(theme.key)) continue;
            names += (names.empty() ? "" : ", ") + tr(theme.name);
        }
        return names;
    }

    void next(App& app) {
        requested_ = true;
        failed_ = false;
        if (lesson_ != nullptr) return begin(puzzle_);
        if (!queue_.empty()) {
            if (queued_ >= queue_.size()) return app.pop();
            return begin(queue_[queued_++]);
        }
        if (source_ != PuzzleSource::Local) {
            // Le problème du jour ne change pas : après lui, on enchaîne au hasard.
            const bool daily = (source_ == PuzzleSource::ChessComDaily || source_ == PuzzleSource::LichessDaily) && puzzle_.moves.empty();
            loading_ = true;
            if (fromLichess()) return app.library.requestPuzzle(daily, theme_, app.settings.puzzleRating);
            app.chesscom.requestPuzzle(daily);
            return;
        }
        Puzzle puzzle;
        // Dans un niveau aussi, chaque problème est un peu plus dur que le précédent.
        const int target = level_ >= 0 ? levelRating(level_) + static_cast<int>(results_.size()) * 15 - 30 : app.settings.puzzleRating;
        if (!app.puzzles.pick(theme_, target, app.settings.solvedIds, app.random, puzzle)) {
            app.toast("Aucun problème disponible pour ce thème");
            return app.pop();
        }
        begin(puzzle);
    }

    bool levelDone() const { return level_ >= 0 && results_.size() == PuzzlesPerLevel; }

    void finishLevel(App& app) {
        const int firstTry = static_cast<int>(std::count(results_.begin(), results_.end(), true)), stars = starsFor(firstTry);
        const int level = level_;
        app.settings.setLevelStars(level, stars);
        app.settings.save();
        const std::string score = say("{0} du premier coup sur 5.", {plural(firstTry, "problème trouvé", "problèmes trouvés")}) + " ";
        if (stars == 0) {
            return app.ask("Niveau à refaire", score + tr("Il en faut 3 pour passer au suivant."), {"Réessayer", "Retour au parcours"}, [&app, level](int choice) {
                if (choice == 0) app.replace(makeLevelScreen(level));
                else app.pop();
            });
        }
        const bool last = level + 1 == LevelCount;
        const bool promoted = !last && (level + 1) % LevelsPerRank == 0;
        app.ask(promoted ? say("Nouveau rang : {0} !", {ranks()[(level + 1) / LevelsPerRank].name}) : "Niveau réussi !",
                score + say("Vous gagnez {0}.", {plural(stars, "étoile", "étoiles")}), {last ? "Rejouer" : "Niveau suivant", "Retour au parcours"},
                [&app, level, last](int choice) {
                    if (choice == 0) app.replace(makeLevelScreen(last ? level : level + 1));
                    else app.pop();
                });
    }

    void begin(const Puzzle& source, bool replay = false) {
        const Puzzle puzzle = source;  // source peut être puzzle_ lui-même
        puzzle_ = puzzle;
        record_ = GameRecord(puzzle.start);
        board_.reset();
        board_.flipped = mySide() == Color::Black;
        board_.cursor = board_.flipped ? 52 : 12;
        board_.hint = board_.wrong = -1;
        moves_ = MoveList{};
        loading_ = failed_ = revealed_ = helped_ = feedbackWrong_ = false;
        scored_ = replay;
        mistakes_ = ratingDelta_ = helpStep_ = 0;
        turnAt_ = SDL_GetTicks();
    }

    void advance(App& app) {
        record_.play(puzzle_.moves[record_.size()]);
        turnAt_ = app.now();
        helpStep_ = 0;
        feedbackWrong_ = false;
        board_.wrong = -1;
    }

    void answer(App& app, const chess::Move& move) {
        const chess::Move& expected = puzzle_.moves[record_.size()];
        if (!(move == expected)) {
            // Un autre mat vaut la solution.
            chess::Position after = record_.last();
            chess::Undo undo;
            chess::makeMove(after, move, undo);
            const bool mates = lesson_ == nullptr && chess::isInCheck(after, after.sideToMove) &&
                               chess::legalMoves(after).empty();
            if (!mates) {
                ++mistakes_;
                feedbackWrong_ = true;
                wrongAt_ = app.now();
                board_.cancel();
                board_.reject(move.to);
                app.audio.play(AudioCue::Notify);
                return score(app, false);
            }
            puzzle_.moves.resize(record_.size());
            puzzle_.moves.push_back(move);
        }
        advance(app);
        if (done()) score(app, true);
    }

    void help(App& app) {
        const chess::Move& expected = puzzle_.moves[record_.size()];
        board_.cancel();
        helped_ = true;
        score(app, false);
        if (++helpStep_ == 1) {
            board_.hint = expected.from;
        } else {
            advance(app);
            if (done()) score(app, true);
        }
    }

    void reveal(App& app) {
        board_.cancel();
        score(app, false);
        revealed_ = true;
        const std::size_t from = record_.size();
        while (!done()) advance(app);
        record_.goTo(from);
    }

    // Seule la première issue compte pour le classement.
    void score(App& app, bool solved) {
        if (scored_) return;
        if (lesson_ != nullptr) {  // de mémoire : la première issue décide de la prochaine révision
            scored_ = true;
            return app.revisions.opening(lesson_->name, solved, today());
        }
        if (!rated()) return;
        scored_ = true;
        if (level_ >= 0) results_.push_back(solved);
        Settings& s = app.settings;
        const int before = s.puzzleRating;
        s.puzzleRating = std::clamp(before + ratingChange(before, puzzle_.rating, solved), 400, 3000);
        ratingDelta_ = s.puzzleRating - before;
        if (solved) {
            ++s.puzzlesSolved;
            s.bestStreak = std::max(s.bestStreak, ++s.puzzleStreak);
            s.markSolved(puzzle_.id);
        } else {
            ++s.puzzlesFailed;
            s.puzzleStreak = 0;
        }
        s.save();
    }

    PuzzleSource source_ = PuzzleSource::Local;
    std::string theme_;
    const Lesson* lesson_ = nullptr;
    bool revision_ = false;
    std::vector<Puzzle> queue_;  // problèmes imposés, à la suite
    std::size_t queued_ = 0;
    int level_ = -1;             // niveau du parcours, ou -1
    std::vector<bool> results_;  // vrai : trouvé du premier coup
    Puzzle puzzle_;
    GameRecord record_;
    BoardView board_;
    MoveList moves_;
    bool requested_ = false, loading_ = false, failed_ = false;
    bool revealed_ = false, helped_ = false, scored_ = false, feedbackWrong_ = false;
    int mistakes_ = 0, ratingDelta_ = 0, helpStep_ = 0;
    Uint32 turnAt_ = 0, wrongAt_ = 0;
};

}  // namespace

std::unique_ptr<Screen> makePuzzlesScreen() { return std::make_unique<PuzzlesScreen>(); }
std::unique_ptr<Screen> makePuzzleScreen(PuzzleSource source, const std::string& theme) {
    return std::make_unique<ExerciseScreen>(source, theme);
}
std::unique_ptr<Screen> makePuzzlesScreen(std::vector<Puzzle> queue) { return std::make_unique<ExerciseScreen>(std::move(queue)); }
std::unique_ptr<Screen> makeLessonScreen(const Lesson& lesson, bool revision) { return std::make_unique<ExerciseScreen>(lesson, revision); }
const Lesson* lessonToRevise(const App& app) {
    for (const std::string& name : app.revisions.dueOpenings(today())) if (const Lesson* lesson = lessonNamed(name)) return lesson;
    return nullptr;
}
std::unique_ptr<Screen> makeLevelScreen(int level) { return std::make_unique<ExerciseScreen>(level); }
