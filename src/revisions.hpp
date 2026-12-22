#pragma once

#include "chess.hpp"

#include <map>
#include <string>
#include <vector>

struct Verdict;
class GameRecord;

// Révision espacée : chaque réussite repousse la prochaine fois, un échec ramène au lendemain.
struct Card {
    static constexpr int Steps = 5;
    static constexpr int Days[Steps] = {1, 3, 7, 16, 35};
    int step = -1;  // -1 : jamais réussie
    int due = 0;    // numéro du jour

    void answer(bool success, int day) {
        step = success ? (step + 1 < Steps ? step + 1 : Steps - 1) : 0;
        due = day + Days[step];
    }
};

// Une erreur de la personne, à rejouer comme un problème.
struct Mistake {
    static constexpr int Learned = 4;  // réussites espacées pour la considérer comprise
    std::string position;  // FEN, la personne au trait
    std::string played, best;  // UCI
    int before = 0;        // évaluation avec le meilleur coup, en centipions, vue de la personne
    std::string quality;   // clé du badge
    std::string opponent;  // nom à afficher
    std::string date;
    int seen = 0;          // combien de fois cette erreur a été commise
    Card card;

    bool learned() const { return card.step >= Learned; }
};

class Revisions {
public:
    static constexpr std::size_t Most = 300;

    void load(const std::string& directory);

    // Ajoute les erreurs, coups manqués et gaffes d'une partie analysée ; renvoie combien sont nouveaux.
    int collect(const GameRecord& record, const Verdict& verdict, chess::Color human, const std::string& opponent, const std::string& date);
    const std::vector<Mistake>& mistakes() const { return mistakes_; }
    std::vector<std::string> dueMistakes(int day) const;  // positions à revoir, les plus en retard d'abord
    const Mistake* find(const std::string& position) const;
    void answer(const std::string& position, bool success, int day);
    void forget(const std::string& position);
    int learned() const;

    // Leçons d'ouverture déjà jouées de mémoire, par nom.
    const std::map<std::string, Card>& openings() const { return openings_; }
    std::vector<std::string> dueOpenings(int day) const;
    // Une leçon rejouée avant l'heure ne progresse pas ; ratée, elle revient quand même demain.
    void opening(const std::string& name, bool success, int day);

private:
    void saveMistakes() const;
    void saveOpenings() const;

    std::string directory_;
    std::vector<Mistake> mistakes_;
    std::map<std::string, Card> openings_;
};
