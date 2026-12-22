// Accueil, choix du bot, partie à deux, réglages et apparence.
#include "bots.hpp"
#include "openings.hpp"
#include "screens.hpp"
#include "widgets.hpp"

#include <algorithm>

namespace {

using chess::Color;
using chess::PieceType;

void startBotGame(App& app) {
    GameSetup setup;
    setup.opponent = app.settings.bot;
    chooseSide(app, setup, app.settings.botColor);
    setPace(setup, app.settings.botPace);
    drawStart(app, setup);
    resumeOr(app, setup, [&app, setup] { app.push(makeGameScreen(setup)); });
}

// Mode des tuiles « À deux » et « Entraînement ».
GameSetup hotseat() {
    GameSetup setup;
    setup.bot = false;
    return setup;
}

GameSetup training() {
    GameSetup setup;
    setup.training = true;
    return setup;
}

}  // namespace

void chooseSide(App& app, GameSetup& setup, int side) {
    setup.randomSide = side != 0 && side != 1;
    if (setup.randomSide) side = static_cast<int>(app.random() % 2);
    setup.human = side == 1 ? Color::Black : Color::White;
}

void randomBot(App& app) {
    // Parmi les grands joueurs s'il s'agit de l'un d'eux, à la même force.
    std::string other;
    do {
        if (isPlayerKey(app.settings.bot)) other = playerKey(famousPlayers()[app.random() % famousPlayers().size()].key, botByKey(app.settings.bot).elo);
        else other = bots()[app.random() % bots().size()].key;
    } while (other == app.settings.bot);
    app.settings.bot = other;
    app.settings.save();
    app.audio.play(AudioCue::Notify);
}

namespace {

struct Tile {
    const char* title;
    const char* subtitle;
    const char* icon;  // assets/images/menu
};

class HomeScreen : public Screen {
public:
    void update(App& app, const Input& input) override {
        const int chosen = focus_.update(app, input);
        if (input.action == Action::Plus || input.action == Action::Back) {
            app.ask("Quitter SwitChess ?", "Vos réglages et votre progression sont enregistrés.",
                    {"Rester", "Quitter"}, [&app](int choice) { if (choice == 1) app.quit(); });
            return;
        }
        if (input.action == Action::Y) return app.push(makeSettingsScreen());
        if (input.action == Action::X) return app.push(makeBotsScreen());
        switch (chosen) {
            case 0:
                if (const SavedGame* waiting = app.saved.latest()) resumeGame(app, *waiting);
                else startBotGame(app);
                break;
            case 1: app.push(makeBotsScreen()); break;
            case 2: resumeOr(app, GameSetup{}, [&app] { app.push(makeBotsScreen()); }); break;
            case 3: resumeOr(app, hotseat(), [&app] { app.push(makeHotseatScreen()); }); break;
            case 4: app.push(makeLichessScreen()); break;
            case 5: resumeOr(app, training(), [&app] { app.push(makeTrainingScreen()); }); break;
            case 6: app.push(makeCoursesScreen()); break;
            case 7: app.push(makeOpeningsScreen()); break;
            case 8: app.push(makePuzzlesScreen()); break;
            case 9: app.push(makeChessComScreen()); break;
            case 10: app.push(makeSettingsScreen()); break;
            case 11: app.push(makeProfileScreen()); break;
            default: break;
        }
    }

