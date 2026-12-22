#pragma once

#include "chess.hpp"
#include "settings.hpp"

#include <SDL.h>

#include <string>
#include <vector>

// Parcours de problèmes : 10 rangs de 10 niveaux de 5 problèmes.
constexpr int RankCount = 10, LevelsPerRank = 10, LevelCount = RankCount * LevelsPerRank;
constexpr int PuzzlesPerLevel = 5;

struct Rank {
    const char* name;
    SDL_Color color;
    const char* icon;  // assets/images/rangs
};
const std::vector<Rank>& ranks();

int levelRating(int level);          // difficulté visée, croissante
std::string levelName(int level);    // « Bronze, niveau 3 »
bool levelOpen(const Settings& settings, int level);
int currentLevel(const Settings& settings);  // premier niveau ouvert sans étoile
int totalStars(const Settings& settings);
int starsFor(int firstTry);          // 5 réussis : 3 étoiles, 4 : 2, 3 : 1, sinon 0
