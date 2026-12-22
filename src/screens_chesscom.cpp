// Profil, classements et parties chess.com (lecture seule).
#include "board_view.hpp"
#include "screens.hpp"
#include "widgets.hpp"

namespace {

using chess::Color;

class ReplayScreen : public Screen {
public:
    ReplayScreen(const chesscom::Game& game, const std::string& username) : game_(game) {
        const chess::PgnGame pgn = chess::parsePgn(game.pgn);
        record_ = GameRecord(pgn.start);
        for (const chess::Move& move : pgn.moves) record_.play(move);
        complete_ = pgn.valid;
        board_.flipped = !game.playedWhite(username);
        if (!game.ongoing) record_.goTo(0);
    }

    void update(App& app, const Input& input) override {
        if (!complete_ && !warned_) {
            warned_ = true;
            app.toast("Partie lue partiellement");
        }
        if (input.action == Action::Back) return app.pop();
        if (input.action == Action::Y) board_.flipped = !board_.flipped;
        if (input.action == Action::X && !game_.ongoing) {
            GameSetup setup;
            setup.start = record_.shown();
            setup.human = setup.start.sideToMove;
            setup.opponent = app.settings.bot;
            return resumeOr(app, setup, [&app, setup] { app.push(makeGameScreen(setup)); });
        }
        const SDL_Point touch{input.x, input.y};
        if (!game_.ongoing && record_.size() > 0 && (input.action == Action::Plus || (input.tapped && SDL_PointInRect(&touch, &ReviewButton)))) {
            return app.push(makeReviewScreen({record_, reviewer(true), reviewer(false), outcome(), board_.flipped}));
        }
        Action action = input.action;
        if (action == Action::Left) action = Action::L;
        if (action == Action::Right || action == Action::Confirm) action = Action::R;
        if (action == Action::Up) action = Action::ZL;
        if (action == Action::Down) action = Action::ZR;
        browse(record_, action);
        if (const auto ply = moves_.update(app, input, record_)) record_.goTo(*ply);
        // Toucher la moitié droite du plateau avance, la gauche recule.
        const SDL_Point point{input.x, input.y};
        if (input.tapped && SDL_PointInRect(&point, &board_.rect)) {
            browse(record_, input.x > board_.rect.x + board_.rect.w / 2 ? Action::R : Action::L);
        }
        board_.show(app, record_);
    }

    void draw(App& app) override {
        const Theme& t = app.theme();
        board_.draw(app, false);
        const Color above = board_.flipped ? Color::White : Color::Black;
        const Color below = board_.flipped ? Color::Black : Color::White;
        playerCard(app, {SidePanel.x, 32, SidePanel.w, 76}, info(above), record_.shown());
        playerCard(app, {SidePanel.x, 516, SidePanel.w, 76}, info(below), record_.shown());
        const SDL_Rect strip{SidePanel.x, 118, SidePanel.w, 66};
        app.gfx.round(strip, 16, t.card);
        app.gfx.text(outcome(), strip.x + 20, strip.y + 9, 21, t.text, Align::Left, true, strip.w - 40);
        const std::string opening = openingLabel(app, record_);
        app.gfx.text(opening.empty() ? chesscom::timeText(game_) + "   " + chesscom::dateText(game_.endTime) : opening,
                     strip.x + 20, strip.y + 38, 17, t.muted, Align::Left, false, strip.w - 40);
        const bool reviewable = !game_.ongoing && record_.size() > 0;
        if (reviewable) {
            app.gfx.round(ReviewButton, 16, t.accent);
            app.gfx.image("badges/brillant", {ReviewButton.x + 18, ReviewButton.y + 10, 36, 36});
            app.gfx.image("badges/gaffe", {ReviewButton.x + 46, ReviewButton.y + 10, 36, 36});
            app.gfx.text("Bilan complet de la partie", ReviewButton.x + 100, ReviewButton.y + 14, 22, t.onAccent, Align::Left, true);
            app.gfx.text("+", ReviewButton.x + ReviewButton.w - 30, ReviewButton.y + 11, 26, t.onAccent, Align::Center, true);
        }
        moves_.view = {SidePanel.x, reviewable ? 260 : 194, SidePanel.w, reviewable ? 246 : 312};
        moves_.draw(app, record_);
        std::vector<Hint> commands{{Action::L, "Reculer"}, {Action::R, "Avancer"}, {Action::Y, "Retourner"},
                                   {Action::Back, "Retour"}};
        if (!game_.ongoing) commands.insert(commands.begin() + 2, {Action::X, "Jouer d'ici"});
        hints(app, {SidePanel.x, 606, SidePanel.w, 82}, commands);
    }

private:
    static constexpr SDL_Rect ReviewButton{SidePanel.x, 194, SidePanel.w, 56};