    void draw(App& app) override {
        static const Tile tiles[9] = {
            {"Contre un bot", "18 bots, Elo 250 à 3000", "bot"},
            {"À deux", "Côte à côte", "a-deux"},
            {"En ligne", "En direct sur Lichess", "en-ligne"},
            {"Entraînement", "Bilan en direct, menaces", "entrainement"},
            {"Leçons", "Tactique, finales, méthode", "lecons"},
            {"Ouvertures", "Apprendre et explorer", "ouvertures"},
            {"Problèmes", "Tactiques à votre niveau", "problemes"},
            {"Chess.com", "Parties et bilan complet", "chesscom"},
            {"Réglages", "Apparence, langue et sons", "reglages"},
        };
        const Theme& t = app.theme();
        app.gfx.image("logo", {48, 40, 88, 88});
        app.gfx.text("Swit", 154, 30, 62, t.text, Align::Left, true);
        app.gfx.text("Chess", 154 + app.gfx.textWidth("Swit", 62, true), 30, 62, t.accent, Align::Left, true);
        app.gfx.text("par lucarchives", 156, 104, 19, t.muted);

        const std::pair<const char*, std::string> stats[4] = {
            {"Niveau tactique", std::to_string(app.settings.puzzleRating)}, {"Résolus", std::to_string(app.settings.puzzlesSolved)},
            {"Série", std::to_string(app.settings.puzzleStreak)},
            {"Bots battus", std::to_string(beatenCount(app.settings.beatenBots)) + "/" + std::to_string(bots().size())}};
        // Une seule carte : elle ouvre le profil.
        const SDL_Rect profile{508, 40, 724, 88};
        card(app, profile, focus_.id == 11, 22);
        app.gfx.image("progres/profil", {profile.x + 14, profile.y + 12, 64, 64});
        app.gfx.text("Mon profil", profile.x + 90, profile.y + 30, 21, t.text, Align::Left, true, 120);
        app.zone(profile, 11);
        for (int i = 0; i < 4; ++i) {
            const SDL_Rect box{724 + i * 126, 44, 126, 80};
            app.gfx.text(stats[i].second, box.x + 63, box.y + 10, 28, i == 3 ? t.accent : t.text, Align::Center, true);
            app.gfx.text(stats[i].first, box.x + 63, box.y + 50, 15, t.muted, Align::Center, false, 120);
        }

        const SDL_Rect hero{48, 150, 440, 462};
        app.gfx.shadow(hero);
        app.gfx.ring(hero, 28, 1, mix(t.card, t.muted, 0.3F), t.card);
        const SDL_Rect play{hero.x + 24, hero.y + 322, 392, 62}, other{hero.x + 24, hero.y + 394, 392, 48};
        const BotProfile& bot = botByKey(app.settings.bot);
        const SavedGame* waiting = app.saved.latest();
        if (waiting != nullptr) drawWaiting(app, hero, *waiting);
        else drawOpponent(app, hero, bot);
        const bool against = waiting != nullptr && waiting->setup.bot;
        button(app, play, against ? say("Reprendre contre {0}", {botByKey(waiting->setup.opponent).name}) : waiting != nullptr ? tr("Reprendre") : say("Jouer contre {0}", {bot.name}),
               focus_.id == 0, true);
        app.zone(play, 0);
        app.gfx.round(other, 14, t.raised);
        if (focus_.id == 1) card(app, other, true, 14);
        app.gfx.text(waiting != nullptr ? "Jouer contre un bot" : "Choisir un autre bot", other.x + other.w / 2, other.y + 11, 20, t.text, Align::Center, true, other.w - 24);
        app.zone(other, 1);

        const std::size_t openings = app.revisions.dueOpenings(today()).size(), mistakes = app.revisions.dueMistakes(today()).size();
        for (int i = 0; i < 9; ++i) {
            const SDL_Rect rect{508 + i % 3 * 244, 150 + i / 3 * 158, 236, 146};
            const bool focused = focus_.id == i + 2;
            card(app, rect, focused, 22);
            app.gfx.image(std::string("menu/") + tiles[i].icon, {rect.x + 16, rect.y + 14, 66, 66});
            app.gfx.text(tiles[i].title, rect.x + 18, rect.y + 86, 23, t.text, Align::Left, true, 206);
            const bool pending = (i == 0 && app.saved.at(SavedGames::Bot)) || (i == 1 && app.saved.at(SavedGames::Hotseat)) ||
                                 (i == 3 && app.saved.at(SavedGames::Training));
            // Ce qui attend aujourd'hui passe avant la description.
            const std::size_t due = i == 5 ? openings : i == 6 ? mistakes : 0;
            const std::string subtitle = pending ? "Partie à reprendre" : due == 0 ? tiles[i].subtitle
                : i == 5 ? plural(due, "leçon à réviser", "leçons à réviser") : plural(due, "erreur à revoir", "erreurs à revoir");
            app.gfx.text(subtitle, rect.x + 18, rect.y + 116, 16, pending || due > 0 ? t.accent : t.muted, Align::Left, pending || due > 0, 206);
            app.zone(rect, i + 2);
        }
        footer(app, {{Action::Confirm, "Choisir"}, {Action::X, "Bots"}, {Action::Y, "Réglages"}, {Action::Plus, "Quitter"}});
    }

private:
    // Prochain adversaire, à portée immédiate.
    static void drawOpponent(App& app, const SDL_Rect& hero, const BotProfile& bot) {
        const Theme& t = app.theme();
        app.gfx.portrait(bot.key, {hero.x + 24, hero.y + 24, 188, 188}, 34);
        app.gfx.text("VOTRE ADVERSAIRE", hero.x + 232, hero.y + 34, 15, t.accent, Align::Left, true);
        fittedName(app, bot.name, hero.x + 232, hero.y + 56, 38, 190);
        app.gfx.text("Elo " + std::to_string(bot.elo), hero.x + 232, hero.y + 106, 23, t.muted, Align::Left, true);
        app.gfx.paragraph(bot.title, hero.x + 232, hero.y + 144, 190, 19, t.text);
        const Pace& pace = app.settings.botPace;
        if (pace.mode != Pace::Classic || pace.clock != 0) app.gfx.text(paceText(pace), hero.x + 232, hero.y + 196, 16, t.accent, Align::Left, true, 194);
        app.gfx.paragraph(bot.description, hero.x + 26, hero.y + 230, 390, 18, t.muted);
    }

