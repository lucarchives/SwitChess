// Parties jouées, et erreurs à revoir.
#include "board_view.hpp"
#include "bots.hpp"
#include "review.hpp"
#include "screens.hpp"
#include "widgets.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <thread>

namespace {

using chess::Color;

std::string dayText(const std::string& date) {  // AAAA-MM-JJ
    return date.size() == 10 ? date.substr(8, 2) + "/" + date.substr(5, 2) + "/" + date.substr(0, 4) : date;
}

std::string dueText(const Card& card) {
    const int days = card.due - today();
    if (days <= 0) return tr("Aujourd'hui");
    return days == 1 ? tr("Demain") : say("Dans {0}", {plural(static_cast<std::size_t>(days), "jour", "jours")});
}

struct Outcome {
    const char* text;
    SDL_Color color;
};
Outcome outcomeOf(const Theme& t, const FinishedGame& game) {
    if (game.result == chess::Result::Draw) return {"Nulle", t.muted};
    if (!game.sided) return {game.result == chess::Result::WhiteWins ? "Blancs" : "Noirs", t.text};
    return game.points() == 2 ? Outcome{"Gagnée", inkOf(t, Good)} : Outcome{"Perdue", inkOf(t, Danger)};
}

PgnPlayers playersOf(const FinishedGame& game) {
    PgnPlayers players{tr("Blancs"), tr("Noirs")};
    if (!game.sided) return players;
    const bool white = game.human == Color::White;
    std::string& other = white ? players.black : players.white;
    (white ? players.white : players.black) = tr("Vous");
    other = opponentName(game);
    if (game.kind != FinishedGame::Lichess) {
        // Un bot qui imite un grand joueur n'est pas ce joueur : le fichier le dit.
        other += " (bot SwitChess)";
        (white ? players.blackElo : players.whiteElo) = botByKey(game.opponent).elo;
    }
    return players;
}

class HistoryScreen : public Screen {
public:
    void update(App& app, const Input& input) override {
        if (input.action == Action::Back) return app.pop();
        const int touched = input.tapped ? app.hit(input.x, input.y) : -1;
        if (input.action == Action::L) return show((tab_ + Tabs - 1) % Tabs);
        if (input.action == Action::R) return show((tab_ + 1) % Tabs);
        if (touched >= TabId && touched < TabId + Tabs) return show(touched - TabId);
        refresh(app);
        if (input.action == Action::X && !app.history.games().empty()) return exportAll(app);
        const int chosen = list_.update(app, input, static_cast<int>(shown_.size()));
        if (chosen >= 0) choose(app, shown_[static_cast<std::size_t>(chosen)]);
    }

    void draw(App& app) override {
        const Theme& t = app.theme();
        refresh(app);
        header(app, "Mes parties", plural(app.history.games().size(), "partie enregistrée", "parties enregistrées"));
        static const char* names[Tabs] = {"Toutes", "Contre un bot", "À deux", "Entraînement", "Lichess"};
        for (int i = 0; i < Tabs; ++i) {
            const SDL_Rect rect{40 + i * 242, 98, 232, 46};
            const bool on = i == tab_;
            app.gfx.round(rect, 14, on ? t.accent : t.raised);
            app.gfx.text(names[i], rect.x + rect.w / 2, rect.y + 11, 19, on ? t.onAccent : t.text, Align::Center, true, rect.w - 20);
            app.zone(rect, TabId + i);
        }
        list_.view = {40, 156, 1188, 496};
        list_.itemHeight = 71;
        if (shown_.empty()) {
            app.gfx.image("progres/historique", {580, 270, 120, 120});
            app.gfx.text(app.history.games().empty() ? "Vos parties terminées apparaîtront ici." : "Aucune partie de ce type pour l'instant.", 640, 416, 22, t.muted, Align::Center);
        }
        app.gfx.clip(&list_.view);
        for (int i = 0; i < static_cast<int>(shown_.size()); ++i) {
            if (!list_.visible(i)) continue;
            if (const FinishedGame* game = app.history.find(shown_[static_cast<std::size_t>(i)])) row(app, list_.item(i), *game, i == list_.focus);
        }
        app.gfx.clip(nullptr);
        list_.drawBar(app, static_cast<int>(shown_.size()));
        std::vector<Hint> commands;
        if (!shown_.empty()) commands.push_back({Action::Confirm, "Ouvrir"});
        commands.insert(commands.end(), {{Action::L, "Précédent"}, {Action::R, "Suivant"}});
        if (!app.history.games().empty()) commands.push_back({Action::X, "Tout exporter"});
        commands.push_back({Action::Back, "Retour"});
        footer(app, commands);
    }

private:
    static constexpr int Tabs = 5, TabId = 5000;

