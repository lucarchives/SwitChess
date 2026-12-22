#pragma once

#include "screens.hpp"

#include <array>
#include <optional>

// Partie locale quittée avant la fin.
struct SavedGame {
    GameSetup setup;
    GameRecord record;
    long left[2] = {0, 0};  // temps restant, blancs puis noirs
    bool helped = false;    // un coup a été annulé
    int order = 0;          // la plus grande est la dernière jouée
};

// Une partie en attente par mode, écrite à chaque coup : elle survit aussi à la fermeture de l'application.
class SavedGames {
public:
    enum Slot { Bot, Hotseat, Training, Count };
    static Slot slotOf(const GameSetup& setup) { return setup.training ? Training : setup.bot ? Bot : Hotseat; }

    void load(const std::string& directory);  // un fichier illisible est ignoré
    const std::optional<SavedGame>& at(Slot slot) const { return games_[slot]; }
    const SavedGame* latest() const;  // la dernière jouée, tous modes confondus
    void keep(SavedGame game);
    void forget(Slot slot);

private:
    std::string path(int slot) const;

    std::string directory_;
    std::array<std::optional<SavedGame>, Count> games_;
};
