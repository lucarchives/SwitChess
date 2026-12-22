// Parties célèbres des grands joueurs : les regarder commentées, ou deviner leurs coups.
#include "board_view.hpp"
#include "famous_games.hpp"
#include "screens.hpp"
#include "widgets.hpp"

#include <algorithm>

namespace {

using chess::Color;

const FamousPlayer& playerOf(const FamousGame& game) {
    for (const FamousPlayer& player : famousPlayers()) if (std::string(player.key) == game.player) return player;
    return famousPlayers().front();
}

int bestOf(const App& app, const FamousGame& game) {
    const auto found = app.settings.famousBest.find(game.player);
    return found == app.settings.famousBest.end() ? -1 : found->second;
}

class FamousGameScreen : public Screen {
public:
    FamousGameScreen(const FamousGame& game, bool guess) : game_(game), guess_(guess), moves_(chess::parsePgn(game.line).moves) {
        for (const chess::Move& move : moves_) {
            if (guess_) break;
            record_.play(move);
        }
        record_.goTo(0);
        board_.flipped = game.side == Color::Black;
        board_.cursor = board_.flipped ? 52 : 12;
        for (std::size_t ply = static_cast<std::size_t>(game.from); ply < moves_.size(); ++ply) total_ += mine(ply);
    }

    const GameRecord* record() const override { return &record_; }

    void update(App& app, const Input& input) override {
        if (input.action == Action::Back) {
            if (!board_.cancel()) app.pop();
            return;
        }
        if (input.action == Action::Y && !guessing()) board_.flipped = !board_.flipped;
        const bool go = input.action == Action::Confirm || (input.tapped && app.hit(input.x, input.y) == NextZone);
        if (!guess_) watch(app, input, go);
        else play(app, input, go);
        board_.show(app, record_);
    }

    void draw(App& app) override {
        const Theme& t = app.theme();
        const FamousPlayer& player = playerOf(game_);
        board_.draw(app, guessing());
        const SDL_Rect head{SidePanel.x, 32, SidePanel.w, 92};
        app.gfx.round(head, 18, t.card);
        app.gfx.portrait(game_.player, {head.x + 14, head.y + 14, 64, 64}, 16);
        app.gfx.text(player.name, head.x + 94, head.y + 11, 24, t.text, Align::Left, true, head.w - 116);
        app.gfx.text(say("contre {0}", {game_.opponent}), head.x + 94, head.y + 41, 17, t.muted, Align::Left, false, head.w - 116);
        app.gfx.text(game_.event, head.x + 94, head.y + 63, 16, t.accent, Align::Left, true, head.w - 116);

        const SDL_Rect box{SidePanel.x, 134, SidePanel.w, 206};
        const std::size_t ply = record_.view();
        const bool over = ply == moves_.size();
        app.gfx.ring(box, 20, 1, mix(t.card, t.muted, 0.3F), t.card);
        const int note = noteBefore(ply);
        if (note == 0) {
            app.gfx.text("L'histoire", box.x + 24, box.y + 16, 18, t.accent, Align::Left, true);
            app.gfx.paragraph(game_.story, box.x + 24, box.y + 46, box.w - 48, 21, t.text, 150);
        } else {
            const bool white = note % 2 == 1;
            app.gfx.circle(box.x + 38, box.y + 34, 13, t.muted);
            app.gfx.circle(box.x + 38, box.y + 34, 11, white ? SDL_Color{250, 250, 250, 255} : SDL_Color{25, 25, 28, 255});
            app.gfx.text(std::to_string((note + 1) / 2) + (white ? ". " : "... ") + app.san(record_.sans()[static_cast<std::size_t>(note) - 1]),
                         box.x + 62, box.y + 16, 27, t.text, Align::Left, true);
            app.gfx.paragraph(game_.noteAt(note), box.x + 24, box.y + 62, box.w - 48, 21, t.text, 134);
        }

        const SDL_Rect strip{SidePanel.x, 350, SidePanel.w, 76};
        SDL_Color fill = t.card, ink = t.text, soft = t.muted;
        std::string line1, line2;
        if (over) {
            fill = t.accent;
            ink = soft = t.onAccent;
            line1 = guess_ ? say("{0} sur {1} trouvés du premier coup", {std::to_string(found_), std::to_string(total_)}) : tr("Fin de la partie");
            line2 = guess_ ? "A pour rejouer" : "A pour deviner les coups à votre tour";
        } else if (!guess_) {
            line1 = say("Coup {0} sur {1}", {std::to_string(ply), std::to_string(moves_.size())});
            line2 = "A pour le coup suivant";
        } else if (!guessing()) {
            line1 = paused_ ? "A pour continuer" : ply < static_cast<std::size_t>(game_.from) ? "Le début de la partie..." : "L'adversaire répond...";
            line2 = score();
        } else {
            if (board_.wrong >= 0 || tries_ > 0) {
                fill = Danger;
                ink = soft = {255, 255, 255, 255};
            }
            line1 = tries_ > 0 ? "Ce n'est pas le coup joué, réessayez" : say("Quel coup joue {0} ?", {player.name});
            line2 = board_.hint >= 0 ? tr("Jouez la pièce en bleu") : score();
        }
        app.gfx.round(strip, 16, fill);
        app.gfx.text(line1, strip.x + 22, strip.y + 11, 21, ink, Align::Left, true, strip.w - 44);
        app.gfx.text(line2, strip.x + 22, strip.y + 43, 17, soft, Align::Left, false, strip.w - 44);
        if (!guessing()) app.zone(strip, NextZone);

        moves_list_.view = {SidePanel.x, 436, SidePanel.w, 160};
        moves_list_.draw(app, record_);
        std::vector<Hint> commands;
        if (guessing()) commands = {{Action::X, "Indice"}, {Action::Minus, "Voir le coup"}};
        else commands = {{Action::Confirm, over ? (guess_ ? "Rejouer" : "Deviner") : "Suivant"}, {Action::Y, "Retourner"}};
        if (!guess_ || over) commands.insert(commands.end(), {{Action::L, "Reculer"}, {Action::R, "Avancer"}});
        commands.push_back({Action::Back, "Retour"});
        hints(app, {SidePanel.x, 610, SidePanel.w, 78}, commands);
    }

private:
    static constexpr int NextZone = 700;

