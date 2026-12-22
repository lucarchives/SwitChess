// Jeu en ligne par la Board API officielle de Lichess.
#include "board_view.hpp"
#include "screens.hpp"
#include "widgets.hpp"

namespace {

using chess::Color;

class LichessScreen : public Screen {
public:
    bool acceptsOnlineGame() const override { return true; }

    void update(App& app, const Input& input) override {
        lichess::LichessClient& client = *app.lichess;
        if (input.action == Action::Back) {
            if (client.searching()) client.cancelQuickMatch();
            app.online.expecting = false;
            return app.pop();
        }
        const int chosen = focus_.update(app, input);
        if (!client.authenticated()) {
            if (chosen == 0 && !client.tokenValidationPending()) askToken(app);
            return;
        }
        if (input.action == Action::X && client.searching()) {
            app.online.expecting = false;
            return client.cancelQuickMatch();
        }
        if (chosen < 0) return;
        if (chosen < 3) {
            if (client.searching()) return app.toast("Une recherche est déjà en cours");
            app.online.expecting = true;
            client.startQuickMatch(static_cast<lichess::TimeControl>(chosen));
        } else if (chosen == 3) {
            app.askText("Défier un joueur", "Pseudo Lichess, partie amicale 10+0.", "", 30, false,
                        [&app](const std::string& name) {
                            app.online.expecting = true;
                            app.lichess->createChallenge(name, lichess::TimeControl::Rapid);
                            app.toast(say("Défi envoyé à {0}", {name}));
                        });
        } else if (chosen == 4) {
            app.ask("Se déconnecter de Lichess ?", "Le jeton sera révoqué et effacé de la console.",
                    {"Rester connecté", "Se déconnecter"},
                    [&app](int choice) { if (choice == 1) { app.lichess->logout(); app.online.games.clear(); } }, true);
        } else if (chosen >= 100 && chosen < 100 + static_cast<int>(app.online.games.size())) {
            app.online.open(app, app.online.games[chosen - 100].id);
        } else if (chosen >= 200 && chosen < 200 + static_cast<int>(client.incomingChallenges().size())) {
            const lichess::Challenge challenge = client.incomingChallenges()[chosen - 200];
            app.ask(say("Défi de {0}", {challenge.username}), say("Cadence : {0}", {challenge.timeControl}),
                    {"Refuser", "Accepter"}, [&app, id = challenge.id](int choice) {
                        if (choice == 0) return app.lichess->declineChallenge(id);
                        app.online.expecting = true;
                        app.lichess->acceptChallenge(id);
                    });
        }
    }

    void draw(App& app) override {
        const Theme& t = app.theme();
        lichess::LichessClient& client = *app.lichess;
        header(app, "Jouer en ligne", client.authenticated() ? say("Connecté à Lichess : {0}", {client.username()}) : "Avec un compte Lichess gratuit");
        if (!client.authenticated()) return drawLogin(app);
        static const char* names[5] = {"Rapide 10+0", "Classique 30+0", "Correspondance", "Défier un joueur", "Se déconnecter"};
        static const char* details[5] = {"10 minutes chacun", "30 minutes chacun", "Un jour par coup", "Partie amicale 10+0 par pseudo", "Révoque le jeton enregistré"};
        for (int i = 0; i < 5; ++i) {
            const SDL_Rect rect{40, 110 + i * 92, 520, 82};
            card(app, rect, focus_.id == i, 18);
            static const char* icons[5] = {"rapide", "classique", "correspondance", "defier", "deconnexion"};
            app.gfx.image(std::string("en-ligne/") + icons[i], {rect.x + 13, rect.y + 13, 56, 56});
            app.gfx.text(names[i], rect.x + 86, rect.y + 13, 24, t.text, Align::Left, true, 420);
            app.gfx.text(details[i], rect.x + 86, rect.y + 46, 18, t.muted, Align::Left, false, 420);
            app.zone(rect, i);
        }
        int y = 110;
        if (client.searching()) {
            const SDL_Rect rect{590, y, 650, 82};
            app.gfx.round(rect, 18, t.accent);
            app.gfx.text(tr("Recherche d'un adversaire") + std::string(app.now() / 400 % 4, '.'), rect.x + 26, rect.y + 13, 24, t.onAccent, Align::Left, true);
            app.gfx.text("X pour annuler", rect.x + 26, rect.y + 46, 18, t.onAccent);
            app.actionZone(rect, Action::X);
            y += 100;
        }
        y = list(app, y, "Parties en cours", app.online.games.size(), 100, [&](std::size_t i) {
            const Online::Listed& game = app.online.games[i];
            return std::pair<std::string, std::string>{game.opponent, game.myTurn ? "À vous de jouer" : "Reprendre"};
        });
        list(app, y, "Défis reçus", client.incomingChallenges().size(), 200, [&](std::size_t i) {
            const lichess::Challenge& challenge = client.incomingChallenges()[i];
            return std::pair<std::string, std::string>{challenge.username, challenge.timeControl};
        });
        app.gfx.text(app.online.notice, 44, 584, 18, t.muted, Align::Left, false, 1190);
        app.gfx.text("L'ordinateur n'intervient jamais dans vos parties en ligne.", 44, 612, 17, t.muted);
        std::vector<Hint> commands{{Action::Confirm, "Choisir"}, {Action::Back, "Retour"}};
        if (client.searching()) commands.insert(commands.begin() + 1, {Action::X, "Annuler la recherche"});
        footer(app, commands);
    }

private:
    template <class Describe>
    int list(App& app, int y, const std::string& title, std::size_t count, int base, Describe describe) {
        const Theme& t = app.theme();
        app.gfx.text(title, 594, y, 21, t.muted, Align::Left, true);
        y += 34;
        if (count == 0) {
            app.gfx.text("Rien pour l'instant", 594, y, 18, t.muted);
            return y + 48;
        }
        for (std::size_t i = 0; i < count && i < 4 && y < 530; ++i) {
            const auto [name, detail] = describe(i);
            const int id = base + static_cast<int>(i);
            const SDL_Rect rect{590, y, 650, 52};
            card(app, rect, focus_.id == id, 14);
            app.gfx.text(name, rect.x + 22, rect.y + 12, 20, t.text, Align::Left, true, 380);
            app.gfx.text(detail, rect.x + rect.w - 22, rect.y + 14, 18, t.accent, Align::Right);
            app.zone(rect, id);
            y += 60;
        }
        return y + 14;
    }