    // La dernière partie quittée : l'icône de son mode, ou son bot.
    static void drawWaiting(App& app, const SDL_Rect& hero, const SavedGame& game) {
        const Theme& t = app.theme();
        const GameSetup& setup = game.setup;
        const char* icon = setup.training ? "menu/entrainement" : setup.bot ? "menu/bot" : "menu/a-deux";
        const SDL_Rect picture{hero.x + 24, hero.y + 24, 188, 188};
        if (setup.bot) {
            app.gfx.portrait(setup.opponent, picture, 34);
            app.gfx.round({picture.x + 133, picture.y + 133, 62, 62}, 20, t.card);
            app.gfx.image(icon, {picture.x + 137, picture.y + 137, 54, 54});
        } else {
            app.gfx.image(std::string(icon) + "-grand", picture);
        }
        const int x = hero.x + 232;
        app.gfx.text("PARTIE EN COURS", x, hero.y + 34, 15, t.accent, Align::Left, true, 194);
        app.gfx.text(setup.training ? "Entraînement" : setup.bot ? "Contre un bot" : "À deux", x, hero.y + 56, 30, t.text, Align::Left, true, 194);
        app.gfx.text(say("Coup {0}", {std::to_string((game.record.size() + 1) / 2)}), x, hero.y + 100, 21, t.muted, Align::Left, true, 194);
        const bool white = game.record.last().sideToMove == Color::White;
        const char* turn = setup.bot && game.record.last().sideToMove == setup.human ? "À vous de jouer" : white ? "Trait aux Blancs" : "Trait aux Noirs";
        app.gfx.paragraph(turn, x, hero.y + 136, 190, 19, t.text);
        if (setup.seconds > 0) app.gfx.text(clockText(game.left[0]) + " · " + clockText(game.left[1]), x, hero.y + 190, 19, t.accent, Align::Left, true, 194);
        app.gfx.paragraph(openingLabel(app, game.record), hero.x + 26, hero.y + 234, 390, 18, t.muted);
    }

    Focus focus_;
};

// Deux onglets : les bots du jeu, puis les grands joueurs, à la force voulue.
class BotsScreen : public Screen {
public:
    void update(App& app, const Input& input) override {
        if (input.action == Action::Back) return app.pop();
        if (first_) {
            first_ = false;
            focus_.id = current(app);
        }
        if (input.action == Action::Y || (input.tapped && app.hit(input.x, input.y) == 101)) {
            randomBot(app);
            first_ = true;  // le curseur rejoint le bot tiré
            return;
        }
        const int chosen = focus_.update(app, input);
        if (input.action == Action::X || chosen == 102) return app.push(makePaceScreen(app.settings.botPace));
        const bool other = input.action == Action::L || input.action == Action::R;
        if (other || (chosen >= TabId && chosen < TabId + 2)) return open(app, other ? !famous(app) : chosen == TabId + 1);
        if (focus_.id < count(app)) {
            app.settings.bot = famous(app) ? playerKey(famousPlayers()[focus_.id].key, botByKey(app.settings.bot).elo) : std::string(bots()[focus_.id].key);
        }
        if (chosen >= LevelId && chosen < LevelId + 4) app.settings.bot = playerKey(famousPlayers()[current(app)].key, PlayerLevels[chosen - LevelId]);
        if (chosen >= 200 && chosen < 203) app.settings.botColor = chosen - 200;
        // Au doigt, un portrait sélectionne ; à la manette, A lance la partie.
        const bool onBot = chosen >= 0 && chosen < count(app) && !input.tapped;
        if (chosen >= 0 || input.action == Action::Plus) app.settings.save();
        if (input.action == Action::Plus || chosen == 100 || onBot) startBotGame(app);
    }

    void draw(App& app) override {
        const Theme& t = app.theme();
        header(app, "Choisissez votre adversaire", say("{0} sur {1}", {plural(beatenCount(app.settings.beatenBots), "bot battu", "bots battus"), std::to_string(bots().size())}));
        static const char* tabs[2] = {"Bots", "Grands joueurs"};
        for (int i = 0; i < 2; ++i) {
            const SDL_Rect rect{40 + i * 402, 92, 394, 44};
            const bool on = famous(app) == (i == 1), focused = focus_.id == TabId + i;
            app.gfx.round(rect, 14, on ? t.accent : t.raised);
            if (focused) card(app, rect, true, 14);
            const int x = rect.x + (rect.w - 40 - app.gfx.textWidth(tabs[i], 20, true)) / 2;
            app.gfx.image(i == 0 ? "menu/bot" : "rangs/legende", {x, rect.y + 7, 30, 30});
            app.gfx.text(tabs[i], x + 40, rect.y + 9, 20, focused ? (on ? t.accent : t.text) : on ? t.onAccent : t.text, Align::Left, true);
            app.zone(rect, TabId + i);
        }
        if (famous(app)) drawPlayers(app);
        else drawBots(app);

        const BotProfile& bot = botByKey(app.settings.bot);
        const SDL_Rect panel{856, 102, 384, 552};
        app.gfx.shadow(panel);
        app.gfx.ring(panel, 26, 1, mix(t.card, t.muted, 0.3F), t.card);
        app.gfx.portrait(bot.key, {panel.x + 22, panel.y + 20, 104, 104}, 24);
        fittedName(app, bot.name, panel.x + 144, panel.y + 18, 34, 224);
        app.gfx.text("Elo " + std::to_string(bot.elo), panel.x + 144, panel.y + 62, 22, t.accent, Align::Left, true);
        app.gfx.text(bot.title, panel.x + 144, panel.y + 95, 18, t.muted, Align::Left, false, 228);
        app.gfx.paragraph(bot.description, panel.x + 24, panel.y + 138, 338, 18, t.text, 112);
        static const char* names[4] = {"Attaque", "Défense", "Tactique", "Stratégie"};
        for (int k = 0; k < 4; ++k) {
            const int y = panel.y + 256 + k * 26;
            app.gfx.text(names[k], panel.x + 24, y, 18, t.muted);
            for (int j = 0; j < 5; ++j) {
                app.gfx.round({panel.x + 134 + j * 46, y + 7, 40, 10}, 5, j < bot.traits[k] ? t.accent : t.raised);
            }
        }
        for (int k = 0; k < 3; ++k) {
            const SDL_Rect rect{panel.x + 22 + k * 116, panel.y + 420, 108, 48};
            sideButton(app, rect, k, app.settings.botColor == k, focus_.id == 200 + k);
            app.zone(rect, 200 + k);
        }
        paceButton(app, {panel.x + 22, panel.y + 368, 340, 44}, app.settings.botPace, focus_.id == 102, 102);
        const SDL_Rect go{panel.x + 22, panel.y + 477, 340, 58};
        button(app, go, "Jouer", focus_.id == 100, true);
        app.zone(go, 100);
        footer(app, {{Action::Confirm, "Jouer"}, {Action::X, "Type de partie"}, {Action::Y, "Bot au hasard"}, {Action::L, "Onglet"}, {Action::Back, "Retour"}});
    }

private:
    static constexpr int TabId = 400, LevelId = 300;