    void show(int tab) {
        tab_ = tab;
        list_.reset();
        count_ = static_cast<std::size_t>(-1);
    }

    void refresh(const App& app) {
        if (count_ == app.history.games().size()) return;
        count_ = app.history.games().size();
        shown_.clear();
        for (auto game = app.history.games().rbegin(); game != app.history.games().rend(); ++game) {
            if (tab_ == 0 || game->kind == static_cast<FinishedGame::Kind>(tab_ - 1)) shown_.push_back(game->id);
        }
        if (list_.focus >= static_cast<int>(shown_.size())) list_.reset();
    }

    static void row(App& app, const SDL_Rect& rect, const FinishedGame& game, bool focused) {
        const Theme& t = app.theme();
        const SDL_Color ink = focused ? t.onAccent : t.text, soft = focused ? t.onAccent : t.muted;
        app.gfx.round(rect, 15, focused ? t.accent : t.card);
        const SDL_Rect face{rect.x + 12, rect.y + (rect.h - 46) / 2, 46, 46};
        if (!game.opponent.empty() && game.kind != FinishedGame::Lichess) app.gfx.portrait(game.opponent, face, 12);
        else app.gfx.image(game.kind == FinishedGame::Lichess ? "menu/en-ligne" : game.kind == FinishedGame::Training ? "menu/entrainement" : "menu/a-deux", face);
        std::string name = opponentName(game);
        if (name.empty()) name = tr(game.kind == FinishedGame::Training ? "Entraînement" : "À deux");
        else if (game.kind != FinishedGame::Lichess) name += "  ·  " + std::to_string(botByKey(game.opponent).elo);
        app.gfx.text(name, rect.x + 74, rect.y + 9, 20, ink, Align::Left, true, 330);
        std::string kind = game.kind == FinishedGame::Training && !game.opponent.empty() ? tr("Entraînement") : "";
        const auto add = [&](const std::string& text) { kind += (kind.empty() ? "" : "  ·  ") + text; };
        if (game.chess960) add("Chess960");
        if (game.seconds > 0) add(say(game.increment > 0 ? "{0} min + {1} s" : "{0} min", {std::to_string(game.seconds / 60), std::to_string(game.increment)}));
        add(plural(static_cast<std::size_t>((game.plies() + 1) / 2), "coup", "coups"));
        app.gfx.text(kind, rect.x + 74, rect.y + 37, 15, soft, Align::Left, false, 330);
        app.gfx.text(game.opening.empty() ? "" : openingName(game.opening), rect.x + 424, rect.y + 21, 17, soft, Align::Left, false, 330);
        const Outcome outcome = outcomeOf(t, game);
        app.gfx.text(outcome.text, rect.x + 850, rect.y + 20, 19, focused ? t.onAccent : outcome.color, Align::Center, true, 130);
        std::string precision = "-";
        if (game.sided && game.mine() >= 0) precision = std::to_string(std::lround(game.mine())) + " %";
        else if (!game.sided && game.reviewed()) precision = std::to_string(std::lround(game.accuracy[0])) + " / " + std::to_string(std::lround(game.accuracy[1]));
        app.gfx.text(precision, rect.x + 990, rect.y + 11, 20, ink, Align::Center, true);
        app.gfx.text("Précision", rect.x + 990, rect.y + 39, 14, soft, Align::Center, false, 110);
        app.gfx.text(dayText(game.date), rect.x + rect.w - 20, rect.y + 22, 16, soft, Align::Right);
    }

