#pragma once

#include "http_client.hpp"
#include "puzzles.hpp"

#include <optional>
#include <string>
#include <vector>

// Accès à la Published-Data API de chess.com : publique, sans compte et en
// lecture seule. Elle ne permet ni de jouer un coup ni de se connecter.
namespace chesscom {

struct Rating {
    std::string name;
    int last = 0;
    int best = 0;
    int win = 0, loss = 0, draw = 0;
};

struct Profile {
    std::string username;
    std::string name;
    std::string title;
    std::string country;  // code ISO
    int followers = 0;
    std::vector<Rating> ratings;
};

struct Game {
    std::string white, black;
    int whiteRating = 0, blackRating = 0;
    std::string whiteResult, blackResult;
    std::string timeClass, timeControl;
    long long endTime = 0;
    std::string pgn;
    bool ongoing = false;

    // 1 victoire, 0 nulle, -1 défaite, du point de vue du joueur.
    int score(const std::string& username) const;
    bool playedWhite(const std::string& username) const;
};

struct Month {
    int year = 0, month = 0;
};

// Analyse des réponses, séparée du réseau pour être testable.
bool parseProfile(const std::string& json, Profile& profile);
std::vector<Rating> parseStats(const std::string& json);
std::vector<Month> parseArchives(const std::string& json);
// Les variantes (Chess960, bughouse...) sont ignorées et comptées dans skipped.
bool parseGames(const std::string& json, std::vector<Game>& games, int& skipped);
bool parsePuzzle(const std::string& json, Puzzle& puzzle);

std::string normalizeUsername(const std::string& input);  // vide si invalide
bool sameUser(const std::string& a, const std::string& b);
std::string resultText(const std::string& code);
std::string timeText(const Game& game);
std::string dateText(long long timestamp);
std::string monthText(const Month& month);

class Client {
public:
    explicit Client(HttpClient& http) : http_(http) {}

    void open(const std::string& username);
    void close();
    void loadMonth(int index);   // index dans months()
    void loadOngoing();
    void requestPuzzle(bool daily);
    std::optional<Puzzle> takePuzzle();
    void cancelPuzzle() { http_.cancelAll(); loading_ = false; puzzle_.reset(); }

    bool loading() const { return loading_; }
    const std::string& error() const { return error_; }
    const std::optional<Profile>& profile() const { return profile_; }
    const std::vector<Month>& months() const { return months_; }
    int month() const { return month_; }           // -1 : parties en cours
    const std::vector<Game>& games() const { return games_; }
    int skipped() const { return skipped_; }

private:
    void fetch(const std::string& path, HttpClient::Callback onSuccess);
    void loadGames(const std::string& path);

    HttpClient& http_;
    std::string username_;
    std::optional<Profile> profile_;
    std::vector<Month> months_;
    std::vector<Game> games_;
    std::optional<Puzzle> puzzle_;
    std::string error_;
    int month_ = -1;
    int skipped_ = 0;
    bool loading_ = false;
};

}  // namespace chesscom
