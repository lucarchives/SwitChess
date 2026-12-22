#pragma once

#include "game_record.hpp"

#include <optional>
#include <string>
#include <vector>

// Une partie finie, telle que rangée dans l'historique.
struct FinishedGame {
    enum Kind { Bot, Hotseat, Training, Lichess, KindCount };
    int id = 0;
    std::string date;      // AAAA-MM-JJ
    Kind kind = Bot;
    std::string opponent;  // clé du bot, ou pseudo Lichess ; vide à deux
    bool sided = true;     // false : une même personne tient les deux camps, ou deux joueurs sur la console
    chess::Color human = chess::Color::White;
    int seconds = 0, increment = 0;
    bool chess960 = false;
    int startNumber = 0;
    std::string start;     // FEN de départ
    chess::Result result = chess::Result::Draw;
    chess::EndReason reason = chess::EndReason::None;
    bool helped = false;   // coup annulé ou aides : ne compte pas dans les statistiques
    double accuracy[2] = {-1, -1};  // blancs, noirs ; -1 tant que le bilan n'est pas fait
    std::string eco, opening;       // nom d'origine, en anglais
    std::string moves;     // coups UCI séparés par des espaces
    std::string reference; // identifiant Lichess, pour ne pas ranger deux fois la même partie

    bool reviewed() const { return accuracy[0] >= 0 || accuracy[1] >= 0; }
    int plies() const;
    // Points de la personne : 2 gagné, 1 nul, 0 perdu.
    int points() const;
    double mine() const { return accuracy[static_cast<int>(human)]; }
};

// Lève une exception si un coup est illégal.
GameRecord recordOf(const FinishedGame& game);
chess::GameStatus statusOf(const FinishedGame& game);
struct PgnPlayers { std::string white, black; int whiteElo = 0, blackElo = 0; };
std::string toPgn(const FinishedGame& game, const PgnPlayers& players);

std::string todayText();  // AAAA-MM-JJ, selon l'horloge de la console
int today();              // numéro du jour, pour compter les intervalles

struct Tally {
    int won = 0, drawn = 0, lost = 0;
    int total() const { return won + drawn + lost; }
    int percent() const { return total() == 0 ? 0 : (won * 100 + drawn * 50) / total(); }
    void add(int points) { ++(points == 2 ? won : points == 1 ? drawn : lost); }
};

struct Statistics {
    Tally all;
    int elo = 0;       // 0 : pas encore assez de parties
    int eloGames = 0;  // parties prises en compte
    std::vector<double> accuracy;  // de la plus ancienne à la plus récente
    struct Bot { std::string key; Tally tally; };
    std::vector<Bot> bots;         // le plus joué d'abord
    struct Opening { std::string eco, name; chess::Color color; Tally tally; };
    std::vector<Opening> openings; // la plus réussie d'abord
};
constexpr int GamesForElo = 3;

class History {
public:
    static constexpr std::size_t Most = 1000;

    void load(const std::string& directory);
    int add(FinishedGame game);  // renvoie son numéro ; 0 si elle est déjà rangée
    void reviewed(int id, double white, double black);
    void remove(int id);
    const std::vector<FinishedGame>& games() const { return games_; }  // de la plus ancienne à la plus récente
    const FinishedGame* find(int id) const;
    Statistics statistics() const;

    // Écrit dans le dossier pgn ; renvoie le nom du fichier, ou une chaîne vide en cas d'échec.
    std::string writePgn(const std::string& name, const std::string& text) const;

private:
    bool save() const;
    std::string path() const { return directory_ + "/historique.txt"; }

    std::string directory_;
    std::vector<FinishedGame> games_;
};
