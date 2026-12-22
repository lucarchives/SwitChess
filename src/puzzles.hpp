#pragma once

#include "chess.hpp"

#include <random>
#include <string>
#include <unordered_set>
#include <vector>

struct Puzzle {
    std::string id;
    chess::Position start;
    std::vector<chess::Move> moves;
    int rating = 0;            // 0 : non classé
    std::string themes;        // séparés par des espaces
    std::string title;         // titre chess.com, vide pour la base locale
    bool opponentFirst = false;  // le premier coup est joué par l'adversaire

    bool hasTheme(const std::string& theme) const;
};

struct PuzzleTheme {
    const char* key;
    const char* name;
    const char* description;
};
const std::vector<PuzzleTheme>& puzzleThemes();

class PuzzleSet {
public:
    bool load(const std::string& path, std::string& error);
    std::size_t size() const { return lines_.size(); }
    // Lit le problème d'indice donné ; false si la ligne est invalide.
    bool read(std::size_t index, Puzzle& puzzle) const;
    // Choisit un problème du thème (vide = tous) proche du niveau, non résolu si possible.
    bool pick(const std::string& theme, int rating,
              const std::unordered_set<std::string>& solved,
              std::mt19937& random, Puzzle& puzzle) const;

private:
    struct Line {
        std::string text;
        std::string id;
        std::string themes;
        int rating;
    };
    std::vector<Line> lines_;
};

// Variation de classement après un problème (Elo, K = 32).
int ratingChange(int player, int puzzle, bool solved);