    void drawLogin(App& app) {
        const Theme& t = app.theme();
        const bool pending = app.lichess->tokenValidationPending();
        const SDL_Rect box{140, 120, 1000, 500};
        app.gfx.shadow(box);
        app.gfx.round(box, 26, t.card);
        const auto step = [&](int y, const char* number, const std::string& title, const std::string& detail) {
            app.gfx.circle(208, y + 24, 22, t.accent);
            app.gfx.text(number, 208, y + 9, 24, t.onAccent, Align::Center, true);
            app.gfx.text(title, 250, y, 23, t.text, Align::Left, true);
            app.gfx.text(detail, 250, y + 30, 18, t.muted);
        };
        app.gfx.text("Connecter votre compte", 190, 146, 30, t.text, Align::Left, true);
        step(206, "1", "Sur un téléphone ou un ordinateur, ouvrez", "lichess.org/account/oauth/token/create");
        step(286, "2", "Créez un jeton avec la seule permission", "Jouer des parties avec l'API board (board:play)");
        step(366, "3", "Saisissez ce jeton ici", "Il est enregistré en clair sur la carte SD : ne la prêtez pas sans vous déconnecter");
        app.gfx.text(app.online.notice, 190, 446, 18, t.accent, Align::Left, false, 900);
        const SDL_Rect go{190, 500, 380, 72};
        button(app, go, pending ? "Vérification..." : "Saisir le jeton", focus_.id == 0, true);
        app.zone(go, 0);
        footer(app, {{Action::Confirm, "Saisir"}, {Action::Back, "Retour"}});
    }

    void askToken(App& app) {
        app.askText("Jeton Lichess", "Jeton personnel avec la permission board:play.", "", 512, true,
                    [&app](const std::string& value) {
                        std::string token = value, error;
                        while (!token.empty() && token.back() == ' ') token.pop_back();
                        if (!app.lichess->connectWithPersonalToken(token, error)) app.toast(error);
                        std::fill(token.begin(), token.end(), '\0');
                    });
    }

    Focus focus_;
};

class OnlineGameScreen : public Screen {
public:
    bool acceptsOnlineGame() const override { return true; }

    void update(App& app, const Input& input) override {
        OnlineGame& game = app.online.game;
        if (!oriented_ && game.synced) {
            oriented_ = true;
            board_.flipped = game.side == Color::Black;
            board_.cursor = board_.flipped ? 52 : 12;
        }
        if (input.action == Action::Back || (game.finished && input.action == Action::Confirm)) {
            if (!board_.cancel()) leave(app);
            return;
        }
        if (game.finished && input.action == Action::X && game.record.size() > 0) {
            ReviewSetup::Player mine{game.player, game.playerInfo, ""}, other{game.opponent, game.opponentInfo, ""};
            const bool white = game.side == Color::White;
            ReviewSetup review{game.record, white ? mine : other, white ? other : mine, game.endMessage(), board_.flipped};
            for (const FinishedGame& kept : app.history.games()) if (!game.id.empty() && kept.reference == game.id) review.game = kept.id;
            review.mine = game.side;
            review.opponent = game.opponent;
            review.date = todayText();
            return app.push(makeReviewScreen(std::move(review)));
        }
        if (browse(game.record, input.action)) return board_.show(app, game.record);
        if (const auto ply = moves_.update(app, input, game.record)) game.record.goTo(*ply);
        const bool live = game.synced && !game.finished;
        if (live && input.action == Action::X) return draws(app);
        if (live && input.action == Action::Minus) {
            return app.ask("Abandonner ?", "La partie sera perdue.", {"Continuer à jouer", "Abandonner"},
                           [&app](int choice) { if (choice == 1) app.lichess->resign(app.online.game.id); }, true);
        }
        if (input.action == Action::Y) board_.flipped = !board_.flipped;
        const bool myTurn = live && !game.pending && game.record.atEnd() && game.record.last().sideToMove == game.side;
        if (const auto move = board_.update(app, input, myTurn)) {
            // Affiché tout de suite, annulé si Lichess refuse le coup.
            game.record.play(*move);
            game.pending = true;
            app.lichess->sendMove(game.id, chess::toUci(*move), game.offerDraw);
            game.offerDraw = false;
        }
        board_.show(app, game.record);
    }

