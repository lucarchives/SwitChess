#pragma once

#include "chess.hpp"
#include "texture_packs.hpp"
#include "theme.hpp"

#include <SDL.h>
#include <SDL_ttf.h>

#include <map>
#include <string>
#include <tuple>
#include <vector>

constexpr int ScreenWidth = 1280;
constexpr int ScreenHeight = 720;

enum class Align { Left, Center, Right };

// Primitives de dessin : formes arrondies lissées, texte vectoriel, pièces.
class Gfx {
public:
    bool initialize(const std::string& assetDirectory, bool hidden, std::string& error);
    void shutdown();
    // Plateau et pièces intégrés, puis fichiers du skin de la carte SD par-dessus.
    bool applySkin(const TexturePackManager& packs, const BoardStyle& board,
                   const std::string& pieces, std::string& error);

    void setTheme(const Theme& theme) { theme_ = &theme; }
    const Theme& theme() const { return *theme_; }

    void begin();    // fond dégradé
    void present();
    bool screenshot(const std::string& path);

    void fill(const SDL_Rect& rect, SDL_Color color);
    void round(const SDL_Rect& rect, int radius, SDL_Color color);
    void ring(const SDL_Rect& rect, int radius, int thickness, SDL_Color outer, SDL_Color inner);
    void circle(int x, int y, int radius, SDL_Color color);
    void shadow(const SDL_Rect& rect);
    void line(float x0, float y0, float x1, float y1, float thickness, SDL_Color color);
    void arrow(float x0, float y0, float x1, float y1, float thickness, SDL_Color color);
    // Image de assets/images, chargée au premier usage.
    void image(const std::string& name, const SDL_Rect& rect, Uint8 alpha = 255);
    void portrait(const std::string& name, const SDL_Rect& rect, int radius);
    void clip(const SDL_Rect* rect);

    // Renvoie la largeur dessinée. maxWidth > 0 : tronque avec "...".
    int text(const std::string& value, int x, int y, int size, SDL_Color color,
             Align align = Align::Left, bool bold = false, int maxWidth = 0);
    int textWidth(const std::string& value, int size, bool bold = false);
    // Texte sur plusieurs lignes ; renvoie la hauteur occupée.
    // maxHeight > 0 : réduit les caractères pour y tenir.
    int paragraph(const std::string& value, int x, int y, int width, int size, SDL_Color color, int maxHeight = 0);
    int paragraphHeight(const std::string& value, int width, int size);
    void languageChanged();  // à appeler après setLanguage()

    // Contrôle des débordements dans les tests : textes et cartes dessinés pendant l'image.
    struct Drawn { SDL_Rect rect; std::string text; bool cut = false; };
    std::vector<Drawn>* audit = nullptr;

    void piece(chess::Piece piece, const SDL_Rect& rect, Uint8 alpha = 255);
    // Échiquier nu : skin actif ou couleurs du thème.
    void board(const SDL_Rect& rect);
    void board(const SDL_Rect& rect, const BoardStyle& style);  // aperçu d'un autre style
    SDL_Color lightSquare() const { return themed() ? theme_->light : style_->light; }
    SDL_Color darkSquare() const { return themed() ? theme_->dark : style_->dark; }

private:
    struct Label {
        SDL_Texture* texture = nullptr;
        int width = 0, height = 0, top = 0;
        Uint32 lastUsed = 0;
    };
    bool themed() const { return style_ == nullptr || style_ == &boardStyles().front(); }
    SDL_Texture* loadRounded(const std::string& path, float radius, std::string& error);
    void squares(const SDL_Rect& rect, SDL_Color light, SDL_Color dark);
    // Police 0 : celles de l'application. Les suivantes, celles de la console, pour les autres écritures.
    struct Source { const void* data = nullptr; std::size_t size = 0; std::string path; int kind = 0; };
    void findSystemFonts();
    TTF_Font* font(int size, bool bold, int source = 0);
    std::vector<std::pair<TTF_Font*, std::string>> runs(const std::string& value, int size, bool bold);
    int measure(const std::string& value, int size, bool bold);
    int write(const std::string& value, int x, int y, int size, SDL_Color color, Align align, bool bold, int maxWidth);
    std::vector<std::string> wrap(const std::string& value, int width, int size);
    void clearFonts();
    const Label& label(const std::string& value, int size, bool bold);
    SDL_Texture* loadImage(const std::string& path, int size, std::string& error);
    void clearLabels();
    void updateScale();

    const Theme* theme_ = &themes().front();
    std::string assets_;
    SDL_Window* window_ = nullptr;
    SDL_Renderer* renderer_ = nullptr;
    SDL_Texture* disc_ = nullptr;
    SDL_Texture* blur_ = nullptr;
    SDL_Texture* board_ = nullptr;
    SDL_Texture* pieces_[2][6]{};
    const BoardStyle* style_ = nullptr;
    std::map<std::string, SDL_Texture*> images_;
    float scale_ = 1.0F;
    std::map<std::tuple<int, bool, int>, TTF_Font*> fonts_;
    std::vector<Source> systemFonts_;
    std::map<std::string, int> widths_;
    std::map<std::string, Label> labels_;
};