    static bool famous(const App& app) { return isPlayerKey(app.settings.bot); }
    static int count(const App& app) { return static_cast<int>(famous(app) ? famousPlayers().size() : bots().size()); }

    static int current(const App& app) {
        const std::string& key = app.settings.bot;
        for (int i = 0; i < count(app); ++i) {
            if (key.substr(0, key.find('@')) == (famous(app) ? famousPlayers()[i].key : bots()[i].key)) return i;
        }
        return 0;
    }

    // Chaque onglet retrouve l'adversaire qu'on y avait choisi.
    void open(App& app, bool players) {
        if (players == famous(app)) return;
        std::swap(app.settings.bot, other_);
        if (app.settings.bot.empty()) app.settings.bot = players ? playerKey(famousPlayers()[0].key, PlayerLevels[1]) : std::string(bots()[0].key);
        app.settings.save();
        focus_.id = current(app);
    }

    static SDL_Rect cell(int i) { return {40 + i / 3 * 134, 168 + i % 3 * 164, 126, 156}; }

    void drawCell(App& app, int i, const BotProfile& bot) {
        const Theme& t = app.theme();
        const SDL_Rect rect = cell(i);
        card(app, rect, focus_.id == i, 20);
        if (app.settings.bot == bot.key && focus_.id != i) app.gfx.ring(rect, 20, 2, t.accent, t.raised);
        app.gfx.portrait(bot.key, {rect.x + 17, rect.y + 10, 92, 92}, 19);
        if (app.settings.beatenBots.count(bot.key) > 0) app.gfx.image("badges/meilleur", {rect.x + 90, rect.y + 6, 30, 30});
        app.zone(rect, i);
    }

    void drawBots(App& app) {
        const Theme& t = app.theme();
        for (std::size_t tier = 0; tier < botTiers().size(); ++tier) {
            app.gfx.text(botTiers()[tier], 40 + static_cast<int>(tier) * 134 + 63, 142, 18, t.muted, Align::Center, true, 128);
        }
        for (int i = 0; i < static_cast<int>(bots().size()); ++i) {
            const BotProfile& bot = bots()[i];
            const SDL_Rect rect = cell(i);
            drawCell(app, i, bot);
            app.gfx.text(bot.name, rect.x + 63, rect.y + 105, 20, t.text, Align::Center, true, 116);
            app.gfx.text(std::to_string(bot.elo), rect.x + 63, rect.y + 130, 17, t.muted, Align::Center, true);
        }
    }

    void drawPlayers(App& app) {
        const Theme& t = app.theme();
        app.gfx.text("Des bots qui imitent leurs ouvertures et leur style, à la force que vous choisissez", 42, 142, 17, t.muted, Align::Left, false, 796);
        const int level = botByKey(app.settings.bot).elo;
        for (int i = 0; i < static_cast<int>(famousPlayers().size()); ++i) {
            const SDL_Rect rect = cell(i);
            drawCell(app, i, botByKey(playerKey(famousPlayers()[i].key, level)));
            // Le prénom au-dessus du nom.
            const std::string name = tr(famousPlayers()[i].name);
            std::size_t cut = std::string::npos, width = 0;
            for (const std::string space : {" ", "・", "·"}) {
                if (cut != std::string::npos) break;
                cut = name.find(space);
                width = space.size();
            }
            if (cut == std::string::npos) {
                app.gfx.text(name, rect.x + 63, rect.y + 115, 19, t.text, Align::Center, true, 118);
                continue;
            }
            app.gfx.text(name.substr(0, cut), rect.x + 63, rect.y + 104, 16, t.muted, Align::Center, false, 118);
            app.gfx.text(name.substr(cut + width), rect.x + 63, rect.y + 125, 19, t.text, Align::Center, true, 118);
        }
        app.gfx.text("Force", 773, 340, 18, t.muted, Align::Center, true, 126);
        for (int k = 0; k < 4; ++k) {
            const SDL_Rect rect{710, 368 + k * 72, 126, 64};
            const bool on = level == PlayerLevels[k], focused = focus_.id == LevelId + k;
            app.gfx.round(rect, 14, on ? t.accent : t.raised);
            if (focused) card(app, rect, true, 14);
            app.gfx.text(std::to_string(PlayerLevels[k]), rect.x + 63, rect.y + 17, 24, focused ? (on ? t.accent : t.text) : on ? t.onAccent : t.text, Align::Center, true);
            app.zone(rect, LevelId + k);
        }
    }

