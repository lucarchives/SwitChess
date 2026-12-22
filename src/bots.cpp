#include "bots.hpp"

#include "notation.hpp"
#include "openings.hpp"
#include "strong_engine.hpp"

#include <algorithm>
#include <cmath>
#include <deque>

const std::vector<const char*>& botTiers() {
    static const std::vector<const char*> list = {"Débutants", "Amateurs", "Club", "Confirmés", "Experts", "Maîtres"};
    return list;
}

const std::vector<BotProfile>& bots() {
    // style : attaque, abri, mobilité, pions, échanges, cavaliers
    static const std::vector<BotProfile> list = {
        {"leo", "Léo", 250, "Le petit nouveau", "Il vient d'apprendre les règles. Il avance ce qui lui plaît et oublie souvent ses pièces.",
         {1, 1, 1, 1}, {60, 20, 40, 40, 0, 0}, 1, 400, 330, 0, 0, 25, 0, 0,
         {"a4", "h4", "e4"}, {"e4 h5", "e4 a5", "d4 h6"},
         "Salut ! Le cheval, il saute, c'est ça ?", "Oh, je peux prendre ça !", "Échec ! C'est bien, non ?",
         "J'ai gagné ? Pour de vrai ?", "Bravo ! Tu m'apprends ?"},
        {"mina", "Mina", 400, "La dame pressée", "Elle sort sa dame dès les premiers coups et la promène partout. Attaquez-la en développant vos pièces.",
         {3, 1, 1, 1}, {150, 20, 60, 50, 0, 0}, 1, 600, 235, 0, 70, 0, 20, 0,
         {"e4 e5 Qh5", "e4 c5 Qf3", "e4 e6 Qg4", "d4 d5 Qd3"}, {"e4 e5 Nf3 Qf6", "d4 e5 dxe5 Qh4", "e4 d5 exd5 Qxd5"},
         "Ma dame a très envie de sortir.", "Ma dame adore ça !", "La reine te salue !",
         "Tu vois, une dame suffit !", "Ma dame s'est encore perdue..."},
        {"gaspard", "Gaspard", 550, "Le gourmand", "Il prend tout ce qui se présente, sans se demander pourquoi. Tendez-lui des pièges.",
         {2, 1, 2, 1}, {60, 40, 50, 60, 0, 0}, 1, 900, 170, 80, 0, 0, 0, 0,
         {"e4 d5 exd5", "d4 d5 c4 dxc4 Qa4+", "e4 e5 Nf3 Nc6 Nxe5"}, {"d4 d5 c4 dxc4", "e4 d5 exd5 Qxd5", "e4 e5 f4 exf4"},
         "J'ai une de ces faims...", "Miam ! Un de plus.", "Échec, et je passe à table.",
         "Je n'en ai laissé aucune miette.", "J'ai eu les yeux plus gros que le ventre."},

        {"zoe", "Zoé", 700, "La vague de pions", "Elle lance ses pions à l'assaut et laisse des trous derrière elle. Contre-attaquez au centre.",
         {3, 1, 2, 2}, {110, 30, 60, 150, 0, 0}, 2, 1500, 145, 0, 0, 35, 0, 0,
         {"e4 e5 f4", "g4", "b4", "h4"}, {"e4 g5", "d4 f5 c4 g5", "e4 a6 d4 b5"},
         "En avant, les petits pions !", "Un pion de moins sur ma route.", "Les pions poussent ton roi !",
         "La vague a tout emporté !", "Mes pions étaient un peu seuls."},
        {"basile", "Basile", 850, "Le prudent", "Il se barricade, roque vite et attend vos erreurs. Prenez de l'espace sans vous précipiter.",
         {1, 4, 1, 2}, {40, 220, 60, 120, 0, 0}, 2, 2500, 118, 0, 0, -10, 0, 2,
         {"d4 d5 Nf3 Nf6 e3 e6 Bd3", "e3 e5 d3 d5 Be2", "Nf3 d5 g3 Nf6 Bg2"}, {"e4 e6 d4 d5 e5 c5", "d4 d5 c4 e6", "e4 d6 d4 Nf6"},
         "Doucement. J'installe mes défenses.", "Celui-là, je peux le prendre sans risque.", "Échec. Prudemment.",
         "La patience paie toujours.", "Mon mur avait donc une brèche."},
        {"nora", "Nora", 1000, "Le coup du berger", "Elle rêve de mater en quatre coups. Défendez f7, et son attaque s'éteint.",
         {4, 1, 3, 1}, {190, 50, 80, 60, 0, 0}, 2, 3500, 96, 0, 30, 0, 25, 2,
         {"e4 e5 Bc4 Nc6 Qh5 g6 Qf3", "e4 e5 Bc4 Nf6 Qf3", "e4 c5 Bc4 Nc6 Qf3"}, {"e4 e5 Nf3 Nc6 Bc4 Bc5", "e4 e5 Nc3 Bc5", "d4 e5"},
         "Quatre coups, je n'en demande pas plus.", "Ton roi se sent seul ?", "Échec ! Ça sent le mat.",
         "Le berger a encore frappé !", "Bon, il fallait un cinquième coup."},

        {"hugo", "Hugo", 1150, "Le simplificateur", "Il échange tout pour arriver en finale. Gardez vos pièces pour compliquer la partie.",
         {2, 3, 2, 3}, {60, 110, 90, 120, 14, 0}, 3, 5000, 92, 20, 0, 0, 0, 4,
         {"e4 e5 Nf3 Nc6 Bb5 a6 Bxc6", "e4 e6 d4 d5 exd5", "d4 d5 c4 e6 cxd5"}, {"e4 e5 Nf3 Nf6 Nxe5 d6 Nf3 Nxe4", "e4 d5 exd5 Qxd5 Nc3 Qa5", "d4 d5 c4 dxc4"},
         "Et si on simplifiait tout ça ?", "Un échange, et on y voit plus clair.", "Échec. On échange ?",
         "Une finale simple et propre.", "Trop de pièces pour moi."},
        {"ines", "Inès", 1300, "La cavalière", "Ses cavaliers sont ses pièces préférées : attention aux fourchettes. Ouvrez la position pour vos fous.",
         {3, 2, 4, 2}, {120, 90, 90, 90, -4, 45}, 3, 9000, 88, 0, 0, 0, 5, 4,
         {"Nf3 d5 g3 Nf6", "Nc3 d5 e4", "e4 e5 Nf3 Nc6 Nc3 Nf6"}, {"e4 Nf6 e5 Nd5", "d4 Nf6 c4 Nc6", "e4 Nc6 d4 d5"},
         "Mes cavaliers sont sellés.", "Belle prise, au galop !", "Échec ! Regarde bien la fourchette.",
         "Rien n'arrête un bon cavalier.", "Désarçonnée..."},
        {"malik", "Malik", 1450, "Le gambiteur", "Il offre un pion pour prendre l'initiative. Acceptez, rendez-le au bon moment et restez solide.",
         {5, 2, 4, 2}, {190, 80, 140, 60, -8, 0}, 4, 9000, 80, -10, 0, 0, 10, 6,
         {"e4 e5 f4 exf4 Nf3", "e4 e5 d4 exd4 c3", "e4 c5 d4 cxd4 c3", "d4 d5 e4"},
         {"d4 Nf6 c4 e5", "d4 Nf6 c4 c5 d5 b5", "e4 e5 Nf3 Nc6 Bc4 Nf6 Ng5 d5 exd5 b5", "d4 d5 c4 e5"},
         "Un pion ? Je te l'offre.", "Voilà mon pion remboursé.", "Échec ! L'initiative a un prix.",
         "Un pion bien investi !", "J'ai trop donné."},

        {"clara", "Clara", 1550, "La stratège", "Système de Londres, cases fortes, petits avantages : elle joue lentement mais ne lâche rien.",
         {2, 4, 3, 4}, {80, 130, 130, 150, 0, 0}, 4, 13000, 66, 0, 0, 0, 0, 8,
         {"d4 d5 Bf4 Nf6 e3 c5 c3", "d4 Nf6 Bf4 e6 e3 d5 Nf3", "d4 g6 Bf4 Bg7 e3"}, {"e4 c6 d4 d5 e5 Bf5", "d4 d5 c4 c6 Nf3 Nf6", "e4 c6 Nc3 d5 Nf3 Bg4"},
         "Un bon plan vaut mieux qu'une menace.", "Un petit avantage de plus.", "Échec, pour améliorer ma position.",
         "Les petits avantages s'additionnent.", "Ton plan était meilleur."},
        {"sacha", "Sacha", 1650, "L'attaquant", "Roques opposés, pions lancés, sacrifices : tout pour atteindre votre roi. Échangez les dames si possible.",
         {5, 2, 4, 2}, {220, 90, 130, 70, -12, 0}, 5, 17000, 64, 0, 0, 6, 10, 8,
         {"e4 c5 Nf3 d6 d4 cxd4 Nxd4 Nf6 Nc3 g6 Be3", "e4 e6 d4 d5 Nc3 Bb4 Qg4", "e4 e5 Nf3 Nc6 Bc4 Bc5 b4"},
         {"e4 c5 Nf3 d6 d4 cxd4 Nxd4 Nf6 Nc3 g6", "d4 f5 g3 Nf6 Bg2 g6", "e4 c5 Nc3 Nc6"},
         "Ton roi ferait mieux de courir.", "La brèche s'ouvre !", "Échec ! Et ce n'est que le début.",
         "L'attaque était trop belle.", "Mon feu s'est éteint."},
        {"yuki", "Yuki", 1750, "La contre-attaque", "Elle vous laisse le centre, puis le démolit. Ne vous étendez pas trop.",
         {3, 4, 4, 4}, {120, 130, 150, 100, -6, 0}, 5, 22000, 54, 0, 0, 0, 0, 10,
         {"g3 d5 Bg2 e5 d3 Nf6 Nf3", "Nf3 d5 g3 c5 Bg2 Nc6 O-O", "b3 e5 Bb2 Nc6 e3"}, {"e4 d6 d4 Nf6 Nc3 g6", "d4 Nf6 c4 g6 Nc3 Bg7 e4 d6", "e4 g6 d4 Bg7"},
         "Prends le centre, je t'en prie.", "Ton centre s'effrite.", "Échec, au bon moment.",
         "Tu avançais trop vite.", "Ton centre a tenu. Respect."},

        {"viktor", "Viktor", 1850, "La muraille", "Française, Caro-Kann, structures en béton. Il faut un vrai plan pour le faire céder.",
         {2, 5, 3, 4}, {70, 210, 110, 150, 2, 0}, 6, 30000, 46, 0, 0, -4, 0, 12,
         {"d4 d5 c4 e6 Nc3 Nf6 Bg5 Be7 e3", "d4 Nf6 c4 e6 Nf3 b6 g3", "c4 e5 Nc3 Nf6 g3"}, {"e4 e6 d4 d5 Nc3 Nf6 Bg5 Be7", "e4 c6 d4 d5 Nc3 dxe4 Nxe4 Nd7", "d4 d5 c4 e6 Nc3 Be7"},
         "Tu peux frapper. Le mur est épais.", "Une pierre de plus.", "Échec. Mur contre mur.",
         "La muraille tient encore.", "Une fissure, enfin. Bien joué."},
        {"elena", "Elena", 1950, "La reine des finales", "Elle échange les dames et gagne avec un pion de plus. Gagnez avant la finale.",
         {2, 4, 4, 5}, {80, 130, 120, 180, 8, 0}, 7, 45000, 36, 0, 0, 0, 0, 12,
         {"e4 e5 Nf3 Nc6 Bb5 a6 Bxc6 dxc6 O-O", "d4 d5 c4 c6 cxd5 cxd5 Nc3", "e4 c5 Nf3 d6 Bb5+"}, {"e4 e5 Nf3 Nc6 Bb5 Nf6 O-O Nxe4", "d4 d5 c4 c6 Nf3 Nf6 Nc3 dxc4", "e4 c6 d4 d5 exd5 cxd5"},
         "Rendez-vous en finale.", "Chaque pion comptera.", "Échec. Ton roi s'éloigne du centre.",
         "Un pion d'avance, c'est tout.", "Finale parfaite de ta part."},
        {"raphael", "Raphaël", 2050, "Le tacticien", "Il calcule vite et loin. Une pièce mal protégée lui suffit pour gagner.",
         {5, 3, 5, 3}, {160, 100, 150, 80, -6, 0}, 8, 70000, 30, 0, 0, 0, 0, 14,
         {"e4 c5 Nf3 d6 d4 cxd4 Nxd4 Nf6 Nc3 a6 Bg5", "e4 e5 Nf3 Nc6 d4 exd4 Nxd4", "e4 e6 d4 d5 Nc3 Nf6 e5"},
         {"e4 c5 Nf3 d6 d4 cxd4 Nxd4 Nf6 Nc3 a6", "d4 Nf6 c4 g6 Nc3 d5", "e4 e5 Nf3 Nc6 Bb5 f5"},
         "Une pièce sans défense, et c'est fini.", "Je l'avais vu venir.", "Échec. La suite est forcée.",
         "Tout était calculé.", "Tu as vu plus loin que moi."},

        {"ada", "Ada", 2200, "L'universelle", "À l'aise partout, sans faiblesse évidente. Il faudra la surpasser à chaque phase.",
         {4, 4, 4, 4}, {}, 0, 80000, 0, 0, 0, 0, 0, 16,
         {}, {}, "Montre-moi ton meilleur jeu.", "C'était le coup juste.", "Échec.",
         "Une belle partie, merci.", "Remarquable. Tu l'as méritée."},
        {"magnar", "Magnar", 2600, "Le rouleau compresseur", "Il gagne les positions égales en jouant sans relâche. Restez actif jusqu'au bout.",
         {4, 5, 5, 5}, {}, 0, 500000, 0, 0, 0, 0, 0, 16,
         {}, {}, "On a tout notre temps.", "Je prends, et je continue.", "Échec. Encore un effort.",
         "À la longue, tout cède.", "Tu n'as rien lâché. Bravo."},
        {"caissa", "Caïssa", 3000, "La déesse des échecs", "La muse du jeu : Stockfish à pleine puissance. Aucun humain ne l'a encore battue.",
         {5, 5, 5, 5}, {}, 0, 1500000, 0, 0, 0, 0, 0, 16,
         {}, {}, "Les mortels commencent, je termine.", "Un tribut acceptable.", "Échec, mortel.",
         "Tel était ton destin.", "Tu mérites ta place sur l'Olympe."},
    };
    return list;
}

