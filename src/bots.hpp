#pragma once

#include "ai.hpp"

#include <optional>
#include <random>
#include <set>
#include <string>
#include <vector>

class OpeningBook;

// Un adversaire : force, caractère, répertoire et répliques.
struct BotProfile {
    const char* key;     // aussi le nom de son portrait
    const char* name;
    int elo;             // indicatif, voir tools/bot_match.cpp
    const char* title;
    const char* description;
    int traits[4];       // attaque, défense, tactique, stratégie : 1 à 5
    chess::Style style;
    int depth;           // 0 : joué par Stockfish, limité à elo (pleine puissance au-delà de 2850)
    long nodes;
    int noise;           // écart-type de l'erreur d'appréciation, en centipions
    // Penchants appliqués au choix final, en centipions.
    int greed;           // prises
    int queen;           // sorties de dame précoces
    int storm;           // poussées de pions
    int checks;
    int bookPlies;       // demi-coups joués avec le livre général après son répertoire
    std::vector<const char*> white;   // lignes en SAN
    std::vector<const char*> black;
    const char* hello;
    const char* capture;
    const char* check;
    const char* wins;
    const char* loses;
    bool styled = false;  // au niveau Stockfish : départage les meilleurs coups selon son style
};

constexpr int BotsPerTier = 3;
const std::vector<BotProfile>& bots();
const std::vector<const char*>& botTiers();
// Les grands joueurs, chacun à quatre forces : « tal@1600 ». Même ordre que famousPlayers().
constexpr int PlayerLevels[4] = {1200, 1600, 2000, 2600};
std::string playerKey(const std::string& player, int level);
bool isPlayerKey(const std::string& key);
const std::vector<BotProfile>& players();  // quatre à la suite par joueur
// Bots battus, sans compter les grands joueurs.
std::size_t beatenCount(const std::set<std::string>& beaten);
const BotProfile& botByKey(const std::string& key);  // le premier si la clé est inconnue

// Coup du répertoire personnel, s'il suit la partie depuis la position initiale.
std::optional<chess::Move> repertoireMove(const BotProfile& bot, const std::vector<chess::Move>& played,
                                          std::mt19937& random);
// Partie en cours : position de départ et coups joués.
struct BotGame {
    chess::Position start, current;
    std::vector<chess::Move> moves;
};

// Coup calculé : analyse, puis erreurs et penchants du bot.
std::optional<chess::Move> botMove(chess::Engine& engine, const BotProfile& bot, const BotGame& game,
                                   std::mt19937& random, int milliseconds, const std::atomic<bool>* stop);
