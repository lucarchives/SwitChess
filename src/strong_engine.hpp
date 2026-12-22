#pragma once

#include "ai.hpp"

#include <atomic>
#include <optional>
#include <string>
#include <vector>

// Stockfish 11 (GPLv3, third_party/stockfish), appelé directement dans l'application.
namespace strong {

struct Request {
    chess::Position start = chess::initialPosition();
    std::vector<chess::Move> moves;  // joués depuis start : nécessaires aux répétitions
    long nodes = 0;
    int milliseconds = 0;
    int lines = 1;   // nombre de meilleurs coups évalués
    int elo = 0;     // 1350 à 2850 pour limiter sa force ; 0 : pleine puissance
};

// Bloque jusqu'à la fin : à appeler hors du fil d'affichage. Une seule recherche à la
// fois, les appels simultanés attendent leur tour. Vide si interrompu ou sans coup légal.
std::vector<chess::RootMove> analyse(const Request& request, const std::atomic<bool>* stop = nullptr);

void shutdown();

}  // namespace strong
