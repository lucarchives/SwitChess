#pragma once

#include "game_record.hpp"

#include <vector>

// Une partie célèbre d'un grand joueur, à revivre ou à deviner.
struct FamousGame {
    struct Note {
        int ply;           // après ce demi-coup
        const char* text;
    };
    const char* player;    // clé de famousPlayers()
    const char* opponent;
    const char* event;     // lieu et année
    chess::Color side;     // camp du grand joueur
    int from;              // demi-coups joués avant le premier à deviner
    const char* line;      // SAN
    const char* story;
    std::vector<Note> notes;  // la dernière conclut la partie

    const char* noteAt(int ply) const {
        for (const Note& note : notes) if (note.ply == ply) return note.text;
        return nullptr;
    }
};
const std::vector<FamousGame>& famousGames();
const FamousGame* famousGameOf(const std::string& player);
