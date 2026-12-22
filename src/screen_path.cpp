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
            medal(app, i, rect.x + 55, rect.y + 44, 33, open);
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
            const SDL_Rect tile{at.x - 38, at.y - 38, 76, 76};
            if (selected) app.gfx.round({at.x - 44, at.y - 44, 88, 88}, 27, t.text);
            if (open) {
                app.gfx.image(std::string("rangs/") + ranks()[rank_].icon + "-case", tile);
                // Ombre sous le numéro : il reste lisible sur les rangs clairs.
                app.gfx.text(std::to_string(i + 1), at.x + 1, at.y - 19, 32, {0, 0, 0, 90}, Align::Center, true);
                app.gfx.text(std::to_string(i + 1), at.x, at.y - 21, 32, {255, 255, 255, 255}, Align::Center, true);
            } else {
                app.gfx.round(tile, 22, mix(t.raised, t.muted, 0.12F));
                app.gfx.image("badges/cadenas", {at.x - 17, at.y - 18, 34, 34});
            }
            for (int k = 0; k < 3; ++k) {
                app.gfx.image(k < stars ? "badges/etoile" : "badges/etoile-vide", {at.x - 36 + k * 25, at.y + 48 - (k == 1 ? -4 : 0), 22, 22}, open && (k < stars || t.card.r < 128) ? 255 : 90);
            }
            app.zone({at.x - 48, at.y - 48, 96, 120}, i);
        }

        const SDL_Rect info{40, 530, 1200, 122};
        app.gfx.round(info, 22, t.card);
        const bool open = levelOpen(s, level_);
        medal(app, rank_, info.x + 66, info.y + 61, 42, open);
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
    app.gfx.image(std::string("rangs/") + ranks()[rank].icon, {x - radius, y - radius, radius * 2, radius * 2}, open ? 255 : 105);
    if (open) return;
    const int corner = radius * 5 / 7, size = radius * 2 / 5;
    app.gfx.circle(x + corner, y + corner, size, app.theme().card);
    app.gfx.image("badges/cadenas", {x + corner - size * 3 / 4, y + corner - size * 3 / 4, size * 3 / 2, size * 3 / 2});
}

std::unique_ptr<Screen> makePathScreen() { return std::make_unique<PathScreen>(); }