    ReviewSetup::Player reviewer(bool white) const {
        const int rating = white ? game_.whiteRating : game_.blackRating;
        return {white ? game_.white : game_.black, rating > 0 ? std::to_string(rating) : "", ""};
    }

    PlayerInfo info(Color color) const {
        PlayerInfo player;
        const bool white = color == Color::White;
        player.color = color;
        player.name = white ? game_.white : game_.black;
        const int rating = white ? game_.whiteRating : game_.blackRating;
        if (rating > 0) player.detail = std::to_string(rating);
        player.active = record_.shown().sideToMove == color;
        return player;
    }

    std::string outcome() const {
        if (game_.ongoing) return "Partie en cours, consultation seule";
        const bool whiteWon = game_.whiteResult == "win", blackWon = game_.blackResult == "win";
        if (!whiteWon && !blackWon) return say("Partie nulle ({0})", {chesscom::resultText(game_.whiteResult)});
        const std::string reason = chesscom::resultText(whiteWon ? game_.blackResult : game_.whiteResult);
        return say(whiteWon ? "Victoire des Blancs ({0})" : "Victoire des Noirs ({0})", {reason});
    }

    chesscom::Game game_;
    GameRecord record_;
    BoardView board_;
    MoveList moves_;
    bool complete_ = true, warned_ = false;
};

class ChessComScreen : public Screen {
public:
    void update(App& app, const Input& input) override {
        chesscom::Client& client = app.chesscom;
        if (!opened_) {
            opened_ = true;
            if (!app.settings.chesscomUser.empty()) client.open(app.settings.chesscomUser);
            else client.close();
        }
        if (input.action == Action::Back) {
            app.http.cancelAll();
            client.close();
            return app.pop();
        }
        if (input.action == Action::Y) return askUser(app);
        if (app.settings.chesscomUser.empty() || !client.profile()) {
            if (input.action != Action::Confirm && !(input.tapped && app.hit(input.x, input.y) == 1)) return;
            if (app.settings.chesscomUser.empty()) askUser(app);
            else if (!client.loading()) client.open(app.settings.chesscomUser);
            return;
        }
        const int last = static_cast<int>(client.months().size()) - 1;
        if (input.action == Action::X) {
            list_.reset();
            if (client.month() < 0) client.loadMonth(last);
            else client.loadOngoing();
            return;
        }
        if ((input.action == Action::L || input.action == Action::Left) && client.month() > 0) {
            list_.reset();
            return client.loadMonth(client.month() - 1);
        }
        if ((input.action == Action::R || input.action == Action::Right) && client.month() >= 0 && client.month() < last) {
            list_.reset();
            return client.loadMonth(client.month() + 1);
        }
        const int chosen = list_.update(app, input, static_cast<int>(client.games().size()));
        if (chosen >= 0) {
            app.push(std::make_unique<ReplayScreen>(client.games()[chosen], client.profile()->username));
        }
    }