    Focus focus_;
    bool first_ = true;
    std::string other_;  // l'adversaire choisi dans l'autre onglet
};

class HotseatScreen : public Screen {
public:
    void update(App& app, const Input& input) override {
        if (input.action == Action::Back) return app.pop();
        const int chosen = focus_.update(app, input);
        if (input.action == Action::X || chosen == 400) return app.push(makePaceScreen(app.settings.hotseatPace));
        if (input.action == Action::Plus || chosen == 100) {
            GameSetup setup;
            setup.bot = false;
            setPace(setup, app.settings.hotseatPace);
            drawStart(app, setup);
            setup.autoRotate = app.settings.autoRotate;
            chooseSide(app, setup, app.settings.hotseatSide);
            setup.twoPads = app.settings.twoPads;
            if (setup.twoPads && !app.pairPads()) return app.toast("Il faut deux Joy-Con ou deux manettes. Sinon, choisissez Tactile");
            return app.replace(makeGameScreen(setup));
        }
        if (chosen < 0) return;
        if (chosen >= 300) app.settings.twoPads = chosen == 301;
        else if (chosen >= 200) app.settings.hotseatSide = chosen - 200;
        else app.settings.autoRotate = chosen == 1;
        app.settings.save();
    }

    void draw(App& app) override {
        const Theme& t = app.theme();
        header(app, "Partie à deux", "Au tactile, ou chacun son Joy-Con");
        static const char* names[2] = {"Plateau fixe", "Rotation automatique"};
        static const char* details[2] = {"Le joueur 1 reste en bas", "Le plateau se tourne vers le joueur au trait"};
        for (int i = 0; i < 2; ++i) {
            const SDL_Rect rect{40 + i * 608, 110, 592, 244};
            const bool on = app.settings.autoRotate == (i == 1);
            card(app, rect, focus_.id == i, 24);
            const SDL_Rect board{rect.x + 14, rect.y + 14, 216, 216};
            app.gfx.board(board);
            static const PieceType order[8] = {PieceType::Rook, PieceType::Knight, PieceType::Bishop, PieceType::Queen,
                                               PieceType::King, PieceType::Bishop, PieceType::Knight, PieceType::Rook};
            for (int file = 0; file < 8; ++file) {
                app.gfx.piece({order[i == 1 ? 7 - file : file], i == 1 ? Color::White : Color::Black}, {board.x + file * 27 + 1, board.y + 1, 25, 25});
                app.gfx.piece({order[i == 1 ? 7 - file : file], i == 1 ? Color::Black : Color::White}, {board.x + file * 27 + 1, board.y + 190, 25, 25});
            }
            app.gfx.circle(rect.x + 270, rect.y + 46, 14, on ? t.accent : t.muted);
            app.gfx.circle(rect.x + 270, rect.y + 46, on ? 6 : 11, on ? t.onAccent : t.card);
            const int name = app.gfx.paragraph(names[i], rect.x + 256, rect.y + 74, 316, 27, t.text, 72);
            app.gfx.paragraph(details[i], rect.x + 256, rect.y + 82 + name, 316, 19, t.muted, 82);
            app.zone(rect, i);
        }
        app.gfx.paragraph(app.settings.twoPads
                              ? "Détachez les Joy-Con et tenez-les de côté, un par joueur : le stick déplace le curseur, le bouton de droite valide, celui du bas annule, celui du haut reprend le coup. Deux manettes complètes conviennent aussi, et le tactile reste actif."
                              : "Posez la console entre vous ou passez-la à chaque coup : touchez une pièce puis sa case, ou faites-la glisser. La manette reste active, commune aux deux joueurs.",
                          42, 486, 720, 18, t.muted, 150);
        app.gfx.text("Couleur du joueur 1", 42, 370, 18, t.muted, Align::Left, true);
        for (int k = 0; k < 3; ++k) {
            const SDL_Rect rect{40 + k * 124, 402, 116, 62};
            sideButton(app, rect, k, app.settings.hotseatSide == k, focus_.id == 200 + k);
            app.zone(rect, 200 + k);
        }
        app.gfx.text("Commandes", 436, 370, 18, t.muted, Align::Left, true);
        static const char* controls[2] = {"Tactile", "2 Joy-Con"};
        for (int k = 0; k < 2; ++k) {
            const SDL_Rect rect{434 + k * 164, 402, 156, 62};
            const bool on = app.settings.twoPads == (k == 1);
            app.gfx.round(rect, 14, on ? t.accent : t.raised);
            if (focus_.id == 300 + k) card(app, rect, true, 14);
            app.gfx.text(controls[k], rect.x + 78, rect.y + 18, 20, on && focus_.id != 300 + k ? t.onAccent : on ? t.accent : t.text, Align::Center, true);
            app.zone(rect, 300 + k);
        }
        app.gfx.text("Type de partie", 790, 370, 18, t.muted, Align::Left, true);
        paceButton(app, {788, 402, 452, 62}, app.settings.hotseatPace, focus_.id == 400, 400);
        const SDL_Rect go{788, 492, 452, 84};
        button(app, go, "Commencer la partie", focus_.id == 100, true);
        app.zone(go, 100);
        footer(app, {{Action::Confirm, "Choisir"}, {Action::X, "Type de partie"}, {Action::Plus, "Commencer"}, {Action::Back, "Retour"}});
    }

private:
    Focus focus_{100};
};

// Les réglages tiennent en deux onglets : L et R, ou le doigt, passent de l'un à l'autre.
constexpr int SettingsTab = 400;

bool changeTab(App& app, const Input& input, int chosen, int current) {
    const int wanted = input.action == Action::L ? 0 : input.action == Action::R ? 1 : chosen - SettingsTab;
    if (wanted != 0 && wanted != 1) return false;
    if (wanted != current) app.replace(wanted == 0 ? makeSettingsScreen() : makeAppearanceScreen());
    return true;
}

void drawTabs(App& app, int current, int focus) {
    const Theme& t = app.theme();
    static const char* names[2] = {"Général", "Apparence"};
    for (int i = 0; i < 2; ++i) {
        const SDL_Rect rect{884 + i * 182, 32, 174, 48};
        app.gfx.round(rect, 14, i == current ? t.accent : t.raised);
        if (focus == SettingsTab + i) card(app, rect, true, 14);
        const SDL_Color ink = i != current ? t.text : focus == SettingsTab + i ? t.accent : t.onAccent;
        app.gfx.text(names[i], rect.x + 87, rect.y + 11, 20, ink, Align::Center, true, 158);
        app.zone(rect, SettingsTab + i);
    }
}

class AppearanceScreen : public Screen {
public:
    void update(App& app, const Input& input) override {
        if (input.action == Action::Back) return app.pop();
        if (first_) {
            first_ = false;
            for (std::size_t i = 0; i < themes().size(); ++i) if (app.settings.theme == themes()[i].key) focus_.id = static_cast<int>(i);
        }
        const int chosen = focus_.update(app, input);
        if (changeTab(app, input, chosen, 1) || chosen < 0) return;
        Settings& s = app.settings;
        if (chosen < 100) {
            s.theme = themes()[chosen].key;
            app.applyTheme();
        } else if (chosen < 200) {
            s.board = boardStyles()[chosen - 100].key;
        } else if (chosen < 300) {
            s.pieces = pieceSets()[chosen - 200].key;
        } else {
            return cycleSkin(app);
        }
        // Un skin de la carte SD remplacerait ce choix : on l'enlève.
        if (chosen >= 100 && !app.skins->activePack().empty()) {
            std::string error;
            if (!app.skins->setActivePack("", error)) app.toast(error);
        }
        app.applySkin();
        if (!s.save()) app.toast("Enregistrement des réglages impossible");
    }

