#pragma once

#include <SDL.h>

#include <vector>

struct Theme {
    const char* key;
    const char* name;
    SDL_Color light, dark;            // cases
    SDL_Color top, bottom;            // dégradé de fond
    SDL_Color card, raised;           // cartes, élément sélectionné
    SDL_Color text, muted;
    SDL_Color accent, onAccent;
};

inline const std::vector<Theme>& themes() {
    static const std::vector<Theme> list = {
        {"emeraude", "Émeraude", {236, 238, 212, 255}, {106, 148, 84, 255},
         {24, 32, 36, 255}, {13, 18, 21, 255}, {33, 43, 48, 255}, {47, 60, 66, 255},
         {240, 244, 242, 255}, {146, 163, 163, 255}, {150, 205, 105, 255}, {16, 28, 12, 255}},
        {"clair", "Clair", {240, 236, 226, 255}, {132, 160, 190, 255},
         {247, 249, 252, 255}, {230, 235, 242, 255}, {255, 255, 255, 255}, {219, 230, 246, 255},
         {24, 31, 42, 255}, {88, 100, 117, 255}, {32, 96, 196, 255}, {255, 255, 255, 255}},
        // Fond noir absolu : sur l'écran OLED, ces pixels sont éteints.
        {"oled", "OLED", {214, 218, 222, 255}, {92, 122, 96, 255},
         {0, 0, 0, 255}, {0, 0, 0, 255}, {15, 17, 19, 255}, {34, 38, 42, 255},
         {236, 240, 240, 255}, {142, 152, 156, 255}, {134, 214, 112, 255}, {8, 24, 6, 255}},
        {"noyer", "Noyer", {240, 217, 181, 255}, {176, 128, 92, 255},
         {40, 31, 27, 255}, {23, 17, 15, 255}, {54, 42, 36, 255}, {74, 58, 49, 255},
         {250, 243, 235, 255}, {181, 160, 145, 255}, {238, 172, 98, 255}, {45, 26, 8, 255}},
        {"ocean", "Océan", {222, 231, 238, 255}, {100, 143, 178, 255},
         {18, 31, 48, 255}, {9, 16, 27, 255}, {26, 43, 64, 255}, {38, 60, 87, 255},
         {238, 245, 252, 255}, {138, 160, 184, 255}, {94, 190, 240, 255}, {5, 27, 42, 255}},
        {"amethyste", "Améthyste", {234, 228, 244, 255}, {146, 122, 184, 255},
         {33, 25, 48, 255}, {17, 12, 27, 255}, {46, 36, 66, 255}, {64, 51, 90, 255},
         {246, 241, 252, 255}, {166, 152, 188, 255}, {196, 154, 250, 255}, {33, 14, 58, 255}},
        {"graphite", "Graphite", {212, 214, 217, 255}, {126, 131, 138, 255},
         {30, 31, 34, 255}, {15, 16, 18, 255}, {43, 45, 49, 255}, {61, 64, 70, 255},
         {244, 245, 247, 255}, {153, 157, 165, 255}, {255, 255, 255, 255}, {20, 21, 23, 255}},
        {"minuit", "Minuit", {196, 204, 236, 255}, {88, 98, 168, 255},
         {22, 22, 46, 255}, {9, 9, 22, 255}, {33, 34, 66, 255}, {50, 52, 96, 255},
         {240, 241, 255, 255}, {146, 150, 192, 255}, {255, 112, 168, 255}, {48, 6, 26, 255}},
        {"braise", "Braise", {244, 222, 204, 255}, {190, 96, 76, 255},
         {44, 24, 24, 255}, {22, 11, 12, 255}, {60, 34, 33, 255}, {84, 48, 45, 255},
         {253, 242, 238, 255}, {192, 152, 146, 255}, {255, 138, 92, 255}, {54, 16, 4, 255}},
    };
    return list;
}

struct BoardStyle {
    const char* key;
    const char* name;
    SDL_Color light, dark;
    bool textured;  // image assets/images/boards/<key>.png
};

// Le premier suit les couleurs du thème.
inline const std::vector<BoardStyle>& boardStyles() {
    static const std::vector<BoardStyle> list = {
        {"theme", "Du thème", {}, {}, false},
        {"bois", "Bois", {216, 176, 122, 255}, {130, 80, 50, 255}, true},
        {"marbre", "Marbre", {238, 238, 234, 255}, {92, 112, 106, 255}, true},
        {"feutre", "Feutre", {214, 224, 196, 255}, {52, 108, 78, 255}, true},
        {"acier", "Acier", {190, 198, 208, 255}, {88, 98, 112, 255}, true},
        {"nuit", "Nuit étoilée", {92, 102, 162, 255}, {28, 28, 66, 255}, true},
        {"tournoi", "Tournoi", {238, 238, 210, 255}, {118, 150, 86, 255}, false},
        {"glacier", "Glacier", {236, 244, 250, 255}, {128, 172, 200, 255}, false},
        {"corail", "Corail", {252, 232, 222, 255}, {226, 128, 112, 255}, false},
        {"lavande", "Lavande", {240, 234, 250, 255}, {160, 136, 204, 255}, false},
        {"sable", "Sable", {246, 236, 212, 255}, {208, 174, 122, 255}, false},
        {"encre", "Encre", {226, 228, 232, 255}, {70, 78, 92, 255}, false},
    };
    return list;
}

struct PieceSet {
    const char* key;  // dossier assets/images/pieces/<key>
    const char* name;
};
inline const std::vector<PieceSet>& pieceSets() {
    static const std::vector<PieceSet> list = {
        {"classique", "Classique"}, {"bois", "Bois"}, {"metal", "Or et acier"}, {"verre", "Cristal"},
        {"neon", "Néon"}, {"bonbon", "Bonbon"}, {"encre", "Encre"}, {"pixel", "Pixel"},
        {"minimal", "Minimal"}, {"jetons", "Jetons"},
    };
    return list;
}

// Texte rouge, vert ou or : assombri sur fond clair pour rester lisible.
inline SDL_Color inkOf(const Theme& theme, SDL_Color color);

constexpr SDL_Color Danger{229, 92, 86, 255};
constexpr SDL_Color Good{86, 180, 104, 255};
constexpr SDL_Color Gold{242, 190, 70, 255};

inline SDL_Color mix(SDL_Color a, SDL_Color b, float k) {
    const auto part = [k](Uint8 x, Uint8 y) { return static_cast<Uint8>(x + (y - x) * k); };
    return {part(a.r, b.r), part(a.g, b.g), part(a.b, b.b), 255};
}

inline SDL_Color inkOf(const Theme& theme, SDL_Color color) {
    return theme.card.r > 128 ? mix(color, {0, 0, 0, 255}, 0.38F) : color;
}

inline SDL_Color withAlpha(SDL_Color color, Uint8 alpha) {
    color.a = alpha;
    return color;
}