    bool mine(std::size_t ply) const { return (ply % 2 == 0) == (game_.side == Color::White); }
    bool finished() const { return record_.size() == moves_.size(); }
    bool guessing() const { return guess_ && !finished() && !paused_ && record_.size() >= static_cast<std::size_t>(game_.from) && mine(record_.size()); }

    // Le dernier commentaire atteint ; 0 : encore l'histoire.
    int noteBefore(std::size_t ply) const {
        int last = 0;
        for (const FamousGame::Note& note : game_.notes) if (note.ply <= static_cast<int>(ply)) last = note.ply;
        return last;
    }

    std::string score() const {
        return done_ == 0 ? say("{0} à trouver", {plural(total_, "coup", "coups")})
                          : say("Du premier coup : {0} sur {1}", {std::to_string(found_), std::to_string(done_)});
    }

    void watch(App& app, const Input& input, bool go) {
        if (go && record_.atEnd()) return app.replace(std::make_unique<FamousGameScreen>(game_, true));
        if (go) record_.next();
        else if (!browse(record_, input.action)) {
            if (const auto ply = moves_list_.update(app, input, record_)) record_.goTo(*ply);
        }
    }

    void play(App& app, const Input& input, bool go) {
        if (finished()) {
            if (go) return app.replace(std::make_unique<FamousGameScreen>(game_, true));
            if (browse(record_, input.action)) return;
            if (const auto ply = moves_list_.update(app, input, record_)) record_.goTo(*ply);
            return;
        }
        if (turnAt_ == 0) turnAt_ = app.now();
        if (paused_) {
            if (go) {
                paused_ = false;
                turnAt_ = app.now();
            }
            return;
        }
        if (!guessing()) {
            // Le début défile vite, A l'accélère encore ; ensuite, laisser voir chaque réponse.
            const bool opening = record_.size() < static_cast<std::size_t>(game_.from);
            if (app.now() - turnAt_ > (record_.size() == 0 ? 2200U : opening ? 380U : 650U) || (go && opening)) advance(app);
            return;
        }
        if (input.action == Action::X) {
            board_.hint = moves_[record_.size()].from;
            missed_ = true;
            return;
        }
        if (input.action == Action::Minus) {
            missed_ = true;
            return answered(app);
        }
        if (board_.wrong >= 0 && app.now() - wrongAt_ > 700) board_.wrong = -1;
        const auto move = board_.update(app, input, true);
        if (!move) return;
        if (*move == moves_[record_.size()]) return answered(app);
        missed_ = true;
        wrongAt_ = app.now();
        board_.reject(move->to);
        app.audio.play(AudioCue::Notify);
        if (++tries_ >= 2) board_.hint = moves_[record_.size()].from;
    }