    void draw(App& app) override {
        const Theme& t = app.theme();
        header(app, "Réglages", "Combinez librement thème, plateau et pièces");
        drawTabs(app, 1, focus_.id);
        drawPreview(app, {40, 112, 440, 440});
        const SDL_Rect skin{40, 582, 440, 70};
        card(app, skin, focus_.id == 300, 16);
        const std::string active = app.skins->activePack();
        app.gfx.text("Skin de la carte SD", skin.x + 22, skin.y + 11, 20, t.text, Align::Left, true);
        app.gfx.text(say("{0} dans switch/ChessSkins", {plural(app.skins->packs().size(), "skin", "skins")}), skin.x + 22, skin.y + 39, 16, t.muted);
        app.gfx.text(active.empty() ? "Aucun" : active, skin.x + skin.w - 22, skin.y + 22, 20, t.accent, Align::Right, true, 170);
        app.zone(skin, 300);

        app.gfx.text("Thème de l'interface", 512, 98, 18, t.muted, Align::Left, true);
        for (int i = 0; i < static_cast<int>(themes().size()); ++i) {
            const Theme& theme = themes()[i];
            const SDL_Rect rect{510 + i * 81, 126, 76, 84};
            tile(app, rect, i, app.settings.theme == theme.key, theme.name);
            app.gfx.ring({rect.x + 10, rect.y + 10, 56, 42}, 10, 2, mix(theme.card, theme.muted, 0.6F), theme.card);
            app.gfx.round({rect.x + 18, rect.y + 18, 24, 26}, 5, theme.accent);
            app.gfx.round({rect.x + 46, rect.y + 18, 13, 26}, 4, theme.text);
            check(app, rect, app.settings.theme == theme.key);
        }
        app.gfx.text("Plateau", 512, 220, 18, t.muted, Align::Left, true);
        for (int i = 0; i < static_cast<int>(boardStyles().size()); ++i) {
            const SDL_Rect rect{510 + i % 6 * 122, 248 + i / 6 * 100, 114, 94};
            tile(app, rect, 100 + i, app.settings.board == boardStyles()[i].key, boardStyles()[i].name);
            // Un quart de plateau suffit à voir la matière.
            const SDL_Rect window{rect.x + 25, rect.y + 8, 64, 58};
            app.gfx.clip(&window);
            app.gfx.board({window.x, window.y, 128, 128}, boardStyles()[i]);
            app.gfx.clip(nullptr);
            check(app, rect, app.settings.board == boardStyles()[i].key);
        }
        app.gfx.text("Pièces", 512, 450, 18, t.muted, Align::Left, true);
        for (int i = 0; i < static_cast<int>(pieceSets().size()); ++i) {
            const SDL_Rect rect{510 + i % 5 * 146, 478 + i / 5 * 92, 138, 86};
            tile(app, rect, 200 + i, app.settings.pieces == pieceSets()[i].key, pieceSets()[i].name);
            const std::string folder = std::string("pieces/") + pieceSets()[i].key;
            app.gfx.round({rect.x + 14, rect.y + 7, 110, 53}, 10, mix(app.gfx.lightSquare(), app.gfx.darkSquare(), 0.6F));
            app.gfx.image(folder + "/wn", {rect.x + 18, rect.y + 8, 51, 51});
            app.gfx.image(folder + "/bq", {rect.x + 70, rect.y + 8, 51, 51});
            check(app, rect, app.settings.pieces == pieceSets()[i].key);
        }
        footer(app, {{Action::Confirm, "Appliquer"}, {Action::L, "Général"}, {Action::R, "Apparence"}, {Action::Back, "Retour"}});
    }

private:
    void tile(App& app, const SDL_Rect& rect, int id, bool active, const char* name) {
        const Theme& t = app.theme();
        card(app, rect, focus_.id == id, 14);
        app.gfx.text(name, rect.x + rect.w / 2, rect.y + rect.h - 25, 15, active ? t.accent : t.text, Align::Center, true, rect.w - 6);
        app.zone(rect, id);
    }

