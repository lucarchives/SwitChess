#include "puzzle_path.hpp"
#include "lang.hpp"

#include <algorithm>

const std::vector<Rank>& ranks() {
    static const std::vector<Rank> list = {
        {"Bois", {188, 134, 84, 255}, "bois"},          {"Pierre", {140, 133, 124, 255}, "pierre"},
        {"Bronze", {214, 138, 78, 255}, "bronze"},      {"Argent", {168, 184, 202, 255}, "argent"},
        {"Or", {244, 196, 72, 255}, "or"},              {"Platine", {130, 210, 206, 255}, "platine"},
        {"Émeraude", {86, 200, 122, 255}, "emeraude"},  {"Rubis", {236, 92, 110, 255}, "rubis"},
        {"Diamant", {112, 184, 255, 255}, "diamant"},   {"Légende", {186, 128, 255, 255}, "legende"},
    };
    return list;
}

int levelRating(int level) { return 550 + level * 20; }

std::string levelName(int level) {
    return say("{0}, niveau {1}", {ranks()[level / LevelsPerRank].name, std::to_string(level % LevelsPerRank + 1)});
}

bool levelOpen(const Settings& settings, int level) {
    if (level == 0 || settings.levelStars(level - 1) > 0 || settings.levelStars(level) > 0) return true;
    // Un bon joueur n'a pas à repartir du premier rang : le début des rangs à sa portée est ouvert.
    return level % LevelsPerRank == 0 && settings.puzzlesSolved >= 10 && levelRating(level) + 100 <= settings.puzzleRating;
}

int currentLevel(const Settings& settings) {
    int last = 0;
    for (int level = 0; level < LevelCount; ++level) if (settings.levelStars(level) > 0) last = std::min(level + 1, LevelCount - 1);
    return last;
}

int totalStars(const Settings& settings) {
    int total = 0;
    for (int level = 0; level < LevelCount; ++level) total += settings.levelStars(level);
    return total;
}

int starsFor(int firstTry) { return std::clamp(firstTry - 2, 0, 3); }
