// Profil : niveau estimé, précision, ouvertures et résultats contre chaque bot.
#include "bots.hpp"
#include "screens.hpp"
#include "widgets.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace {

using chess::Color;

class ProfileScreen : public Screen {
public:
    void update(App& app, const Input& input) override {
        if (input.action == Action::Back) return app.pop();
        const int chosen = focus_.update(app, input);
        if (chosen == 0 || input.action == Action::X) app.push(makeHistoryScreen());
        else if (chosen == 1 || input.action == Action::Y) app.push(makeMistakesScreen());
    }

    void resumed(App&) override { fresh_ = false; }

    void draw(App& app) override {
        if (!fresh_) {
            stats_ = app.history.statistics();
            fresh_ = true;
        }
        const Theme& t = app.theme();
        header(app, "Mon profil", "Calculé sur vos parties terminées depuis la version 2.4");
        drawFigures(app);
        drawAccuracy(app, {40, 236, 392, 314});
        drawOpenings(app, {444, 236, 392, 314});
        drawBots(app, {848, 236, 392, 314});
        const std::size_t due = app.revisions.dueMistakes(today()).size();
        const struct { const char* icon; const char* name; std::string detail; } links[2] = {
            {"progres/historique", "Mes parties", plural(app.history.games().size(), "partie enregistrée", "parties enregistrées")},
            {"progres/erreurs", "Mes erreurs", due == 0 ? tr("Rien à revoir aujourd'hui") : plural(due, "position à revoir", "positions à revoir")}};
        for (int i = 0; i < 2; ++i) {
            const SDL_Rect rect{40 + i * 606, 562, 594, 90};
            card(app, rect, focus_.id == i, 20);
            app.gfx.image(links[i].icon, {rect.x + 16, rect.y + 14, 62, 62});
            app.gfx.text(links[i].name, rect.x + 96, rect.y + 16, 25, t.text, Align::Left, true, 460);
            app.gfx.text(links[i].detail, rect.x + 96, rect.y + 52, 17, i == 1 && due > 0 ? t.accent : t.muted, Align::Left, false, 460);
            app.zone(rect, i);
        }
        footer(app, {{Action::Confirm, "Ouvrir"}, {Action::X, "Mes parties"}, {Action::Y, "Mes erreurs"}, {Action::Back, "Retour"}});
    }

private:
    static double mean(const std::vector<double>& values) {
        return values.empty() ? 0 : std::accumulate(values.begin(), values.end(), 0.0) / static_cast<double>(values.size());
    }

    void drawFigures(App& app) {
        const Theme& t = app.theme();
        const auto box = [&](int i) {
            const SDL_Rect rect{40 + i * 303, 104, 291, 120};
            app.gfx.round(rect, 20, t.card);
            return rect;
        };
        const auto figure = [&](const SDL_Rect& rect, const std::string& name, const std::string& value, const std::string& detail, SDL_Color ink) {
            app.gfx.text(name, rect.x + 20, rect.y + 12, 16, t.muted, Align::Left, true, 251);
            app.gfx.text(value, rect.x + 20, rect.y + 32, 44, ink, Align::Left, true, 251);
            app.gfx.text(detail, rect.x + 20, rect.y + 90, 15, t.muted, Align::Left, false, 251);
        };
        const int missing = GamesForElo - static_cast<int>(rated());
        figure(box(0), "Elo estimé", stats_.elo > 0 ? std::to_string(stats_.elo) : "-",
               stats_.elo > 0 ? tr(levelText(stats_.elo)) + "  ·  " + plural(static_cast<std::size_t>(stats_.eloGames), "partie", "parties")
                              : say("Encore {0} contre un bot", {plural(static_cast<std::size_t>(std::max(1, missing)), "partie", "parties")}), t.accent);

        const SDL_Rect games = box(1);
        const Tally& all = stats_.all;
        app.gfx.text("Victoires, nulles, défaites", games.x + 20, games.y + 12, 16, t.muted, Align::Left, true, 251);
        const int parts[3] = {all.won, all.drawn, all.lost};
        const SDL_Color colors[3] = {inkOf(t, Good), t.muted, inkOf(t, Danger)};
        for (int i = 0; i < 3; ++i) app.gfx.text(std::to_string(parts[i]), games.x + 50 + i * 95, games.y + 38, 34, colors[i], Align::Center, true);
        bar(app, {games.x + 20, games.y + 94, 251, 10}, all);

        figure(box(2), "Précision moyenne", stats_.accuracy.empty() ? "-" : std::to_string(std::lround(mean(stats_.accuracy))) + " %",
               stats_.accuracy.empty() ? tr("Faites le bilan d'une partie") : plural(stats_.accuracy.size(), "partie analysée", "parties analysées"), t.text);
        const Settings& s = app.settings;
        figure(box(3), "Problèmes", std::to_string(s.puzzleRating),
               plural(static_cast<std::size_t>(s.puzzlesSolved), "résolu", "résolus") + "  ·  " + say("Record : {0}", {std::to_string(s.bestStreak)}), t.text);
    }

    std::size_t rated() const {
        std::size_t count = 0;
        for (const Statistics::Bot& bot : stats_.bots) count += static_cast<std::size_t>(bot.tally.total());
        return count;
    }

