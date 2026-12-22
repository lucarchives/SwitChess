#pragma once

#include "lang.hpp"
#include "app.hpp"
#include "game_record.hpp"

#include <functional>
#include <initializer_list>
#include <optional>
#include <string>
#include <utility>

// Panneau à droite de l'échiquier.
constexpr SDL_Rect SidePanel{716, 32, 532, 656};

// Focus générique sur les zones de l'écran : flèches, A ou doigt.
struct Focus {
    int id = 0;
    // Renvoie l'identifiant activé, ou -1.
    int update(App& app, const Input& input);
};

// Liste défilante au doigt et aux flèches.
struct ScrollList {
    SDL_Rect view{};
    int itemHeight = 64;
    int focus = 0;
    float offset = 0;

    int update(App& app, const Input& input, int count, bool keys = true);
    SDL_Rect item(int index) const;
    bool visible(int index) const;
    void reset() { focus = 0; offset = 0; }
    void ensureVisible(int count);
    void drawBar(App& app, int count) const;
};

struct MoveList {
    SDL_Rect view{};
    float offset = 0;
    std::size_t lastView = static_cast<std::size_t>(-1);
    // Coup touché, exprimé en demi-coups joués.
    std::optional<std::size_t> update(App& app, const Input& input, const GameRecord& record);
    // badge : nom de l'image à afficher devant un coup, ou nullptr.
    std::function<const char*(std::size_t)> badge;
    void draw(App& app, const GameRecord& record);
};

void card(App& app, const SDL_Rect& rect, bool focused = false, int radius = 16);
// Un nom sur une ligne, réduit autant qu'il le faut.
void fittedName(App& app, const std::string& name, int x, int y, int size, int width);
void header(App& app, const std::string& title, const std::string& subtitle);
void button(App& app, const SDL_Rect& rect, const std::string& label, bool focused, bool primary = false);

// Choix de la couleur (0 Blancs, 1 Noirs, 2 au hasard), avec son icône.
void sideButton(App& app, const SDL_Rect& rect, int side, bool on, bool focused);
void sideIcon(App& app, chess::Color color, const SDL_Rect& rect);

using Hint = std::pair<Action, std::string>;
// Rappel des commandes ; chaque élément est aussi un bouton tactile.
void hints(App& app, const SDL_Rect& area, const std::vector<Hint>& items);
void footer(App& app, const std::vector<Hint>& items);

struct PlayerInfo {
    chess::Color color = chess::Color::White;
    std::string name;
    std::string detail;
    std::string clock;
    std::string bot;  // clé du portrait, vide pour un humain
    bool active = false;
    bool hurry = false;  // presque plus de temps
};
void playerCard(App& app, const SDL_Rect& rect, const PlayerInfo& player,
                const chess::Position& position);

// Nom de la dernière ouverture répertoriée rencontrée jusqu'à la position affichée.
const Opening* openingOf(const App& app, const GameRecord& record);
std::string openingLabel(const App& app, const GameRecord& record);
// Barre d'évaluation à gauche de l'échiquier ; shown glisse vers target, en % de chances des Blancs.
void evalBar(App& app, double& shown, double target, bool flipped);
void scoreTag(App& app, const SDL_Rect& rect, const std::string& score, bool whiteBetter);
// Bulle de dialogue d'un bot.
void speech(App& app, const SDL_Rect& rect, const std::string& text);
std::string endText(const chess::GameStatus& status);
// L/R, ZL/ZR : parcourt la partie. true si l'action a été consommée.
bool browse(GameRecord& record, Action action);
std::string levelText(int rating);
