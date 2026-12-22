#include "screens.hpp"
#include "widgets.hpp"

#include <algorithm>
#include <cstdio>

namespace {

std::string megabytes(std::size_t bytes) {
    char text[16];
    std::snprintf(text, sizeof(text), "%.1f", static_cast<double>(bytes) / 1e6);
    return text;
}

class UpdateScreen : public Screen {
public:
    void update(App& app, const Input& input) override {
        Updater& updater = app.updater;
        if (first_) {
            first_ = false;
            if (updater.state() != Updater::State::Available) updater.check();
        }
        if (input.action == Action::Back) return app.pop();
        if (focus_.update(app, input) != 1) return;
        switch (updater.state()) {
            case Updater::State::Available:
                if (!updater.possible()) return app.toast("Sur ordinateur, téléchargez la nouvelle version sur GitHub");
                return updater.download();
            case Updater::State::Ready:
                app.restart = true;
                return app.quit();
            case Updater::State::UpToDate:
            case Updater::State::Failed: return updater.check();
            default: return;
        }
    }

    void draw(App& app) override {
        using State = Updater::State;
        const Theme& t = app.theme();
        const Updater& updater = app.updater;
        const State state = updater.state();
        header(app, "Mise à jour", say("Version installée : {0}", {update::currentVersion()}));
        const SDL_Rect box{240, 130, 800, 440};
        app.gfx.shadow(box);
        app.gfx.round(box, 22, t.card);
        app.gfx.image("reglages/maj", {box.x + box.w / 2 - 48, box.y + 36, 96, 96});

        std::string title, detail, action;
        switch (state) {
            case State::Idle:
            case State::Checking: title = "Recherche d'une nouvelle version..."; break;
            case State::UpToDate:
                title = "SwitChess est à jour";
                detail = "Vous avez déjà la dernière version publiée.";
                action = "Vérifier à nouveau";
                break;
            case State::Available:
                title = say("La version {0} est disponible", {updater.version()});
                detail = say("Téléchargement de {0} Mo depuis GitHub. Réglages, parties et progression sont conservés.", {megabytes(updater.size())});
                action = "Télécharger et installer";
                break;
            case State::Downloading:
                title = say("Téléchargement de la version {0}", {updater.version()});
                detail = say("{0} Mo sur {1}. Vous pouvez continuer à jouer pendant ce temps.", {megabytes(updater.received()), megabytes(updater.size())});
                break;
            case State::Installing: title = "Installation..."; break;
            case State::Ready:
                title = say("La version {0} est prête", {updater.version()});
                detail = "Elle sera mise en place à la fermeture de l'application. N'éteignez pas la console à ce moment-là.";
                action = "Redémarrer SwitChess";
                break;
            case State::Failed:
                title = "Mise à jour impossible";
                detail = updater.error();
                action = "Réessayer";
                break;
        }
        app.gfx.text(title, box.x + box.w / 2, box.y + 156, 30, t.text, Align::Center, true, box.w - 80);
        if (!detail.empty()) app.gfx.paragraph(detail, box.x + 80, box.y + 212, box.w - 160, 21, t.muted, 90);
        if (state == State::Downloading) {
            const SDL_Rect bar{box.x + 80, box.y + 330, box.w - 160, 16};
            const double part = updater.size() == 0 ? 0 : std::min(1.0, static_cast<double>(updater.received()) / updater.size());
            app.gfx.round(bar, 8, t.raised);
            if (part > 0) app.gfx.round({bar.x, bar.y, std::max(16, static_cast<int>(bar.w * part)), bar.h}, 8, t.accent);
        }
        if (action.empty()) return footer(app, {{Action::Back, "Retour"}});
        const SDL_Rect go{box.x + 200, box.y + 330, 400, 66};
        button(app, go, action, true, true);
        app.zone(go, 1);
        footer(app, {{Action::Confirm, action}, {Action::Back, "Retour"}});
    }

private:
    Focus focus_{1};
    bool first_ = true;
};

}  // namespace

std::unique_ptr<Screen> makeUpdateScreen() { return std::make_unique<UpdateScreen>(); }