    static void bar(App& app, const SDL_Rect& rect, const Tally& tally) {
        const Theme& t = app.theme();
        app.gfx.round(rect, rect.h / 2, t.raised);
        if (tally.total() == 0) return;
        const int won = rect.w * tally.won / tally.total(), drawn = rect.w * tally.drawn / tally.total();
        app.gfx.round(rect, rect.h / 2, tally.lost > 0 ? Danger : tally.drawn > 0 ? t.muted : Good);
        if (drawn > 0 && tally.lost > 0) app.gfx.fill({rect.x + won, rect.y, drawn, rect.h}, t.muted);
        if (won > 0 && won < rect.w) {
            app.gfx.round({rect.x, rect.y, std::max(rect.h, won), rect.h}, rect.h / 2, Good);
            if (won > rect.h) app.gfx.fill({rect.x + won - rect.h / 2, rect.y, rect.h / 2, rect.h}, Good);
        }
    }

    static void title(App& app, const SDL_Rect& rect, const char* text) {
        app.gfx.round(rect, 22, app.theme().card);
        app.gfx.text(text, rect.x + 22, rect.y + 16, 20, app.theme().text, Align::Left, true, rect.w - 44);
    }

    static void empty(App& app, const SDL_Rect& rect, const char* text) {
        app.gfx.paragraph(text, rect.x + 30, rect.y + 120, rect.w - 60, 18, app.theme().muted, 100);
    }

    void drawAccuracy(App& app, const SDL_Rect& rect) {
        const Theme& t = app.theme();
        title(app, rect, "Précision au fil des parties");
        std::vector<double> values = stats_.accuracy;
        if (values.size() < 2) return empty(app, rect, "La courbe apparaît après deux parties analysées.");
        if (values.size() > 20) values.erase(values.begin(), values.end() - 20);
        const SDL_Rect area{rect.x + 58, rect.y + 62, rect.w - 84, rect.h - 104};
        // L'échelle s'ajuste, pour que les progrès se voient.
        const double low = std::floor(std::min(*std::min_element(values.begin(), values.end()), 90.0) / 10) * 10;
        for (int k = 0; k <= 2; ++k) {
            const double level = low + (100 - low) * k / 2;
            const int y = area.y + area.h - area.h * k / 2;
            app.gfx.fill({area.x, y, area.w, 1}, withAlpha(t.muted, 60));
            app.gfx.text(std::to_string(std::lround(level)), area.x - 10, y - 10, 15, t.muted, Align::Right);
        }
        const auto place = [&](std::size_t i) {
            return SDL_Point{area.x + 8 + static_cast<int>((area.w - 16) * i / (values.size() - 1)),
                             area.y + area.h - static_cast<int>(area.h * (values[i] - low) / (100 - low))};
        };
        for (std::size_t i = 0; i + 1 < values.size(); ++i) {
            const SDL_Point a = place(i), b = place(i + 1);
            app.gfx.line(a.x, a.y, b.x, b.y, 4, t.accent);
        }
        for (std::size_t i = 0; i < values.size(); ++i) app.gfx.circle(place(i).x, place(i).y, 5, t.accent);
        app.gfx.text(say("{0} dernières parties", {std::to_string(values.size())}), rect.x + rect.w / 2, rect.y + rect.h - 32, 15, t.muted, Align::Center, false, rect.w - 40);
    }

    void drawOpenings(App& app, const SDL_Rect& rect) {
        const Theme& t = app.theme();
        title(app, rect, "Vos meilleures ouvertures");
        if (stats_.openings.empty()) return empty(app, rect, "Terminez une partie contre un bot pour les voir ici.");
        for (int i = 0; i < std::min(5, static_cast<int>(stats_.openings.size())); ++i) {
            const Statistics::Opening& opening = stats_.openings[static_cast<std::size_t>(i)];
            const int y = rect.y + 56 + i * 50;
            sideIcon(app, opening.color, {rect.x + 20, y, 32, 32});
            app.gfx.text(openingName(opening.name), rect.x + 64, y - 2, 17, t.text, Align::Left, true, 226);
            app.gfx.text(plural(static_cast<std::size_t>(opening.tally.total()), "partie", "parties"), rect.x + 64, y + 20, 14, t.muted);
            app.gfx.text(std::to_string(opening.tally.percent()) + " %", rect.x + rect.w - 20, y + 4, 20, ofPercent(t, opening.tally.percent()), Align::Right, true);
        }
    }

    void drawBots(App& app, const SDL_Rect& rect) {
        const Theme& t = app.theme();
        title(app, rect, "Résultats contre les bots");
        if (stats_.bots.empty()) return empty(app, rect, "Vos adversaires les plus fréquents apparaîtront ici.");
        for (int i = 0; i < std::min(5, static_cast<int>(stats_.bots.size())); ++i) {
            const Statistics::Bot& bot = stats_.bots[static_cast<std::size_t>(i)];
            const BotProfile& profile = botByKey(bot.key);
            const int y = rect.y + 56 + i * 50;
            app.gfx.portrait(profile.key, {rect.x + 18, y - 2, 38, 38}, 10);
            app.gfx.text(profile.name, rect.x + 68, y - 3, 17, t.text, Align::Left, true, 170);
            app.gfx.text("Elo " + std::to_string(profile.elo), rect.x + 68, y + 19, 14, t.muted);
            const int parts[3] = {bot.tally.won, bot.tally.drawn, bot.tally.lost};
            const SDL_Color colors[3] = {inkOf(t, Good), t.muted, inkOf(t, Danger)};
            for (int k = 0; k < 3; ++k) app.gfx.text(std::to_string(parts[k]), rect.x + 272 + k * 42, y + 5, 19, colors[k], Align::Center, true);
        }
    }

    static SDL_Color ofPercent(const Theme& t, int percent) { return inkOf(t, percent >= 60 ? Good : percent >= 40 ? Gold : Danger); }

    Focus focus_;
    Statistics stats_;
    bool fresh_ = false;
};

}  // namespace

std::unique_ptr<Screen> makeProfileScreen() { return std::make_unique<ProfileScreen>(); }
