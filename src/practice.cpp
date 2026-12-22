#include "practice.hpp"
#include "lang.hpp"

#include "json.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

const std::vector<PracticeStudy>& practiceStudies() {
    static const std::vector<PracticeStudy> studies = {
        {"BJy6fEDf", "Mats élémentaires", "Mats"}, {"fE4k21MW", "Tableaux de mat 1", "Mats"},
        {"8yadFPpU", "Tableaux de mat 2", "Mats"}, {"PDkQDt6u", "Tableaux de mat 3", "Mats"},
        {"96Lij7wH", "Tableaux de mat 4", "Mats"}, {"Rg2cMBZ6", "Mats difficiles", "Mats"},
        {"9ogFv8Ac", "Le clouage", "Tactique"}, {"tuoBxVE5", "L'enfilade", "Tactique"},
        {"Qj281y1p", "La fourchette", "Tactique"}, {"MnsJEWnI", "La découverte", "Tactique"},
        {"RUQASaZm", "L'échec double", "Tactique"}, {"o734CNqp", "La surcharge", "Tactique"},
        {"ITWY4GN2", "Coup intermédiaire", "Tactique"}, {"lyVYjhPG", "Les rayons X", "Tactique"},
        {"9cKgYrHb", "Le zugzwang", "Tactique avancée"}, {"g1fxVZu9", "L'interception", "Tactique avancée"},
        {"s5pLU7Of", "Le cadeau grec", "Tactique avancée"}, {"kdKpaYLW", "La déviation", "Tactique avancée"},
        {"jOZejFWk", "L'attraction", "Tactique avancée"}, {"49fDW0wP", "Sous-promotion", "Tactique avancée"},
        {"0YcGiH4Y", "Le desperado", "Tactique avancée"}, {"CgjKPvxQ", "Le contre-échec", "Tactique avancée"},
        {"udx042D6", "Saper la défense", "Tactique avancée"}, {"Grmtwuft", "Le dégagement", "Tactique avancée"},
        {"xebrDvFe", "Les cases clés", "Finales de pions"}, {"A4ujYOer", "L'opposition", "Finales de pions"},
        {"pt20yRkT", "Dame contre pion", "Finales de pions"}, {"pqUSUw8Y", "Tours : les bases", "Finales de tours"},
        {"heQDnvq7", "Tours : la suite", "Finales de tours"}, {"wS23j5Tm", "Tours en pratique", "Finales de tours"},
    };
    return studies;
}

PracticeGoal parseGoal(const std::string& termination) {
    using Kind = PracticeGoal::Kind;
    std::string text = termination;
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(c < 128 ? std::tolower(c) : c); });
    PracticeGoal goal;
    if (const std::size_t in = text.find(" in "); in != std::string::npos) goal.moves = std::max(0, std::atoi(text.c_str() + in + 4));
    if (text.rfind("promotion", 0) == 0) {
        goal.kind = Kind::Promotion;
        const std::size_t with = text.find("with ");
        goal.score = with == std::string::npos ? 0 : std::atoi(text.c_str() + with + 5);
    } else if (text.rfind("draw", 0) == 0) {
        goal.kind = Kind::Draw;
    } else if (text.rfind("equal", 0) == 0) {
        goal.kind = Kind::Equal;
    } else if (text.find("cp") != std::string::npos) {
        goal.kind = Kind::Score;
        goal.score = std::atoi(text.c_str());
    } else {
        goal.kind = goal.moves > 0 ? Kind::MateIn : Kind::Mate;
    }
    return goal;
}

std::string goalText(const PracticeGoal& goal) {
    const std::string moves = plural(goal.moves, "coup", "coups");
    switch (goal.kind) {
        case PracticeGoal::Kind::Mate: return "Faites échec et mat.";
        case PracticeGoal::Kind::MateIn: return say("Faites échec et mat en {0}.", {moves});
        case PracticeGoal::Kind::Promotion: return "Menez un pion à promotion sans rien perdre.";
        case PracticeGoal::Kind::Equal: return say("Rétablissez l'égalité en {0}.", {moves});
        case PracticeGoal::Kind::Draw: return say("Tenez la nulle pendant {0}.", {moves});
        case PracticeGoal::Kind::Score: break;
    }
    return say(std::abs(goal.score) >= 250 ? "Obtenez un avantage gagnant en {0}." : "Prenez l'avantage en {0}.", {moves});
}

PracticeResult judgeGoal(const PracticeGoal& goal, const GameRecord& record, std::optional<int> score) {
    using Kind = PracticeGoal::Kind;
    const chess::Color player = record.at(0).sideToMove;
    const chess::GameStatus status = record.status();
    const bool holds = goal.kind == Kind::Equal || goal.kind == Kind::Draw;
    if (status.result == chess::Result::Draw) return holds ? PracticeResult::Success : PracticeResult::Failure;
    if (status.result != chess::Result::Ongoing) {
        const bool won = (status.result == chess::Result::WhiteWins) == (player == chess::Color::White);
        return won ? PracticeResult::Success : PracticeResult::Failure;
    }
    if (record.size() % 2 == 0) return PracticeResult::Ongoing;  // jugé après les coups du joueur
    const int played = static_cast<int>(record.size() + 1) / 2;
    const auto judged = [&](bool reached) { return reached ? PracticeResult::Success : PracticeResult::Failure; };
    const auto reached = [&] { return player == chess::Color::White ? *score >= goal.score : *score <= goal.score; };
    switch (goal.kind) {
        case Kind::Mate: return PracticeResult::Ongoing;
        case Kind::MateIn: return played >= goal.moves ? PracticeResult::Failure : PracticeResult::Ongoing;
        case Kind::Promotion:
            if (record.moves().back().promotion == chess::PieceType::Empty || !score) return PracticeResult::Ongoing;
            return judged(reached());
        case Kind::Score: return played < goal.moves || !score ? PracticeResult::Ongoing : judged(reached());
        case Kind::Equal:
        case Kind::Draw:
            if (!score) return PracticeResult::Ongoing;
            if (played >= goal.moves) return judged(std::abs(*score) < 150);
            // Une nulle qui échappe en route ne se rattrape pas.
            return goal.kind == Kind::Draw && (player == chess::Color::White ? *score : -*score) < -300 ? PracticeResult::Failure : PracticeResult::Ongoing;
    }
    return PracticeResult::Ongoing;
}