    void choose(App& app, int id) {
        const FinishedGame* game = app.history.find(id);
        if (game == nullptr) return;
        const std::string name = opponentName(*game);
        app.ask(name.empty() ? tr("Partie") : say("Contre {0}", {name}), endText(statusOf(*game)) + "  ·  " + dayText(game->date),
                {"Bilan complet de la partie", "Exporter en PGN", "Supprimer"}, [this, &app, id](int choice) {
                    const FinishedGame* chosen = app.history.find(id);
                    if (chosen == nullptr) return;
                    try {
                        if (choice == 0) return app.push(makeReviewScreen(reviewOf(*chosen)));
                        if (choice == 1) return report(app, app.history.writePgn("switchess-" + chosen->date + "-" + std::to_string(id) + ".pgn", toPgn(*chosen, playersOf(*chosen))));
                    } catch (const std::exception&) {
                        return app.toast("Partie illisible");
                    }
                    app.ask("Supprimer cette partie ?", "Elle disparaîtra aussi de vos statistiques.", {"Garder", "Supprimer"}, [this, &app, id](int sure) {
                        if (sure == 1) app.history.remove(id);
                        count_ = static_cast<std::size_t>(-1);
                    }, true);
                }, true);
    }

    static void exportAll(App& app) {
        std::string all;
        for (const FinishedGame& game : app.history.games()) {
            try {
                all += toPgn(game, playersOf(game));
            } catch (const std::exception&) {
                // Une ligne abîmée n'empêche pas d'exporter les autres.
            }
        }
        report(app, app.history.writePgn("switchess-toutes-les-parties.pgn", all));
    }

    static void report(App& app, const std::string& file) {
        app.toast(file.empty() ? tr("Écriture impossible sur la carte SD") : say("Enregistré : {0}", {"switch/SwitChess/" + file}));
    }

    ScrollList list_;
    std::vector<int> shown_;
    std::size_t count_ = static_cast<std::size_t>(-1);
    int tab_ = 0;
};

// Une erreur à la fois : retrouver mieux que le coup joué dans la partie.
class MistakeScreen : public Screen {
public:
    explicit MistakeScreen(std::vector<std::string> positions) : positions_(std::move(positions)) {}
    ~MistakeScreen() override { cancelCheck(); }

    const GameRecord* record() const override { return &record_; }

    void update(App& app, const Input& input) override {
        if (!started_) {
            started_ = true;
            if (!open(app)) return;
        }
        if (input.action == Action::Back) {
            if (!board_.cancel()) app.pop();
            return;
        }
        if (thread_.joinable()) {
            if (checked_) judged(app);
        } else if (solved_) {
            const bool go = input.action == Action::Confirm || (input.tapped && app.hit(input.x, input.y) == NextZone);
            if (go) return next(app);
        } else {
            if (board_.wrong >= 0 && app.now() - wrongAt_ > 900) board_.wrong = -1;
            if (input.action == Action::X) {
                missed_ = true;
                board_.hint = best_.from;
            } else if (input.action == Action::Y) {
                missed_ = revealed_ = true;
                solve(app, best_);
            } else if (const auto move = board_.update(app, input, true)) {
                if (*move == best_) solve(app, best_);
                else if (*move == played_) refuse(app, *move);
                else check(*move);
            }
        }
        board_.show(app, record_);
    }

