#include "history.hpp"

#include "bots.hpp"
#include "files.hpp"

#include <algorithm>
#include <cmath>
#include <ctime>
#include <map>
#include <stdexcept>

namespace {

using chess::Color;

std::string write(const FinishedGame& g) {
    std::ostringstream line;
    line << g.id << '\t' << g.date << '\t' << g.kind << '\t' << oneField(g.opponent) << '\t' << g.sided << '\t' << static_cast<int>(g.human) << '\t'
         << g.seconds << '\t' << g.increment << '\t' << g.chess960 << '\t' << g.startNumber << '\t' << g.start << '\t'
         << static_cast<int>(g.result) << '\t' << static_cast<int>(g.reason) << '\t' << g.helped << '\t'
         << std::lround(g.accuracy[0] * 10) << '\t' << std::lround(g.accuracy[1] * 10) << '\t' << g.eco << '\t' << oneField(g.opening) << '\t'
         << oneField(g.reference) << '\t' << g.moves << "\tfin\n";
    return line.str();
}

bool read(const std::string& line, FinishedGame& g) {
    const std::vector<std::string> f = splitFields(line);
    if (f.size() != 21 || f[20] != "fin") return false;  // ligne coupée
    try {
        g.id = std::stoi(f[0]);
        g.date = f[1];
        g.kind = static_cast<FinishedGame::Kind>(std::clamp(std::stoi(f[2]), 0, FinishedGame::KindCount - 1));
        g.opponent = f[3];
        g.sided = f[4] == "1";
        g.human = f[5] == "1" ? Color::Black : Color::White;
        g.seconds = std::stoi(f[6]);
        g.increment = std::stoi(f[7]);
        g.chess960 = f[8] == "1";
        g.startNumber = std::clamp(std::stoi(f[9]), 0, 959);
        g.start = f[10];
        g.result = static_cast<chess::Result>(std::clamp(std::stoi(f[11]), 1, 3));
        g.reason = static_cast<chess::EndReason>(std::clamp(std::stoi(f[12]), 0, static_cast<int>(chess::EndReason::Resignation)));
        g.helped = f[13] == "1";
        g.accuracy[0] = std::stoi(f[14]) / 10.0;
        g.accuracy[1] = std::stoi(f[15]) / 10.0;
        g.eco = f[16];
        g.opening = f[17];
        g.reference = f[18];
        g.moves = f[19];
    } catch (const std::exception&) {
        return false;
    }
    return g.id > 0 && g.date.size() == 10;
}

double expected(double mine, double other) { return 1 / (1 + std::pow(10.0, (other - mine) / 400)); }

// Niveau pour lequel ce total de points était le plus attendu. Une victoire et une défaite fictives
// contre la moyenne évitent un résultat infini après une série parfaite.
int performance(const std::vector<std::pair<int, double>>& results) {
    double score = 1, mean = 0;
    for (const auto& [elo, points] : results) {
        score += points;
        mean += elo;
    }
    mean /= static_cast<double>(results.size());
    double low = 100, high = 3300;
    for (int i = 0; i < 40; ++i) {
        const double middle = (low + high) / 2;
        double sum = 2 * expected(middle, mean);
        for (const auto& result : results) sum += expected(middle, result.first);
        (sum < score ? low : high) = middle;
    }
    return static_cast<int>(std::lround(low / 10) * 10);
}

}  // namespace

int FinishedGame::plies() const {
    return moves.empty() ? 0 : static_cast<int>(std::count(moves.begin(), moves.end(), ' ')) + 1;
}

int FinishedGame::points() const {
    if (result == chess::Result::Draw) return 1;
    return (result == chess::Result::WhiteWins) == (human == Color::White) ? 2 : 0;
}

GameRecord recordOf(const FinishedGame& game) {
    GameRecord record(game.chess960 ? chess::chess960Position(game.startNumber) : chess::positionFromFen(game.start));
    std::istringstream list(game.moves);
    for (std::string uci; list >> uci;) {
        const auto move = chess::parseUci(uci);
        const std::vector<chess::Move> legal = chess::legalMoves(record.last());
        const auto found = move ? std::find(legal.begin(), legal.end(), *move) : legal.end();
        if (found == legal.end()) throw std::invalid_argument("coup illégal");
        record.play(*found);
    }
    return record;
}

