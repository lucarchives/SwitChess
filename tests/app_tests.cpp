// Pilote la vraie application sans écran : manette, tactile, dialogues, captures.
// usage: app_tests dossier_captures themes|jeu|entrainement|bots|bilan|etude|lecons|progres|divers [pseudo_chesscom]
// Le pseudo, avec « divers », active les tests réseau.
#include "app.hpp"
#include "bots.hpp"
#include "courses.hpp"
#include "famous_games.hpp"
#include "game_record.hpp"
#include "lang.hpp"
#include "live_review.hpp"
#include "openings.hpp"
#include "practice.hpp"
#include "review.hpp"
#include "screens.hpp"

#include <SDL.h>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <tuple>

namespace {

App* app = nullptr;
std::string captures;

void require(bool condition, const std::string& message) {
    if (!condition) throw std::runtime_error(message);
}

void wait(int milliseconds) {
    const Uint32 end = SDL_GetTicks() + milliseconds;
    // Sur une machine chargée, une seule image peut durer plus que l'attente demandée.
    int frames = 0;
    do {
        app->frame({});
        SDL_Delay(5);
    } while (++frames < 4 || static_cast<Sint32>(end - SDL_GetTicks()) > 0);
}

bool press(Action action) {
    Input input;
    input.action = action;
    const bool running = app->frame(input);
    if (running) app->frame({});
    return running;
}

void touch(int x, int y) {
    Input input;
    input.x = x;
    input.y = y;
    input.pressed = input.held = true;
    app->frame(input);
    input.pressed = input.held = false;
    input.released = input.tapped = true;
    app->frame(input);
    app->frame({});
}

void drag(int x, int y, int toX, int toY) {
    Input input;
    input.x = x;
    input.y = y;
    input.pressed = input.held = true;
    app->frame(input);
    input.pressed = false;
    input.x = toX;
    input.y = toY;
    app->frame(input);
    input.held = false;
    input.released = true;
    app->frame(input);
}

int squareX(const std::string& square) { return 32 + (square[0] - 'a') * 82 + 41; }
int squareY(const std::string& square) { return 32 + ('8' - square[1]) * 82 + 41; }
void tapMove(const std::string& uci) {
    touch(squareX(uci.substr(0, 2)), squareY(uci.substr(0, 2)));
    touch(squareX(uci.substr(2)), squareY(uci.substr(2)));
    wait(220);
}

void dragMove(const std::string& uci) {
    drag(squareX(uci.substr(0, 2)), squareY(uci.substr(0, 2)), squareX(uci.substr(2)), squareY(uci.substr(2)));
}

// Relève les textes coupés, sortis de leur carte ou de l'écran, ou superposés.
std::vector<std::string> flaws;
void inspect(const std::string& name) {
    std::vector<Gfx::Drawn> drawn;
    app->gfx.audit = &drawn;
    app->frame({});
    app->gfx.audit = nullptr;
    const auto report = [&](const std::string& what) {
        const std::string line = language().code + std::string(" ") + name + " : " + what;
        if (std::find(flaws.begin(), flaws.end(), line) == flaws.end()) flaws.push_back(line);
    };
    for (std::size_t i = 0; i < drawn.size(); ++i) {
        const SDL_Rect& at = drawn[i].rect;
        const std::string& text = drawn[i].text;
        if (text.empty()) continue;
        if (at.x < 0 || at.y < 0 || at.x + at.w > 1280 || at.y + at.h > 726) report("hors écran « " + text + " »");
        if (drawn[i].cut) report("coupé « " + text + " »");
        // La dernière carte dessinée sous le début du texte.
        const SDL_Point start{at.x + 1, at.y + at.h / 2};
        const SDL_Rect* card = nullptr;
        for (std::size_t k = 0; k < i; ++k) {
            const SDL_Rect& other = drawn[k].rect;
            if (drawn[k].text.empty() && other.w > 60 && other.h > 20 && SDL_PointInRect(&start, &other)) card = &other;
        }
        if (card != nullptr && (at.x + at.w > card->x + card->w + 1 || at.y + at.h > card->y + card->h + 8)) report("déborde « " + text + " »");
        for (std::size_t k = 0; k < i; ++k) {
            const SDL_Rect& other = drawn[k].rect;
            SDL_Rect common;
            if (drawn[k].text.empty() || drawn[k].text == text || SDL_IntersectRect(&at, &other, &common) != SDL_TRUE ||
                common.w <= 4 || common.h <= std::min(at.h, other.h) * 2 / 5) continue;
            // Une fenêtre ouverte par-dessus cache le texte du dessous.
            const SDL_Point middle{common.x + common.w / 2, common.y + common.h / 2};
            const bool hidden = std::any_of(drawn.begin() + k, drawn.begin() + i, [&](const Gfx::Drawn& cover) {
                return cover.text.empty() && cover.rect.w > 60 && cover.rect.h > 20 && SDL_PointInRect(&middle, &cover.rect) == SDL_TRUE;
            });
            if (!hidden) report("superposés « " + drawn[k].text + " » / « " + text + " »");
        }
    }
}

void shot(const std::string& name) {
    wait(230);
    wait(230);  // une première image lente ne doit pas figer le fondu
    inspect(name);
    require(app->gfx.screenshot(captures + "/" + name + ".png"), "capture " + name);
}

Screen* screen() { return app->top(); }

// Le bouton « Revoir les coups » n'existe qu'une fois l'analyse terminée.
void waitReview() {
    for (int i = 0; i < 900 && app->hit(1040, 600) != 1; ++i) wait(100);
    require(app->hit(1040, 600) == 1, "le bilan doit se terminer");
}

// Les tuiles proposeraient sinon la partie laissée par le test précédent.
void forgetGames() {
    for (const auto slot : {SavedGames::Bot, SavedGames::Hotseat, SavedGames::Training}) app->saved.forget(slot);
}

void testHotseat() {
    Screen* const home = screen();
    touch(870, 223);  // tuile « À deux »
    Screen* const setup = screen();
    require(setup != home, "la tuile doit ouvrir la préparation");
    touch(346, 433);
    require(app->settings.hotseatSide == 2, "à deux, couleur au hasard");
    touch(98, 433);
    shot("02-preparation-deux");
    press(Action::Plus);
    Screen* const game = screen();
    tapMove("e2e4");
    drag(squareX("e7"), squareY("e7"), squareX("e5"), squareY("e5"));
    wait(50);
    for (const char* move : {"g1f3", "b8c6", "f1b5", "a7a6", "b5c6", "d7c6"}) tapMove(move);
    press(Action::X);
    require(game->record()->size() == 7, "à deux, X annule un seul coup");
    tapMove("d7c6");
    require(game->record()->size() == 8, "le coup se rejoue après annulation");
    touch(800, 623);  // rappel « Annuler le coup »
    require(game->record()->size() == 7, "le rappel touché annule le coup");
    tapMove("d7c6");
    touch(squareX("f3"), squareY("f3"));
    shot("03-partie-a-deux");
    press(Action::Back);  // désélectionne seulement
    require(screen() == game, "B doit d'abord annuler la sélection");
    press(Action::Back);
    shot("04-confirmation");
    press(Action::Confirm);  // « Continuer à jouer » par défaut
    require(screen() == game, "la réponse par défaut doit garder la partie");
    press(Action::Back);
    press(Action::Right);
    press(Action::Confirm);
    require(screen() == home, "la confirmation doit ramener à l'accueil");
}

// Une manette par joueur : chacun ne joue qu'à son tour, le tactile reste ouvert à tous.
void testTwoPads() {
    forgetGames();
    Screen* const home = screen();
    touch(870, 223);
    touch(676, 433);
    require(app->settings.twoPads, "choix des deux Joy-Con");
    shot("02-preparation-joycons");
    press(Action::Plus);
    require(app->padsReady() && screen()->twoPads(), "manettes attribuées");
    const auto pad = [](int player, std::initializer_list<Action> actions) {
        for (const Action action : actions) {
            Input input;
            input.player = player;
            input.action = action;
            app->frame(input);
        }
        wait(220);
    };
    const GameRecord& record = *screen()->record();
    pad(2, {Action::Confirm, Action::Up, Action::Up, Action::Confirm});
    require(record.size() == 0, "le joueur 2 ne joue pas les Blancs");
    pad(1, {Action::Confirm, Action::Up, Action::Up, Action::Confirm});  // e2-e4
    require(record.size() == 1 && record.sans()[0] == "e4", "le joueur 1 ouvre");
    pad(1, {Action::Up, Action::Up, Action::Up, Action::Confirm, Action::Down, Action::Down, Action::Confirm});
    require(record.size() == 1, "le joueur 1 attend son tour");
    pad(2, {Action::Up, Action::Up, Action::Up, Action::Confirm, Action::Down, Action::Down, Action::Confirm});  // e7-e5
    require(record.size() == 2 && record.sans()[1] == "e5", "le joueur 2 répond");
    shot("03-deux-joycons");
    tapMove("g1f3");
    require(record.size() == 3, "le tactile reste actif");
    pad(1, {Action::X});
    require(record.size() == 2, "annulation à la manette");
    pad(2, {Action::Back});
    require(app->dialogOpen(), "chacun peut demander à quitter");
    pad(2, {Action::Right, Action::Confirm});
    require(screen() == home && !app->padsReady(), "les Joy-Con sont rendus à la sortie");
    app->settings.twoPads = false;
}

// Choix du mode et du temps, puis pendule, Chess960 et défaite au temps.
void testPaces() {
    forgetGames();
    Screen* const home = screen();
    touch(870, 223);
    Screen* const setup = screen();
    touch(1010, 433);
    require(screen() != setup, "le type de partie s'ouvre");
    shot("08-type-classique");
    press(Action::Down);
    for (int i = 0; i < 3; ++i) press(Action::Right);
    press(Action::Confirm);
    require(app->settings.hotseatPace.clock == 3, "10 minutes, à la manette");
    touch(640, 250);
    touch(400, 467);
    require(app->settings.hotseatPace.mode == Pace::Blitz && app->settings.hotseatPace.blitz == 1, "blitz, 3 minutes et 2 secondes");
    shot("08-type-blitz");
    touch(1030, 566);
    require(screen() == setup, "Valider revient à la préparation");
    shot("08-preparation-blitz");
    press(Action::Plus);
    for (const char* move : {"e2e4", "e7e5"}) tapMove(move);
    wait(1200);
    shot("08-partie-blitz");
    press(Action::Back);
    press(Action::Right);
    press(Action::Confirm);
    require(screen() == home, "retour à l'accueil");

    forgetGames();
    app->settings.hotseatPace = {Pace::Chess960, 0, 0};
    touch(870, 223);
    press(Action::X);
    shot("08-type-960");
    press(Action::Back);
    press(Action::Plus);
    require(screen()->record()->keyAt(0) != chess::positionKey(chess::initialPosition()), "position de départ mélangée");
    shot("08-partie-960");
    press(Action::Plus);
    require(screen() == home, "partie sans coup : pas de confirmation");
    app->settings.hotseatPace = {};

    // Roque en touchant la tour, même voisine du roi, puis en visant la case d'arrivée.
    GameSetup castling;
    castling.bot = false;
    castling.chess960 = true;
    castling.start = chess::positionFromFen("1rk4r/pppppppp/8/8/8/8/PPPPPPPP/1RK4R w HBhb - 0 1");
    app->push(makeGameScreen(castling));
    wait(250);
    tapMove("c1b1");
    require(screen()->record()->size() == 1 && screen()->record()->sans()[0] == "O-O-O", "grand roque sur la tour voisine");
    drag(squareX("c8"), squareY("c8"), squareX("g8"), squareY("g8"));
    wait(250);
    require(screen()->record()->size() == 2 && screen()->record()->sans()[1] == "O-O", "petit roque par la case d'arrivée");
    shot("08-roques-960");
    app->push(makeReviewScreen({*screen()->record(), {"Blancs", "", ""}, {"Noirs", "", ""}, "", false}));
    wait(100);
    waitReview();
    shot("08-bilan-960");
    press(Action::Back);
    press(Action::X);
    press(Action::X);
    require(screen()->record()->size() == 0 && screen()->record()->shown().squares[2].type == chess::PieceType::King, "roque annulé");
    app->pop();
    app->frame({});

    // Le bot tient la cadence, puis le joueur laisse filer son temps.
    GameSetup hurried;
    hurried.opponent = "caissa";
    hurried.seconds = 4;
    hurried.chess960 = true;
    hurried.startNumber = 1;
    hurried.start = chess::chess960Position(1);
    app->push(makeGameScreen(hurried));
    wait(250);
    tapMove("a2a3");
    for (int i = 0; i < 40 && screen()->record()->size() < 2; ++i) wait(50);
    require(screen()->record()->size() == 2, "le bot répond avant la fin de son temps");
    wait(1000);
    shot("08-temps-court");
    wait(3600);
    shot("08-temps-ecoule");
    Screen* const over = screen();
    press(Action::X);
    require(screen() != over, "bilan d'une partie perdue au temps");
    waitReview();
    press(Action::Back);
    tapMove("b2b3");
    require(screen()->record()->size() == 2, "plus de coup après la chute du drapeau");
    Screen* const lost = screen();
    press(Action::Confirm);
    require(screen() != lost && screen()->record()->size() <= 1, "revanche");
    require(screen()->record()->keyAt(0) != chess::positionKey(chess::chess960Position(1)), "nouveau tirage à la revanche");
    app->pop();
    app->frame({});
    require(screen() == home, "retour à l'accueil");
}

void testResign() {
    forgetGames();
    Screen* const home = screen();
    touch(870, 223);
    press(Action::Plus);
    Screen* const game = screen();
    press(Action::Minus);
    require(!app->dialogOpen(), "rien à abandonner avant le premier coup");
    tapMove("e2e4");
    press(Action::Minus);
    require(app->dialogOpen(), "l'abandon demande confirmation");
    shot("09-abandon");
    press(Action::Confirm);
    tapMove("e7e5");
    require(game->record()->size() == 2, "la réponse par défaut continue la partie");
    press(Action::Minus);
    press(Action::Right);
    press(Action::Confirm);
    shot("09-abandonnee");
    tapMove("g1f3");
    require(game->record()->size() == 2, "plus de coup après l'abandon");
    press(Action::Back);
    require(screen() == home, "partie finie : pas de confirmation");

    // Contre un bot, depuis la question de sortie.
    GameSetup setup;
    setup.opponent = "nora";
    app->push(makeGameScreen(setup));
    wait(250);
    tapMove("e2e4");
    press(Action::Plus);
    shot("09-quitter");
    press(Action::Left);
    press(Action::Confirm);
    require(app->dialogOpen(), "l'abandon se confirme aussi ici");
    shot("09-abandon-bot");
    press(Action::Right);
    press(Action::Confirm);
    shot("09-abandon-bot-fini");
    Screen* const over = screen();
    press(Action::X);
    require(screen() != over, "bilan après un abandon");
    waitReview();
    press(Action::Back);
    press(Action::Back);
    require(screen() == home, "retour à l'accueil");
}

void testResume() {
    forgetGames();
    Screen* const home = screen();
    // À deux, avec pendule : quitter garde la partie, la tuile la rend.
    GameSetup two;
    two.bot = false;
    two.seconds = 300;
    app->push(makeGameScreen(two));
    wait(250);
    for (const char* move : {"e2e4", "e7e5", "g1f3"}) tapMove(move);
    press(Action::Back);
    press(Action::Down);
    press(Action::Confirm);
    require(screen() == home, "quitter ramène à l'accueil");
    shot("10-accueil-reprise");
    touch(870, 223);
    require(app->dialogOpen(), "la partie en attente est proposée");
    shot("10-reprendre");
    press(Action::Confirm);
    wait(100);
    require(screen()->record() != nullptr && screen()->record()->size() == 3, "la partie reprend au même coup");
    shot("10-reprise");
    tapMove("b8c6");
    require(screen()->record()->size() == 4, "la partie reprise se joue");
    press(Action::X);
    press(Action::X);
    require(screen()->record()->size() == 2, "et s'annule");
    // Fermeture brutale : le fichier suffit.
    SavedGames reread;
    reread.load((std::filesystem::temp_directory_path() / "switchess-tests-jeu").string());
    require(reread.at(SavedGames::Hotseat) && reread.at(SavedGames::Hotseat)->record.size() == 2, "partie gardée sur la carte à chaque coup");
    press(Action::Minus);
    press(Action::Right);
    press(Action::Confirm);
    require(!app->saved.at(SavedGames::Hotseat), "une partie abandonnée ne se reprend pas");
    press(Action::Back);
    require(screen() == home, "retour à l'accueil");

    // Contre un bot : le bouton de l'accueil change, et une nouvelle partie remplace l'ancienne.
    GameSetup setup;
    setup.opponent = "nora";
    app->push(makeGameScreen(setup));
    wait(250);
    tapMove("e2e4");
    press(Action::Plus);
    press(Action::Down);
    press(Action::Confirm);
    require(app->saved.at(SavedGames::Bot).has_value(), "partie contre un bot gardée");
    shot("10-accueil-bot");
    touch(268, 503);
    wait(100);
    require(screen()->record() != nullptr && screen()->record()->size() >= 1, "le bouton de l'accueil reprend aussitôt");
    press(Action::Plus);
    press(Action::Down);
    press(Action::Confirm);
    touch(268, 568);
    press(Action::Plus);
    require(app->dialogOpen(), "nouvelle partie : le choix est proposé");
    press(Action::Right);
    press(Action::Confirm);
    wait(100);
    require(screen()->record() != nullptr && screen()->record()->size() == 0, "nouvelle partie");
    require(!app->saved.at(SavedGames::Bot), "l'ancienne est remplacée");
    press(Action::Back);
    require(!app->dialogOpen(), "rien de joué : on sort sans question");
    press(Action::Back);
    require(screen() == home, "retour à l'accueil");
}

void testFoolsMate() {
    forgetGames();
    touch(870, 223);
    press(Action::Plus);
    for (const char* move : {"f2f3", "e7e5", "g2g4", "d8h4"}) tapMove(move);
    shot("05-mat");
    Screen* const game = screen();
    press(Action::X);
    require(screen() != game, "X ouvre le bilan d'une partie finie");
    waitReview();
    shot("27-bilan-court");
    press(Action::Back);
    press(Action::Back);  // partie finie : pas de confirmation
    require(screen() != game, "retour à l'accueil");
}

void testBotGame() {
    forgetGames();
    Screen* const home = screen();
    app->settings.botColor = 0;
    press(Action::X);
    require(screen() != home, "X ouvre le choix du bot");
    shot("06-bots");
    touch(40 + 5 * 134 + 60, 132 + 2 * 176 + 60);  // Caïssa
    require(app->settings.bot == "caissa", "toucher un portrait le sélectionne");
    shot("06-bots-maitre");
    for (const auto& [key, tier, row] : {std::tuple{"ines", 2, 1}, std::tuple{"caissa", 5, 2}}) {
        touch(40 + tier * 134 + 60, 132 + row * 176 + 60);
        require(app->settings.bot == key, "sélection du bot");
        press(Action::Plus);
        tapMove("d2d4");
        wait(3500);
        tapMove("c2c4");
        wait(3500);
        shot(std::string("07-contre-") + key);
        const std::size_t before = screen()->record()->size();
        press(Action::X);
        require(before % 2 == 1 || screen()->record()->size() == before - 2, "contre un bot, X annule le coup et la réponse");
        press(Action::L);
        press(Action::Plus);
        press(Action::Right);
        press(Action::Confirm);
        forgetGames();
    }
    press(Action::R);
    require(app->settings.bot == "morphy@1600", "R ouvre les grands joueurs");
    shot("06-bots-joueurs");
    touch(40 + 60, 168 + 2 * 164 + 60);  // Tal
    require(app->settings.bot == "tal@1600", "toucher un grand joueur le sélectionne");
    touch(773, 368 + 72 * 3 + 30);
    require(app->settings.bot == "tal@2600", "choix de la force");
    shot("06-bots-tal");
    app->settings.botColor = 0;
    press(Action::Plus);
    tapMove("d2d4");
    wait(1500);
    require(screen()->record()->size() == 2 && screen()->record()->moves()[1].to == 45, "Tal répond 1...Cf6");
    tapMove("b1c3");  // hors répertoire : Stockfish, départagé par le style
    wait(6000);
    require(screen()->record()->size() == 4, "le grand joueur répond hors de son répertoire");
    shot("07-contre-tal");
    press(Action::Plus);
    press(Action::Right);
    press(Action::Confirm);
    forgetGames();
    press(Action::Back);
    require(screen() == home, "retour à l'accueil après un grand joueur");
    shot("01-accueil-tal");
    press(Action::X);
    press(Action::L);
    require(app->settings.bot == "leo", "retour aux bots");
    press(Action::Back);
    require(screen() == home, "retour à l'accueil après les bots");
}

// Partie de l'Opéra, Morphy 1858 : contient des brillants connus et des erreurs.
void testReview() {
    Screen* const home = screen();
    ReviewSetup setup;
    for (const chess::Move& move : chess::parsePgn("1. e4 e5 2. Nf3 d6 3. d4 Bg4 4. dxe5 Bxf3 5. Qxf3 dxe5 6. Bc4 Nf6 7. Qb3 Qe7 8. Nc3 c6 "
             "9. Bg5 b5 10. Nxb5 cxb5 11. Bxb5+ Nbd7 12. O-O-O Rd8 13. Rxd7 Rxd7 14. Rd1 Qe6 15. Bxd7+ Nxd7 16. Qb8+ Nxb8 17. Rd8#").moves) {
        setup.record.play(move);
    }
    setup.white = {"Morphy", "", ""};
    setup.black = {"Duc et comte", "", ""};
    setup.outcome = "Échec et mat, les Blancs gagnent";
    app->push(makeReviewScreen(setup));
    wait(600);
    shot("28-bilan-analyse");
    waitReview();
    shot("29-bilan");
    press(Action::Confirm);
    for (int i = 0; i < 25; ++i) press(Action::R);
    wait(500);
    shot("30-bilan-brillant");
    press(Action::ZL);
    // Première faute signalée : selon l'analyse, 9...b5 ou 10...cxb5. Le bouton « Réessayer » l'indique.
    for (int i = 0; i < 33 && app->hit(1144, 179) != 2; ++i) press(Action::R);
    require(app->hit(1144, 179) == 2, "une faute doit proposer de réessayer");
    wait(500);
    shot("31-bilan-erreur");
    press(Action::Minus);
    press(Action::X);
    shot("32-bilan-reessayer");
    press(Action::Back);
    press(Action::Down);
    press(Action::Back);
    press(Action::Back);
    require(screen() == home && !app->dialogOpen(), "sortie du bilan");
    // Quitter pendant l'analyse ne doit ni bloquer ni planter.
    app->push(makeReviewScreen(setup));
    wait(200);
    press(Action::Back);
    require(screen() == home, "annulation de l'analyse");
}

void testPuzzles() {
    touch(625, 539);
    shot("08-problemes");
    Screen* const menu = screen();
    press(Action::Confirm);
    require(screen() != menu, "le parcours s'ouvre");
    app->settings.pathStars = "3323231";
    press(Action::R);
    press(Action::L);
    shot("08-parcours");
    app->settings.pathStars.clear();
    Screen* const path = screen();
    press(Action::Left);
    touch(118, 408);  // niveau 1
    press(Action::Plus);
    require(screen() != path, "un niveau se lance");
    wait(1300);
    shot("08-parcours-probleme");
    for (int i = 0; i < 5; ++i) {  // solutions demandées : aucun réussi du premier coup
        wait(1200);
        press(Action::Y);
        if (i == 4) shot("08-parcours-fin");
        press(Action::Confirm);
    }
    shot("08-parcours-resultat");
    require(app->settings.levelStars(0) == 0, "niveau raté");
    press(Action::Right);
    press(Action::Confirm);
    require(screen() == path, "retour au parcours");
    press(Action::Back);
    const int failed = app->settings.puzzlesFailed;
    const int solved = app->settings.puzzlesSolved;
    touch(1000, 130);  // « Mat en 1 »
    wait(1300);
    shot("09-probleme");
    press(Action::X);
    shot("10-indice");
    require(app->settings.puzzlesFailed == failed + 1, "un indice compte comme un échec");
    press(Action::X);
    wait(300);
    shot("11-resolu");
    require(app->settings.puzzlesSolved == solved, "un problème aidé n'est pas compté réussi");
    press(Action::Confirm);
    wait(1200);
    press(Action::Y);
    press(Action::Back);
    press(Action::Back);
}

void testOpenings() {
    touch(1115, 381);
    shot("12-ouvertures");
    press(Action::Confirm);
    shot("13-lecon-choix");
    press(Action::Confirm);
    Screen* const guide = screen();
    shot("14-lecon-intro");
    for (int i = 0; i < 5; ++i) press(Action::Confirm);
    shot("14-lecon-coup");
    press(Action::X);
    require(screen() != guide, "X explore depuis la leçon");
    shot("14-lecon-exploration");
    press(Action::Back);
    require(screen() == guide, "retour à la leçon");
    press(Action::R);
    shot("14-lecon-reponses");
    touch(980, 457);  // première autre réponse de l'adversaire
    require(screen() != guide, "une autre réponse ouvre sa variante");
    shot("14-lecon-variante");
    press(Action::Back);
    for (int i = 0; i < 6; ++i) press(Action::R);
    shot("14-lecon-fin");
    press(Action::Confirm);
    require(screen() != guide, "la fin de la leçon mène à l'entraînement");
    press(Action::Back);
    press(Action::Confirm);
    press(Action::Right);
    press(Action::Confirm);
    wait(800);
    tapMove("d2d4");  // mauvais coup volontaire : la leçon commence par e4
    shot("15-lecon-erreur");
    tapMove("e2e4");
    wait(700);
    tapMove("g1f3");
    wait(700);
    shot("16-lecon-entrainement");
    press(Action::Back);
    touch(640, 120);
    shot("12-ouvertures-noirs");
    press(Action::R);
    shot("12-ouvertures-joueurs");
    press(Action::Right);
    press(Action::Confirm);
    shot("13-joueur");
    Screen* const list = screen();
    press(Action::Confirm);
    require(screen() != list, "un grand joueur ouvre sa leçon");
    press(Action::Back);
    press(Action::Confirm);
    press(Action::Down);
    press(Action::Down);
    press(Action::Confirm);
    require(app->settings.bot == "alekhine@1600" && screen() != list, "jouer contre son style mène au choix de l'adversaire");
    press(Action::Back);
    require(screen() == list, "retour à la liste des joueurs");
    app->settings.bot = "leo";
    press(Action::X);
    shot("17-explorateur");
    press(Action::Back);
    press(Action::Back);
}

// Tous les états de la mise à jour, avec des réponses simulées.
void updateStates(const std::string& prefix) {
    Updater& updater = app->updater;
    for (int i = 0; i < 200 && updater.busy(); ++i) wait(20);
    shot(prefix + "echec");  // les tests tournent sans réseau
    require(updater.state() == Updater::State::Failed, "sans réseau, la mise à jour le dit");
    const auto answer = [](const char* version) {
        return HttpResponse{200, std::string(R"({"tag_name":"V)") + version + R"(","assets":[{"name":"SwitChess-99.0.0.zip","size":9355304,"browser_download_url":"https://github.com/lucarchives/SwitChess/releases/download/V99.0.0/SwitChess-99.0.0.zip"}]})", ""};
    };
    updater.checked(answer("1.0.0"));
    shot(prefix + "a-jour");
    updater.checked(answer("99.0.0"));
    shot(prefix + "disponible");
    press(Action::Confirm);
    require(updater.state() == Updater::State::Available, "un ordinateur ne se remplace pas tout seul");
    for (const char* error : {"Trop de demandes, réessayez dans une heure", "Réponse de GitHub illisible", "Téléchargement incomplet", "Le fichier de mise à jour est abîmé",
                              "Cette version n'a pas encore son fichier. Réessayez plus tard.", "Écriture impossible : vérifiez la place libre sur la carte SD"}) {
        updater.checked({0, "", error});
        inspect(error);
    }
}

void testSettings() {
    press(Action::Y);
    Screen* const settings = screen();
    shot("18-reglages");
    press(Action::Confirm);  // la langue vient en premier
    shot("18-langues");
    press(Action::Down);
    press(Action::Confirm);
    require(!app->settings.language.empty() && app->settings.language != "fr", "choix d'une autre langue");
    app->settings.language = "fr";
    app->applyLanguage();
    if (screen() != settings) press(Action::Back);
    app->push(makeUpdateScreen());
    app->frame({});
    updateStates("18-maj-");
    press(Action::Back);
    require(screen() == settings, "retour aux réglages");
    press(Action::R);
    require(screen() != settings, "R passe à l'onglet Apparence");
    touch(970, 56);
    shot("18-reglages-general");
    touch(1150, 56);
    shot("19-apparence");
    static const char* looks[][3] = {{"noyer", "bois", "bois"}, {"minuit", "nuit", "neon"}, {"ocean", "marbre", "metal"},
                                     {"clair", "glacier", "verre"}, {"graphite", "acier", "minimal"}, {"braise", "corail", "encre"},
                                     {"amethyste", "lavande", "bonbon"}, {"emeraude", "feutre", "jetons"}, {"noyer", "sable", "pixel"}};
    for (const auto& look : looks) {
        app->settings.theme = look[0];
        app->settings.board = look[1];
        app->settings.pieces = look[2];
        app->applyTheme();
        app->applySkin();
        shot(std::string("19-apparence-") + look[2]);
    }
    touch(552, 160);   // premier thème
    touch(560, 290);   // plateau du thème
    touch(570, 510);   // pièces classiques
    require(app->settings.theme == "emeraude" && app->settings.board == "theme" && app->settings.pieces == "classique", "choix au doigt");
    press(Action::Back);
}

void testOnlineScreens(const std::string& user) {
    touch(1115, 223);
    shot("20-lichess");
    press(Action::Back);
    touch(870, 539);
    shot("21-chesscom-accueil");
    press(Action::Back);
    if (user.empty()) return;
    app->settings.chesscomUser = user;
    touch(870, 539);
    for (int i = 0; i < 100 && app->chesscom.games().empty(); ++i) wait(200);
    require(!app->chesscom.games().empty(), "parties chess.com absentes : " + app->chesscom.error());
    shot("22-chesscom-profil");
    press(Action::Confirm);
    for (int i = 0; i < 15; ++i) press(Action::R);
    shot("23-chesscom-partie");
    press(Action::Plus);
    waitReview();
    shot("33-chesscom-bilan");
    press(Action::Confirm);
    press(Action::Down);
    wait(500);
    shot("34-chesscom-coup");
    press(Action::Back);
    press(Action::Back);
    press(Action::Back);
    press(Action::Back);
    touch(625, 539);
    Screen* const puzzles = screen();
    touch(118, 512);  // problème du jour
    require(screen() != puzzles, "le problème du jour s'ouvre");
    for (int i = 0; i < 100 && app->chesscom.loading(); ++i) wait(100);
    wait(500);
    require(app->chesscom.error().empty(), "problème du jour : " + app->chesscom.error());
    shot("24-chesscom-probleme");
    press(Action::Back);
    press(Action::Back);
}

// Vrais problèmes et exercices de Lichess, sans compte.
void testLichessLibrary() {
    Screen* const home = screen();
    const auto loaded = [&] {
        const std::string empty = chess::positionKey(chess::initialPosition());
        for (int i = 0; i < 200 && app->library.error().empty(); ++i) {
            wait(100);
            const GameRecord* record = screen()->record();
            if (record != nullptr ? record->keyAt(0) != empty : !app->library.loading() && i > 3) break;
        }
        wait(100);
        require(app->library.error().empty(), "Lichess : " + app->library.error());
    };
    app->push(makePuzzleScreen(PuzzleSource::LichessDaily, {}));
    wait(100);
    loaded();
    shot("60-lichess-du-jour");
    press(Action::Back);
    app->push(makePuzzleScreen(PuzzleSource::Lichess, "fork"));
    wait(100);
    loaded();
    shot("61-lichess-fourchette");
    press(Action::Back);
    app->push(makeStudiesScreen());
    app->frame({});
    shot("62-lichess-series");
    // Un exercice joué jusqu'au bout avec l'aide.
    app->push(makePracticeScreen(practiceStudies()[1]));
    wait(100);
    loaded();
    shot("63-lichess-exercice");
    LiveReview guide;
    const GameRecord& record = *screen()->record();
    const std::string start = record.keyAt(0);
    for (int i = 0; i < 400 && app->settings.coursesDone.empty(); ++i) {
        guide.update(record, app->openings, false);
        const Evaluation* now = guide.position(record.size());
        if (record.size() % 2 == 0 && now != nullptr && now->best && record.keyAt(0) == start) {
            const bool flipped = record.at(0).sideToMove == chess::Color::Black;
            for (const int square : {now->best->from, now->best->to}) {
                const int file = flipped ? 7 - square % 8 : square % 8, rank = flipped ? square / 8 : 7 - square / 8;
                touch(32 + file * 82 + 41, 32 + rank * 82 + 41);
            }
        }
        wait(100);
    }
    require(!app->settings.coursesDone.empty(), "exercice Lichess réussi");
    shot("64-lichess-reussi");
    press(Action::Back);
    press(Action::Back);
    require(screen() == home, "retour à l'accueil");
}

void testOnlineGame() {
    Screen* const home = screen();
    lichess::JsonValue event;
    std::string error;
    require(lichess::parseJson(R"({"white":{"name":"Alice","rating":1510},"black":{"name":"Bruno","rating":1495},
        "state":{"moves":"e2e4 e7e5 g1f3 b8c6 f1b5 a7a6 b5c6 d7c6","wtime":512000,"btime":498000,"status":"started","bdraw":true}})", event, error), error);
    app->online.game.id = "essai";
    require(app->online.game.sync(event, true, SDL_GetTicks(), error), error);
    require(!app->dialogOpen(), "aucune fenêtre ne doit traîner");
    app->push(makeOnlineGameScreen());
    wait(50);
    shot("25-partie-en-ligne");
    press(Action::Minus);
    shot("26-abandon");
    press(Action::Back);
    press(Action::Back);
    press(Action::Right);
    press(Action::Confirm);
    require(screen() == home && app->online.game.id.empty(), "quitter la partie en ligne");
}

void testCourses() {
    Screen* const home = screen();
    touch(870, 381);
    Screen* const menu = screen();
    require(menu != home, "la tuile ouvre les leçons");
    shot("50-lecons");
    int index = 0;
    for (const CourseGroup& group : courseGroups()) {
        for (const Course& course : group.courses) {
            app->push(makeCourseScreen(course));
            app->frame({});
            Screen* const lesson = screen();
            for (std::size_t i = 0; i < course.steps.size(); ++i) {
                const CourseStep& step = course.steps[i];
                wait(20);
                inspect(std::string(course.key) + "-" + std::to_string(i + 1));
                if (index % 5 == 1 || step.arrows[0] != 0) shot("51-lecon-" + std::string(course.key) + "-" + std::to_string(i + 1));
                std::istringstream line(step.solution == nullptr ? "" : step.solution);
                std::size_t played = 0;
                for (std::string token; line >> token; ++played) {
                    const GameRecord& record = *lesson->record();
                    if (played % 2 == 1) {
                        for (int k = 0; k < 60 && record.size() == played; ++k) wait(50);
                        require(record.size() == played + 1, "la réponse est jouée");
                        continue;
                    }
                    const chess::Move move = *chess::parseSan(record.last(), token.substr(0, token.find('|')));
                    // Jouer au doigt, plateau retourné ou non.
                    const bool flipped = record.at(0).sideToMove == chess::Color::Black;
                    const auto tap = [&](int square) {
                        const int file = flipped ? 7 - square % 8 : square % 8, rank = flipped ? square / 8 : 7 - square / 8;
                        touch(32 + file * 82 + 41, 32 + rank * 82 + 41);
                    };
                    for (int k = 0; k < 40 && record.size() == played; ++k) {
                        wait(60);
                        tap(move.from);
                        tap(move.to);
                        if (move.promotion != chess::PieceType::Empty) {
                            const int choice = move.promotion == chess::PieceType::Queen ? 0 : 3;
                            touch(32 + 328 - 230 + choice * 116 + 50, 32 + 328 + 10);
                        }
                    }
                    require(record.size() == played + 1, std::string("exercice ") + course.key + " " + std::to_string(i + 1));
                }
                inspect(std::string(course.key) + "-" + std::to_string(i + 1) + "-fin");
                if (index % 5 == 1 && played > 0) shot("52-reussi-" + std::string(course.key) + "-" + std::to_string(i + 1));
                press(Action::Confirm);
            }
            require(app->settings.coursesDone.count(course.key) == 1, std::string("leçon terminée : ") + course.key);
            if (app->dialogOpen()) {
                press(Action::Right);
                press(Action::Confirm);
            }
            require(screen() == menu, "retour au sommaire");
            ++index;
        }
    }
    shot("53-lecons-faites");
    // Mauvais coup, puis indice.
    app->push(makeCourseScreen(courseGroups()[1].courses[0]));
    app->frame({});
    tapMove("d5b4");
    require(screen()->record()->size() == 0, "un mauvais coup est refusé");
    press(Action::X);
    press(Action::X);
    shot("54-lecon-indice");
    press(Action::Back);
    press(Action::Back);
    require(screen() == home, "retour à l'accueil");
}

void testTraining() {
    forgetGames();
    Screen* const home = screen();
    app->settings.bot = "leo";
    touch(625, 381);
    Screen* const setup = screen();
    require(setup != home, "la tuile ouvre l'entraînement");
    shot("41-entrainement");
    const std::string drawn = app->settings.bot;
    press(Action::Y);
    require(app->settings.bot != drawn, "bot au hasard");
    app->settings.bot = "leo";
    // Couleur au hasard : les deux doivent sortir.
    touch(340, 200);
    require(app->settings.trainSide == 3, "couleur au hasard");
    bool seen[2] = {false, false};
    for (int i = 0; i < 40; ++i) {
        GameSetup draw;
        chooseSide(*app, draw, 3);
        seen[static_cast<int>(draw.human)] = draw.randomSide;
    }
    require(seen[0] && seen[1], "les deux couleurs sortent");
    touch(97, 200);
    touch(900, 132 + 3 * 99 + 40);
    require(app->settings.trainAids[AidBest], "activer les meilleurs coups");
    press(Action::R);
    require(app->settings.bot == "mina", "bot suivant");
    press(Action::L);
    press(Action::Plus);
    const GameRecord* game = screen()->record();
    require(game != nullptr, "la partie commence");
    wait(4000);
    shot("42-entrainement-debut");
    dragMove("e2e4");
    require(game->size() == 1, "coup du joueur");
    // Deux pré-coups pendant que le bot réfléchit.
    dragMove("g1f3");
    dragMove("b1c3");
    require(game->size() == 1, "un pré-coup attend");
    app->gfx.screenshot(captures + "/43-pre-coups.png");
    for (int i = 0; i < 100 && game->size() < 5; ++i) wait(100);
    require(game->size() >= 5 && game->moves()[2] == chess::Move{6, 21} && game->moves()[4] == chess::Move{1, 18}, "les pré-coups sont joués dans l'ordre");
    // B annule un pré-coup sans quitter la partie.
    for (int i = 0; i < 100 && game->size() < 6; ++i) wait(100);
    Screen* const playing = screen();
    std::string line;
    for (const std::string& san : game->sans()) line += san + " ";
    dragMove("a2a3");
    const std::size_t played = game->size();
    dragMove("h2h3");
    const std::size_t then = game->size();
    press(Action::Back);
    require(screen() == playing && !app->dialogOpen(), "B annule le pré-coup, après " + line + std::to_string(played) + " " + std::to_string(then));
    for (int i = 0; i < 100 && game->size() < 8; ++i) wait(100);
    wait(300);
    require(game->size() == 8, "le pré-coup annulé n'est pas joué");
    wait(5000);
    shot("44-entrainement-bilan");
    press(Action::X);
    require(game->size() == 6, "reprendre son coup");
    // Aides à la manette : - puis A coupe le bilan en direct.
    press(Action::Minus);
    press(Action::Confirm);
    require(!app->settings.trainAids[AidReview], "couper le bilan à la manette");
    press(Action::Confirm);
    press(Action::Back);
    require(screen() == playing && !app->dialogOpen(), "B referme les aides");
    press(Action::Back);
    press(Action::Right);
    press(Action::Confirm);
    require(screen() == setup, "retour à la préparation");

    forgetGames();
    // Avec les Noirs : le bot commence.
    touch(218, 200);
    press(Action::Plus);
    game = screen()->record();
    for (int i = 0; i < 100 && game->size() < 1; ++i) wait(100);
    require(game->size() == 1, "le bot ouvre la partie");
    wait(2500);
    shot("45-entrainement-noirs");
    press(Action::Back);
    if (app->dialogOpen()) {
        press(Action::Right);
        press(Action::Confirm);
    }

    forgetGames();
    // Les deux camps : une menace de mat, la gaffe, puis la fin.
    touch(462, 200);
    shot("46-entrainement-deux");
    press(Action::Plus);
    game = screen()->record();
    for (const char* move : {"e2e4", "e7e5", "f1c4", "b8c6", "d1h5"}) tapMove(move);
    require(game->size() == 5, "les deux camps");
    press(Action::X);
    require(game->size() == 4, "les deux camps : X annule un coup");
    tapMove("d1h5");
    wait(6000);
    shot("47-menace");
    tapMove("g8f6");
    wait(6000);
    shot("48-gaffe-en-direct");
    tapMove("h5f7");
    wait(4000);
    shot("49-entrainement-fin");
    Screen* const ended = screen();
    press(Action::X);
    require(screen() != ended, "le bilan complet s'ouvre");
    waitReview();
    press(Action::Back);
    press(Action::Back);
    press(Action::Back);
    require(screen() == home, "retour à l'accueil");
}

// Les écrans principaux dans les thèmes clair et OLED.
void testThemes() {
    ReviewSetup review;
    for (const chess::Move& move : chess::parsePgn("e4 e5 Bc4 Nc6 Qh5 Nf6 Qxf7#").moves) review.record.play(move);
    review.white.name = "Alice";
    review.black.name = "Bruno";
    review.outcome = "Échec et mat, les Blancs gagnent";
    for (const char* theme : {"clair", "oled"}) {
        app->settings.theme = theme;
        app->applyTheme();
        app->applySkin();
        const std::string prefix = std::string("40-") + theme + "-";
        shot(prefix + "accueil");
        const auto page = [&](std::unique_ptr<Screen> opened, const char* name) {
            app->push(std::move(opened));
            shot(prefix + name);
            app->pop();
            app->frame({});
        };
        page(makeBotsScreen(), "bots");
        app->settings.bot = "tal@1600";
        page(makeBotsScreen(), "grands-joueurs");
        app->settings.bot = "nora";
        page(makeTrainingScreen(), "entrainement");
        app->settings.pathStars = "3321";
        page(makePathScreen(), "parcours");
        app->settings.pathStars.clear();
        page(makePuzzlesScreen(), "problemes");
        page(makeCoursesScreen(), "lecons");
        page(makeOpeningsScreen(), "ouvertures");
        page(makeAppearanceScreen(), "apparence");
        app->push(makeGuideScreen(openingLessons().front()));
        app->frame({});
        for (int i = 0; i < 12; ++i) press(Action::R);
        shot(prefix + "lecon");
        press(Action::Back);
        app->push(makeReviewScreen(review));
        wait(100);
        waitReview();
        shot(prefix + "bilan");
        press(Action::Confirm);
        for (int i = 0; i < 6; ++i) press(Action::R);
        shot(prefix + "bilan-coup");
        press(Action::Back);
        press(Action::Back);
    }
    const Theme& oled = app->theme();
    require(oled.top.r + oled.top.g + oled.top.b + oled.bottom.r + oled.bottom.g + oled.bottom.b == 0, "le fond OLED est noir");
}

// Chaque langue sur les écrans principaux : rien ne manque, rien ne déborde.
// Une langue demandée seule passe aussi par toutes les leçons et par un bilan (plus long).
// Des parties finies : la première contient de vraies fautes des Noirs.
void fillHistory() {
    const std::tuple<const char*, const char*, chess::Color, chess::Result, double> played[] = {
        {"nora", "e4 e5 Nf3 d6 d4 Bg4 dxe5 Bxf3 Qxf3 dxe5 Bc4 Nf6 Qb3 Qe7 Nc3 c6 Bg5 b5 Nxb5 cxb5 Bxb5+ Nbd7 O-O-O Rd8 Rxd7 Rxd7 Rd1 Qe6 Bxd7+ Nxd7 Qb8+ Nxb8 Rd8#", chess::Color::Black, chess::Result::WhiteWins, -1},
        {"leo", "e4 e5 Nf3 Nc6 Bc4 Bc5 c3 Nf6 d3 d6", chess::Color::White, chess::Result::WhiteWins, 61},
        {"leo", "e4 c5 Nf3 d6 d4 cxd4 Nxd4 Nf6 Nc3 a6", chess::Color::White, chess::Result::Draw, 68},
        {"nora", "d4 d5 c4 e6 Nc3 Nf6 Bg5 Be7", chess::Color::Black, chess::Result::BlackWins, 74},
        {"morphy@1600", "e4 e6 d4 d5 Nc3 Nf6 Bg5 Be7", chess::Color::White, chess::Result::BlackWins, 72},
        {"leo", "e4 e5 Nf3 Nc6 Bb5 a6 Ba4 Nf6", chess::Color::White, chess::Result::WhiteWins, 83},
    };
    int day = 1;
    for (const auto& [bot, line, human, result, accuracy] : played) {
        FinishedGame game;
        game.opponent = bot;
        game.human = human;
        game.result = result;
        game.reason = result == chess::Result::Draw ? chess::EndReason::Repetition : chess::EndReason::Resignation;
        game.date = "2026-12-0" + std::to_string(day++);
        game.seconds = day % 2 == 0 ? 300 : 0;
        game.increment = day % 4 == 0 ? 3 : 0;
        game.start = chess::toFen(chess::initialPosition());
        GameRecord record;
        const Opening* opening = nullptr;
        for (const chess::Move& move : chess::parsePgn(line).moves) {
            record.play(move);
            if (const Opening* found = app->openings.find(record.last())) opening = found;
            game.moves += (game.moves.empty() ? "" : " ") + chess::toUci(move);
        }
        if (opening != nullptr) {
            game.eco = opening->eco;
            game.opening = opening->name;
        }
        const int id = app->history.add(game);
        if (accuracy >= 0) app->history.reviewed(id, accuracy, accuracy);
    }
}

// Une gaffe connue, sans attendre l'analyse.
void addMistake() {
    const FinishedGame& game = app->history.games().front();
    const GameRecord record = recordOf(game);
    Verdict verdict;
    verdict.moves.resize(record.size());
    verdict.moves[17].quality = Quality::Blunder;  // 9... b5
    verdict.moves[17].best = chess::parseUci("e7c7");
    app->revisions.collect(record, verdict, game.human, opponentName(game), game.date);
}

// Profil, parties, erreurs, chrono et parties célèbres, dans la langue en cours.
void testProgressTexts(const std::string& prefix, bool brief) {
    // La langue précédente a déjà résolu l'erreur : elle doit être à revoir aujourd'hui.
    while (!app->revisions.mistakes().empty()) app->revisions.forget(std::string(app->revisions.mistakes().front().position));
    addMistake();
    const auto open = [&](std::unique_ptr<Screen> opened, const std::string& name) {
        app->push(std::move(opened));
        wait(30);
        shot(prefix + name);
    };
    const auto close = [&] {
        app->pop();
        app->frame({});
    };
    open(makeProfileScreen(), "profil");
    close();
    open(makeHistoryScreen(), "parties");
    press(Action::Confirm);
    inspect("actions sur une partie");
    press(Action::Up);
    press(Action::Confirm);
    inspect("supprimer une partie");
    press(Action::Back);
    close();
    open(makeMistakesScreen(), "erreurs");
    press(Action::X);
    inspect("oublier une erreur");
    press(Action::Back);
    press(Action::Plus);
    shot(prefix + "erreur");
    press(Action::X);
    inspect("erreur, indice");
    press(Action::Y);
    shot(prefix + "erreur-solution");
    close();
    close();
    open(makeRushScreen(), "chrono");
    press(Action::Confirm);
    wait(400);
    shot(prefix + "chrono-partie");
    press(Action::Back);
    inspect("arrêter la série");
    press(Action::Right);
    press(Action::Confirm);
    require(app->hit(1000, 546) == 700, "la série est arrêtée");
    shot(prefix + "chrono-fin");
    close();
    close();
    open(makeFamousGamesScreen(), "celebres");
    close();
    for (const FamousGame& game : famousGames()) {
        openFamousGame(*app, game);
        inspect(std::string("partie célèbre ") + game.player);
        press(Action::Confirm);
        wait(20);
        for (const FamousGame::Note& note : game.notes) {
            while (screen()->record()->view() < static_cast<std::size_t>(note.ply)) app->top()->update(*app, [] { Input next; next.action = Action::R; return next; }());
            inspect(std::string("partie célèbre ") + game.player + " " + std::to_string(note.ply));
        }
        if (&game == &famousGames().front()) shot(prefix + "celebre");
        close();
        if (brief) break;
    }
    openFamousGame(*app, famousGames().front());
    press(Action::Right);
    press(Action::Confirm);
    wait(30);
    inspect("partie célèbre à deviner");
    close();
    app->push(makeLessonScreen(openingLessons()[0], true));
    wait(20);
    shot(prefix + "revision");
    close();
    if (brief) return;
    shot(prefix + "accueil");
    open(makePuzzlesScreen(), "problemes");
    close();
    open(makeOpeningsScreen(), "ouvertures");
    press(Action::R);
    press(Action::R);
    press(Action::Confirm);
    inspect("grand joueur et sa partie");
    press(Action::Back);
    close();
    open(makeCoursesScreen(), "lecons");
    close();
}

void testLanguages(const std::string& only) {
    fillHistory();
    app->revisions.opening(openingLessons()[0].name, false, today() - 1);
    ReviewSetup review;
    for (const chess::Move& move : chess::parsePgn("e4 e5 Bc4 Nc6 Qh5 Nf6 Qxf7#").moves) review.record.play(move);
    review.white.name = "Alice";
    review.black.name = "Bruno";
    review.outcome = "Échec et mat, les Blancs gagnent";
    for (const Language& item : languages()) {
        const std::string code = item.code;
        if (!only.empty() && only != code) continue;
        const bool system = code == "ru" || code == "ja" || code == "ko" || code.rfind("zh", 0) == 0;
        app->settings.language = code;
        app->applyLanguage();
        require(language().code == code, "langue " + code);
        require(code == "fr" || tr("Réglages") != "Réglages", "traduction chargée : " + code);
        // Hors console, ces écritures demandent une police fournie par SWITCHESS_POLICE.
        if (system && std::getenv("SWITCHESS_POLICE") == nullptr) continue;
        const std::string prefix = "70-" + code + "-";
        const auto open = [&](std::unique_ptr<Screen> opened, const std::string& name) {
            app->push(std::move(opened));
            wait(30);
            shot(prefix + name);
        };
        const auto close = [&] {
            app->pop();
            app->frame({});
        };
        shot(prefix + "accueil");
        app->settings.bot = "carlsen@2000";
        open(makeBotsScreen(), "grands-joueurs");
        for (int i = 0; i < (only.empty() ? 0 : 5); ++i) {
            for (int k = 0; k < 3; ++k) {
                press(Action::Down);
                shot(prefix + "grands-joueurs-" + std::to_string(i * 3 + k));
            }
            press(Action::Right);
        }
        close();
        for (const char* key : {"anand@1200", "caruana@1200", "fischer@1200"}) {
            app->settings.bot = key;
            shot(prefix + "accueil-" + std::string(key).substr(0, 5));
            open(makeTrainingScreen(), "entrainement-joueur");
            close();
        }
        app->settings.bot = "leo";
        open(makeBotsScreen(), "bots");
        for (int i = 0; i < (only.empty() ? 1 : 25); ++i) {
            press(Action::Right);
            wait(20);
            inspect("bot " + std::to_string(i));
        }
        close();
        open(makeHotseatScreen(), "a-deux");
        close();
        for (const int mode : {Pace::Classic, Pace::Chess960, Pace::Blitz}) {
            app->settings.botPace = {mode, 5, 3};  // les textes les plus longs
            open(makePaceScreen(app->settings.botPace), "type-" + std::to_string(mode));
            close();
        }
        app->settings.hotseatPace = app->settings.botPace;
        open(makeBotsScreen(), "bots-blitz");
        close();
        open(makeHotseatScreen(), "a-deux-blitz");
        close();
        inspect("accueil en blitz");
        GameSetup quit;
        quit.bot = false;
        app->push(makeGameScreen(quit));
        wait(250);
        tapMove("e2e4");
        inspect("partie à deux");
        press(Action::Plus);
        inspect("quitter ou abandonner");
        press(Action::Left);
        press(Action::Confirm);
        inspect("abandon");
        press(Action::Right);
        press(Action::Confirm);
        wait(50);
        inspect("partie abandonnée");
        close();
        for (int mode = 0; mode < 3; ++mode) {
            GameSetup left;
            left.bot = mode != 0;
            left.training = mode == 2;
            left.opponent = "capablanca";
            app->push(makeGameScreen(left));
            wait(250);
            tapMove("e2e4");
            press(Action::Plus);
            press(Action::Down);
            press(Action::Confirm);
        }
        for (const auto slot : {SavedGames::Training, SavedGames::Bot}) {
            inspect("accueil avec parties en attente " + std::to_string(slot));
            app->saved.keep(*app->saved.at(slot));
        }
        inspect("accueil, entraînement à deux camps");
        touch(625, 223);
        inspect("reprendre contre un bot");
        press(Action::Back);
        touch(870, 223);
        inspect("reprendre à deux");
        press(Action::Back);
        forgetGames();
        app->settings.botPace = app->settings.hotseatPace = {};
        open(makeTrainingScreen(), "entrainement");
        close();
        app->settings.pathStars = "3321";
        open(makePathScreen(), "parcours");
        close();
        open(makeLevelScreen(2), "niveau");
        press(Action::X);
        wait(30);
        inspect("niveau, indice");
        close();
        app->settings.pathStars.clear();
        open(makePuzzlesScreen(), "problemes");
        close();
        open(makeCoursesScreen(), "lecons");
        close();
        open(makeStudiesScreen(), "exercices");
        close();
        open(makeOpeningsScreen(), "ouvertures");
        for (int tab = 0; tab < 3; ++tab) {
            const int columns = tab == 2 ? 4 : 3;
            for (int i = 0; i < (only.empty() ? 1 : tab == 2 ? 16 : 18); ++i) {
                touch(140 + i % columns * (1206 / columns), 186 + i / columns * (tab == 2 ? 103 : 69));
                require(app->dialogOpen(), "choix de la leçon");
                inspect("choix d'ouverture " + std::to_string(tab) + "-" + std::to_string(i));
                press(Action::Back);
            }
            press(Action::R);
            inspect("onglet d'ouvertures " + std::to_string(tab));
        }
        close();
        for (const Lesson& lesson : openingLessons()) {
            if (only.empty() && &lesson != &openingLessons().front()) break;
            app->push(makeGuideScreen(lesson));
            for (std::size_t i = 0, last = 0; i < 24; ++i) {
                inspect(std::string("visite ") + lesson.name + " " + std::to_string(i));
                Input next;
                next.action = Action::R;
                app->frame(next);
                const std::size_t ply = screen()->record() != nullptr ? screen()->record()->size() : i + 1;
                if (ply == last && i > 1) break;
                last = ply;
            }
            if (&lesson == &openingLessons().front()) shot(prefix + "visite");
            close();
        }
        for (const Lesson& lesson : openingLessons()) {
            app->push(makeLessonScreen(lesson));
            wait(20);
            inspect(std::string("leçon d'ouverture ") + lesson.name);
            if (&lesson == &openingLessons().front()) shot(prefix + "a-jouer");
            close();
        }
        open(makeExplorerScreen(nullptr), "explorateur");
        close();
        for (const auto& group : courseGroups()) {
            for (const Course& course : group.courses) {
                if (only.empty()) break;
                app->push(makeCourseScreen(course));
                wait(20);
                inspect(std::string("leçon ") + course.key);
                close();
            }
        }
        if (only.empty()) testProgressTexts(prefix, true);
        open(makeChessComScreen(), "chesscom");
        close();
        open(makeLichessScreen(), "lichess");
        close();
        open(makeSettingsScreen(), "reglages");
        press(Action::Confirm);
        shot(prefix + "langues");
        close();
        close();
        open(makeUpdateScreen(), "maj");
        updateStates(prefix + "maj-");
        close();
        open(makeAppearanceScreen(), "apparence");
        close();
        if (only.empty()) continue;
        app->push(makeReviewScreen(review));
        wait(100);
        waitReview();
        shot(prefix + "bilan");
        press(Action::Confirm);
        for (int i = 0; i < 7; ++i) {
            wait(30);
            inspect("bilan, coup " + std::to_string(i));
            press(Action::R);
        }
        shot(prefix + "bilan-coup");
        press(Action::Back);
        press(Action::Back);
        press(Action::Plus);
        shot(prefix + "quitter");
        press(Action::Back);
    }
    app->settings.language = "fr";
    app->applyLanguage();
}

void testMistakes() {
    Screen* const list = screen();
    for (int i = 0; i < 900 && app->revisions.mistakes().empty(); ++i) wait(100);
    require(!app->revisions.mistakes().empty() && app->history.games().front().reviewed(), "la partie en attente est analysée toute seule");
    wait(100);
    shot("83-erreurs");
    const std::size_t due = app->revisions.dueMistakes(today()).size();
    press(Action::Plus);
    require(screen() != list, "la révision commence");
    shot("84-erreur");
    const auto position = [] { return chess::toFen(screen()->record()->at(0)); };
    const auto play = [](const std::string& uci) {
        const bool flipped = screen()->record()->at(0).sideToMove == chess::Color::Black;
        const auto at = [&](const std::string& square) {
            const int x = squareX(square), y = squareY(square);
            touch(flipped ? 720 - x : x, flipped ? 720 - y : y);
        };
        at(uci.substr(0, 2));
        at(uci.substr(2, 2));
    };
    const Mistake first = *app->revisions.find(position());
    play(first.played);  // la même erreur est refusée sans calcul
    require(screen()->record()->size() == 0, "le coup de la partie est refusé");
    shot("85-erreur-refusee");
    wait(900);
    play(first.best);
    require(screen()->record()->size() == 1 && app->revisions.find(first.position)->card.due == today() + 1, "trouvé au second essai : à revoir demain");
    shot("86-erreur-trouvee");
    if (due > 1) {
        press(Action::Confirm);
        const Mistake second = *app->revisions.find(position());
        // Un autre coup légal, quelconque : Stockfish juge sans bloquer.
        for (const chess::Move& move : chess::legalMoves(screen()->record()->at(0))) {
            const std::string uci = chess::toUci(move);
            if (uci == second.best || uci == second.played || uci.size() > 4) continue;
            play(uci);
            break;
        }
        inspect("vérification d'un coup");
        for (int i = 0; i < 80 && screen()->record()->size() == 0; ++i) wait(50);
        wait(900);
        if (screen()->record()->size() == 0) press(Action::Y);
        require(screen()->record()->size() == 1, "solution montrée");
        shot("87-erreur-solution");
    }
    press(Action::Back);
    require(screen() == list, "retour aux erreurs");
}

void testRush() {
    app->push(makeRushScreen());
    shot("88-chrono");
    Screen* const modes = screen();
    press(Action::Confirm);
    Screen* const rush = screen();
    require(rush != modes, "la série commence");
    const auto ready = [] {
        for (int i = 0; i < 60; ++i) {
            wait(30);
            if (screen()->record() != nullptr && screen()->record()->size() % 2 == 1) return;
        }
    };
    const auto side = [&](const std::string& uci) {
        const bool flipped = screen()->record()->last().sideToMove == chess::Color::Black;
        const auto at = [&](const std::string& square) { touch(flipped ? 720 - squareX(square) : squareX(square), flipped ? 720 - squareY(square) : squareY(square)); };
        at(uci.substr(0, 2));
        at(uci.substr(2, 2));
    };
    // Les vraies solutions, retrouvées par la position de départ.
    std::map<std::string, Puzzle> solutions;
    for (std::size_t i = 0; i < app->puzzles.size(); ++i) {
        Puzzle puzzle;
        if (app->puzzles.read(i, puzzle) && puzzle.rating < 900) solutions[chess::toFen(puzzle.start)] = puzzle;
    }
    const auto solve = [&] {
        const auto found = solutions.find(chess::toFen(screen()->record()->at(0)));
        require(found != solutions.end(), "solution connue");
        const Puzzle& puzzle = found->second;
        for (int guard = 0; guard < 200; ++guard) {
            const GameRecord& record = *screen()->record();
            if (chess::toFen(record.at(0)) != found->first) return;  // problème suivant
            const std::size_t ply = record.size();
            if (ply < puzzle.moves.size() && (ply % 2 == 1) == puzzle.opponentFirst) {
                const std::string uci = chess::toUci(puzzle.moves[ply]);
                side(uci);
                if (uci.size() > 4) press(Action::Confirm);
            }
            wait(30);
        }
    };
    // N'importe quel coup légal qui n'est presque jamais la solution : la tour ou le roi le plus loin.
    const auto miss = [&] {
        const chess::Position& position = screen()->record()->last();
        const auto moves = chess::legalMoves(position);
        side(chess::toUci(moves.back()));
    };
    const int rating = app->settings.puzzleRating;
    ready();
    for (int i = 0; i < 7; ++i) {
        solve();
        ready();
    }
    shot("89-chrono-partie");
    press(Action::Back);
    require(app->dialogOpen(), "arrêter demande confirmation");
    inspect("arrêter la série");
    press(Action::Confirm);
    for (int i = 0; i < 12 && app->hit(1000, 546) != 700; ++i) {
        ready();
        if (app->hit(1000, 546) != 700) miss();
        wait(30);
        if (i == 0) inspect("problème raté");
        wait(1250);
    }
    require(app->hit(1000, 546) == 700, "trois erreurs arrêtent la série");
    shot("90-chrono-fin");
    require(app->settings.rushBest[0] >= 5, "record gardé : " + std::to_string(app->settings.rushBest[0]));
    require(app->settings.puzzleRating == rating, "le niveau tactique ne bouge pas");
    press(Action::X);
    require(screen() != rush, "revoir les problèmes ratés");
    wait(1000);
    shot("91-chrono-rates");
    press(Action::Back);
    press(Action::Back);
    require(screen() == modes, "retour aux modes");
    press(Action::Back);
}

void testFamous() {
    app->push(makeFamousGamesScreen());
    shot("92-celebres");
    Screen* const list = screen();
    press(Action::Confirm);
    require(app->dialogOpen(), "choix du mode");
    shot("93-celebre-choix");
    press(Action::Confirm);
    require(screen() != list, "la partie s'ouvre");
    shot("94-celebre-histoire");
    for (int i = 0; i < 25; ++i) press(Action::R);
    shot("95-celebre-commentaire");
    while (!screen()->record()->atEnd()) press(Action::R);
    shot("96-celebre-fin");
    press(Action::Confirm);  // deviner
    wait(100);
    for (int i = 0; i < 400 && screen()->record()->size() < 6; ++i) wait(50);
    wait(250);
    shot("97-celebre-deviner");
    tapMove("h2h3");
    require(screen()->record()->size() == 6, "mauvais coup refusé");
    inspect("coup célèbre raté");
    wait(800);
    const std::vector<chess::Move> moves = chess::parsePgn(famousGameOf("morphy")->line).moves;
    for (int guard = 0; guard < 200 && screen()->record()->size() < moves.size(); ++guard) {
        const std::size_t ply = screen()->record()->size();
        if (ply % 2 == 0) {
            tapMove(chess::toUci(moves[ply]));
            if (screen()->record()->size() == ply) press(Action::Confirm);  // commentaire en pause
        } else {
            press(Action::Confirm);
            wait(700);
        }
    }
    require(screen()->record()->size() == moves.size(), "partie devinée jusqu'au bout");
    shot("98-celebre-score");
    const int score = app->settings.famousBest.at("morphy");
    require(score > 80 && score < 100, "un seul coup raté : " + std::to_string(score));
    press(Action::Back);
    require(screen() == list, "retour à la liste");
    shot("92-celebres-score");
    press(Action::Back);
}

void testProgress() {
    Screen* const home = screen();
    touch(600, 84);
    require(screen() != home, "la carte du haut ouvre le profil");
    shot("80-profil-vide");
    press(Action::X);
    shot("80-parties-vides");
    press(Action::Back);
    press(Action::Back);
    // Une vraie partie abandonnée entre dans l'historique.
    GameSetup setup;
    setup.opponent = "leo";
    app->push(makeGameScreen(setup));
    wait(250);
    tapMove("e2e4");
    for (int i = 0; i < 200 && screen()->record()->size() < 2; ++i) wait(50);
    press(Action::Plus);
    press(Action::Left);
    press(Action::Confirm);
    press(Action::Right);
    press(Action::Confirm);
    wait(100);
    require(app->history.games().size() == 1 && app->history.games()[0].points() == 0 && app->history.games()[0].opponent == "leo", "partie abandonnée rangée");
    app->pop();
    app->frame({});
    app->history.remove(app->history.games()[0].id);
    GameSetup two;
    two.bot = false;
    app->push(makeGameScreen(two));
    wait(250);
    for (const char* move : {"f2f3", "e7e5", "g2g4", "d8h4"}) tapMove(move);
    require(app->history.games().size() == 1 && app->history.games()[0].reason == chess::EndReason::Checkmate, "mat à deux rangé");
    app->pop();
    app->frame({});
    app->history.remove(app->history.games()[0].id);
    fillHistory();
    app->push(makeProfileScreen());
    shot("81-profil");
    press(Action::X);
    Screen* const games = screen();
    shot("82-parties");
    press(Action::R);
    inspect("parties contre un bot");
    press(Action::R);
    shot("82-parties-a-deux");
    press(Action::L);
    press(Action::L);
    press(Action::Confirm);
    require(app->dialogOpen(), "actions sur une partie");
    shot("82-partie-choix");
    press(Action::Confirm);
    require(screen() != games, "le bilan s'ouvre");
    wait(100);
    press(Action::Back);
    press(Action::X);
    inspect("export PGN");
    press(Action::Back);
    press(Action::Y);
    testMistakes();
    press(Action::Back);
    press(Action::Back);
    require(screen() == home, "retour à l'accueil");
    shot("99-accueil-a-revoir");
    testRush();
    testFamous();
    // Une leçon sue de mémoire revient à la révision.
    app->push(makeOpeningsScreen());
    wait(20);
    press(Action::Y);
    inspect("rien à réviser");
    app->revisions.opening(openingLessons()[0].name, false, today() - 1);
    app->revisions.opening(openingLessons()[1].name, true, today());
    wait(3200);  // le message précédent s'efface
    shot("99-ouvertures");
    app->push(makePuzzlesScreen());
    shot("99-problemes");
    app->pop();
    app->frame({});
    Screen* const openings = screen();
    press(Action::Y);
    require(screen() != openings, "la révision commence");
    wait(800);
    shot("99-revision");
    press(Action::Back);
    press(Action::Back);
    app->push(makeCoursesScreen());
    touch(778, 58);
    shot("99-lecons-celebres");
    press(Action::Back);
    press(Action::Back);
}

void testQuit() {
    require(press(Action::Plus), "Plus demande confirmation");
    press(Action::Right);
    require(!press(Action::Confirm), "confirmer doit fermer l'application");
}

}  // namespace

int main(int argc, char** argv) {
    captures = argc > 1 ? argv[1] : "captures";
    const std::string part = argc > 2 ? argv[2] : "jeu";
    const std::string user = argc > 3 ? argv[3] : "";
    std::filesystem::create_directories(captures);
    const std::string data = (std::filesystem::temp_directory_path() / ("switchess-tests-" + part + user)).string();
    std::filesystem::remove_all(data);
    int status = 0;
    {
        App instance;
        app = &instance;
        std::string error;
        try {
            require(instance.initialize({std::string(SOURCE_DIR) + "/assets", data, data + "/skins"}, true,
                                        !user.empty(), error), error);
            const char* wanted = std::getenv("SWITCHESS_LANGUE");
            app->settings.language = wanted != nullptr ? wanted : "fr";  // pas celle de la machine
            app->applyLanguage();
            shot("01-accueil");
            if (part.rfind("langues", 0) == 0) {  // « langues-de » : une seule
                testLanguages(part.size() > 8 ? part.substr(8) : "");
            } else if (part == "themes") {
                testThemes();
            } else if (part == "jeu") {
                testHotseat();
                testTwoPads();
                testPaces();
                testResign();
                testResume();
                testFoolsMate();
            } else if (part == "entrainement") {
                testTraining();
            } else if (part == "lecons") {
                testCourses();
            } else if (part.rfind("progres-", 0) == 0) {  // « progres-de » : une seule langue
                app->settings.language = part.substr(8);
                app->applyLanguage();
                fillHistory();
                app->revisions.opening(openingLessons()[0].name, false, today() - 1);
                testProgressTexts("71-" + part.substr(8) + "-", false);
            } else if (part == "progres") {
                testProgress();
            } else if (part == "bots") {
                testBotGame();
            } else if (part == "bilan") {
                testReview();
            } else if (part == "etude") {
                testPuzzles();
                testOpenings();
            } else if (part == "lichess") {  // à la main, avec un pseudo : passe par le réseau
                require(!user.empty(), "cette partie demande le réseau");
                testLichessLibrary();
            } else {
                testSettings();
                testOnlineScreens(user);
                testOnlineGame();
            }
            testQuit();
            for (const std::string& flaw : flaws) std::cerr << flaw << '\n';
            require(flaws.empty(), std::to_string(flaws.size()) + " défauts d'affichage");
            std::cout << "Tests de l'application réussis\n";
        } catch (const std::exception& failure) {
            instance.gfx.screenshot(captures + "/echec.png");
            std::cerr << "ÉCHEC : " << failure.what() << '\n';
            status = 1;
        }
        instance.shutdown();
    }
    SDL_Quit();
    return status;
}