    void draw(App& app) override {
        const Theme& t = app.theme();
        const chesscom::Client& client = app.chesscom;
        header(app, "Chess.com", "Données publiques en lecture seule");
        if (app.settings.chesscomUser.empty() || !client.profile()) return drawWelcome(app);

        const chesscom::Profile& profile = *client.profile();
        const SDL_Rect side{40, 104, 340, 548};
        app.gfx.round(side, 20, t.card);
        app.gfx.circle(side.x + 54, side.y + 56, 32, t.accent);
        app.gfx.text(profile.username.substr(0, 1), side.x + 54, side.y + 36, 34, t.onAccent, Align::Center, true);
        int x = side.x + 100;
        if (!profile.title.empty()) {
            const int width = app.gfx.textWidth(profile.title, 16, true) + 14;
            app.gfx.round({x, side.y + 31, width, 24}, 6, Danger);
            app.gfx.text(profile.title, x + width / 2, side.y + 33, 16, {255, 255, 255, 255}, Align::Center, true);
            x += width + 8;
        }
        app.gfx.text(profile.username, x, side.y + 27, 25, t.text, Align::Left, true, side.x + side.w - x - 16);
        std::string about = profile.name;
        if (profile.country.size() == 2 && profile.country != "XX") about += (about.empty() ? "" : ", ") + profile.country;
        app.gfx.text(about, side.x + 100, side.y + 61, 17, t.muted, Align::Left, false, 224);
        int y = side.y + 112;
        for (const chesscom::Rating& rating : profile.ratings) {
            const SDL_Rect box{side.x + 16, y, side.w - 32, 78};
            app.gfx.round(box, 14, t.raised);
            app.gfx.text(rating.name, box.x + 18, box.y + 12, 18, t.muted);
            app.gfx.text(std::to_string(rating.last), box.x + 18, box.y + 34, 28, t.text, Align::Left, true);
            app.gfx.text(say("Record {0}", {std::to_string(rating.best)}), box.x + box.w - 16, box.y + 12, 16, t.muted, Align::Right);
            const int total = rating.win + rating.loss + rating.draw;
            if (total > 0) {
                const int width = 140, left = box.x + box.w - 16 - width;
                const int win = static_cast<int>(static_cast<long long>(width) * rating.win / total);
                const int draw = static_cast<int>(static_cast<long long>(width) * rating.draw / total);
                app.gfx.fill({left, box.y + 46, width, 8}, Danger);
                app.gfx.fill({left, box.y + 46, win + draw, 8}, t.muted);
                app.gfx.fill({left, box.y + 46, win, 8}, Good);
                app.gfx.text(plural(total, "partie", "parties"), box.x + box.w - 16, box.y + 57, 14, t.muted, Align::Right);
            }
            y += 86;
        }

        const int last = static_cast<int>(client.months().size()) - 1;
        const std::string month = client.month() < 0 ? "Parties en cours" : say("Parties de {0}", {chesscom::monthText(client.months()[client.month()])});
        app.gfx.text(month, 404, 106, 25, t.text, Align::Left, true);
        std::string count = plural(client.games().size(), "partie", "parties");
        if (client.skipped() > 0) count = say("{0}, {1}", {count, plural(client.skipped(), "variante masquée", "variantes masquées")});
        if (!client.loading() && client.error().empty()) app.gfx.text(count, 1226, 111, 18, t.muted, Align::Right);

        list_.view = {404, 148, 822, 504};
        list_.itemHeight = 72;
        if (client.loading() || !client.error().empty() || client.games().empty()) {
            app.gfx.round(list_.view, 20, t.card);
            app.gfx.text(client.loading() ? "Chargement des parties..." : !client.error().empty() ? client.error() : "Aucune partie ici",
                         815, 380, 22, client.error().empty() ? t.muted : Danger, Align::Center, false, 780);
        } else {
            app.gfx.clip(&list_.view);
            for (int i = 0; i < static_cast<int>(client.games().size()); ++i) {
                if (list_.visible(i)) drawGame(app, client.games()[i], profile.username, list_.item(i), i == list_.focus);
            }
            app.gfx.clip(nullptr);
            list_.drawBar(app, static_cast<int>(client.games().size()));
        }
        std::vector<Hint> commands{{Action::Confirm, "Revoir"}};
        if (client.month() > 0) commands.push_back({Action::L, "Mois précédent"});
        if (client.month() >= 0 && client.month() < last) commands.push_back({Action::R, "Mois suivant"});
        commands.push_back({Action::X, client.month() < 0 ? "Terminées" : "En cours"});
        commands.push_back({Action::Y, "Autre joueur"});
        commands.push_back({Action::Back, "Retour"});
        footer(app, commands);
    }

private:
    void drawWelcome(App& app) {
        const Theme& t = app.theme();
        const chesscom::Client& client = app.chesscom;
        const SDL_Rect box{240, 150, 800, 430};
        app.gfx.shadow(box);
        app.gfx.round(box, 26, t.card);
        app.gfx.round({588, 184, 104, 104}, 30, t.dark);
        app.gfx.piece({chess::PieceType::Queen, Color::White}, {596, 192, 88, 88});
        const bool missing = app.settings.chesscomUser.empty();
        const bool failed = !client.error().empty();
        app.gfx.text(missing ? "Retrouvez votre compte chess.com" : failed ? "Impossible d'ouvrir ce profil" : "Chargement du profil...",
                     640, 308, 30, t.text, Align::Center, true);
        if (failed) {
            app.gfx.text(tr(client.error()) + " (" + app.settings.chesscomUser + ")", 640, 358, 20, Danger, Align::Center, false, 720);
        } else if (missing) {
            app.gfx.text("Indiquez seulement votre pseudo : classements, parties et bilan complet.",
                         640, 356, 20, t.muted, Align::Center, false, 740);
        }
        app.gfx.text("Chess.com ne laisse aucune application tierce jouer des coups.", 640, 390, 18, t.muted, Align::Center);
        app.gfx.text("Pour affronter quelqu'un en ligne, passez par Lichess depuis l'accueil.", 640, 416, 18, t.muted, Align::Center);
        if (missing || failed) {
            const SDL_Rect go{470, 470, 340, 68};
            button(app, go, missing ? "Saisir mon pseudo" : "Réessayer", true, true);
            app.zone(go, 1);
        }
        footer(app, {{Action::Confirm, "Valider"}, {Action::Y, "Changer de pseudo"}, {Action::Back, "Retour"}});
    }