chess::GameStatus statusOf(const FinishedGame& game) {
    chess::GameStatus status;
    status.result = game.result;
    status.reason = game.reason;
    return status;
}

std::string toPgn(const FinishedGame& game, const PgnPlayers& players) {
    const GameRecord record = recordOf(game);
    std::ostringstream pgn;
    const auto tag = [&](const char* name, const std::string& value) {
        pgn << '[' << name << " \"";
        for (const char c : oneField(value)) {
            if (c == '"' || c == '\\') pgn << '\\';
            pgn << c;
        }
        pgn << "\"]\n";
    };
    const std::string result = game.result == chess::Result::WhiteWins ? "1-0" : game.result == chess::Result::BlackWins ? "0-1" : "1/2-1/2";
    std::string date = game.date;
    std::replace(date.begin(), date.end(), '-', '.');
    tag("Event", "SwitChess");
    tag("Site", game.reference.empty() ? "Nintendo Switch" : "https://lichess.org/" + game.reference);
    tag("Date", date);
    tag("Round", "-");
    tag("White", players.white);
    tag("Black", players.black);
    tag("Result", result);
    if (players.whiteElo > 0) tag("WhiteElo", std::to_string(players.whiteElo));
    if (players.blackElo > 0) tag("BlackElo", std::to_string(players.blackElo));
    if (!game.eco.empty()) tag("ECO", game.eco);
    if (!game.opening.empty()) tag("Opening", game.opening);
    tag("TimeControl", game.kind == FinishedGame::Lichess ? "?" : game.seconds == 0 ? "-" : std::to_string(game.seconds) + (game.increment > 0 ? "+" + std::to_string(game.increment) : ""));
    tag("Termination", game.reason == chess::EndReason::Time ? "time forfeit" : "normal");
    if (game.chess960) tag("Variant", "Chess960");
    if (chess::positionKey(record.at(0)) != chess::positionKey(chess::initialPosition())) {
        tag("SetUp", "1");
        tag("FEN", chess::toFen(record.at(0)));
    }
    pgn << '\n';
    std::size_t column = 0;
    const auto word = [&](const std::string& text) {
        if (column > 0 && column + 1 + text.size() > 79) {
            pgn << '\n';
            column = 0;
        } else if (column > 0) {
            pgn << ' ';
            ++column;
        }
        pgn << text;
        column += text.size();
    };
    int number = record.at(0).fullmoveNumber;
    for (std::size_t i = 0; i < record.size(); ++i) {
        const bool white = record.at(i).sideToMove == Color::White;
        if (white) word(std::to_string(number) + ".");
        else if (i == 0) word(std::to_string(number) + "...");
        word(record.sans()[i]);
        if (!white) ++number;
    }
    word(result);
    pgn << "\n\n";
    return pgn.str();
}

std::string todayText() {
    const std::time_t now = std::time(nullptr);
    std::tm local{};
    if (const std::tm* found = std::localtime(&now)) local = *found;
    char text[16];
    std::strftime(text, sizeof text, "%Y-%m-%d", &local);
    return text;
}

int today() {
    // Le jour civil de la console, sans dépendre de l'heure ni du changement d'heure.
    int year = 1970, month = 1, day = 1;
    std::sscanf(todayText().c_str(), "%d-%d-%d", &year, &month, &day);
    year -= month <= 2;
    const int era = year / 400, inEra = year - era * 400;
    const int inYear = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
    return era * 146097 + inEra * 365 + inEra / 4 - inEra / 100 + inYear - 719468;
}

void History::load(const std::string& directory) {
    directory_ = directory;
    games_.clear();
    std::ifstream file(path());
    for (std::string line; std::getline(file, line);) {
        FinishedGame game;
        if (read(line, game)) games_.push_back(std::move(game));
    }
}