    void draw(App& app) override {
        const Theme& t = app.theme();
        if (!mistake_) return;
        board_.draw(app, !solved_);
        const SDL_Rect head{SidePanel.x, 32, SidePanel.w, 176};
        app.gfx.round(head, 20, t.card);
        app.gfx.image("badges/" + mistake_->quality, {head.x + 20, head.y + 18, 48, 48});
        app.gfx.text(say("Vous aviez joué {0}", {app.san(chess::toSan(start_, played_))}), head.x + 84, head.y + 16, 24, t.text, Align::Left, true, head.w - 106);
        const std::string where = mistake_->opponent.empty() ? dayText(mistake_->date) : say("Contre {0}", {mistake_->opponent}) + "  ·  " + dayText(mistake_->date);
        app.gfx.text(where, head.x + 84, head.y + 48, 17, t.muted, Align::Left, false, head.w - 106);
        const bool white = start_.sideToMove == Color::White;
        app.gfx.circle(head.x + 44, head.y + 98, 12, t.muted);
        app.gfx.circle(head.x + 44, head.y + 98, 10, white ? SDL_Color{250, 250, 250, 255} : SDL_Color{25, 25, 28, 255});
        app.gfx.text(white ? "Vous avez les Blancs" : "Vous avez les Noirs", head.x + 84, head.y + 86, 19, t.text, Align::Left, false, head.w - 106);
        app.gfx.text(say("Erreur {0} sur {1}", {std::to_string(index_ + 1), std::to_string(positions_.size())}), head.x + 24, head.y + 132, 17, t.accent, Align::Left, true);
        if (mistake_->seen > 1) app.gfx.text(say("Commise {0} fois", {std::to_string(mistake_->seen)}), head.x + head.w - 24, head.y + 132, 17, t.muted, Align::Right);

        const SDL_Rect strip{SidePanel.x, 220, SidePanel.w, 128};
        SDL_Color fill = t.card, ink = t.text;
        std::string title, text;
        if (thread_.joinable()) {
            title = "Je vérifie votre coup...";
            text = "Stockfish compare avec le meilleur.";
        } else if (solved_) {
            fill = missed_ ? t.raised : Good;
            if (!missed_) ink = {255, 255, 255, 255};
            title = revealed_ ? "Voici la solution" : other_ ? "Très bien, ce coup est aussi bon !" : missed_ ? "Trouvé, avec un coup de pouce" : "Oui, c'était le meilleur coup !";
            text = mistake_->learned() ? tr("Erreur comprise : elle ne reviendra plus.") : say("Prochaine révision : {0}", {dueText(mistake_->card)});
        } else if (board_.wrong >= 0 || refused_) {
            fill = Danger;
            ink = {255, 255, 255, 255};
            title = "Ce n'est pas assez bon";
            text = "Réessayez, ou X pour un indice";
        } else {
            title = "Trouvez mieux";
            text = board_.hint >= 0 ? "Jouez la pièce en bleu, ou Y pour voir le coup" : "Tout coup presque aussi fort que le meilleur est accepté.";
        }
        app.gfx.round(strip, 18, fill);
        app.gfx.text(title, strip.x + 24, strip.y + 18, 23, ink, Align::Left, true, strip.w - 48);
        app.gfx.paragraph(text, strip.x + 24, strip.y + 58, strip.w - 48, 18, ink, 56);
        if (solved_) {
            const SDL_Rect go{SidePanel.x, 360, SidePanel.w, 62};
            button(app, go, index_ + 1 < positions_.size() ? "Erreur suivante" : "Terminer", true, true);
            app.zone(go, NextZone);
            if (other_) app.gfx.text(say("Meilleur : {0}", {app.san(chess::toSan(start_, best_))}), SidePanel.x + 24, 440, 19, t.muted, Align::Left, true);
        }
        std::vector<Hint> commands;
        if (solved_) commands = {{Action::Confirm, index_ + 1 < positions_.size() ? "Suivant" : "Terminer"}};
        else commands = {{Action::X, "Indice"}, {Action::Y, "Solution"}};
        commands.push_back({Action::Back, "Retour"});
        hints(app, {SidePanel.x, 610, SidePanel.w, 78}, commands);
    }

private:
    static constexpr int NextZone = 700;

    bool open(App& app) {
        while (index_ < positions_.size() && app.revisions.find(positions_[index_]) == nullptr) ++index_;
        if (index_ >= positions_.size()) {
            app.pop();
            return false;
        }
        mistake_ = *app.revisions.find(positions_[index_]);
        start_ = chess::positionFromFen(mistake_->position);
        best_ = *chess::parseUci(mistake_->best);
        played_ = *chess::parseUci(mistake_->played);
        record_ = GameRecord(start_);
        board_.reset();
        board_.badge.clear();
        board_.hint = board_.wrong = -1;
        board_.flipped = start_.sideToMove == Color::Black;
        board_.cursor = board_.flipped ? 52 : 12;
        solved_ = missed_ = revealed_ = other_ = refused_ = false;
        return true;
    }

