#pragma once

#include "game_record.hpp"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class Screen;
struct Pace;
struct SDL_Rect;
struct Lesson;
struct Course;
struct PracticeStudy;
class App;
struct Puzzle;
struct SavedGame;
struct FinishedGame;
struct FamousGame;

struct GameSetup {
    bool bot = true;
    chess::Color human = chess::Color::White;  // à deux : couleur du joueur 1
    bool randomSide = false;                   // nouveau tirage à chaque partie
    std::string opponent;  // clé du bot
    bool autoRotate = false;
    bool twoPads = false;   // à deux : chacun sa manette
    bool training = false;  // bilan en direct, menaces, pré-coups
    int seconds = 0;    // par joueur ; 0 : sans pendule
    int increment = 0;  // secondes ajoutées à chaque coup
    bool chess960 = false;
    int startNumber = 0;  // parmi les 960
    chess::Position start = chess::initialPosition();
};

// Partie terminée à analyser.
struct ReviewSetup {
    struct Player {
        std::string name, detail, bot;
    };
    GameRecord record;
    Player white, black;
    std::string outcome;
    bool flipped = false;
    int game = 0;  // numéro dans l'historique, où ranger la précision
    std::optional<chess::Color> mine;  // camp dont les erreurs seront à revoir
    std::string opponent, date;
};

enum class PuzzleSource { Local, ChessComDaily, ChessComRandom, LichessDaily, Lichess };

// 0 blancs, 1 noirs ; tout autre choix est tiré au sort.
void chooseSide(App& app, GameSetup& setup, int side);
void setPace(GameSetup& setup, const Pace& pace);
void drawStart(App& app, GameSetup& setup);  // position de départ, tirée au sort en Chess960
std::string paceText(const Pace& pace);
void paceButton(App& app, const SDL_Rect& rect, const Pace& pace, bool focused, int id);
void randomBot(App& app);  // un autre bot que l'actuel
std::unique_ptr<Screen> makeHomeScreen();
std::unique_ptr<Screen> makeBotsScreen();
std::unique_ptr<Screen> makeHotseatScreen();
std::unique_ptr<Screen> makePaceScreen(Pace& pace);  // pace : dans app.settings
std::unique_ptr<Screen> makeTrainingScreen();
std::unique_ptr<Screen> makeCoursesScreen();
std::unique_ptr<Screen> makeStudiesScreen();  // exercices de Lichess
std::unique_ptr<Screen> makePracticeScreen(const PracticeStudy& study);
std::unique_ptr<Screen> makeCourseScreen(const Course& course);
std::unique_ptr<Screen> makeReviewScreen(ReviewSetup setup);
std::unique_ptr<Screen> makeGameScreen(const GameSetup& setup);
void resumeGame(App& app, SavedGame game);
// S'il reste une partie du même mode en attente, propose de la reprendre ; sinon, ou au refus, fresh.
void resumeOr(App& app, const GameSetup& mode, std::function<void()> fresh);
std::unique_ptr<Screen> makePuzzlesScreen();
std::unique_ptr<Screen> makePathScreen();
std::unique_ptr<Screen> makeLevelScreen(int level);  // cinq problèmes du parcours
// Médaille d'un rang du parcours.
void medal(App& app, int rank, int x, int y, int radius, bool open);
std::unique_ptr<Screen> makePuzzleScreen(PuzzleSource source, const std::string& theme);
std::unique_ptr<Screen> makePuzzlesScreen(std::vector<Puzzle> queue);  // à la suite, sans classement
// revision : une fois jouée, on enchaîne avec la prochaine leçon à réviser.
std::unique_ptr<Screen> makeLessonScreen(const Lesson& lesson, bool revision = false);
const Lesson* lessonToRevise(const App& app);  // nullptr : rien à réviser aujourd'hui
std::unique_ptr<Screen> makeProfileScreen();
std::unique_ptr<Screen> makeHistoryScreen();
std::unique_ptr<Screen> makeMistakesScreen();
std::unique_ptr<Screen> makeRushScreen();  // problèmes contre la montre
std::unique_ptr<Screen> makeFamousGamesScreen();
void openFamousGame(App& app, const FamousGame& game);  // demande : deviner ou regarder
ReviewSetup reviewOf(const FinishedGame& game);
std::string opponentName(const FinishedGame& game);
std::unique_ptr<Screen> makeOpeningsScreen();
// Visite guidée d'une leçon, coup par coup.
std::unique_ptr<Screen> makeGuideScreen(const Lesson& lesson);
// Part de la position donnée de la leçon, ou du début sans leçon.
std::unique_ptr<Screen> makeExplorerScreen(const Lesson* lesson, std::size_t ply = 0, const chess::Move* reply = nullptr);
std::unique_ptr<Screen> makeChessComScreen();
std::unique_ptr<Screen> makeLichessScreen();
std::unique_ptr<Screen> makeOnlineGameScreen();
std::unique_ptr<Screen> makeSettingsScreen();
std::unique_ptr<Screen> makeUpdateScreen();
std::unique_ptr<Screen> makeAppearanceScreen();
