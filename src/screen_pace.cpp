// Type de partie : classique, blitz ou Chess960, et temps de chaque joueur.
#include "screens.hpp"
#include "widgets.hpp"

#include <iterator>

namespace {

using chess::Color;
using chess::PieceType;

constexpr int Minutes[] = {0, 3, 5, 10, 20, 30};
constexpr std::pair<int, int> Blitz[] = {{3, 0}, {3, 2}, {5, 0}, {5, 3}};  // minutes, secondes par coup
static_assert(std::size(Minutes) == ClockChoices && std::size(Blitz) == BlitzChoices);

std::string minutesText(int minutes, int increment) {
    if (minutes == 0) return tr("Temps illimité");
    if (increment == 0) return say("{0} min", {std::to_string(minutes)});
    return say("{0} min + {1} s", {std::to_string(minutes), std::to_string(increment)});
}

class PaceScreen : public Screen {
public:
    explicit PaceScreen(Pace& pace) : pace_(pace) { focus_.id = pace.mode; }

    void update(App& app, const Input& input) override {
        if (input.action == Action::Back || input.action == Action::Plus) return app.pop();
        const int chosen = focus_.update(app, input);
        if (chosen < 0) return;
        if (chosen == Done) return app.pop();
        if (chosen >= Times) (pace_.mode == Pace::Blitz ? pace_.blitz : pace_.clock) = chosen - Times;
        else pace_.mode = chosen;
        app.settings.save();
    }

    void draw(App& app) override {
        const Theme& t = app.theme();
        header(app, "Type de partie", "Mode de jeu et temps de chaque joueur");
        static const std::pair<const char*, const char*> modes[3] = {
            {"Classique", "Les règles habituelles, avec ou sans pendule."},
            {"Blitz", "Des parties éclair : 3 ou 5 minutes chacun, avec ou sans temps ajouté à chaque coup."},
            {"Chess960", "Les pièces de la première rangée sont mélangées au départ, de la même façon pour les deux camps."},
        };
        for (int i = 0; i < 3; ++i) {
            const SDL_Rect rect{40 + i * 404, 110, 392, 272};
            card(app, rect, focus_.id == i, 24);
            const SDL_Rect art{rect.x + 20, rect.y + 20, 352, 88};
            if (i == Pace::Blitz) drawClock(app, art);
            else drawPieces(app, art, i == Pace::Chess960);
            app.gfx.text(modes[i].first, rect.x + 22, rect.y + 122, 27, pace_.mode == i ? t.accent : t.text, Align::Left, true, 348);
            app.gfx.paragraph(modes[i].second, rect.x + 22, rect.y + 164, 348, 18, t.muted, 98);
            if (pace_.mode == i) app.gfx.image("badges/bon", {rect.x + rect.w - 30, rect.y - 8, 36, 36});
            app.zone(rect, i);
        }

        const bool blitz = pace_.mode == Pace::Blitz;
        const int count = blitz ? BlitzChoices : ClockChoices, width = (1200 - (count - 1) * 12) / count;
        app.gfx.text("Temps par joueur", 42, 404, 18, t.muted, Align::Left, true);
        for (int i = 0; i < count; ++i) {
            const SDL_Rect rect{40 + i * (width + 12), 434, width, 66};
            const bool on = (blitz ? pace_.blitz : pace_.clock) == i, focused = focus_.id == Times + i;
            app.gfx.round(rect, 14, on ? t.accent : t.raised);
            if (focused) card(app, rect, true, 14);
            const std::string label = blitz ? minutesText(Blitz[i].first, Blitz[i].second) : minutesText(Minutes[i], 0);
            app.gfx.text(label, rect.x + width / 2, rect.y + 20, 20, on && !focused ? t.onAccent : on ? t.accent : t.text, Align::Center, true, width - 16);
            app.zone(rect, Times + i);
        }

        GameSetup setup;
        setPace(setup, pace_);
        std::string note = tr(setup.seconds == 0 ? "Sans pendule : prenez tout votre temps." : "La pendule part au premier coup. À zéro, la partie est perdue.");
        if (setup.increment > 0) note += " " + say("Chaque coup joué ajoute {0} secondes.", {std::to_string(setup.increment)});
        if (setup.chess960) note += " " + tr("Pour roquer, déplacez le roi sur sa tour.");
        app.gfx.paragraph(note, 42, 530, 740, 19, t.muted, 110);
        const SDL_Rect done{820, 530, 420, 72};
        button(app, done, "Valider", focus_.id == Done, true);
        app.zone(done, Done);
        footer(app, {{Action::Confirm, "Choisir"}, {Action::Back, "Retour"}});
    }

private:
    static constexpr int Times = 10, Done = 100;