bool History::save() const {
    std::string all;
    for (const FinishedGame& game : games_) all += write(game);
    return replaceFile(path(), all);
}

int History::add(FinishedGame game) {
    if (game.moves.empty()) return 0;
    if (!game.reference.empty() && std::any_of(games_.begin(), games_.end(), [&](const FinishedGame& g) { return g.reference == game.reference; })) return 0;
    game.id = games_.empty() ? 1 : games_.back().id + 1;
    if (game.date.empty()) game.date = todayText();
    games_.push_back(game);
    if (games_.size() > Most) {
        games_.erase(games_.begin(), games_.begin() + static_cast<std::ptrdiff_t>(games_.size() - Most));
        save();
        return game.id;
    }
    // Une ligne ajoutée à la fin : rien à réécrire. La ligne vide isole une éventuelle ligne coupée.
    std::ofstream file(path(), std::ios::app | std::ios::binary);
    file << '\n' << write(game);
    return game.id;
}

void History::reviewed(int id, double white, double black) {
    for (FinishedGame& game : games_) {
        if (game.id != id) continue;
        if (std::abs(game.accuracy[0] - white) < 0.05 && std::abs(game.accuracy[1] - black) < 0.05) return;
        game.accuracy[0] = white;
        game.accuracy[1] = black;
        save();
        return;
    }
}

void History::remove(int id) {
    games_.erase(std::remove_if(games_.begin(), games_.end(), [&](const FinishedGame& game) { return game.id == id; }), games_.end());
    save();
}

const FinishedGame* History::find(int id) const {
    for (const FinishedGame& game : games_) if (game.id == id) return &game;
    return nullptr;
}

Statistics History::statistics() const {
    Statistics result;
    std::map<std::string, Tally> bots;
    std::map<std::pair<std::string, int>, Statistics::Opening> openings;
    std::vector<std::pair<int, double>> rated;
    for (const FinishedGame& game : games_) {
        if (game.sided && game.mine() >= 0) result.accuracy.push_back(game.mine());
        if (!game.sided || game.helped || game.kind == FinishedGame::Training || game.kind == FinishedGame::Hotseat) continue;
        const int points = game.points();
        result.all.add(points);
        if (game.kind == FinishedGame::Bot) {
            bots[game.opponent].add(points);
            rated.push_back({botByKey(game.opponent).elo, points / 2.0});
        }
        if (game.opening.empty()) continue;
        // « Sicilian Defense: Najdorf Variation » compte comme une sicilienne.
        const std::string family = game.opening.substr(0, game.opening.find(':'));
        Statistics::Opening& opening = openings[{family, static_cast<int>(game.human)}];
        if (opening.name.empty()) opening = {game.eco, family, game.human, {}};
        opening.tally.add(points);
    }
    if (rated.size() >= static_cast<std::size_t>(GamesForElo)) {
        if (rated.size() > 30) rated.erase(rated.begin(), rated.end() - 30);
        result.elo = performance(rated);
        result.eloGames = static_cast<int>(rated.size());
    }
    for (const auto& [key, tally] : bots) result.bots.push_back({key, tally});
    std::stable_sort(result.bots.begin(), result.bots.end(), [](const auto& a, const auto& b) { return a.tally.total() > b.tally.total(); });
    for (const auto& entry : openings) result.openings.push_back(entry.second);
    // Une seule partie gagnée ne vaut pas une ouverture jouée dix fois : on rapproche les petits nombres de la moyenne.
    const auto worth = [](const Tally& t) { return (t.won + t.drawn * 0.5 + 1) / (t.total() + 2); };
    std::stable_sort(result.openings.begin(), result.openings.end(), [&](const auto& a, const auto& b) { return worth(a.tally) > worth(b.tally); });
    return result;
}

std::string History::writePgn(const std::string& name, const std::string& text) const {
    std::error_code ignored;
    std::filesystem::create_directories(directory_ + "/pgn", ignored);
    return replaceFile(directory_ + "/pgn/" + name, text) ? "pgn/" + name : std::string{};
}