    // Le cadre montre le curseur ; la coche, dessinée en dernier, le choix actif.
    static void check(App& app, const SDL_Rect& rect, bool active) {
        if (active) app.gfx.image("badges/bon", {rect.x + rect.w - 23, rect.y - 5, 28, 28});
    }

    static void drawPreview(App& app, const SDL_Rect& rect) {
        static const chess::Position position = chess::positionFromFen("r2q1rk1/ppp2ppp/2npbn2/2b1p3/2B1P3/2NPBN2/PPP2PPP/R2Q1RK1 w - - 0 8");
        app.gfx.shadow(rect);
        app.gfx.round({rect.x - 6, rect.y - 6, rect.w + 12, rect.h + 12}, 10, app.theme().raised);
        app.gfx.board(rect);
        const int size = rect.w / 8;
        for (int square = 0; square < 64; ++square) {
            app.gfx.piece(position.squares[square], {rect.x + square % 8 * size + 2, rect.y + (7 - square / 8) * size + 2, size - 4, size - 4});
        }
    }

    void cycleSkin(App& app) {
        std::string error;
        if (!app.skins->refresh(error)) return app.toast(error);
        std::vector<std::string> names{""};
        for (const TexturePack& pack : app.skins->packs()) {
            if (pack.usable()) names.push_back(pack.name);
        }
        if (names.size() == 1) return app.toast("Ajoutez un skin dans switch/ChessSkins sur la carte SD");
        const auto current = std::find(names.begin(), names.end(), app.skins->activePack());
        const std::size_t next = current == names.end() ? 0 : (current - names.begin() + 1) % names.size();
        if (!app.skins->setActivePack(names[next], error)) return app.toast(error);
        app.applySkin();
        const TexturePack* pack = app.skins->findPack(names[next]);
        if (pack != nullptr && pack->validAssetCount < static_cast<int>(pack->assets.size())) {
            app.toast(say("Skin incomplet : {0}, {1}", {plural(pack->missingCount(), "fichier absent", "fichiers absents"),
                                                    plural(pack->invalidCount(), "invalide", "invalides")}));
        }
    }

    Focus focus_;
    bool first_ = true;
};

class LanguageScreen : public Screen {
public:
    explicit LanguageScreen(const App& app) {
        for (int i = 0; i < static_cast<int>(languages().size()); ++i) if (app.settings.language == languages()[i].code) focus_.id = i + 1;
    }

    void update(App& app, const Input& input) override {
        if (input.action == Action::Back) return app.pop();
        const int chosen = focus_.update(app, input);
        if (chosen < 0) return;
        app.settings.language = chosen == 0 ? "" : languages()[chosen - 1].code;
        app.applyLanguage();
        if (!app.settings.save()) app.toast("Enregistrement des réglages impossible");
    }

    void draw(App& app) override {
        const Theme& t = app.theme();
        header(app, "Langue", "Choisissez la langue de l'application");
        for (int i = 0; i <= static_cast<int>(languages().size()); ++i) {
            const SDL_Rect rect{40 + i % 3 * 404, 112 + i / 3 * 106, 392, 94};
            const bool on = i == 0 ? app.settings.language.empty() : app.settings.language == languages()[i - 1].code;
            card(app, rect, focus_.id == i, 18);
            app.gfx.text(i == 0 ? "Langue de la console" : languages()[i - 1].name, rect.x + 24, rect.y + (i == 0 ? 20 : 33), 24,
                         on ? t.accent : t.text, Align::Left, i == 0 || std::string(languages()[i - 1].code) != "ru", rect.w - 80);
            if (i == 0) app.gfx.text(on ? language().name : "Automatique", rect.x + 24, rect.y + 54, 17, t.muted, Align::Left, false, rect.w - 80);
            if (on) app.gfx.image("badges/bon", {rect.x + rect.w - 50, rect.y + 31, 32, 32});
            app.zone(rect, i);
        }
        footer(app, {{Action::Confirm, "Appliquer"}, {Action::Back, "Retour"}});
    }

private:
    Focus focus_;
};

class SettingsScreen : public Screen {
public:
    void update(App& app, const Input& input) override {
        if (input.action == Action::Back) return app.pop();
        const int chosen = focus_.update(app, input);
        if (changeTab(app, input, chosen, 0) || chosen < 0) return;
        Settings& s = app.settings;
        switch (chosen) {
            case 1:
                s.sounds = !s.sounds;
                app.audio.setEnabled(s.sounds);
                app.audio.play(AudioCue::Move);
                break;
            case 2: s.localNotation = !s.localNotation; break;
            case 3: s.coordinates = !s.coordinates; break;
            case 4: s.legalMoves = !s.legalMoves; break;
            case 5: return app.push(std::make_unique<LanguageScreen>(app));
            case 6: return app.push(makeUpdateScreen());
            default: break;
        }
        if (!s.save()) app.toast("Enregistrement des réglages impossible");
    }

