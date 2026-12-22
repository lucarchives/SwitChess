#pragma once

#include <deque>
#include <string>

enum class Action {
    None, Up, Down, Left, Right,
    Confirm, Back, X, Y, L, R, ZL, ZR, Plus, Minus
};

// Entrées d'une image : boutons, clavier, et pointeur (écran tactile ou souris).
struct Input {
    Action action = Action::None;
    int player = 0;          // à deux manettes : joueur 1 ou 2 ; 0 pour le tactile ou une manette commune
    bool quit = false;
    bool pressed = false;    // le doigt vient de se poser
    bool held = false;
    bool released = false;
    bool tapped = false;     // relâché sans avoir glissé
    bool touching = false;   // le pointeur a servi plus récemment que les boutons
    int x = 0, y = 0;
    int dragY = 0;           // glissement vertical depuis l'image précédente
    int wheel = 0;

    bool up() const { return action == Action::Up; }
    bool direction() const { return action >= Action::Up && action <= Action::Right; }
};

class InputReader {
public:
    void initialize();
    void shutdown();
    Input poll();

    // Une manette par joueur (Joy-Con séparés tenus de côté, ou deux manettes). La console affiche au
    // besoin son écran de connexion ; false s'il n'y a toujours pas deux manettes.
    bool pair();
    void unpair();
    bool paired() const { return paired_; }
    bool ready() const;  // les deux manettes répondent

    // Saisie de texte au clavier physique (ordinateur seulement).
    void beginText(const std::string& initial, std::size_t maxBytes);
    void endText();
    const std::string& typed() const { return text_; }

private:
    struct Press {
        Action action;
        int player;
    };
    Action repeat(int pad, Action held);
    bool waitPads(unsigned milliseconds);

    bool paired_ = false;
    std::deque<Press> presses_;  // deux joueurs peuvent appuyer dans la même image

    bool typing_ = false;
    std::size_t maxBytes_ = 0;
    std::string text_;
    Action heldAction_[2] = {Action::None, Action::None};
    unsigned nextRepeat_[2] = {0, 0};
    bool held_ = false, moved_ = false, touching_ = false;
    int x_ = 0, y_ = 0, startX_ = 0, startY_ = 0;
    void* controller_ = nullptr;
};