    void next(App& app) {
        ++index_;
        if (index_ < positions_.size()) {
            open(app);
            return;
        }
        app.toast(say("Révision terminée : {0} sur {1} du premier coup", {std::to_string(found_), std::to_string(positions_.size())}));
        app.pop();
    }

    void solve(App& app, const chess::Move& move) {
        record_.play(move);
        solved_ = true;
        refused_ = false;
        board_.hint = board_.wrong = -1;
        board_.badge = other_ ? "excellent" : "meilleur";
        found_ += !missed_;
        app.revisions.answer(mistake_->position, !missed_, today());
        if (const Mistake* updated = app.revisions.find(mistake_->position)) mistake_ = *updated;
        app.audio.play(AudioCue::Notify);
    }

    void refuse(App& app, const chess::Move& move) {
        missed_ = refused_ = true;
        wrongAt_ = app.now();
        board_.reject(move.to);
        app.audio.play(AudioCue::Notify);
    }

    // Un autre coup peut valoir le meilleur : Stockfish tranche, sans figer l'écran.
    void check(const chess::Move& move) {
        tried_ = move;
        stop_ = checked_ = false;
        GameRecord after(start_);
        after.play(move);
        thread_ = std::thread([this, after] {
            const Evaluation evaluation = evaluate(after, 1, 120000, 3000, 1, &stop_);
            score_ = after.at(0).sideToMove == Color::White ? evaluation.score : -evaluation.score;
            checked_ = true;
        });
    }

    void judged(App& app) {
        thread_.join();
        // Cinq points de chances de gain : moins qu'une imprécision.
        if (winChance(mistake_->before) - winChance(score_) <= 5) {
            other_ = true;
            solve(app, tried_);
        } else {
            refuse(app, tried_);
        }
    }

    void cancelCheck() {
        stop_ = true;
        if (thread_.joinable()) thread_.join();
    }

    std::vector<std::string> positions_;
    std::size_t index_ = 0;
    std::optional<Mistake> mistake_;
    chess::Position start_ = chess::initialPosition();
    chess::Move best_, played_, tried_;
    GameRecord record_;
    BoardView board_;
    std::thread thread_;
    std::atomic<bool> stop_{false}, checked_{false};
    int score_ = 0, found_ = 0;
    bool started_ = false, solved_ = false, missed_ = false, revealed_ = false, other_ = false, refused_ = false;
    Uint32 wrongAt_ = 0;
};

class MistakesScreen : public Screen {
public:
    void update(App& app, const Input& input) override {
        if (input.action == Action::Back) return app.pop();
        analyse(app);
        const auto& all = app.revisions.mistakes();
        const bool start = input.action == Action::Plus || (input.tapped && app.hit(input.x, input.y) == StartId);
        if (start) {
            const std::vector<std::string> due = app.revisions.dueMistakes(today());
            if (due.empty()) return app.toast("Rien à revoir aujourd'hui");
            return practise(app, due);
        }
        const int chosen = list_.update(app, input, static_cast<int>(all.size()));
        if (chosen < 0) {
            if (input.action == Action::X && list_.focus < static_cast<int>(all.size())) {
                const std::string position = at(app, list_.focus).position;
                app.ask("Oublier cette erreur ?", "Elle ne reviendra plus dans vos révisions.", {"Garder", "Oublier"}, [this, &app, position](int choice) {
                    if (choice != 1) return;
                    app.revisions.forget(position);
                    list_.reset();
                }, true);
            }
            return;
        }
        practise(app, {at(app, chosen).position});
    }