    void draw(App& app) override {
        const Theme& t = app.theme();
        const Settings& s = app.settings;
        header(app, "Réglages", "Langue, affichage, sons et notation");
        drawTabs(app, 0, focus_.id);
        // Toujours lisible sans connaître la langue affichée.
        row(app, 0, 5, std::string(language().code) == "en" ? "Language" : tr("Langue") + "  ·  Language", language().name,
            s.language.empty() ? "Suit la langue de la console" : "Choisie dans l'application");
        row(app, 1, 1, "Sons", s.sounds ? "Activés" : "Coupés", "Coups, prises, échecs et fin de partie");
        // Certaines langues n'ont pas d'initiales à elles : la notation internationale y est la seule.
        const bool local = s.localNotation && language().pieces[0] != 0;
        std::string letters;
        for (const char* piece : {"K", "Q", "R", "B", "N"}) letters += (letters.empty() ? "" : " ") + (local ? localSan(piece) : piece);
        row(app, 2, 2, "Notation des coups", say(local ? "Locale ({0})" : "Internationale ({0})", {letters}),
            say("Exemple : {0}", {local ? localSan("Nf3") + ", " + localSan("Qxd5+") : "Nf3, Qxd5+"}));
        row(app, 3, 3, "Coordonnées sur le plateau", s.coordinates ? "Affichées" : "Masquées", "Lettres et chiffres dans les cases");
        row(app, 4, 4, "Coups possibles", s.legalMoves ? "Affichés" : "Masqués", "Points sur les cases où la pièce peut aller");
        row(app, 5, 6, "Mise à jour", say("Version {0}", {update::currentVersion()}), "Cherche une nouvelle version sur GitHub");
        const SDL_Rect about{40, 552, 1200, 102};
        app.gfx.round(about, 18, t.card);
        app.gfx.text(say("SwitChess {0}, par lucarchives", {update::currentVersion()}), about.x + 24, about.y + 14, 21, t.text, Align::Left, true);
        app.gfx.text("Basé sur Chess NX de DanyBOMB (MIT). Bilan et bots Maîtres : Stockfish 11 (GPLv3). Pièces : d'après Green Chess (CC BY-SA 3.0).",
                     about.x + 24, about.y + 45, 16, t.muted, Align::Left, false, about.w - 48);
        app.gfx.text("Logiciel libre sous licence GPLv3. Projet non officiel, sans lien avec Nintendo, Chess.com ou Lichess.",
                     about.x + 24, about.y + 69, 16, t.muted, Align::Left, false, about.w - 48);
        footer(app, {{Action::Confirm, "Modifier"}, {Action::L, "Général"}, {Action::R, "Apparence"}, {Action::Back, "Retour"}});
    }

private:
    void row(App& app, int line, int id, const std::string& label, const std::string& value, const std::string& detail) {
        const Theme& t = app.theme();
        const SDL_Rect rect{40, 104 + line * 73, 1200, 66};
        static const char* icons[6] = {"reglages/langue", "reglages/sons", "reglages/notation", "reglages/coordonnees", "entrainement/coups", "reglages/maj"};
        card(app, rect, focus_.id == id, 18);
        app.gfx.image(icons[line], {rect.x + 16, rect.y + 10, 46, 46});
        app.gfx.text(label, rect.x + 82, rect.y + 8, 22, t.text, Align::Left, true, 600);
        app.gfx.text(detail, rect.x + 82, rect.y + 37, 17, t.muted, Align::Left, false, 600);
        app.gfx.text(value, rect.x + rect.w - 28, rect.y + 19, 22, t.accent, Align::Right, true, 520);
        app.zone(rect, id);
    }

    Focus focus_{5};
};

}  // namespace

std::unique_ptr<Screen> makeHomeScreen() { return std::make_unique<HomeScreen>(); }
std::unique_ptr<Screen> makeBotsScreen() { return std::make_unique<BotsScreen>(); }
std::unique_ptr<Screen> makeHotseatScreen() { return std::make_unique<HotseatScreen>(); }
std::unique_ptr<Screen> makeAppearanceScreen() { return std::make_unique<AppearanceScreen>(); }
std::unique_ptr<Screen> makeSettingsScreen() { return std::make_unique<SettingsScreen>(); }
