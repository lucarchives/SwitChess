#include "app.hpp"

#include <SDL.h>

#include <cstdio>
#include <filesystem>
#include <string>

#ifdef CHESS_NX_SWITCH
#include <switch.h>
#endif

int main(int argc, char** argv) {
    AppPaths paths;
#ifdef CHESS_NX_SWITCH
    if (R_FAILED(romfsInit())) return 1;
    const bool network = R_SUCCEEDED(socketInitializeDefault());
    paths = {"romfs:/assets", "sdmc:/switch/SwitChess", "sdmc:/switch/ChessSkins", ""};
    // Chemin donné par le Homebrew Menu : le fichier peut avoir été renommé ou rangé ailleurs.
    const std::string program = argc > 0 && argv[0] != nullptr ? argv[0] : "";
    if (program.rfind("sdmc:/", 0) == 0 && program.size() > 4 && program.compare(program.size() - 4, 4, ".nro") == 0) {
        paths.program = program;
        update::clean(program);
    }
    // Reprend les réglages et la progression de l'ancien nom, Caissa NX.
    std::error_code ignored;
    if (!std::filesystem::exists(paths.data, ignored) && std::filesystem::exists("sdmc:/switch/CaissaNX", ignored)) {
        std::filesystem::rename("sdmc:/switch/CaissaNX", paths.data, ignored);
    }
#else
    (void)argc, (void)argv;
    const bool network = true;
    char* preferences = SDL_GetPrefPath("lucarchives", "SwitChess");
    const std::string base = preferences != nullptr ? preferences : "./";
    SDL_free(preferences);
    char* executable = SDL_GetBasePath();
    paths = {(executable != nullptr ? std::string(executable) : std::string("./")) + "assets",
             base + "donnees", base + "ChessSkins", ""};
    SDL_free(executable);
#endif
    int status = 0;
    bool restart = false;
    {
        App app;
        std::string error;
        if (app.initialize(paths, false, network, error)) {
            app.run();
            restart = app.restart;
        } else {
            std::fprintf(stderr, "Démarrage impossible : %s\n", error.c_str());
            status = 1;
        }
        app.shutdown();
    }
    SDL_Quit();
#ifdef CHESS_NX_SWITCH
    if (network) socketExit();
    romfsExit();
    // Le fichier n'est remplaçable qu'une fois romfs, qui le lit, refermé.
    if (update::apply(paths.program) && restart && envHasNextLoad()) {
        envSetNextLoad(paths.program.c_str(), ('"' + paths.program + '"').c_str());
    }
#else
    (void)restart;
#endif
    return status;
}
