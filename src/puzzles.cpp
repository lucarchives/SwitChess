#include "puzzles.hpp"
#include "notation.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace {

bool containsWord(const std::string& words, const std::string& word) {
    return (" " + words + " ").find(" " + word + " ") != std::string::npos;
}

}  // namespace

bool Puzzle::hasTheme(const std::string& theme) const {
    return containsWord(themes, theme);
}

const std::vector<PuzzleTheme>& puzzleThemes() {
    static const std::vector<PuzzleTheme> themes = {
        {"", "Entraînement adapté", "Tous les thèmes, à votre niveau"},
        {"mateIn1", "Mat en 1", "Un seul coup suffit"},
        {"mateIn2", "Mat en 2", "Deux coups pour mater"},
        {"mateIn3", "Mat en 3", "Calculez plus loin"},
        {"fork", "Fourchette", "Attaquer deux cibles à la fois"},
        {"pin", "Clouage", "Une pièce ne peut plus bouger"},
        {"skewer", "Enfilade", "La pièce importante doit s'écarter"},
        {"discoveredAttack", "Attaque à la découverte", "Démasquer une menace"},
        {"sacrifice", "Sacrifice", "Donner pour mieux recevoir"},
        {"deflection", "Déviation", "Éloigner un défenseur"},
        {"hangingPiece", "Pièce en prise", "Punir une pièce non défendue"},
        {"backRankMate", "Mat du couloir", "Profiter de la dernière rangée"},
        {"promotion", "Promotion", "Pousser le pion jusqu'au bout"},
        {"pawnEndgame", "Finale de pions", "Roi, opposition et tempo"},
        {"rookEndgame", "Finale de tours", "La finale la plus fréquente"},
        {"endgame", "Toutes les finales", "Peu de pièces, beaucoup de précision"},
    };
    return themes;
}

bool PuzzleSet::load(const std::string& path, std::string& error) {
    lines_.clear();
    std::ifstream file(path);
    std::string line;
    while (std::getline(file, line)) {
        const std::size_t id = line.find('|');
        const std::size_t themes = line.rfind('|');
        if (id == std::string::npos || themes == id) continue;
        const std::size_t rating = line.rfind('|', themes - 1);
        if (rating == std::string::npos || rating == id) continue;
        Line item;
        item.id = line.substr(0, id);
        item.themes = line.substr(themes + 1);
        item.rating = std::atoi(line.c_str() + rating + 1);
        item.text = line.substr(id + 1, rating - id - 1);
        lines_.push_back(std::move(item));
    }
    if (lines_.empty()) error = "Fichier de problèmes introuvable ou vide";
    return !lines_.empty();
}

bool PuzzleSet::read(std::size_t index, Puzzle& puzzle) const {
    if (index >= lines_.size()) return false;
    const Line& line = lines_[index];
    puzzle = Puzzle{};
    puzzle.id = line.id;
    puzzle.themes = line.themes;
    puzzle.rating = line.rating;
    puzzle.opponentFirst = true;
    const std::size_t bar = line.text.find('|');
    if (bar == std::string::npos) return false;
    try {
        puzzle.start = chess::positionFromFen(line.text.substr(0, bar));
    } catch (const std::exception&) {
        return false;
    }
    chess::Position position = puzzle.start;
    std::istringstream moves(line.text.substr(bar + 1));
    std::string uci;
    while (moves >> uci) {
        const auto move = chess::parseUci(uci);
        if (!move || !chess::isLegal(position, *move)) return false;
        chess::Undo undo;
        chess::makeMove(position, *move, undo);
        puzzle.moves.push_back(*move);
    }
    return puzzle.moves.size() >= 2;
}

bool PuzzleSet::pick(const std::string& theme, int rating,
                     const std::unordered_set<std::string>& solved,
                     std::mt19937& random, Puzzle& puzzle) const {
    // D'abord les problèmes nouveaux et proches, puis on élargit.
    for (const bool allowSolved : {false, true}) {
        for (const int window : {100, 250, 600, 4000}) {
            std::vector<std::size_t> candidates;
            for (std::size_t i = 0; i < lines_.size(); ++i) {
                const Line& line = lines_[i];
                if (std::abs(line.rating - rating) > window ||
                    (!theme.empty() && !containsWord(line.themes, theme)) ||
                    (!allowSolved && solved.count(line.id) != 0)) continue;
                candidates.push_back(i);
            }
            std::shuffle(candidates.begin(), candidates.end(), random);
            for (const std::size_t index : candidates) {
                if (read(index, puzzle)) return true;
            }
        }
    }
    return false;
}

int ratingChange(int player, int puzzle, bool solved) {
    const double expected = 1.0 / (1.0 + std::pow(10.0, (puzzle - player) / 400.0));
    const int change = static_cast<int>(std::lround(32.0 * ((solved ? 1.0 : 0.0) - expected)));
    return solved ? std::max(1, change) : std::min(-1, change);
}