    void draw(App& app) override {
        const Theme& t = app.theme();
        const OnlineGame& game = app.online.game;
        board_.draw(app);
        const Color above = board_.flipped ? Color::White : Color::Black;
        const Color below = board_.flipped ? Color::Black : Color::White;
        playerCard(app, {SidePanel.x, 32, SidePanel.w, 76}, info(app, above), game.record.shown());
        playerCard(app, {SidePanel.x, 516, SidePanel.w, 76}, info(app, below), game.record.shown());
        const SDL_Rect strip{SidePanel.x, 118, SidePanel.w, 66};
        app.gfx.round(strip, 16, game.finished ? t.accent : t.card);
        std::string line = "Connexion à la partie...";
        if (game.finished) line = game.endMessage();
        else if (game.synced) line = game.pending ? "Envoi du coup..." : game.record.last().sideToMove == game.side ? "À vous de jouer" : "Au tour de l'adversaire";
        std::string detail = openingLabel(app, game.record);
        if (game.finished) detail = "X pour le bilan complet, A pour revenir au menu";
        else if (game.opponentOffersDraw) detail = "Nulle proposée par l'adversaire, X pour répondre";
        else if (game.offerDraw) detail = "Nulle proposée avec votre prochain coup";
        else if (game.opponentGone) detail = "Adversaire déconnecté";
        app.gfx.text(line, strip.x + 20, strip.y + 9, 22, game.finished ? t.onAccent : t.text, Align::Left, true, strip.w - 40);
        app.gfx.text(detail, strip.x + 20, strip.y + 38, 17, game.finished ? t.onAccent : t.muted, Align::Left, false, strip.w - 40);
        moves_.view = {SidePanel.x, 194, SidePanel.w, 312};
        moves_.draw(app, game.record);
        std::vector<Hint> commands{{Action::L, "Précédent"}, {Action::R, "Suivant"}, {Action::Y, "Retourner"}, {Action::Back, "Quitter"}};
        if (game.finished) commands.insert(commands.begin(), {Action::X, "Bilan"});
        else commands.insert(commands.begin(), {{Action::X, "Nulle"}, {Action::Minus, "Abandonner"}});
        hints(app, {SidePanel.x, 606, SidePanel.w, 82}, commands);
    }

private:
    static PlayerInfo info(const App& app, Color color) {
        const OnlineGame& game = app.online.game;
        const bool mine = color == game.side;
        PlayerInfo player;
        player.color = color;
        player.name = mine ? game.player : game.opponent;
        player.detail = mine ? game.playerInfo : game.opponentInfo;
        player.clock = clockText(game.remaining(color, app.now()));
        player.active = game.synced && !game.finished && game.record.last().sideToMove == color;
        return player;
    }

    static void draws(App& app) {
        OnlineGame& game = app.online.game;
        if (game.opponentOffersDraw) {
            app.ask("Accepter la nulle ?", "Votre adversaire propose de partager le point.", {"Refuser", "Accepter"},
                    [&app](int choice) { app.lichess->acceptDraw(app.online.game.id, choice == 1); });
            return;
        }
        game.offerDraw = !game.offerDraw;
        app.toast(game.offerDraw ? "La nulle sera proposée avec votre prochain coup" : "Proposition de nulle retirée");
    }

    static void leave(App& app) {
        const auto exit = [&app] {
            app.online.leave(app);
            app.pop();
        };
        if (app.online.game.finished || !app.online.game.synced) return exit();
        app.ask("Quitter la partie ?", "Elle continue sur Lichess et votre pendule tourne. Vous pourrez la reprendre.",
                {"Rester", "Quitter"}, [exit](int choice) { if (choice == 1) exit(); }, true);
    }

    BoardView board_;
    MoveList moves_;
    bool oriented_ = false;
};

}  // namespace

std::unique_ptr<Screen> makeLichessScreen() { return std::make_unique<LichessScreen>(); }
std::unique_ptr<Screen> makeOnlineGameScreen() { return std::make_unique<OnlineGameScreen>(); }
