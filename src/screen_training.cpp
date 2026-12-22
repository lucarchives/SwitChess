// Préparation d'une partie d'entraînement : camp, adversaire et aides.
#include "bots.hpp"
#include "screens.hpp"
#include "widgets.hpp"

namespace {

using chess::Color;
using chess::PieceType;

class TrainingScreen : public Screen {
public:
    void update(App& app, const Input& input) override {
        if (input.action == Action::Back) return app.pop();
        const int chosen = focus_.update(app, input);
        if (input.action == Action::Plus || chosen == Start) return start(app);
        if ((input.action == Action::Y || chosen == Random) && app.settings.trainSide != 2) return randomBot(app);
        if (input.action == Action::L) return cycle(app, -1);
        if (input.action == Action::R) return cycle(app, 1);
        if (chosen < 0) return;
        if (chosen < 4) app.settings.trainSide = chosen == 2 ? 3 : chosen == 3 ? 2 : chosen;
        else if (chosen == Previous || chosen == Next) return cycle(app, chosen == Next ? 1 : -1);
        else if (chosen >= Aids) app.settings.trainAids[chosen - Aids] = !app.settings.trainAids[chosen - Aids];
        app.settings.save();
    }

    void draw(App& app) override {
        const Theme& t = app.theme();
        header(app, "Entraînement", "Les aides restent modifiables pendant la partie");
        app.gfx.text("Vous jouez", 42, 104, 18, t.muted, Align::Left, true);
        static const char* sides[4] = {"Blancs", "Noirs", "Hasard", "Les deux"};
        for (int i = 0; i < 4; ++i) {
            static constexpr int order[4] = {0, 1, 3, 2};
            const SDL_Rect rect{40 + i * 122, 132, 114, 150};
            const bool on = app.settings.trainSide == order[i];
            card(app, rect, focus_.id == i, 20);
            app.gfx.round({rect.x + 13, rect.y + 16, 88, 88}, 18, app.gfx.darkSquare());
            if (i < 2) {
                app.gfx.piece({PieceType::King, i == 0 ? Color::White : Color::Black}, {rect.x + 21, rect.y + 23, 72, 72});
            } else if (i == 2) {
                app.gfx.text("?", rect.x + 57, rect.y + 25, 54, SDL_Color{250, 250, 250, 255}, Align::Center, true);
            } else {
                app.gfx.piece({PieceType::King, Color::White}, {rect.x + 13, rect.y + 34, 50, 50});
                app.gfx.piece({PieceType::King, Color::Black}, {rect.x + 51, rect.y + 34, 50, 50});
            }
            app.gfx.text(sides[i], rect.x + 57, rect.y + 113, 19, on ? t.accent : t.text, Align::Center, true);
            if (on) app.gfx.image("badges/bon", {rect.x + rect.w - 26, rect.y - 5, 30, 30});
            app.zone(rect, i);
        }

        app.gfx.text("Adversaire", 42, 306, 18, t.muted, Align::Left, true);
        const SDL_Rect box{40, 334, 480, 172};
        card(app, box, false, 20);
        if (app.settings.trainSide == 2) {
            app.gfx.text("Sans adversaire", box.x + 28, box.y + 36, 26, t.text, Align::Left, true);
            app.gfx.paragraph("Vous déplacez les deux camps, pour essayer une idée ou refaire une partie.", box.x + 28, box.y + 82, 424, 19, t.muted);
        } else {
            const BotProfile& bot = botByKey(app.settings.bot);
            app.gfx.portrait(bot.key, {box.x + 18, box.y + 18, 136, 136}, 26);
            app.gfx.text(bot.name, box.x + 174, box.y + 26, 30, t.text, Align::Left, true, 170);
            app.gfx.text("Elo " + std::to_string(bot.elo), box.x + 174, box.y + 68, 21, t.accent, Align::Left, true);
            app.gfx.paragraph(bot.title, box.x + 174, box.y + 102, 172, 17, t.muted);
            const std::pair<const char*, SDL_Rect> controls[3] = {{"<", {box.x + 350, box.y + 28, 54, 54}}, {">", {box.x + 412, box.y + 28, 54, 54}},
                                                                  {"Hasard", {box.x + 350, box.y + 92, 116, 50}}};
            for (int i = 0; i < 3; ++i) {
                button(app, controls[i].second, controls[i].first, focus_.id == Previous + i);
                app.zone(controls[i].second, Previous + i);
            }
        }
        const SDL_Rect go{40, 536, 480, 84};
        button(app, go, "Commencer", focus_.id == Start, true);
        app.zone(go, Start);

        app.gfx.text("Aides", 562, 104, 18, t.muted, Align::Left, true);
        static const std::pair<const char*, const char*> aids[AidCount] = {
            {"Bilan en direct", "Chaque coup est jugé et expliqué dès qu'il est joué"},
            {"Coups possibles", "Les cases où va la pièce que vous touchez"},
            {"Menaces", "Vos pièces en danger, et ce que prépare l'adversaire"},
            {"Meilleurs coups", "Les trois meilleurs coups selon Stockfish"},
            {"Pré-coups", "Préparez vos coups pendant que l'adversaire réfléchit"},
        };
        for (int i = 0; i < AidCount; ++i) {
            const SDL_Rect rect{560, 132 + i * 99, 680, 90};
            const bool on = app.settings.trainAids[i];
            card(app, rect, focus_.id == Aids + i, 18);
            app.gfx.text(aids[i].first, rect.x + 24, rect.y + 17, 23, t.text, Align::Left, true);
            app.gfx.text(aids[i].second, rect.x + 24, rect.y + 51, 17, t.muted, Align::Left, false, 540);
            const SDL_Rect track{rect.x + rect.w - 86, rect.y + 28, 62, 34};
            app.gfx.round(track, 17, on ? t.accent : mix(t.card, t.muted, 0.35F));
            app.gfx.circle(track.x + (on ? 45 : 17), track.y + 17, 12, on ? t.onAccent : t.card);
            app.zone(rect, Aids + i);
        }
        footer(app, {{Action::Confirm, "Choisir"}, {Action::L, "Précédent"}, {Action::R, "Suivant"}, {Action::Y, "Bot au hasard"},
                     {Action::Plus, "Commencer"}, {Action::Back, "Retour"}});
    }

private:
    static constexpr int Previous = 10, Next = 11, Random = 12, Aids = 20, Start = 100;

    static void cycle(App& app, int step) {
        if (app.settings.trainSide == 2) return;
        const int count = static_cast<int>(bots().size());
        int index = 0;
        for (int i = 0; i < count; ++i) if (app.settings.bot == bots()[i].key) index = i;
        app.settings.bot = bots()[(index + step + count) % count].key;
        app.settings.save();
    }

    static void start(App& app) {
        GameSetup setup;
        setup.training = true;
        setup.bot = app.settings.trainSide != 2;
        chooseSide(app, setup, app.settings.trainSide == 2 ? 0 : app.settings.trainSide);
        setup.opponent = app.settings.bot;
        resumeOr(app, setup, [&app, setup] { app.push(makeGameScreen(setup)); });
    }

    Focus focus_{Start};
};

}  // namespace

std::unique_ptr<Screen> makeTrainingScreen() { return std::make_unique<TrainingScreen>(); }
