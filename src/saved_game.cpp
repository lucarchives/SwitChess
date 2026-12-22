#include "saved_game.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace {

SavedGame read(std::istream& file) {
    SavedGame game;
    GameSetup& setup = game.setup;
    std::string line, start, moves;
    bool complete = false;
    while (std::getline(file, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const std::size_t equal = line.find('=');
        if (equal == std::string::npos) continue;
        const std::string key = line.substr(0, equal), value = line.substr(equal + 1);
        const bool on = value == "1";
        if (key == "bot") setup.bot = on;
        else if (key == "noirs") setup.human = on ? chess::Color::Black : chess::Color::White;
        else if (key == "hasard") setup.randomSide = on;
        else if (key == "adversaire") setup.opponent = value;
        else if (key == "rotation") setup.autoRotate = on;
        else if (key == "manettes") setup.twoPads = on;
        else if (key == "entrainement") setup.training = on;
        else if (key == "secondes") setup.seconds = std::clamp(std::stoi(value), 0, 24 * 3600);
        else if (key == "increment") setup.increment = std::clamp(std::stoi(value), 0, 3600);
        else if (key == "chess960") setup.chess960 = on;
        else if (key == "numero") setup.startNumber = std::clamp(std::stoi(value), 0, 959);
        else if (key == "temps") {
            std::istringstream times(value);
            if (!(times >> game.left[0] >> game.left[1])) throw std::invalid_argument("temps");
        }
        else if (key == "ordre") game.order = std::max(0, std::stoi(value));
        else if (key == "aide") game.helped = on;
        else if (key == "depart") start = value;
        else if (key == "coups") moves = value;
        else if (key == "fin") complete = true;
    }
    if (!complete) throw std::invalid_argument("fichier coupé");
    setup.start = setup.chess960 ? chess::chess960Position(setup.startNumber) : chess::positionFromFen(start);
    game.record = GameRecord(setup.start);
    std::istringstream list(moves);
    for (std::string uci; list >> uci;) {
        const auto move = chess::parseUci(uci);
        const std::vector<chess::Move> legal = chess::legalMoves(game.record.last());
        const auto found = move ? std::find(legal.begin(), legal.end(), *move) : legal.end();
        if (found == legal.end()) throw std::invalid_argument("coup illégal");
        game.record.play(*found);
    }
    if (game.record.size() == 0 || game.record.status().result != chess::Result::Ongoing) throw std::invalid_argument("rien à reprendre");
    if (setup.seconds > 0 && std::min(game.left[0], game.left[1]) <= 0) throw std::invalid_argument("temps écoulé");
    return game;
}

}  // namespace

std::string SavedGames::path(int slot) const {
    static const char* names[Count] = {"partie_bot", "partie_a_deux", "partie_entrainement"};
    return directory_ + "/" + names[slot] + ".txt";
}

void SavedGames::load(const std::string& directory) {
    directory_ = directory;
    for (int slot = 0; slot < Count; ++slot) {
        games_[slot].reset();
        std::ifstream file(path(slot));
        if (!file) continue;
        try {
            SavedGame game = read(file);
            if (slotOf(game.setup) == slot) games_[slot] = std::move(game);
        } catch (const std::exception&) {
            // Fichier abîmé : pas de partie à reprendre.
        }
    }
}

const SavedGame* SavedGames::latest() const {
    const SavedGame* found = nullptr;
    for (const auto& game : games_) if (game && (found == nullptr || game->order > found->order)) found = &*game;
    return found;
}

void SavedGames::keep(SavedGame game) {
    const SavedGame* previous = latest();
    game.order = previous == nullptr ? 1 : previous->order + 1;
    const GameSetup& setup = game.setup;
    const int slot = slotOf(setup);
    games_[slot] = game;
    const std::string temporary = path(slot) + ".tmp";
    {
        std::ofstream file(temporary, std::ios::trunc);
        file << "bot=" << setup.bot << "\nnoirs=" << (setup.human == chess::Color::Black) << "\nhasard=" << setup.randomSide
             << "\nadversaire=" << setup.opponent << "\nrotation=" << setup.autoRotate << "\nmanettes=" << setup.twoPads
             << "\nentrainement=" << setup.training << "\nsecondes=" << setup.seconds << "\nincrement=" << setup.increment
             << "\nchess960=" << setup.chess960 << "\nnumero=" << setup.startNumber
             << "\ntemps=" << game.left[0] << ' ' << game.left[1] << "\nordre=" << game.order << "\naide=" << game.helped
             << "\ndepart=" << chess::toFen(setup.start) << "\ncoups=";
        for (const chess::Move& move : game.record.moves()) file << chess::toUci(move) << ' ';
        file << "\nfin=1\n";
        file.flush();
        if (!file) return;
    }
    std::error_code error;
    std::filesystem::remove(path(slot), error);  // FAT32 : rename n'écrase pas toujours
    std::filesystem::rename(temporary, path(slot), error);
}

void SavedGames::forget(Slot slot) {
    if (!games_[slot]) return;
    games_[slot].reset();
    std::error_code error;
    std::filesystem::remove(path(slot), error);
}