    static void drawPieces(App& app, const SDL_Rect& rect, bool shuffled) {
        static constexpr PieceType usual[8] = {PieceType::Rook, PieceType::Knight, PieceType::Bishop, PieceType::Queen,
                                               PieceType::King, PieceType::Bishop, PieceType::Knight, PieceType::Rook};
        static constexpr PieceType mixed[8] = {PieceType::Bishop, PieceType::Queen, PieceType::Rook, PieceType::Knight,
                                               PieceType::King, PieceType::Knight, PieceType::Rook, PieceType::Bishop};
        const int size = rect.w / 8;
        for (int i = 0; i < 16; ++i) {
            const SDL_Rect cell{rect.x + i % 8 * size, rect.y + i / 8 * size, size, size};
            app.gfx.fill(cell, (i % 8 + i / 8) % 2 == 0 ? app.gfx.lightSquare() : app.gfx.darkSquare());
            const PieceType type = i < 8 ? PieceType::Pawn : (shuffled ? mixed : usual)[i % 8];
            app.gfx.piece({type, Color::White}, {cell.x + 2, cell.y + 2, size - 4, size - 4});
        }
    }

    // Une pendule numérique : à gauche, le joueur au trait.
    static void drawClock(App& app, const SDL_Rect& rect) {
        const Theme& t = app.theme();
        app.gfx.round(rect, 18, app.gfx.darkSquare());
        for (int i = 0; i < 2; ++i) {
            const SDL_Rect face{rect.x + 14 + i * 166, rect.y + 14, 158, 60};
            app.gfx.round(face, 12, i == 0 ? t.accent : t.card);
            app.gfx.text(i == 0 ? "2:47" : "3:00", face.x + 79, face.y + 9, 34, i == 0 ? t.onAccent : t.text, Align::Center, true);
        }
    }

    Pace& pace_;  // dans les réglages, qui durent autant que l'application
    Focus focus_;
};

}  // namespace

void setPace(GameSetup& setup, const Pace& pace) {
    const bool blitz = pace.mode == Pace::Blitz;
    setup.seconds = 60 * (blitz ? Blitz[pace.blitz].first : Minutes[pace.clock]);
    setup.increment = blitz ? Blitz[pace.blitz].second : 0;
    setup.chess960 = pace.mode == Pace::Chess960;
}

void drawStart(App& app, GameSetup& setup) {
    setup.start = chess::initialPosition();
    if (!setup.chess960) return;
    // La position classique fait partie des 960, mais décevrait qui a choisi ce mode.
    do setup.startNumber = static_cast<int>(app.random() % 960); while (setup.startNumber == chess::StandardStart);
    setup.start = chess::chess960Position(setup.startNumber);
}

std::string paceText(const Pace& pace) {
    static const char* names[3] = {"Classique", "Blitz", "Chess960"};
    GameSetup setup;
    setPace(setup, pace);
    return tr(names[pace.mode]) + " · " + minutesText(setup.seconds / 60, setup.increment);
}

void paceButton(App& app, const SDL_Rect& rect, const Pace& pace, bool focused, int id) {
    const Theme& t = app.theme();
    app.gfx.round(rect, 14, t.raised);
    if (focused) card(app, rect, true, 14);
    app.gfx.text(paceText(pace), rect.x + 18, rect.y + rect.h / 2 - 12, 19, t.text, Align::Left, true, rect.w - 56);
    app.gfx.text(">", rect.x + rect.w - 16, rect.y + rect.h / 2 - 13, 20, t.accent, Align::Right, true);
    app.zone(rect, id);
}

std::unique_ptr<Screen> makePaceScreen(Pace& pace) { return std::make_unique<PaceScreen>(pace); }
