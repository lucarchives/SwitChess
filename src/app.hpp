#pragma once

#include "lang.hpp"
#include "audio.hpp"
#include "chesscom.hpp"
#include "gfx.hpp"
#include "history.hpp"
#include "http_client.hpp"
#include "input.hpp"
#include "lichess_client.hpp"
#include "online.hpp"
#include "openings.hpp"
#include "practice.hpp"
#include "puzzles.hpp"
#include "revisions.hpp"
#include "saved_game.hpp"
#include "settings.hpp"
#include "texture_packs.hpp"
#include "updater.hpp"

#include <functional>
#include <memory>
#include <random>
#include <string>
#include <vector>

class App;
class GameRecord;

class Screen {
public:
    virtual ~Screen() = default;
    virtual void update(App& app, const Input& input) = 0;
    virtual bool twoPads() const { return false; }  // une manette par joueur tant que cet écran est ouvert
    virtual void draw(App& app) = 0;
    virtual void resumed(App&) {}  // redevient l'écran du dessus
    virtual const GameRecord* record() const { return nullptr; }  // partie en cours, pour les tests
    virtual bool acceptsOnlineGame() const { return false; }
};

struct AppPaths {
    std::string assets;
    std::string data;
    std::string skins;
    std::string program;  // fichier à remplacer lors d'une mise à jour, vide sur ordinateur
};

class App {
public:
    bool initialize(const AppPaths& paths, bool hidden, bool network, std::string& error);
    void shutdown();
    // Traite une image ; false quand l'application doit se fermer.
    bool frame(const Input& input);
    void run();

    void push(std::unique_ptr<Screen> screen);
    void pop();
    void replace(std::unique_ptr<Screen> screen);
    void quit() { running_ = false; }

    // Zones tactiles déclarées pendant draw() et utilisées à l'image suivante.
    // Un identifiant négatif déclenche l'action de bouton correspondante.
    void zone(const SDL_Rect& rect, int id) { zones_.push_back({rect, id}); }
    void actionZone(const SDL_Rect& rect, Action action) { zone(rect, -static_cast<int>(action)); }
    // Une manette par joueur : à demander avant d'ouvrir un écran twoPads().
    bool pairPads() { return reader_.pair(); }
    bool padsReady() const { return reader_.ready(); }
    bool dialogOpen() const { return dialog_ != nullptr; }
    int hit(int x, int y) const;
    // Déplace le focus vers la zone la plus proche dans la direction demandée.
    int navigate(int focus, Action direction) const;

    void toast(const std::string& message);
    using Choice = std::function<void(int)>;
    // B ou un appui à l'extérieur ferme sans appeler le retour.
    void ask(const std::string& title, const std::string& message,
             std::vector<std::string> options, Choice choice, bool danger = false);
    using TextResult = std::function<void(const std::string&)>;
    void askText(const std::string& title, const std::string& guide, const std::string& initial,
                 std::size_t maxBytes, bool secret, TextResult result);

    std::string san(const std::string& value) const {
        return settings.localNotation ? localSan(value) : value;
    }
    const Theme& theme() const { return gfx.theme(); }
    void applyTheme();
    void applyLanguage();  // langue des réglages : textes et polices
    void applySkin();
    Uint32 now() const { return now_; }

    Gfx gfx;
    AudioPlayer audio;
    Settings settings;
    SavedGames saved;
    History history;
    Revisions revisions;
    OpeningBook openings;
    PuzzleSet puzzles;
    HttpClient http;
    Updater updater;
    bool restart = false;  // relancer après la fermeture
    chesscom::Client chesscom{http};
    LichessLibrary library{http};
    std::unique_ptr<lichess::LichessClient> lichess;
    Online online;
    std::unique_ptr<TexturePackManager> skins;
    std::mt19937 random{std::random_device{}()};
    float focusGrow = 0;  // agrandissement animé de la carte sélectionnée
    void trackFocus(const SDL_Rect& rect);

    Screen* top() const { return screens_.empty() ? nullptr : screens_.back().get(); }

private:
    std::string assets_;
    struct Zone {
        SDL_Rect rect;
        int id;
    };
    struct Dialog {
        std::string title, message;
        std::vector<std::string> options;
        Choice choice;
        bool danger = false;
        int focus = 0;
        bool text = false, secret = false;
        TextResult result;
    };
    void updateDialog(const Input& input);
    void drawDialog();
    void applyPending();

    std::vector<std::unique_ptr<Screen>> screens_;
    std::vector<std::function<void()>> pending_;
    std::vector<Zone> zones_;
    std::unique_ptr<Dialog> dialog_;
    InputReader reader_;
    std::string toast_;
    Uint32 toastAt_ = 0;
    Uint32 toastUntil_ = 0;
    Uint32 transitionAt_ = 0;
    Uint32 now_ = 0;
    SDL_Rect focusRect_{};
    Uint32 focusAt_ = 0;
    bool running_ = true;
};
