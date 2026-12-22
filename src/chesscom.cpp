#include "chesscom.hpp"
#include "lang.hpp"
#include "json.hpp"
#include "notation.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <ctime>

namespace chesscom {
namespace {

using lichess::JsonValue;

const std::string ApiRoot = "https://api.chess.com/pub";

std::string text(const JsonValue& value, const char* key) {
    const JsonValue* field = value.find(key);
    return field == nullptr ? std::string{} : field->stringOr();
}

int integer(const JsonValue& value, const char* key) {
    const JsonValue* field = value.find(key);
    return field == nullptr ? 0 : field->intOr();
}

std::string lower(std::string value) {
    for (char& c : value) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return value;
}

std::string lastSegment(const std::string& url) {
    return url.substr(url.rfind('/') + 1);
}

bool parse(const std::string& json, JsonValue& root) {
    std::string error;
    return lichess::parseJson(json, root, error) && root.type == JsonValue::Type::Object;
}

const char* monthNames[] = {"janvier", "février", "mars", "avril", "mai", "juin", "juillet",
                            "août", "septembre", "octobre", "novembre", "décembre"};

}  // namespace

bool sameUser(const std::string& a, const std::string& b) { return lower(a) == lower(b); }

bool Game::playedWhite(const std::string& username) const { return sameUser(white, username); }

int Game::score(const std::string& username) const {
    if (whiteResult == "win") return playedWhite(username) ? 1 : -1;
    if (blackResult == "win") return playedWhite(username) ? -1 : 1;
    return 0;
}

bool parseProfile(const std::string& json, Profile& profile) {
    JsonValue root;
    if (!parse(json, root)) return false;
    profile.username = text(root, "username");
    // L'URL conserve la casse choisie par le joueur.
    const std::string display = lastSegment(text(root, "url"));
    if (sameUser(display, profile.username)) profile.username = display;
    profile.name = text(root, "name");
    profile.title = text(root, "title");
    profile.country = lastSegment(text(root, "country"));
    profile.followers = integer(root, "followers");
    return !profile.username.empty();
}

std::vector<Rating> parseStats(const std::string& json) {
    static const std::pair<const char*, const char*> modes[] = {
        {"chess_bullet", "Bullet"}, {"chess_blitz", "Blitz"},
        {"chess_rapid", "Rapide"}, {"chess_daily", "Différé"}};
    std::vector<Rating> ratings;
    JsonValue root;
    if (!parse(json, root)) return ratings;
    for (const auto& [key, name] : modes) {
        const JsonValue* mode = root.find(key);
        if (mode == nullptr) continue;
        Rating rating;
        rating.name = name;
        if (const JsonValue* last = mode->find("last")) rating.last = integer(*last, "rating");
        if (const JsonValue* best = mode->find("best")) rating.best = integer(*best, "rating");
        if (const JsonValue* record = mode->find("record")) {
            rating.win = integer(*record, "win");
            rating.loss = integer(*record, "loss");
            rating.draw = integer(*record, "draw");
        }
        if (rating.last > 0) ratings.push_back(rating);
    }
    if (const JsonValue* tactics = root.find("tactics")) {
        if (const JsonValue* highest = tactics->find("highest")) {
            Rating rating;
            rating.name = "Problèmes";
            rating.last = rating.best = integer(*highest, "rating");
            if (rating.last > 0) ratings.push_back(rating);
        }
    }
    return ratings;
}

std::vector<Month> parseArchives(const std::string& json) {
    std::vector<Month> months;
    JsonValue root;
    if (!parse(json, root)) return months;
    const JsonValue* archives = root.find("archives");
    if (archives == nullptr) return months;
    for (const JsonValue& url : archives->array) {
        const std::string value = url.stringOr();
        const std::size_t games = value.find("/games/");
        Month month;
        if (games != std::string::npos &&
            std::sscanf(value.c_str() + games, "/games/%4d/%2d", &month.year, &month.month) == 2 &&
            month.month >= 1 && month.month <= 12) months.push_back(month);
    }
    return months;
}

bool parseGames(const std::string& json, std::vector<Game>& games, int& skipped) {
    games.clear();
    skipped = 0;
    JsonValue root;
    if (!parse(json, root)) return false;
    const JsonValue* list = root.find("games");
    if (list == nullptr || list->type != JsonValue::Type::Array) return false;
    for (const JsonValue& item : list->array) {
        const std::string rules = text(item, "rules");
        Game game;
        game.pgn = text(item, "pgn");
        if ((!rules.empty() && rules != "chess") || game.pgn.empty()) {
            ++skipped;
            continue;
        }
        const JsonValue* white = item.find("white");
        const JsonValue* black = item.find("black");
        if (white == nullptr || black == nullptr) continue;
        if (white->type == JsonValue::Type::Object && black->type == JsonValue::Type::Object) {
            game.white = text(*white, "username");
            game.black = text(*black, "username");
            game.whiteRating = integer(*white, "rating");
            game.blackRating = integer(*black, "rating");
            game.whiteResult = text(*white, "result");
            game.blackResult = text(*black, "result");
        } else {  // parties en cours : seulement les URL des joueurs
            game.white = lastSegment(white->stringOr());
            game.black = lastSegment(black->stringOr());
            game.ongoing = true;
        }
        game.timeClass = text(item, "time_class");
        game.timeControl = text(item, "time_control");
        if (const JsonValue* end = item.find("end_time")) {
            game.endTime = static_cast<long long>(end->number);
        }
        games.push_back(std::move(game));
    }
    std::stable_sort(games.begin(), games.end(),
        [](const Game& a, const Game& b) { return a.endTime > b.endTime; });
    return true;
}

bool parsePuzzle(const std::string& json, Puzzle& puzzle) {
    JsonValue root;
    if (!parse(json, root)) return false;
    chess::PgnGame game = chess::parsePgn(text(root, "pgn"));
    if (game.tag("FEN").empty() || game.moves.empty()) return false;
    // La solution doit se terminer sur un coup du joueur.
    if (game.moves.size() % 2 == 0) game.moves.pop_back();
    puzzle = Puzzle{};
    puzzle.start = game.start;
    puzzle.moves = game.moves;
    puzzle.title = text(root, "title");
    if (puzzle.title.empty()) puzzle.title = "Problème chess.com";
    return true;
}

std::string normalizeUsername(const std::string& input) {
    std::string value;
    for (char c : input) {
        if (std::isspace(static_cast<unsigned char>(c))) continue;
        if (!std::isalnum(static_cast<unsigned char>(c)) && c != '-' && c != '_') return {};
        value += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return value.size() <= 50 ? value : std::string{};
}

std::string resultText(const std::string& code) {
    static const std::pair<const char*, const char*> results[] = {
        {"win", "Victoire"}, {"checkmated", "Échec et mat"}, {"resigned", "Abandon"},
        {"timeout", "Temps écoulé"}, {"abandoned", "Partie quittée"}, {"lose", "Défaite"},
        {"agreed", "Nulle par accord"}, {"repetition", "Répétition"}, {"stalemate", "Pat"},
        {"insufficient", "Matériel insuffisant"}, {"50move", "Règle des 50 coups"},
        {"timevsinsufficient", "Temps / matériel insuffisant"}};
    for (const auto& [key, name] : results) {
        if (code == key) return name;
    }
    return code;
}

std::string timeText(const Game& game) {
    int a = 0, b = 0;
    if (std::sscanf(game.timeControl.c_str(), "%d/%d", &a, &b) == 2) {
        return say("Différé, {0} j/coup", {std::to_string(std::max(1, b / 86400))});
    }
    const char* name = game.timeClass == "bullet" ? "Bullet"
        : game.timeClass == "blitz" ? "Blitz"
        : game.timeClass == "rapid" ? "Rapide" : "Différé";
    const int read = std::sscanf(game.timeControl.c_str(), "%d+%d", &a, &b);
    if (read < 1) return name;
    std::string clock = a % 60 == 0 ? say("{0} min", {std::to_string(a / 60)}) : say("{0} s", {std::to_string(a)});
    if (read == 2) clock += " + " + std::to_string(b);
    return tr(name) + " " + clock;
}

std::string dateText(long long timestamp) {
    if (timestamp <= 0) return {};
    const std::time_t time = static_cast<std::time_t>(timestamp);
    const std::tm* date = std::gmtime(&time);
    if (date == nullptr) return {};
    char buffer[32];
    const std::string code = language().code;
    const int day = date->tm_mday, month = date->tm_mon + 1, year = date->tm_year + 1900;
    if (code == "en") std::snprintf(buffer, sizeof buffer, "%04d-%02d-%02d", year, month, day);
    else if (code == "ja" || code == "ko" || code.rfind("zh", 0) == 0) std::snprintf(buffer, sizeof buffer, "%04d/%02d/%02d", year, month, day);
    else std::snprintf(buffer, sizeof buffer, code == "de" || code == "ru" ? "%02d.%02d.%04d" : "%02d/%02d/%04d", day, month, year);
    return buffer;
}

std::string monthText(const Month& month) {
    return say("{0} {1}", {monthNames[month.month - 1], std::to_string(month.year)});
}

void Client::close() {
    http_.cancelAll();
    username_.clear();
    profile_.reset();
    months_.clear();
    games_.clear();
    error_.clear();
    month_ = -1;
    loading_ = false;
}

void Client::fetch(const std::string& path, HttpClient::Callback onSuccess) {
    loading_ = true;
    error_.clear();
    http_.get(ApiRoot + path, [this, onSuccess](const HttpResponse& response) {
        loading_ = false;
        if (!response.error.empty()) error_ = response.error;
        else if (response.status == 404) error_ = "Introuvable sur chess.com";
        else if (response.status == 429) error_ = "Trop de requêtes, réessayez dans une minute";
        else if (response.status != 200) {
            error_ = say("chess.com a répondu par une erreur {0}", {std::to_string(response.status)});
        } else {
            onSuccess(response);
        }
    });
}

void Client::open(const std::string& username) {
    close();
    username_ = username;
    fetch("/player/" + username_, [this](const HttpResponse& response) {
        Profile profile;
        if (!parseProfile(response.body, profile)) {
            error_ = "Réponse de chess.com illisible";
            return;
        }
        profile_ = profile;
        fetch("/player/" + username_ + "/stats", [this](const HttpResponse& stats) {
            profile_->ratings = parseStats(stats.body);
            fetch("/player/" + username_ + "/games/archives", [this](const HttpResponse& archives) {
                months_ = parseArchives(archives.body);
                if (!months_.empty()) loadMonth(static_cast<int>(months_.size()) - 1);
            });
        });
    });
}

void Client::loadGames(const std::string& path) {
    http_.cancelAll();
    games_.clear();
    skipped_ = 0;
    fetch(path, [this](const HttpResponse& response) {
        if (!parseGames(response.body, games_, skipped_)) error_ = "Réponse de chess.com illisible";
    });
}

void Client::loadMonth(int index) {
    if (index < 0 || index >= static_cast<int>(months_.size())) return;
    month_ = index;
    char path[16];
    std::snprintf(path, sizeof path, "/%04d/%02d", months_[index].year % 10000,
                  months_[index].month % 100);
    loadGames("/player/" + username_ + "/games" + path);
}

void Client::loadOngoing() {
    month_ = -1;
    loadGames("/player/" + username_ + "/games");
}

void Client::requestPuzzle(bool daily) {
    http_.cancelAll();
    puzzle_.reset();
    fetch(daily ? "/puzzle" : "/puzzle/random", [this](const HttpResponse& response) {
        Puzzle puzzle;
        if (parsePuzzle(response.body, puzzle)) puzzle_ = puzzle;
        else error_ = "Ce problème chess.com est illisible";
    });
}

std::optional<Puzzle> Client::takePuzzle() {
    std::optional<Puzzle> puzzle;
    puzzle.swap(puzzle_);
    return puzzle;
}

}  // namespace chesscom
