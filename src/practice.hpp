#pragma once

#include "game_record.hpp"
#include "http_client.hpp"
#include "puzzles.hpp"

#include <optional>
#include <string>
#include <vector>

// Problèmes et exercices publics de Lichess, lus en ligne sans compte. Rien n'en est copié
// dans l'application : les textes et positions des études appartiennent à leurs auteurs.
struct PracticeStudy {
    const char* id;  // https://lichess.org/study/<id>
    const char* name;
    const char* group;
};
const std::vector<PracticeStudy>& practiceStudies();

struct PracticeGoal {
    enum class Kind { Mate, MateIn, Promotion, Score, Equal, Draw };
    Kind kind = Kind::Mate;
    int moves = 0;
    int score = 0;  // centipions à atteindre, vus des Blancs
};
PracticeGoal parseGoal(const std::string& termination);  // « mate in 3 », « -300cp in 2 »...
std::string goalText(const PracticeGoal& goal);

enum class PracticeResult { Ongoing, Success, Failure };
// score : évaluation de la dernière position vue des Blancs, si elle est déjà connue.
PracticeResult judgeGoal(const PracticeGoal& goal, const GameRecord& record, std::optional<int> score);

struct PracticeChapter {
    std::string id, name;
    chess::Position start;
    PracticeGoal goal;
};
// Exercices d'une étude exportée en PGN ; les chapitres commentés sont ignorés.
std::vector<PracticeChapter> parseStudy(const std::string& pgn);
bool parseLichessPuzzle(const std::string& json, Puzzle& puzzle);

class LichessLibrary {
public:
    explicit LichessLibrary(HttpClient& http) : http_(http) {}

    // theme vide : tous les thèmes, à une difficulté proche de rating.
    void requestPuzzle(bool daily, const std::string& theme, int rating);
    void requestStudy(const std::string& id);
    std::optional<Puzzle> takePuzzle();
    std::vector<PracticeChapter> takeStudy();
    void cancel();
    bool loading() const { return loading_; }
    const std::string& error() const { return error_; }

private:
    void fetch(const std::string& path, HttpClient::Callback onSuccess);

    HttpClient& http_;
    std::optional<Puzzle> puzzle_;
    std::vector<PracticeChapter> study_;
    std::string error_;
    bool loading_ = false;
};
