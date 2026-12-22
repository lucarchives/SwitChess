#include "revisions.hpp"

#include "files.hpp"
#include "game_record.hpp"
#include "review.hpp"

#include <algorithm>
#include <stdexcept>

namespace {

// Même position, quels que soient les compteurs de coups.
std::string keyOf(const std::string& fen) { return chess::positionKey(chess::positionFromFen(fen)); }

}  // namespace

void Revisions::load(const std::string& directory) {
    directory_ = directory;
    mistakes_.clear();
    openings_.clear();
    std::ifstream errors(directory + "/erreurs.txt");
    for (std::string line; std::getline(errors, line);) {
        const std::vector<std::string> f = splitFields(line);
        if (f.size() != 11 || f[10] != "fin") continue;
        try {
            Mistake mistake{f[0], f[1], f[2], std::stoi(f[3]), f[4], f[5], f[6], std::stoi(f[7]), {std::clamp(std::stoi(f[8]), -1, Card::Steps - 1), std::stoi(f[9])}};
            const chess::Position position = chess::positionFromFen(mistake.position);
            const auto best = chess::parseUci(mistake.best), played = chess::parseUci(mistake.played);
            if (best && played && chess::isLegal(position, *best) && chess::isLegal(position, *played)) mistakes_.push_back(std::move(mistake));
        } catch (const std::exception&) {
            // Ligne abîmée : on garde les autres.
        }
    }
    std::ifstream lessons(directory + "/ouvertures.txt");
    for (std::string line; std::getline(lessons, line);) {
        const std::vector<std::string> f = splitFields(line);
        if (f.size() != 4 || f[3] != "fin") continue;
        try {
            openings_[f[0]] = {std::clamp(std::stoi(f[1]), 0, Card::Steps - 1), std::stoi(f[2])};
        } catch (const std::exception&) {
        }
    }
}

void Revisions::saveMistakes() const {
    std::ostringstream all;
    for (const Mistake& m : mistakes_) {
        all << m.position << '\t' << m.played << '\t' << m.best << '\t' << m.before << '\t' << m.quality << '\t' << oneField(m.opponent) << '\t'
            << m.date << '\t' << m.seen << '\t' << m.card.step << '\t' << m.card.due << "\tfin\n";
    }
    replaceFile(directory_ + "/erreurs.txt", all.str());
}

void Revisions::saveOpenings() const {
    std::ostringstream all;
    for (const auto& [name, card] : openings_) all << name << '\t' << card.step << '\t' << card.due << "\tfin\n";
    replaceFile(directory_ + "/ouvertures.txt", all.str());
}

int Revisions::collect(const GameRecord& record, const Verdict& verdict, chess::Color human, const std::string& opponent, const std::string& date) {
    int added = 0;
    bool changed = false;
    for (std::size_t i = 0; i < verdict.moves.size() && i < record.size(); ++i) {
        const ReviewedMove& move = verdict.moves[i];
        const chess::Position& before = record.at(i);
        const bool wrong = move.quality == Quality::Mistake || move.quality == Quality::Miss || move.quality == Quality::Blunder;
        if (before.sideToMove != human || !wrong || !move.best || *move.best == record.moves()[i]) continue;
        const std::string fen = chess::toFen(before), key = chess::positionKey(before);
        const auto known = std::find_if(mistakes_.begin(), mistakes_.end(), [&](const Mistake& m) { return keyOf(m.position) == key; });
        if (known != mistakes_.end()) {
            if (known->date == date && known->opponent == opponent) continue;  // même partie analysée à nouveau
            // Refaite dans une autre partie : elle n'était pas comprise.
            ++known->seen;
            known->date = date;
            known->opponent = opponent;
            known->card = {};
            changed = true;
            continue;
        }
        Mistake mistake;
        mistake.position = fen;
        mistake.played = chess::toUci(record.moves()[i]);
        mistake.best = chess::toUci(*move.best);
        mistake.before = human == chess::Color::White ? move.before : -move.before;
        mistake.quality = qualityInfo(move.quality).key;
        mistake.opponent = opponent;
        mistake.date = date;
        mistake.seen = 1;
        mistakes_.push_back(std::move(mistake));
        ++added;
    }
    while (mistakes_.size() > Most) {
        auto old = std::find_if(mistakes_.begin(), mistakes_.end(), [](const Mistake& m) { return m.learned(); });
        mistakes_.erase(old == mistakes_.end() ? mistakes_.begin() : old);
    }
    if (added > 0 || changed) saveMistakes();
    return added;
}

std::vector<std::string> Revisions::dueMistakes(int day) const {
    std::vector<const Mistake*> due;
    for (const Mistake& mistake : mistakes_) if (!mistake.learned() && mistake.card.due <= day) due.push_back(&mistake);
    std::stable_sort(due.begin(), due.end(), [](const Mistake* a, const Mistake* b) { return a->card.due < b->card.due; });
    std::vector<std::string> positions;
    for (const Mistake* mistake : due) positions.push_back(mistake->position);
    return positions;
}

const Mistake* Revisions::find(const std::string& position) const {
    for (const Mistake& mistake : mistakes_) if (mistake.position == position) return &mistake;
    return nullptr;
}

void Revisions::answer(const std::string& position, bool success, int day) {
    for (Mistake& mistake : mistakes_) {
        if (mistake.position != position) continue;
        // Revue en avance : une réussite ne compte pas, sinon il suffirait de la refaire d'affilée.
        if (success && mistake.card.due > day) return;
        mistake.card.answer(success, day);
        return saveMistakes();
    }
}

void Revisions::forget(const std::string& position) {
    mistakes_.erase(std::remove_if(mistakes_.begin(), mistakes_.end(), [&](const Mistake& m) { return m.position == position; }), mistakes_.end());
    saveMistakes();
}

int Revisions::learned() const {
    return static_cast<int>(std::count_if(mistakes_.begin(), mistakes_.end(), [](const Mistake& m) { return m.learned(); }));
}

std::vector<std::string> Revisions::dueOpenings(int day) const {
    std::vector<std::pair<int, std::string>> due;
    for (const auto& [name, card] : openings_) if (card.due <= day) due.push_back({card.due, name});
    std::sort(due.begin(), due.end());
    std::vector<std::string> names;
    for (auto& entry : due) names.push_back(std::move(entry.second));
    return names;
}

void Revisions::opening(const std::string& name, bool success, int day) {
    const auto known = openings_.find(name);
    if (known != openings_.end() && success && known->second.due > day) return;
    openings_[name].answer(success, day);
    saveOpenings();
}