    void answered(App& app) {
        ++done_;
        found_ += !missed_;
        missed_ = false;
        tries_ = 0;
        board_.cancel();
        board_.hint = board_.wrong = -1;
        advance(app);
        // Le temps de lire le commentaire.
        paused_ = !finished() && game_.noteAt(static_cast<int>(record_.size())) != nullptr;
        if (finished()) finish(app);
    }

    void advance(App& app) {
        record_.play(moves_[record_.size()]);
        turnAt_ = app.now();
        if (finished()) finish(app);
    }

    void finish(App& app) {
        if (saved_) return;
        saved_ = true;
        const int percent = total_ == 0 ? 0 : found_ * 100 / total_;
        const int before = bestOf(app, game_);
        if (percent <= before) return;
        app.settings.famousBest[game_.player] = percent;
        app.settings.save();
        if (before >= 0) app.toast("Nouveau record !");
    }

    const FamousGame& game_;
    bool guess_;
    std::vector<chess::Move> moves_;
    GameRecord record_;
    BoardView board_;
    MoveList moves_list_;
    int total_ = 0, done_ = 0, found_ = 0, tries_ = 0;
    bool missed_ = false, paused_ = false, saved_ = false;
    Uint32 turnAt_ = 0, wrongAt_ = 0;
};

class FamousGamesScreen : public Screen {
public:
    void update(App& app, const Input& input) override {
        if (input.action == Action::Back) return app.pop();
        const int chosen = focus_.update(app, input);
        if (chosen >= 0) openFamousGame(app, *famousGameOf(famousPlayers()[chosen].key));
    }

    void draw(App& app) override {
        const Theme& t = app.theme();
        header(app, "Parties célèbres", "Regardez-les commentées, ou devinez les coups des grands joueurs");
        const auto& players = famousPlayers();
        for (int i = 0; i < static_cast<int>(players.size()); ++i) {
            const FamousGame& game = *famousGameOf(players[i].key);
            const SDL_Rect rect{40 + i % 4 * 301, 104 + i / 4 * 137, 289, 127};
            card(app, rect, focus_.id == i, 18);
            app.gfx.portrait(players[i].key, {rect.x + 14, rect.y + 14, 56, 56}, 14);
            app.gfx.text(players[i].name, rect.x + 82, rect.y + 13, 19, t.text, Align::Left, true, 195);
            if (app.gfx.textWidth(game.event, 14, true) <= 195) app.gfx.text(game.event, rect.x + 82, rect.y + 41, 15, t.accent, Align::Left, true, 195);
            else app.gfx.paragraph(game.event, rect.x + 82, rect.y + 38, 199, 14, t.accent, 36);
            const std::string against = say("contre {0}", {game.opponent});
            const int best = bestOf(app, game);
            app.gfx.text(against, rect.x + 16, rect.y + 90, 15, t.muted, Align::Left, false, best < 0 ? 257 : 196);
            if (best >= 0) app.gfx.text(std::to_string(best) + " %", rect.x + rect.w - 16, rect.y + 88, 17, inkOf(t, best >= 60 ? Good : Gold), Align::Right, true);
            app.zone(rect, i);
        }
        footer(app, {{Action::Confirm, "Ouvrir"}, {Action::Back, "Retour"}});
    }

private:
    Focus focus_;
};

}  // namespace

void openFamousGame(App& app, const FamousGame& game) {
    app.ask(say("{0} contre {1}", {playerOf(game).name, game.opponent}), game.story, {"Regarder la partie", "Deviner ses coups"},
            [&app, &game](int choice) { app.push(std::make_unique<FamousGameScreen>(game, choice == 1)); });
}

std::unique_ptr<Screen> makeFamousGamesScreen() { return std::make_unique<FamousGamesScreen>(); }
