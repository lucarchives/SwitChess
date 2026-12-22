#pragma once

#include "app.hpp"
#include "game_record.hpp"

#include <optional>
#include <string>
#include <vector>

// Échiquier interactif : curseur, appui, glisser-déposer, promotion, animations.
class BoardView {
public:
    SDL_Rect rect{32, 32, 656, 656};
    bool flipped = false;
    int cursor = 12;
    int hint = -1;    // case mise en évidence par un indice
    int wrong = -1;   // case d'arrivée d'un coup refusé
    std::string badge;                  // jugement affiché sur le dernier coup
    std::optional<chess::Move> arrow;   // meilleur coup
    std::optional<chess::Move> threat;  // ce que l'adversaire menace
    std::vector<chess::Move> arrows;    // explications d'une leçon
    std::vector<int> marked;
    std::vector<int> attacked;          // pièces en danger
    std::optional<bool> dots;           // coups possibles ; sinon, selon les réglages
    // Camp qui peut préparer ses coups pendant que l'autre réfléchit.
    std::optional<chess::Color> premover;

    // À appeler à chaque image : détecte les changements, anime et sonorise.
    void show(App& app, const GameRecord& record);
    // Coup légal choisi par le joueur au trait, si canMove.
    std::optional<chess::Move> update(App& app, const Input& input, bool canMove, bool keys = true);
    const std::vector<chess::Move>& premoves() const { return premoves_; }
    void clearPremoves();
    // Premier pré-coup s'il est légal dans position ; sinon tous sont oubliés.
    std::optional<chess::Move> takePremove(const chess::Position& position);
    // Annule une sélection, une promotion ou les pré-coups ; false s'il n'y avait rien à annuler.
    bool cancel();
    void draw(App& app, bool showCursor = true);
    bool turning = false;  // le plateau se tourne après chaque coup : attendre la fin de l'animation
    bool animating(const App& app) const;
    void reset() { key_.clear(); }
    void reject(int square) { wrong = square; dropped_ = false; }

private:
    struct Slide {
        chess::Piece piece;
        int from, to;
    };
    std::optional<chess::Move> choose(App& app, const Input& input, bool canMove, bool keys);
    int squareAt(int x, int y) const;
    SDL_Rect squareRect(int square) const;
    SDL_Rect promotionRect(int index) const;
    void select(int square);
    // Position affichée, pré-coups compris.
    chess::Position board() const;
    bool premoving() const { return premover && position_.sideToMove != *premover; }
    std::optional<chess::Move> attempt(int square);
    void slide(const chess::Position& before, const chess::Move& move, bool backwards, Uint32 now);

    chess::Position position_;
    std::string key_;
    int lastFrom_ = -1, lastTo_ = -1;
    bool check_ = false;
    int selected_ = -1;
    std::vector<chess::Move> targets_;
    bool dragging_ = false, wasSelected_ = false, dropped_ = false;
    int pressedSquare_ = -1;
    int dragX_ = 0, dragY_ = 0;
    int promotionTo_ = -1, promotionFocus_ = 0;
    std::vector<chess::Move> premoves_;
    std::vector<Slide> slides_;
    Uint32 slideAt_ = 0;
};
