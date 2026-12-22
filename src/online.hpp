#pragma once

#include "game_record.hpp"
#include "json.hpp"

#include <cstdint>
#include <string>
#include <vector>

class App;

// Partie Lichess reconstruite à partir des événements de la Board API.
struct OnlineGame {
    std::string id;
    GameRecord record;
    chess::Color side = chess::Color::White;
    std::string player, opponent;
    std::string playerInfo, opponentInfo;
    std::string status, winner;
    long whiteMs = -1, blackMs = -1;
    std::uint32_t clockAt = 0;
    bool synced = false, finished = false, pending = false;
    bool opponentOffersDraw = false, opponentGone = false, offerDraw = false;

    // Applique un événement gameFull ou gameState.
    bool sync(const lichess::JsonValue& event, bool full, std::uint32_t now, std::string& error);
    // Abandonne un coup local refusé par le serveur.
    void rollback();
    bool clockRunning() const { return synced && !finished && moveCount >= 2; }
    long remaining(chess::Color color, std::uint32_t now) const;
    std::string endMessage() const;

private:
    bool rebuild(const std::string& moves, std::string& error);
    std::string initialFen_, moves_;
    std::size_t moveCount = 0;
};

class Online {
public:
    struct Listed {
        std::string id, opponent;
        bool myTurn = false;
    };
    void process(App& app);
    void open(App& app, const std::string& id);
    void leave(App& app);
    void archive(App& app) const;  // range la partie finie dans l'historique

    OnlineGame game;
    std::vector<Listed> games;
    std::string notice;
    bool expecting = false;  // une recherche ou un défi est en cours : ouvrir la partie dès son début
};

std::string clockText(long milliseconds);