std::vector<PracticeChapter> parseStudy(const std::string& pgn) {
    std::vector<PracticeChapter> chapters;
    const std::string mark = "[Event ";
    for (std::size_t at = pgn.find(mark); at != std::string::npos;) {
        const std::size_t end = pgn.find("\n" + mark, at + 1);
        // Les étiquettes suffisent : une ligne vide les sépare des coups.
        const std::string text = pgn.substr(at, end == std::string::npos ? end : end - at);
        const chess::PgnGame game = chess::parsePgn(text.substr(0, text.find("\n\n")) + "\n\n*");
        at = end == std::string::npos ? end : end + 1;
        if (!game.valid || game.tag("FEN").empty() || game.tag("ChapterMode") == "gamebook") continue;
        if (chess::legalMoves(game.start).empty()) continue;
        const std::string url = game.tag("ChapterURL");
        chapters.push_back({url.substr(url.rfind('/') + 1), game.tag("ChapterName"), game.start, parseGoal(game.tag("Termination"))});
    }
    return chapters;
}

bool parseLichessPuzzle(const std::string& json, Puzzle& puzzle) {
    lichess::JsonValue root;
    std::string error;
    if (!lichess::parseJson(json, root, error)) return false;
    const lichess::JsonValue* data = root.find("puzzle");
    if (data == nullptr) return false;
    const auto text = [&](const char* key) {
        const lichess::JsonValue* value = data->find(key);
        return value == nullptr ? std::string{} : value->stringOr();
    };
    Puzzle result;
    result.id = text("id");
    if (const auto* rating = data->find("rating")) result.rating = rating->intOr();
    if (const auto* themes = data->find("themes")) {
        for (const auto& theme : themes->array) result.themes += (result.themes.empty() ? "" : " ") + theme.stringOr();
    }
    result.title = "Problème Lichess";
    try {
        result.start = chess::positionFromFen(text("fen"));
    } catch (const std::exception&) {
        return false;
    }
    const lichess::JsonValue* solution = data->find("solution");
    if (solution == nullptr) return false;
    chess::Position position = result.start;
    for (const auto& item : solution->array) {
        const auto move = chess::parseUci(item.stringOr());
        if (!move || !chess::isLegal(position, *move)) return false;
        chess::Undo undo;
        chess::makeMove(position, *move, undo);
        result.moves.push_back(*move);
    }
    if (result.moves.empty()) return false;
    puzzle = std::move(result);
    return true;
}

void LichessLibrary::fetch(const std::string& path, HttpClient::Callback onSuccess) {
    http_.cancelAll();
    puzzle_.reset();
    study_.clear();
    loading_ = true;
    error_.clear();
    http_.get("https://lichess.org" + path, [this, onSuccess](const HttpResponse& response) {
        loading_ = false;
        if (!response.error.empty()) error_ = response.error;
        else if (response.status == 404) error_ = "Introuvable sur Lichess";
        else if (response.status == 429) error_ = "Trop de requêtes, réessayez dans une minute";
        else if (response.status != 200) error_ = say("Lichess a répondu par une erreur {0}", {std::to_string(response.status)});
        else onSuccess(response);
    });
}

void LichessLibrary::requestPuzzle(bool daily, const std::string& theme, int rating) {
    // Sans compte, Lichess règle la difficulté autour de 1500.
    const char* difficulty = rating < 1050 ? "easiest" : rating < 1350 ? "easier" : rating < 1650 ? "normal" : rating < 1950 ? "harder" : "hardest";
    fetch(daily ? "/api/puzzle/daily" : "/api/puzzle/next?angle=" + (theme.empty() ? "mix" : theme) + "&difficulty=" + difficulty,
          [this](const HttpResponse& response) {
              Puzzle puzzle;
              if (parseLichessPuzzle(response.body, puzzle)) puzzle_ = puzzle;
              else error_ = "Ce problème Lichess est illisible";
          });
}

void LichessLibrary::requestStudy(const std::string& id) {
    fetch("/api/study/" + id + ".pgn?comments=false&variations=false", [this](const HttpResponse& response) {
        study_ = parseStudy(response.body);
        if (study_.empty()) error_ = "Aucun exercice lisible dans cette série";
    });
}

std::optional<Puzzle> LichessLibrary::takePuzzle() {
    std::optional<Puzzle> puzzle;
    puzzle.swap(puzzle_);
    return puzzle;
}

std::vector<PracticeChapter> LichessLibrary::takeStudy() {
    std::vector<PracticeChapter> chapters;
    chapters.swap(study_);
    return chapters;
}

void LichessLibrary::cancel() {
    http_.cancelAll();
    loading_ = false;
    puzzle_.reset();
    study_.clear();
}
