#pragma once

#include "chess.hpp"

#include <array>
#include <atomic>
#include <cstdint>
#include <vector>

namespace chess {

// Poids de l'évaluation, en pourcentage : c'est ce qui donne son caractère à un bot.
struct Style {
    int attack = 100;    // pièces braquées sur le roi adverse
    int safety = 100;    // abri de son propre roi
    int mobility = 100;
    int pawns = 100;     // structure et pions passés
    int trades = 0;      // centipions gagnés par pièce échangée ; négatif : garde les pièces
    int knights = 0;     // attachement aux cavaliers, en centipions
};

struct Limits {
    int depth = 4;
    long nodes = 0;         // 0 : illimité
    int milliseconds = 0;   // 0 : illimité
    int window = 0;         // les coups à moins de window du meilleur ont une note exacte
};

struct RootMove {
    Move move;
    int score = 0;  // centipions, du point de vue du joueur au trait
};

struct Analysis {
    std::vector<RootMove> moves;  // du meilleur au moins bon ; vide si interrompu ou sans coup
    int depth = 0;
    long nodes = 0;
};

constexpr int MateScore = 30000;
constexpr bool isMate(int score) { return score > MateScore - 500 || score < 500 - MateScore; }
// Nombre de coups avant le mat, positif si le joueur au trait mate.
constexpr int mateIn(int score) {
    return score > 0 ? (MateScore - score + 1) / 2 : -((MateScore + score + 1) / 2);
}

int pieceValue(PieceType type);
std::uint64_t positionHash(const Position& position);
int evaluate(const Position& position, const Style& white, const Style& black);
// Gain matériel de la meilleure suite de prises commençant par move.
int exchangeValue(const Position& position, const Move& move);

class Engine {
public:
    explicit Engine(int tableBits = 16);

    // Styles des deux camps : un bot suppose que son adversaire joue sans style particulier.
    void setStyles(const Style& white, const Style& black);
    // Positions déjà jouées, pour reconnaître les répétitions.
    void setHistory(std::vector<std::uint64_t> history) { history_ = std::move(history); }
    Analysis analyse(const Position& position, const Limits& limits,
                     const std::atomic<bool>* stop = nullptr, const Move* excluded = nullptr);

private:
    struct Entry {
        std::uint32_t key = 0;
        std::int16_t score = 0;
        std::uint8_t from = 0, to = 0;
        std::uint8_t promotion = 0;
        std::int8_t depth = -1;
        std::uint8_t bound = 0;
    };
    static constexpr int MaxPly = 64;

    int search(int depth, int alpha, int beta, int ply, bool allowNull);
    int quiescence(int alpha, int beta, int ply, int remaining);
    void order(std::vector<Move>& moves, std::vector<int>& scores, const Move& first, int ply) const;
    bool expired();

    std::vector<Entry> table_;
    std::vector<std::uint64_t> history_, path_;
    std::array<std::vector<Move>, MaxPly + 16> moves_;
    std::array<std::vector<int>, MaxPly + 16> scores_;
    std::array<std::array<Move, 2>, MaxPly + 16> killers_;
    std::array<std::array<int, 64 * 64>, 2> quiet_{};
    Position position_;
    Style white_, black_;
    Limits limits_;
    const std::atomic<bool>* stop_ = nullptr;
    long nodes_ = 0;
    std::int64_t deadline_ = 0;
    bool aborted_ = false;
};

}  // namespace chess