    void draw(App& app) override {
        const Theme& t = app.theme();
        const auto& all = app.revisions.mistakes();
        header(app, "Mes erreurs", "Vos propres erreurs deviennent des problèmes, qui reviennent quelques jours plus tard");
        const std::size_t due = app.revisions.dueMistakes(today()).size();
        const SDL_Rect box{40, 104, 392, 300};
        app.gfx.round(box, 24, t.card);
        app.gfx.image("progres/erreurs", {box.x + 24, box.y + 24, 92, 92});
        app.gfx.text(std::to_string(due), box.x + 136, box.y + 12, 64, due > 0 ? t.accent : t.text, Align::Left, true);
        app.gfx.text("À revoir aujourd'hui", box.x + 138, box.y + 90, 18, t.muted, Align::Left, false, 236);
        const int learned = app.revisions.learned();
        const std::pair<const char*, int> facts[2] = {{"En cours", static_cast<int>(all.size()) - learned}, {"Comprises", learned}};
        for (int i = 0; i < 2; ++i) {
            const SDL_Rect rect{box.x + 24 + i * 176, box.y + 136, 168, 64};
            app.gfx.round(rect, 14, t.raised);
            app.gfx.text(std::to_string(facts[i].second), rect.x + 84, rect.y + 5, 25, t.text, Align::Center, true);
            app.gfx.text(facts[i].first, rect.x + 84, rect.y + 38, 15, t.muted, Align::Center, false, 156);
        }
        const SDL_Rect go{box.x + 24, box.y + 216, 344, 60};
        button(app, go, "Commencer", false, due > 0);
        app.zone(go, StartId);

        const SDL_Rect work{40, 416, 392, 236};
        app.gfx.round(work, 24, t.card);
        app.gfx.text("Analyse de vos parties", work.x + 24, work.y + 18, 20, t.text, Align::Left, true, 344);
        const std::size_t waiting = pending(app).size();
        app.gfx.paragraph(waiting == 0 ? tr("Toutes vos parties sont analysées. Jouez, et vos erreurs arriveront ici.")
                                       : say("Encore {0} à analyser. Laissez cet écran ouvert, les erreurs s'ajoutent toutes seules.", {plural(waiting, "partie", "parties")}),
                          work.x + 24, work.y + 54, 344, 18, t.muted, 100);
        if (waiting > 0) {
            const SDL_Rect bar{work.x + 24, work.y + 176, 344, 14};
            const float progress = review_ ? review_->progress() : 0;
            app.gfx.round(bar, 7, t.raised);
            app.gfx.round({bar.x, bar.y, std::max(14, static_cast<int>(bar.w * progress)), bar.h}, 7, t.accent);
            app.gfx.text(name_, bar.x, bar.y + 22, 16, t.muted, Align::Left, false, 344);
        }

        list_.view = {448, 104, 780, 548};
        list_.itemHeight = 78;
        if (all.empty()) {
            app.gfx.text("Aucune erreur enregistrée pour l'instant", 838, 330, 21, t.muted, Align::Center, false, 760);
        }
        app.gfx.clip(&list_.view);
        for (int i = 0; i < static_cast<int>(all.size()); ++i) {
            if (!list_.visible(i)) continue;
            const Mistake& mistake = at(app, i);
            const SDL_Rect rect = list_.item(i);
            const bool focused = i == list_.focus;
            const SDL_Color ink = focused ? t.onAccent : t.text, soft = focused ? t.onAccent : t.muted;
            app.gfx.round(rect, 15, focused ? t.accent : t.card);
            app.gfx.image("badges/" + mistake.quality, {rect.x + 16, rect.y + (rect.h - 40) / 2, 40, 40});
            const chess::Position position = chess::positionFromFen(mistake.position);
            const std::string number = std::to_string(position.fullmoveNumber) + (position.sideToMove == Color::White ? ". " : "... ");
            app.gfx.text(number + app.san(chess::toSan(position, *chess::parseUci(mistake.played))), rect.x + 74, rect.y + 10, 21, ink, Align::Left, true, 260);
            app.gfx.text(mistake.opponent.empty() ? dayText(mistake.date) : say("Contre {0}", {mistake.opponent}) + "  ·  " + dayText(mistake.date),
                         rect.x + 74, rect.y + 40, 16, soft, Align::Left, false, 420);
            for (int k = 0; k < Mistake::Learned; ++k) {
                app.gfx.circle(rect.x + rect.w - 28 - (Mistake::Learned - 1 - k) * 20, rect.y + 23, 7, k < mistake.card.step ? (focused ? t.onAccent : Good) : withAlpha(soft, 70));
            }
            app.gfx.text(mistake.learned() ? tr("Comprise") : dueText(mistake.card), rect.x + rect.w - 20, rect.y + 40, 16, soft, Align::Right, false, 230);
        }
        app.gfx.clip(nullptr);
        list_.drawBar(app, static_cast<int>(all.size()));
        std::vector<Hint> commands{{Action::Plus, "Commencer"}};
        if (!all.empty()) commands.insert(commands.end(), {{Action::Confirm, "Revoir celle-ci"}, {Action::X, "Oublier"}});
        commands.push_back({Action::Back, "Retour"});
        footer(app, commands);
    }

private:
    static constexpr int StartId = 5000;
    static constexpr int ShortestGame = 10;

