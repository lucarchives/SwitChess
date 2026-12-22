#pragma once

#include "chess.hpp"

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace chess {

std::string toSan(const Position& position, const Move& move);
std::optional<Move> parseSan(const Position& position, std::string san);
std::string toUci(const Move& move);
std::string toFen(const Position& position);
// Analyse syntaxique seulement : la légalité reste à vérifier.
std::optional<Move> parseUci(const std::string& uci);
bool isLegal(const Position& position, const Move& move);
bool isCapture(const Position& position, const Move& move);
// Remplace les initiales anglaises (KQRBN) par les françaises (RDTFC).

struct PgnGame {
    std::map<std::string, std::string> tags;
    Position start = initialPosition();
    std::vector<Move> moves;
    bool valid = true;  // false : un coup n'a pas pu être lu, la suite est ignorée

    std::string tag(const std::string& name) const;
};

PgnGame parsePgn(const std::string& text);

}  // namespace chess
