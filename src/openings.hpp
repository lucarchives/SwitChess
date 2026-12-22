#pragma once

#include "chess.hpp"

#include <cstdint>
#include <optional>
#include <random>
#include <string>
#include <unordered_map>
#include <vector>

struct Opening {
    std::string eco;
    std::string name;  // nom d'origine, en anglais
    std::vector<chess::Move> moves;
};

struct Continuation {
    chess::Move move;
    int lines = 0;             // nombre de variantes répertoriées qui passent par ce coup
    const Opening* opening = nullptr;  // ouverture nommée atteinte, si elle existe
};

class OpeningBook {
public:
    // Fichier produit par tools/build_openings : "eco \t nom \t coups uci".
    bool load(const std::string& path, std::string& error);

    std::size_t size() const { return openings_.size(); }
    const std::vector<Opening>& openings() const { return openings_; }
    const Opening* find(const chess::Position& position) const;
    std::vector<Continuation> continuations(const chess::Position& position) const;
    std::optional<chess::Move> pick(const chess::Position& position,
                                    std::mt19937& random) const;

private:
    struct Node {
        int opening = -1;
        std::vector<std::pair<chess::Move, int>> next;
    };
    std::vector<Opening> openings_;
    std::unordered_map<std::string, Node> nodes_;
};

std::string openingName(const std::string& name);

// Ouvertures proposées à l'apprentissage.
struct Lesson {
    const char* name;
    const char* eco;
    chess::Color side;
    const char* level;
    const char* line;  // SAN
    const char* idea;
    std::vector<const char*> notes;  // une explication par coup de la ligne
    const char* plan;  // que faire une fois la ligne jouée
    const char* trap;  // l'erreur à éviter
};
const std::vector<Lesson>& openingLessons();
const Lesson* lessonNamed(const std::string& name);

// Une personnalité des échecs et l'ouverture qui lui est associée.
struct FamousPlayer {
    const char* key;      // son portrait et son style de jeu, voir bots.cpp
    const char* name;
    const char* opening;  // nom d'une leçon
    const char* story;
};
const std::vector<FamousPlayer>& famousPlayers();