    // La plus récente en haut.
    static const Mistake& at(const App& app, int index) { return app.revisions.mistakes()[app.revisions.mistakes().size() - 1 - static_cast<std::size_t>(index)]; }

    void practise(App& app, std::vector<std::string> positions) {
        review_.reset();  // le moteur sera pris par la vérification des coups
        app.push(std::make_unique<MistakeScreen>(std::move(positions)));
    }

    std::vector<int> pending(const App& app) const {
        std::vector<int> ids;
        for (auto game = app.history.games().rbegin(); game != app.history.games().rend(); ++game) {
            if (game->sided && !game->reviewed() && game->plies() >= ShortestGame && std::find(skipped_.begin(), skipped_.end(), game->id) == skipped_.end()) ids.push_back(game->id);
        }
        return ids;
    }

    // Une partie après l'autre, de la plus récente à la plus ancienne.
    void analyse(App& app) {
        if (review_) {
            if (!review_->ready()) return;
            const FinishedGame* game = app.history.find(id_);
            if (game != nullptr) {
                app.revisions.collect(review_->record(), review_->verdict(), game->human, opponentName(*game), game->date);
                app.history.reviewed(id_, review_->side(Color::White).accuracy, review_->side(Color::Black).accuracy);
            }
            review_.reset();
        }
        const std::vector<int> ids = pending(app);
        if (ids.empty()) return;
        id_ = ids.front();
        const FinishedGame& game = *app.history.find(id_);
        name_ = say("Contre {0}", {opponentName(game)}) + "  ·  " + dayText(game.date);
        try {
            review_ = std::make_unique<GameReview>(recordOf(game), app.openings, 80000);
        } catch (const std::exception&) {
            skipped_.push_back(id_);
        }
    }

    ScrollList list_;
    std::unique_ptr<GameReview> review_;
    std::vector<int> skipped_;  // parties illisibles
    int id_ = 0;
    std::string name_;
};

}  // namespace

std::string opponentName(const FinishedGame& game) {
    if (game.opponent.empty()) return {};
    return game.kind == FinishedGame::Lichess ? game.opponent : botByKey(game.opponent).name;
}

ReviewSetup reviewOf(const FinishedGame& game) {
    ReviewSetup setup;
    setup.record = recordOf(game);
    setup.white.name = "Blancs";
    setup.black.name = "Noirs";
    if (game.sided) {
        const bool white = game.human == Color::White;
        (white ? setup.white : setup.black).name = "Vous";
        ReviewSetup::Player& other = white ? setup.black : setup.white;
        other.name = opponentName(game);
        if (game.kind != FinishedGame::Lichess) {
            other.detail = std::to_string(botByKey(game.opponent).elo);
            other.bot = botByKey(game.opponent).key;
        }
        setup.mine = game.human;
        setup.flipped = !white;
    }
    setup.outcome = endText(statusOf(game));
    setup.game = game.id;
    setup.opponent = opponentName(game);
    setup.date = game.date;
    return setup;
}

std::unique_ptr<Screen> makeHistoryScreen() { return std::make_unique<HistoryScreen>(); }
std::unique_ptr<Screen> makeMistakesScreen() { return std::make_unique<MistakesScreen>(); }