namespace {

struct Master {
    int traits[4];
    chess::Style style;
    int greed, queen, storm, checks;
    std::vector<const char*> white, black;
};

// Leurs ouvertures favorites et leur façon de jouer, dans l'ordre de famousPlayers().
const std::vector<Master>& masters() {
    // style : attaque, abri, mobilité, pions, échanges, cavaliers
    static const std::vector<Master> list = {
        {{5, 2, 5, 3}, {210, 80, 170, 60, -10, 0}, -10, 0, 0, 12,
         {"e4 e5 Nf3 Nc6 Bc4 Bc5 b4 Bxb4 c3 Ba5 d4", "e4 e5 Nf3 d6 d4", "e4 e5 f4 exf4 Nf3 g5", "e4 c5 d4 cxd4 Nf3", "e4 e6 d4 d5 exd5"},
         {"e4 e5 Nf3 Nc6 Bb5 a6 Ba4 Nf6", "e4 e5 f4 exf4 Nf3 g5", "d4 f5"}},
        {{5, 3, 5, 4}, {180, 100, 140, 100, -6, 0}, 0, 0, 4, 8,
         {"d4 d5 c4 e6 Nc3 Nf6 Bg5 Be7 e3", "e4 e6 d4 d5 Nc3 Bb4 a3", "e4 e5 Nf3 Nc6 Bb5 a6 Ba4"},
         {"e4 Nf6 e5 Nd5 d4 d6 c4 Nb6", "e4 Nf6 e5 Nd5 d4 d6 Nf3 Bg4", "d4 Nf6 c4 e6 Nc3 Bb4", "d4 d5 c4 dxc4 Nf3 a6"}},
        {{5, 1, 5, 3}, {240, 70, 160, 60, -14, 10}, -12, 0, 6, 14,
         {"e4 c5 Nf3 d6 d4 cxd4 Nxd4 Nf6 Nc3 a6 Bg5", "e4 c6 d4 d5 Nc3 dxe4 Nxe4 Bf5 Ng3 Bg6", "e4 e6 d4 d5 Nc3", "e4 e5 Nf3 Nc6 Bb5 a6 Ba4"},
         {"d4 Nf6 c4 c5 d5 e6 Nc3 exd5 cxd5 d6 e4 g6", "d4 Nf6 c4 c5 d5 e6 Nc3 exd5 cxd5 d6 Nf3 g6", "e4 c5 Nf3 d6 d4 cxd4 Nxd4 Nf6 Nc3 a6"}},
        {{4, 4, 4, 4}, {150, 120, 120, 100, -2, 0}, 0, 0, 2, 6,
         {"e4 e5 f4 exf4 Nf3", "e4 c5 Nc3 Nc6 g3", "d4 Nf6 c4 g6 Nc3 Bg7 e4 d6 f3"},
         {"e4 e5 Nf3 Nc6 Bb5 a6 Ba4 Nf6 O-O Be7 Re1 b5 Bb3 O-O", "d4 d5 c4 e6 Nc3 Be7 Nf3 Nf6", "d4 Nf6 c4 e6 Nf3 b6"}},
        {{5, 4, 5, 5}, {150, 120, 150, 120, 0, 0}, 0, 0, 0, 4,
         {"e4 c5 Nf3 d6 d4 cxd4 Nxd4 Nf6 Nc3 a6 Bc4", "e4 e5 Nf3 Nc6 Bb5 a6 Bxc6 dxc6 O-O", "e4 c6 Nc3 d5 Nf3", "e4 e6 d4 d5 Nc3"},
         {"e4 c5 Nf3 d6 d4 cxd4 Nxd4 Nf6 Nc3 a6 Bg5 e6 f4 Qb6", "d4 Nf6 c4 g6 Nc3 Bg7 e4 d6 Nf3 O-O", "c4 Nf6 Nc3 g6"}},
        {{2, 5, 3, 5}, {70, 170, 130, 170, 4, 0}, 0, 0, -4, 0,
         {"d4 Nf6 c4 e6 Nf3 b6 g3", "e4 e6 d4 d5 Nd2", "e4 c5 Nf3 d6 d4 cxd4 Nxd4 Nf6 Nc3 a6 Be2", "c4 e5 Nc3 Nf6 g3"},
         {"e4 c6 d4 d5 Nc3 dxe4 Nxe4 Nd7", "e4 c6 d4 d5 exd5 cxd5", "e4 c6 d4 d5 e5 Bf5", "d4 Nf6 c4 e6 Nf3 b6 g3 Ba6"}},
        {{5, 3, 5, 5}, {200, 100, 170, 90, -8, 0}, 0, 0, 2, 8,
         {"e4 e5 Nf3 Nc6 d4 exd4 Nxd4", "e4 c5 Nf3 d6 d4 cxd4 Nxd4 Nf6 Nc3 a6 Be3", "e4 c6 d4 d5 e5", "d4 d5 c4 e6 Nc3 Nf6 cxd5"},
         {"e4 c5 Nf3 d6 d4 cxd4 Nxd4 Nf6 Nc3 a6", "d4 Nf6 c4 g6 Nc3 Bg7 e4 d6 Nf3 O-O Be2 e5"}},
        {{5, 3, 5, 3}, {210, 90, 150, 80, -10, 0}, 0, 0, 6, 10,
         {"e4 c5 Nf3 d6 d4 cxd4 Nxd4 Nf6 Nc3 a6 Be3 e6 g4", "e4 e5 Nf3 Nc6 Bb5 a6 Ba4", "e4 e6 d4 d5 Nc3 Nf6 Bg5"},
         {"d4 Nf6 c4 g6 Nc3 Bg7 e4 d6 Nf3 O-O Be2 e5", "e4 c5 Nf3 e6 d4 cxd4 Nxd4 Nc6", "e4 c5 Nf3 d6 d4 cxd4 Nxd4 Nf6 Nc3 a6"}},
        {{4, 4, 5, 4}, {140, 120, 150, 100, 0, 15}, 0, 0, 0, 4,
         {"e4 e5 Nf3 Nc6 Bb5 a6 Ba4 Nf6 O-O Be7 Re1", "e4 c5 Nf3 d6 d4 cxd4 Nxd4 Nf6 Nc3 a6 Be3", "e4 c6 d4 d5 e5 Bf5 Nf3"},
         {"e4 e5 Nf3 Nc6 Bb5 a6 Ba4 Nf6 O-O Be7", "e4 c5 Nf3 d6 d4 cxd4 Nxd4 Nf6 Nc3 a6", "d4 d5 c4 c6 Nf3 Nf6 Nc3 e6"}},
        {{3, 5, 4, 5}, {90, 160, 130, 150, 6, 0}, 0, 0, 0, 0,
         {"d4 Nf6 c4 e6 g3 d5 Bg2", "d4 d5 c4 c6 Nf3 Nf6 Nc3", "Nf3 Nf6 c4 g6 Nc3"},
         {"e4 e5 Nf3 Nc6 Bb5 Nf6 O-O Nxe4 d4 Nd6 Bxc6 dxc6 dxe5 Nf5 Qxd8+ Kxd8", "e4 e5 Nf3 Nf6 Nxe5 d6 Nf3 Nxe4", "d4 d5 c4 c6 Nf3 Nf6 Nc3 e6"}},
        {{4, 5, 4, 5}, {110, 140, 150, 140, 5, 0}, 0, 0, 0, 0,
         {"e4 e5 Nf3 Nc6 Bb5 a6 Ba4 Nf6 d3", "d4 Nf6 Nf3 d5 Bf4", "e4 c5 Nf3 d6 Bb5+", "c4 e5 g3"},
         {"e4 c5 Nf3 Nc6 d4 cxd4 Nxd4 Nf6 Nc3 e5 Ndb5 d6", "e4 e5 Nf3 Nc6 Bb5 Nf6", "d4 Nf6 c4 e6 Nc3 Bb4", "d4 d5 c4 e6 Nf3 Nf6"}},
        {{4, 4, 5, 4}, {120, 130, 140, 120, 0, 0}, 0, 0, 0, 2,
         {"e4 c5 Nf3 Nc6 Bb5", "e4 e5 Nf3 Nc6 Bb5 a6 Ba4 Nf6", "e4 e6 d4 d5 Nc3", "d4 d5 c4 e6 Nc3 Nf6 cxd5"},
         {"e4 e5 Nf3 Nf6 Nxe5 d6 Nf3 Nxe4 d4 d5", "d4 Nf6 c4 e6 Nf3 d5", "d4 Nf6 c4 g6 Nc3 d5"}},
        {{5, 3, 5, 3}, {170, 100, 170, 80, -4, 0}, 4, 0, 4, 8,
         {"b3 e5 Bb2 Nc6 e3", "b3 d5 Bb2 Nf6 e3", "b3 Nf6 Bb2"},
         {"d4 Nf6 c4 g6 Nc3 Bg7 e4 d6 Nf3 O-O Be2 e5", "e4 e5 Nf3 Nc6 Bb5 Nf6", "e4 c6 d4 d5", "d4 f5"}},
        {{3, 5, 4, 5}, {100, 150, 130, 140, 0, 0}, 0, 0, 0, 0,
         {"d4 d5 Bf4 Nf6 e3 c5 c3", "d4 Nf6 Nf3 d5 Bf4 c5 e3", "c4 e5 Nc3 Nf6"},
         {"e4 e5 Nf3 Nc6 Bb5 a6 Ba4 Nf6 O-O Be7", "e4 e6 d4 d5", "d4 Nf6 c4 e6 Nf3 d5"}},
        {{4, 3, 4, 3}, {160, 110, 120, 90, 0, 0}, 4, 0, 2, 8,
         {"e4 e5 Nc3 Nf6 f4", "e4 e5 Nc3 Nc6 Bc4", "e4 c5 c3", "d4 d5 Bf4"},
         {"e4 c6 d4 d5 e5 Bf5", "e4 c6 d4 d5 Nc3 dxe4 Nxe4 Bf5", "e4 c6 d4 d5 exd5 cxd5", "d4 Nf6 c4 g6 Nc3 Bg7"}},
        {{5, 3, 4, 4}, {170, 100, 140, 100, -6, 0}, 0, 0, 0, 6,
         {"d4 d5 c4 e6 Nc3 Nf6 Bg5 Be7 e3", "d4 d5 c4 dxc4 Nf3", "e4 c5 Nf3 d6 d4 cxd4 Nxd4 Nf6 Nc3 a6"},
         {"d4 d5 c4 e6 Nc3 Nf6 Bg5 Be7", "e4 c5 Nf3 d6 d4 cxd4 Nxd4 Nf6 Nc3 a6", "e4 c6 d4 d5 Nc3 dxe4 Nxe4 Nd7"}},
    };
    return list;
}

struct Strength { int depth; long nodes; int noise, bookPlies; };
constexpr Strength Strengths[4] = {{3, 5000, 84, 6}, {5, 16000, 62, 8}, {8, 60000, 32, 12}, {0, 60000, 0, 14}};

}  // namespace

