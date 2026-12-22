#pragma once

#include "ai.hpp"
#include "game_record.hpp"

#include <array>
#include <atomic>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <vector>

class OpeningBook;

// Ordre d'affichage du bilan.
enum class Quality { Brilliant, Great, Best, Excellent, Good, Theory, Inaccuracy, Mistake, Miss, Blunder, Forced };
constexpr int QualityCount = 11;

struct QualityInfo {
    const char* key;   // image du badge
    const char* name;
    const char* sentence;  // « Cf3 est ... »
    unsigned char r, g, b;
};
const QualityInfo& qualityInfo(Quality quality);
inline bool isError(Quality quality) {
    return quality == Quality::Inaccuracy || quality == Quality::Mistake || quality == Quality::Miss || quality == Quality::Blunder;
}

struct ReviewedMove {
    Quality quality = Quality::Good;
    int before = 0, after = 0;    // centipions, vus des Blancs
    double loss = 0;              // points de chances de gain perdus, de 0 à 100
    double accuracy = 100;
    std::optional<chess::Move> best;
    std::string comment;
};

struct SideReview {
    double accuracy = 0;
    std::array<int, QualityCount> count{};
    std::array<double, 3> phase{-1, -1, -1};  // ouverture, milieu, finale ; -1 : sans coup
};

// Chances de gain en pourcentage pour une évaluation en centipions.
double winChance(int score);
std::string scoreText(int score);  // "+1.4", "M3"

// Ce que pense Stockfish d'une position.
struct Evaluation {
    int score = 0;  // vu des Blancs
    std::optional<chess::Move> best;
    int second = 0;       // deuxième meilleur coup, vu du joueur au trait
    bool hasSecond = false;
    std::vector<chess::RootMove> lines;  // meilleurs coups, vus du joueur au trait
};
// Bloque jusqu'à la fin de l'analyse.
Evaluation evaluate(const GameRecord& record, std::size_t ply, long nodes, int milliseconds, int lines,
                    const std::atomic<bool>* stop);

struct Verdict {
    std::vector<ReviewedMove> moves;
    SideReview sides[2];
    std::vector<Evaluation> evaluations;  // corrigées par la suite de la partie
};
// Juge les premiers coups de la partie : un de moins que d'évaluations.
Verdict judge(const GameRecord& record, const OpeningBook& book, std::vector<Evaluation> evaluations);

// Analyse une partie terminée en arrière-plan, avec Stockfish.
class GameReview {
public:
    // book doit rester valide aussi longtemps que le bilan.
    GameReview(const GameRecord& record, const OpeningBook& book, long nodes = 120000);
    ~GameReview();

    float progress() const;
    // À appeler depuis l'affichage ; true une fois le bilan disponible.
    bool ready();
    const std::vector<ReviewedMove>& moves() const { return verdict_.moves; }
    const SideReview& side(chess::Color color) const { return verdict_.sides[static_cast<int>(color)]; }
    // Évaluation vue des Blancs après ply demi-coups.
    int scoreAt(std::size_t ply) const { return verdict_.evaluations[ply].score; }
    const Verdict& verdict() const { return verdict_; }
    std::size_t plies() const { return record_.size(); }
    const GameRecord& record() const { return record_; }

private:
    void work();

    GameRecord record_;
    const OpeningBook& book_;
    long nodes_;
    std::vector<Evaluation> evaluations_;
    Verdict verdict_;
    std::atomic<std::size_t> done_{0};
    std::atomic<bool> stop_{false};
    std::thread worker_;
    bool finished_ = false;
};
