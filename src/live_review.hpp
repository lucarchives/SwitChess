#pragma once

#include "review.hpp"

// Bilan d'une partie en cours : analyse chaque position dès qu'elle est jouée, avec Stockfish,
// sans bloquer l'affichage. Le jugement des coups est celui du bilan final.
class LiveReview {
public:
    static constexpr int Lines = 3;

    ~LiveReview() { cancel(); }

    // À appeler à chaque image. threat : chercher aussi ce que l'adversaire du joueur au trait menace.
    void update(const GameRecord& record, const OpeningBook& book, bool threat);
    bool busy() const { return worker_.joinable(); }

    // Vides tant que l'analyse n'est pas arrivée jusque-là.
    const ReviewedMove* move(std::size_t index) const { return index < verdict_.moves.size() ? &verdict_.moves[index] : nullptr; }
    const Evaluation* position(std::size_t ply) const;
    const SideReview& side(chess::Color color) const { return verdict_.sides[static_cast<int>(color)]; }
    // Coup que l'adversaire jouerait si le joueur au trait passait son tour, s'il fait vraiment mal.
    std::optional<chess::RootMove> threat(std::size_t ply) const;
    bool threatKnown(std::size_t ply) const { return ply < slots_.size() && slots_[ply].threat.has_value(); }

private:
    struct Slot {
        std::optional<Evaluation> evaluation, threat;
    };
    void start(std::size_t ply, bool threat);
    void cancel();
    void refresh(const OpeningBook& book);

    GameRecord record_;
    std::vector<Slot> slots_ = std::vector<Slot>(1);
    Verdict verdict_;
    std::size_t job_ = 0;
    bool jobIsThreat_ = false;
    Evaluation result_;
    std::thread worker_;
    std::atomic<bool> stop_{false}, done_{false};
};

// Même position, l'autre camp au trait.
chess::Position passed(const chess::Position& position);
// Cases des pièces que by peut prendre en gagnant du matériel.
std::vector<int> attackedPieces(const chess::Position& position, chess::Color by);