std::string playerKey(const std::string& player, int level) { return player + "@" + std::to_string(level); }
bool isPlayerKey(const std::string& key) { return key.find('@') != std::string::npos; }

std::size_t beatenCount(const std::set<std::string>& beaten) {
    return static_cast<std::size_t>(std::count_if(beaten.begin(), beaten.end(), [](const std::string& key) { return !isPlayerKey(key); }));
}

const std::vector<BotProfile>& players() {
    static std::deque<std::string> keys;  // adresses stables pour BotProfile::key
    static const std::vector<BotProfile> list = [] {
        std::vector<BotProfile> made;
        for (std::size_t i = 0; i < famousPlayers().size(); ++i) {
            const FamousPlayer& player = famousPlayers()[i];
            const Master& master = masters()[i];
            for (int k = 0; k < 4; ++k) {
                const Strength& force = Strengths[k];
                keys.push_back(playerKey(player.key, PlayerLevels[k]));
                // Des répliques neutres : on ne fait pas parler de vraies personnes.
                BotProfile bot{keys.back().c_str(), player.name, PlayerLevels[k], player.opening, player.story, {},
                               master.style, force.depth, force.nodes, force.noise,
                               master.greed, master.queen, master.storm, master.checks, force.bookPlies, master.white, master.black,
                               "Un bot qui imite ses ouvertures et son style.", "Une pièce de prise !", "Échec au roi !",
                               "Perdu cette fois. Une revanche ?", "Victoire ! Très belle partie.", true};
                std::copy(std::begin(master.traits), std::end(master.traits), bot.traits);
                made.push_back(bot);
            }
        }
        return made;
    }();
    return list;
}

