// Parcours de problèmes : dix rangs de dix niveaux, de plus en plus difficiles.
#include "puzzle_path.hpp"
#include "screens.hpp"
#include "widgets.hpp"

#include <algorithm>

namespace {

class PathScreen : public Screen {
public:
    void update(App& app, const Input& input) override {
        if (input.action == Action::Back) return app.pop();
        if (rank_ < 0) select(currentLevel(app.settings));
        if (input.action == Action::L || input.action == Action::R) {
            const int rank = std::clamp(rank_ + (input.action == Action::R ? 1 : -1), 0, RankCount - 1);
            if (rank != rank_) select(rank * LevelsPerRank);
            return;
        }
        const int chosen = focus_.update(app, input);
        if (focus_.id >= 0 && focus_.id < LevelsPerRank) level_ = rank_ * LevelsPerRank + focus_.id;
        if (chosen >= 100 && chosen < 100 + RankCount) {
            rank_ = chosen - 100;
            level_ = rank_ * LevelsPerRank;
            return;
        }
        // Au doigt, toucher un niveau le sélectionne ; « Jouer » le lance.
        const bool launch = input.action == Action::Plus || chosen == PlayId ||
                            (chosen >= 0 && chosen < LevelsPerRank && !input.tapped);
        if (!launch) return;
        if (!levelOpen(app.settings, level_)) return app.toast("Terminez d'abord le niveau précédent");
        app.push(makeLevelScreen(level_));
    }

    void draw(App& app) override {
        if (rank_ < 0) select(currentLevel(app.settings));
        const Theme& t = app.theme();
        const Settings& s = app.settings;
        header(app, "Parcours", say("{0} étoiles sur {1}", {std::to_string(totalStars(s)), std::to_string(LevelCount * 3)}));
        for (int i = 0; i < RankCount; ++i) {
            const Rank& rank = ranks()[i];
            const SDL_Rect rect{40 + i * 121, 98, 111, 118};
            const bool open = levelOpen(s, i * LevelsPerRank);
            card(app, rect, focus_.id == 100 + i, 18);
            if (i == rank_ && focus_.id != 100 + i) app.gfx.ring(rect, 18, 2, t.accent, t.raised);
            medal(app, i, rect.x + 55, rect.y + 46, 32, open);
            app.gfx.text(rank.name, rect.x + 55, rect.y + 86, 17, open ? t.text : t.muted, Align::Center, true, 105);
            app.zone(rect, 100 + i);
        }

        const SDL_Rect map{40, 228, 1200, 290};
        app.gfx.ring(map, 26, 1, mix(t.card, t.muted, 0.3F), t.card);
        const auto place = [&](int i) { return SDL_Point{map.x + 78 + i * 116, map.y + (i % 2 == 0 ? 180 : 84)}; };
        for (int i = 0; i + 1 < LevelsPerRank; ++i) {
            const SDL_Point a = place(i), b = place(i + 1);
            const bool done = s.levelStars(rank_ * LevelsPerRank + i) > 0;
            app.gfx.line(a.x, a.y, b.x, b.y, 8, done ? ranks()[rank_].color : t.raised);
        }
        for (int i = 0; i < LevelsPerRank; ++i) {
            const int level = rank_ * LevelsPerRank + i, stars = s.levelStars(level);
            const SDL_Point at = place(i);
            const bool open = levelOpen(s, level), selected = level == level_;
            if (selected) app.gfx.circle(at.x, at.y, 46, t.text);
            app.gfx.circle(at.x, at.y, selected ? 41 : 38, open ? mix(ranks()[rank_].color, {0, 0, 0, 255}, 0.35F) : mix(t.raised, {0, 0, 0, 255}, 0.25F));
            app.gfx.circle(at.x, at.y - 3, selected ? 38 : 35, open ? ranks()[rank_].color : t.raised);
            if (open) app.gfx.text(std::to_string(i + 1), at.x, at.y - 23, 32, {30, 28, 34, 255}, Align::Center, true);
            else app.gfx.image("badges/cadenas", {at.x - 17, at.y - 21, 34, 34});
            for (int k = 0; k < 3; ++k) {
                app.gfx.image(k < stars ? "badges/etoile" : "badges/etoile-vide", {at.x - 36 + k * 25, at.y + 46 - (k == 1 ? -4 : 0), 22, 22}, open && (k < stars || t.card.r < 128) ? 255 : 90);
            }
            app.zone({at.x - 48, at.y - 48, 96, 120}, i);
        }

        const SDL_Rect info{40, 530, 1200, 122};
        app.gfx.round(info, 22, t.card);
        const bool open = levelOpen(s, level_);
        medal(app, rank_, info.x + 66, info.y + 61, 40, open);
        app.gfx.text(levelName(level_), info.x + 130, info.y + 16, 28, t.text, Align::Left, true);
        app.gfx.text(say("Difficulté {0}", {std::to_string(levelRating(level_))}), info.x + 130, info.y + 54, 19, t.accent, Align::Left, true);
        app.gfx.text(open ? "5 problèmes. Trouvez-en au moins 3 du premier coup pour débloquer la suite, 5 pour trois étoiles."
                          : "Verrouillé : terminez le niveau précédent pour l'ouvrir.",
                     info.x + 130, info.y + 84, 17, t.muted, Align::Left, false, 770);
        const SDL_Rect go{info.x + 930, info.y + 26, 246, 70};
        button(app, go, !open ? "Verrouillé" : s.levelStars(level_) > 0 ? "Rejouer" : "Jouer", focus_.id == PlayId, open);
        app.zone(go, PlayId);
        footer(app, {{Action::Confirm, "Jouer"}, {Action::L, "Rang précédent"}, {Action::R, "Rang suivant"}, {Action::Back, "Retour"}});
    }

private:
    void select(int level) {
        level_ = level;
        rank_ = level / LevelsPerRank;
        focus_.id = level % LevelsPerRank;
    }

    static constexpr int PlayId = 200;
    Focus focus_;
    int rank_ = -1, level_ = 0;
};

}  // namespace

void medal(App& app, int rank, int x, int y, int radius, bool open) {
    const Theme& t = app.theme();
    const SDL_Color base = open ? ranks()[rank].color : t.raised;
    app.gfx.circle(x, y + 2, radius, mix(base, {0, 0, 0, 255}, 0.45F));
    app.gfx.circle(x, y, radius, mix(base, {255, 255, 255, 255}, open ? 0.35F : 0.05F));
    app.gfx.circle(x, y, radius - radius / 8, base);
    const int side = radius * 3 / 2;
    if (open) app.gfx.piece({ranks()[rank].piece, chess::Color::White}, {x - side / 2, y - side / 2, side, side});
    else app.gfx.image("badges/cadenas", {x - side / 3, y - side / 3, side * 2 / 3, side * 2 / 3});
}

std::unique_ptr<Screen> makePathScreen() { return std::make_unique<PathScreen>(); }
