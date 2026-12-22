#include "openings.hpp"
#include "lang.hpp"
#include "notation.hpp"

#include <algorithm>
#include <fstream>
#include <sstream>

bool OpeningBook::load(const std::string& path, std::string& error) {
    openings_.clear();
    nodes_.clear();
    std::ifstream file(path);
    if (!file) {
        error = "Fichier d'ouvertures introuvable";
        return false;
    }
    openings_.reserve(4000);
    nodes_.reserve(16000);
    std::string line;
    while (std::getline(file, line)) {
        const std::size_t first = line.find('\t');
        const std::size_t second = line.find('\t', first + 1);
        if (first == std::string::npos || second == std::string::npos) continue;
        Opening opening;
        opening.eco = line.substr(0, first);
        opening.name = line.substr(first + 1, second - first - 1);
        std::istringstream moves(line.substr(second + 1));
        std::string uci;
        chess::Position position = chess::initialPosition();
        std::string key = chess::positionKey(position);
        while (moves >> uci) {
            const std::optional<chess::Move> move = chess::parseUci(uci);
            if (!move) break;
            auto& next = nodes_[key].next;
            const auto existing = std::find_if(next.begin(), next.end(),
                [&](const auto& item) { return item.first == *move; });
            if (existing == next.end()) next.emplace_back(*move, 1);
            else ++existing->second;
            chess::Undo undo;
            chess::makeMove(position, *move, undo);
            key = chess::positionKey(position);
            opening.moves.push_back(*move);
        }
        nodes_[key].opening = static_cast<int>(openings_.size());
        openings_.push_back(std::move(opening));
    }
    if (openings_.empty()) error = "Fichier d'ouvertures vide";
    return !openings_.empty();
}

const Opening* OpeningBook::find(const chess::Position& position) const {
    const auto node = nodes_.find(chess::positionKey(position));
    return node == nodes_.end() || node->second.opening < 0
        ? nullptr : &openings_[node->second.opening];
}

std::vector<Continuation> OpeningBook::continuations(const chess::Position& position) const {
    std::vector<Continuation> result;
    const auto node = nodes_.find(chess::positionKey(position));
    if (node == nodes_.end()) return result;
    for (const auto& [move, lines] : node->second.next) {
        chess::Position next = position;
        chess::Undo undo;
        chess::makeMove(next, move, undo);
        result.push_back({move, lines, find(next)});
    }
    std::stable_sort(result.begin(), result.end(),
        [](const Continuation& a, const Continuation& b) { return a.lines > b.lines; });
    return result;
}

std::optional<chess::Move> OpeningBook::pick(const chess::Position& position,
                                             std::mt19937& random) const {
    const std::vector<Continuation> options = continuations(position);
    int total = 0;
    // Les coups peu répertoriés (Grob, Bongcloud...) sont écartés du répertoire du bot.
    const int minimum = options.empty() ? 0 : std::max(2, options.front().lines / 8);
    for (const Continuation& option : options) {
        if (option.lines >= minimum) total += option.lines;
    }
    if (total == 0) return std::nullopt;
    int roll = std::uniform_int_distribution<int>(0, total - 1)(random);
    for (const Continuation& option : options) {
        if (option.lines < minimum) continue;
        roll -= option.lines;
        if (roll < 0) return option.move;
    }
    return std::nullopt;
}