    static void drawGame(App& app, const chesscom::Game& game, const std::string& user, const SDL_Rect& rect, bool focused) {
        const Theme& t = app.theme();
        app.gfx.round(rect, 15, focused ? t.accent : t.card);
        const SDL_Color ink = focused ? t.onAccent : t.text;
        const SDL_Color soft = focused ? t.onAccent : t.muted;
        const bool white = game.playedWhite(user);
        const int score = game.score(user);
        const SDL_Rect badge{rect.x + 14, rect.y + 14, 36, 36};
        app.gfx.round(badge, 10, game.ongoing ? t.raised : score > 0 ? Good : score < 0 ? Danger : SDL_Color{130, 136, 145, 255});
        app.gfx.text(game.ongoing ? "..." : score > 0 ? "+" : score < 0 ? "-" : "=", badge.x + 18, badge.y + 3, 25,
                     {255, 255, 255, 255}, Align::Center, true);
        app.gfx.circle(rect.x + 72, rect.y + 22, 8, soft);
        app.gfx.circle(rect.x + 72, rect.y + 22, 6, white ? SDL_Color{250, 250, 250, 255} : SDL_Color{25, 25, 28, 255});
        const int rating = white ? game.blackRating : game.whiteRating;
        app.gfx.text((white ? game.black : game.white) + (rating > 0 ? "  (" + std::to_string(rating) + ")" : ""),
                     rect.x + 88, rect.y + 8, 21, ink, Align::Left, true, 430);
        const std::string reason = game.ongoing ? "À suivre sur chess.com"
            : chesscom::resultText(game.whiteResult == "win" ? game.blackResult : game.whiteResult);
        app.gfx.text(reason, rect.x + 64, rect.y + 36, 17, soft);
        app.gfx.text(chesscom::timeText(game), rect.x + rect.w - 18, rect.y + 10, 18, ink, Align::Right, true);
        app.gfx.text(chesscom::dateText(game.endTime), rect.x + rect.w - 18, rect.y + 36, 17, soft, Align::Right);
    }

    void askUser(App& app) {
        app.askText("Pseudo chess.com", "Votre pseudo public, sans mot de passe.", app.settings.chesscomUser, 50, false,
                    [this, &app](const std::string& value) {
                        const std::string user = chesscom::normalizeUsername(value);
                        if (user.empty()) return app.toast("Ce pseudo n'est pas valide");
                        app.settings.chesscomUser = user;
                        app.settings.save();
                        list_.reset();
                        app.chesscom.open(user);
                    });
    }

    ScrollList list_;
    bool opened_ = false;
};

}  // namespace

std::unique_ptr<Screen> makeChessComScreen() { return std::make_unique<ChessComScreen>(); }