const BotProfile& botByKey(const std::string& key) {
    for (const BotProfile& bot : isPlayerKey(key) ? players() : bots()) {
        if (key == bot.key) return bot;
    }
    return bots().front();
}

std::optional<chess::Move> repertoireMove(const BotProfile& bot, const std::vector<chess::Move>& played,
                                          std::mt19937& random) {
    const auto& lines = played.size() % 2 == 0 ? bot.white : bot.black;
    std::vector<chess::Move> found;
    for (const char* line : lines) {
        const std::vector<chess::Move> moves = chess::parsePgn(line).moves;
        if (moves.size() > played.size() && std::equal(played.begin(), played.end(), moves.begin())) {
            found.push_back(moves[played.size()]);
        }
    }
    if (found.empty()) return std::nullopt;
    return found[random() % found.size()];
}

std::optional<chess::Move> botMove(chess::Engine& engine, const BotProfile& bot, const BotGame& game,
                                   std::mt19937& random, int milliseconds, const std::atomic<bool>* stop) {
    using chess::PieceType;
    const chess::Position& position = game.current;
    if (bot.depth == 0) {
        strong::Request request;
        request.start = game.start;
        request.moves = game.moves;
        request.nodes = bot.nodes;
        request.milliseconds = milliseconds;
        request.elo = bot.styled || bot.elo > 2850 ? 0 : bot.elo;
        request.lines = bot.styled ? 5 : 1;
        const std::vector<chess::RootMove> found = strong::analyse(request, stop);
        if (found.empty()) return std::nullopt;
        if (!bot.styled || chess::isMate(found.front().score)) return found.front().move;
        // Parmi les coups qui se valent, celui qui ressemble le plus au joueur.
        const bool white = position.sideToMove == chess::Color::White;
        const chess::RootMove* chosen = &found.front();
        int top = -chess::MateScore;
        for (const chess::RootMove& root : found) {
            if (root.score < found.front().score - 35) continue;
            chess::Position next = position;
            chess::Undo undo;
            chess::makeMove(next, root.move, undo);
            // Après le coup, l'évaluation est vue de l'adversaire.
            const int taste = chess::evaluate(next, {}, {}) - chess::evaluate(next, white ? bot.style : chess::Style{}, white ? chess::Style{} : bot.style);
            int value = root.score + std::clamp(taste, -30, 30) + static_cast<int>(random() % 9);
            if (chess::isInCheck(next, next.sideToMove)) value += bot.checks;
            if (position.squares[root.move.from].type == PieceType::Pawn) value += bot.storm;
            if (value > top) {
                top = value;
                chosen = &root;
            }
        }
        return chosen->move;
    }
    chess::Limits limits;
    limits.depth = bot.depth;
    limits.nodes = bot.nodes;
    limits.milliseconds = milliseconds;
    const int leanings = std::max({std::abs(bot.greed), std::abs(bot.queen), std::abs(bot.storm), std::abs(bot.checks)});
    limits.window = bot.noise * 3 + leanings;
    const chess::Analysis analysis = engine.analyse(position, limits, stop);
    if (analysis.moves.empty()) return std::nullopt;

    // Un joueur de plus de 1000 ne rate pas un mat qu'il a vu.
    const int best = analysis.moves.front().score;
    if (limits.window == 0 || (bot.elo >= 1000 && chess::isMate(best) && best > 0)) return analysis.moves.front().move;
    std::normal_distribution<float> error(0.0F, static_cast<float>(std::max(1, bot.noise)));
    const chess::Move* chosen = nullptr;
    float top = 0;
    for (const chess::RootMove& root : analysis.moves) {
        if (root.score < best - limits.window) break;  // triés ; au-delà les notes ne sont que des bornes
        const PieceType piece = position.squares[root.move.from].type;
        float value = static_cast<float>(root.score) + (bot.noise > 0 ? error(random) : 0.0F);
        if (chess::isCapture(position, root.move)) value += bot.greed;
        if (piece == PieceType::Queen && position.fullmoveNumber <= 12) value += bot.queen;
        if (piece == PieceType::Pawn) value += bot.storm;
        if (bot.checks != 0) {
            chess::Position next = position;
            chess::Undo undo;
            chess::makeMove(next, root.move, undo);
            if (chess::isInCheck(next, next.sideToMove)) value += bot.checks;
        }
        if (chosen == nullptr || value > top) {
            top = value;
            chosen = &root.move;
        }
    }
    return *chosen;
}