namespace {

const std::pair<const char*, const char*> families[] = {
    {"Sicilian Defense", "Défense sicilienne"},
    {"Ruy Lopez", "Partie espagnole"},
    {"French Defense", "Défense française"},
    {"Queen's Gambit", "Gambit dame"},
    {"Queen's Gambit Declined", "Gambit dame refusé"},
    {"Queen's Gambit Accepted", "Gambit dame accepté"},
    {"Italian Game", "Partie italienne"},
    {"English Opening", "Ouverture anglaise"},
    {"King's Gambit", "Gambit du roi"},
    {"King's Indian Defense", "Défense est-indienne"},
    {"Caro-Kann Defense", "Défense Caro-Kann"},
    {"Nimzo-Indian Defense", "Défense nimzo-indienne"},
    {"Queen's Pawn Game", "Partie du pion dame"},
    {"Semi-Slav Defense", "Défense semi-slave"},
    {"Dutch Defense", "Défense hollandaise"},
    {"Benoni Defense", "Défense Benoni"},
    {"Grünfeld Defense", "Défense Grünfeld"},
    {"Neo-Grünfeld Defense", "Défense néo-Grünfeld"},
    {"Queen's Indian Defense", "Défense ouest-indienne"},
    {"Alekhine Defense", "Défense Alekhine"},
    {"Scotch Game", "Partie écossaise"},
    {"Indian Defense", "Défense indienne"},
    {"Slav Defense", "Défense slave"},
    {"Petrov's Defense", "Défense russe (Petrov)"},
    {"Four Knights Game", "Partie des quatre cavaliers"},
    {"Three Knights Opening", "Partie des trois cavaliers"},
    {"Zukertort Opening", "Ouverture Zukertort"},
    {"Scandinavian Defense", "Défense scandinave"},
    {"Philidor Defense", "Défense Philidor"},
    {"Réti Opening", "Ouverture Réti"},
    {"Nimzowitsch Defense", "Défense Nimzowitsch"},
    {"Vienna Game", "Partie viennoise"},
    {"Vienna Gambit", "Gambit viennois"},
    {"Bishop's Opening", "Partie du fou"},
    {"Modern Defense", "Défense moderne"},
    {"King's Pawn Game", "Partie du pion roi"},
    {"King's Pawn Opening", "Ouverture du pion roi"},
    {"King's Knight Opening", "Ouverture du cavalier roi"},
    {"Van Geet Opening", "Ouverture Van Geet"},
    {"Pterodactyl Defense", "Défense ptérodactyle"},
    {"Catalan Opening", "Partie catalane"},
    {"Pirc Defense", "Défense Pirc"},
    {"Bird Opening", "Ouverture Bird"},
    {"Tarrasch Defense", "Défense Tarrasch"},
    {"Polish Opening", "Ouverture polonaise"},
    {"Polish Defense", "Défense polonaise"},
    {"Blackmar-Diemer Gambit", "Gambit Blackmar-Diemer"},
    {"Bogo-Indian Defense", "Défense bogo-indienne"},
    {"King's Indian Attack", "Attaque est-indienne"},
    {"Hungarian Opening", "Ouverture hongroise"},
    {"Grob Opening", "Ouverture Grob"},
    {"Nimzo-Larsen Attack", "Attaque Nimzo-Larsen"},
    {"Center Game", "Partie du centre"},
    {"Latvian Gambit", "Gambit letton"},
    {"Ponziani Opening", "Ouverture Ponziani"},
    {"Old Indian Defense", "Défense vieille-indienne"},
    {"Rat Defense", "Défense du rat"},
    {"Trompowsky Attack", "Attaque Trompowsky"},
    {"Benko Gambit", "Gambit Benko"},
    {"Englund Gambit", "Gambit Englund"},
    {"Richter-Veresov Attack", "Attaque Richter-Veresov"},
    {"Owen Defense", "Défense Owen"},
    {"English Defense", "Défense anglaise"},
    {"Torre Attack", "Attaque Torre"},
    {"Lion Defense", "Défense du lion"},
    {"Danish Gambit", "Gambit danois"},
    {"London System", "Système de Londres"},
    {"Colle System", "Système Colle"},
    {"Elephant Gambit", "Gambit de l'éléphant"},
    {"Portuguese Opening", "Ouverture portugaise"},
    {"Rapport-Jobava System", "Système Rapport-Jobava"},
    {"St. George Defense", "Défense Saint-Georges"},
};

void replaceAll(std::string& text, const std::string& from, const std::string& to) {
    for (std::size_t at = 0; (at = text.find(from, at)) != std::string::npos; at += to.size()) {
        text.replace(at, from.size(), to);
    }
}

}  // namespace

// La base Lichess est en anglais : la famille est traduite, le nom de la variante garde sa forme d'origine.
std::string openingName(const std::string& name) {
    const std::string code = language().code;
    if (code == "en") return name;
    std::string result = name;
    std::size_t longest = 0;
    for (const auto& [english, french] : families) {
        const std::string family(english);
        if (family.size() > longest && name.compare(0, family.size(), family) == 0) {
            longest = family.size();
            result = tr(french) + name.substr(family.size());
        }
    }
    if (code != "fr") return result;
    replaceAll(result, ": ", " : ");
    replaceAll(result, " Accepted", " accepté");
    replaceAll(result, " Declined", " refusé");
    replaceAll(result, " Variation", "");
    replaceAll(result, "Exchange", "variante d'échange");
    replaceAll(result, "Advance", "variante d'avance");
    replaceAll(result, "Classical", "variante classique");
    replaceAll(result, "Main Line", "ligne principale");
    replaceAll(result, ", with ", ", avec ");
    return result;
}
