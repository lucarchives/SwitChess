// Bilan d'une partie : précision, jugement de chaque coup, explications et reprise des erreurs.
#include "board_view.hpp"
#include "review.hpp"
#include "screens.hpp"
#include "widgets.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {

using chess::Color;

std::string percent(double value) {
    char text[16];
    std::snprintf(text, sizeof text, "%.1f", value);
    for (char& c : text) if (c == '.') c = ',';
    return text;
}

class ReviewScreen : public Screen {
public:
    explicit ReviewScreen(ReviewSetup setup) : setup_(std::move(setup)), record_(setup_.record) {
        board_.flipped = setup_.flipped;
        record_.goTo(0);
        moves_.badge = [this](std::size_t index) -> const char* {
            return qualityInfo(review_->moves()[index].quality).key;
        };
    }

    void update(App& app, const Input& input) override {
        if (!review_) review_ = std::make_unique<GameReview>(record_, app.openings);
        if (!ready_) {
            if (input.action == Action::Back) return app.pop();
            ready_ = review_->ready();
            if (ready_) finished(app);
            return;
        }
        if (summary_) {
            if (input.action == Action::Back) return app.pop();
            if (graphTouched(input)) summary_ = false;
            else if (input.action == Action::Confirm || (input.tapped && app.hit(input.x, input.y) == 1)) {
                summary_ = false;
                record_.goTo(0);
            }
            board_.reset();
            return;
        }
        if (attempt_) return updateAttempt(app, input);
        if (input.action == Action::Back) {
            summary_ = true;
            return;
        }
        if (input.action == Action::Y) board_.flipped = !board_.flipped;
        if (input.action == Action::X) showBest_ = !showBest_;
        if (input.action == Action::Minus || (input.tapped && app.hit(input.x, input.y) == 2)) return startAttempt(app);
        Action action = input.action;
        if (action == Action::Left) action = Action::L;
        if (action == Action::Right || action == Action::Confirm) action = Action::R;
        if (action == Action::Up) jump(app, -1);
        if (action == Action::Down) jump(app, 1);
        browse(record_, action);
        graphTouched(input);
        if (const auto ply = moves_.update(app, input, record_)) record_.goTo(*ply);
        // Toucher la moitié droite du plateau avance, la gauche recule.
        const SDL_Point point{input.x, input.y};
        if (input.tapped && SDL_PointInRect(&point, &board_.rect)) {
            browse(record_, input.x > board_.rect.x + board_.rect.w / 2 ? Action::R : Action::L);
        }
        refresh(app);
    }

    void draw(App& app) override {
        if (!ready_) return drawProgress(app);
        if (summary_) return drawSummary(app);
        drawMoves(app);
    }

private:
    // Analyse terminée : la précision va dans l'historique, les erreurs dans les révisions.
    void finished(App& app) {
        app.audio.play(AudioCue::Notify);
        if (setup_.game > 0) app.history.reviewed(setup_.game, review_->side(Color::White).accuracy, review_->side(Color::Black).accuracy);
        if (!setup_.mine) return;
        const int added = app.revisions.collect(record_, review_->verdict(), *setup_.mine, setup_.opponent, setup_.date);
        if (added > 0) app.toast(say("{0} dans « Mes erreurs »", {plural(added, "position à revoir", "positions à revoir")}));
    }

    const ReviewedMove* current() const {
        return record_.view() == 0 ? nullptr : &review_->moves()[record_.view() - 1];
    }

    void refresh(App& app) {
        const ReviewedMove* move = current();
        board_.badge = move == nullptr ? "" : qualityInfo(move->quality).key;
        board_.show(app, record_);
        board_.arrow.reset();
        // La flèche part de la position d'avant : elle montre ce qu'il fallait jouer.
        if (showBest_ && move != nullptr && move->best && !(*move->best == record_.moves()[record_.view() - 1])) board_.arrow = move->best;
    }

    // Moments importants : erreurs et très bons coups.
    void jump(App& app, int direction) {
        const auto& all = review_->moves();
        for (int i = static_cast<int>(record_.view()) - 1 + direction; i >= 0 && i < static_cast<int>(all.size()); i += direction) {
            const Quality quality = all[i].quality;
            if (quality == Quality::Brilliant || quality == Quality::Great || (isError(quality) && quality != Quality::Inaccuracy)) {
                record_.goTo(static_cast<std::size_t>(i) + 1);
                return;
            }
        }
        app.toast(direction > 0 ? "Aucun moment clé après celui-ci" : "Aucun moment clé avant celui-ci");
    }

    // --- Rejouer une erreur
    void startAttempt(App& app) {
        const ReviewedMove* move = current();
        if (move == nullptr || !isError(move->quality) || !move->best) return app.toast("Choisissez d'abord une erreur");
        attempt_ = std::make_unique<GameRecord>(record_.at(record_.view() - 1));
        solved_ = false;
        board_.badge.clear();
        board_.arrow.reset();
        board_.reset();
        board_.cursor = move->best->from ^ 8;
        message_ = say("Trouvez mieux que {0}", {app.san(record_.sans()[record_.view() - 1])});
    }

    void updateAttempt(App& app, const Input& input) {
        const chess::Move best = *current()->best;
        if (input.action == Action::Back || input.action == Action::Minus || (solved_ && input.action == Action::Confirm)) {
            attempt_.reset();
            board_.reset();
            board_.wrong = board_.hint = -1;
            return refresh(app);
        }
        if (input.action == Action::X && !solved_) {
            board_.hint = best.from;
            message_ = "Jouez la pièce en bleu";
        }
        if (const auto move = board_.update(app, input, !solved_)) {
            if (*move == best) {
                attempt_->play(best);
                solved_ = true;
                board_.wrong = -1;
                board_.badge = "meilleur";
                message_ = "Oui, c'était le meilleur coup !";
                app.audio.play(AudioCue::Notify);
            } else {
                board_.reject(move->to);
                message_ = "Ce n'est pas le meilleur coup, essayez encore";
            }
        }
        board_.show(app, *attempt_);
    }

    // --- Dessin
    const SDL_Rect graph() const { return summary_ ? SDL_Rect{40, 236, 1200, 130} : SDL_Rect{SidePanel.x, 516, SidePanel.w, 76}; }

    bool graphTouched(const Input& input) {
        const SDL_Rect area = graph();
        const SDL_Point point{input.x, input.y};
        if (!(input.tapped || (input.held && !summary_)) || !SDL_PointInRect(&point, &area) || record_.size() == 0) return false;
        const double part = static_cast<double>(input.x - area.x) / area.w;
        record_.goTo(static_cast<std::size_t>(std::lround(part * static_cast<double>(record_.size()))));
        return true;
    }

    void drawGraph(App& app) {
        const Theme& t = app.theme();
        const SDL_Rect area = graph();
        app.gfx.round(area, 14, {58, 62, 68, 255});
        const int count = static_cast<int>(record_.size());
        const auto height = [&](int ply) { return winChance(review_->scoreAt(static_cast<std::size_t>(ply))) / 100 * (area.h - 8) + 4; };
        const auto xOf = [&](int ply) { return area.x + 14 + (area.w - 28) * static_cast<float>(ply) / std::max(1, count); };
        for (int x = 14; x < area.w - 14; ++x) {  // part des Blancs, en clair
            const double at = static_cast<double>(x - 14) / (area.w - 28) * count;
            const int left = std::min(count, static_cast<int>(at)), right = std::min(count, left + 1);
            const int h = static_cast<int>(height(left) + (height(right) - height(left)) * (at - left));
            app.gfx.fill({area.x + x, area.y + area.h - h, 1, h}, {232, 234, 236, 255});
        }
        app.gfx.fill({area.x + 14, area.y + area.h / 2, area.w - 28, 1}, {128, 134, 142, 180});
        for (int i = 0; i < count; ++i) {
            const Quality quality = review_->moves()[static_cast<std::size_t>(i)].quality;
            if (quality != Quality::Brilliant && quality != Quality::Great && quality != Quality::Blunder &&
                quality != Quality::Mistake && quality != Quality::Miss) continue;
            const QualityInfo& info = qualityInfo(quality);
            const int y = area.y + area.h - static_cast<int>(height(i + 1));
            app.gfx.circle(static_cast<int>(xOf(i + 1)), y, summary_ ? 7 : 5, {255, 255, 255, 255});
            app.gfx.circle(static_cast<int>(xOf(i + 1)), y, summary_ ? 5 : 4, {info.r, info.g, info.b, 255});
        }
        if (!summary_) app.gfx.fill({static_cast<int>(xOf(static_cast<int>(record_.view()))) - 1, area.y, 3, area.h}, t.accent);
    }

    void drawProgress(App& app) {
        const Theme& t = app.theme();
        header(app, "Bilan de la partie", setup_.outcome);
        const SDL_Rect box{290, 210, 700, 280};
        app.gfx.shadow(box);
        app.gfx.round(box, 26, t.card);
        const float progress = review_ ? review_->progress() : 0;
        static const char* names[] = {"brillant", "tres-bon", "meilleur", "excellent", "erreur", "gaffe"};
        for (int i = 0; i < 6; ++i) {
            const double wave = std::sin(app.now() / 260.0 - i * 0.7);
            app.gfx.image(std::string("badges/") + names[i], {box.x + 184 + i * 56, box.y + 46 - static_cast<int>(7 * std::max(0.0, wave)), 48, 48});
        }
        app.gfx.text("Analyse des coups...", 640, box.y + 122, 30, t.text, Align::Center, true);
        app.gfx.text(std::to_string(static_cast<int>(progress * 100)) + " %", 640, box.y + 164, 21, t.muted, Align::Center);
        const SDL_Rect bar{box.x + 60, box.y + 210, box.w - 120, 16};
        app.gfx.round(bar, 8, t.raised);
        app.gfx.round({bar.x, bar.y, std::max(16, static_cast<int>(bar.w * progress)), bar.h}, 8, t.accent);
        footer(app, {{Action::Back, "Annuler"}});
    }

    void drawPlayer(App& app, const SDL_Rect& rect, Color color) {
        const Theme& t = app.theme();
        const ReviewSetup::Player& player = color == Color::White ? setup_.white : setup_.black;
        app.gfx.ring(rect, 20, 1, mix(t.card, t.muted, 0.22F), t.card);
        const SDL_Rect face{rect.x + 18, rect.y + 18, 76, 76};
        if (player.bot.empty()) {
            sideIcon(app, color, face);
        } else {
            app.gfx.portrait(player.bot, face, 22);
        }
        app.gfx.text(player.name, rect.x + 112, rect.y + 24, 27, t.text, Align::Left, true, 270);
        const std::string side = color == Color::White ? "Blancs" : "Noirs";
        app.gfx.text(tr(player.name == side ? "Partie à deux" : side) + (player.detail.empty() ? std::string{} : "  ·  " + tr(player.detail)),
                     rect.x + 112, rect.y + 60, 19, t.muted, Align::Left, false, 270);
        const SDL_Rect score{rect.x + rect.w - 178, rect.y + 16, 160, 80};
        const bool white = color == Color::White;
        app.gfx.round(score, 16, white ? SDL_Color{246, 247, 248, 255} : SDL_Color{34, 36, 40, 255});
        const SDL_Color ink = white ? SDL_Color{30, 34, 38, 255} : SDL_Color{246, 247, 248, 255};
        app.gfx.text(percent(review_->side(color).accuracy), score.x + 80, score.y + 6, 40, ink, Align::Center, true);
        app.gfx.text("Précision", score.x + 80, score.y + 53, 16, withAlpha(ink, 170), Align::Center);
    }

    void drawSummary(App& app) {
        const Theme& t = app.theme();
        header(app, "Bilan de la partie", setup_.outcome);
        drawPlayer(app, {40, 108, 592, 112}, Color::White);
        drawPlayer(app, {648, 108, 592, 112}, Color::Black);
        drawGraph(app);

        // Nombre de coups par catégorie, Blancs à gauche et Noirs à droite.
        const SideReview& white = review_->side(Color::White);
        const SideReview& black = review_->side(Color::Black);
        for (int i = 0; i < 10; ++i) {
            const QualityInfo& info = qualityInfo(static_cast<Quality>(i));
            const SDL_Rect rect{40 + i / 5 * 400, 384 + i % 5 * 53, 384, 46};
            app.gfx.round(rect, 13, t.card);
            const SDL_Color color{info.r, info.g, info.b, 255};
            const auto number = [&](int count, int x) {
                app.gfx.text(std::to_string(count), x, rect.y + 9, 23, count > 0 ? color : withAlpha(t.muted, 120), Align::Center, true);
            };
            number(white.count[i], rect.x + 36);
            number(black.count[i], rect.x + rect.w - 36);
            app.gfx.image(std::string("badges/") + info.key, {rect.x + 88, rect.y + 7, 32, 32});
            app.gfx.text(info.name, rect.x + 132, rect.y + 11, 20, t.text, Align::Left, true);
        }
        const SDL_Rect phases{840, 384, 400, 152};
        app.gfx.round(phases, 16, t.card);
        static const char* names[3] = {"Ouverture", "Milieu de jeu", "Finale"};
        app.gfx.text("Précision par phase", phases.x + 20, phases.y + 12, 18, t.muted);
        app.gfx.text("Blancs", phases.x + 270, phases.y + 13, 16, t.muted, Align::Center);
        app.gfx.text("Noirs", phases.x + 350, phases.y + 13, 16, t.muted, Align::Center);
        for (int p = 0; p < 3; ++p) {
            const int y = phases.y + 44 + p * 34;
            app.gfx.text(names[p], phases.x + 20, y, 20, t.text, Align::Left, true);
            for (int c = 0; c < 2; ++c) {
                const double value = (c == 0 ? white : black).phase[p];
                const SDL_Color ink = value < 0 ? t.muted : inkOf(t, value >= 85 ? Good : value >= 65 ? Gold : Danger);
                app.gfx.text(value < 0 ? "-" : std::to_string(static_cast<int>(std::lround(value))), phases.x + 270 + c * 80, y - 1, 22, ink, Align::Center, true);
            }
        }
        const SDL_Rect go{840, 552, 400, 91};
        button(app, go, "Revoir les coups", true, true);
        app.zone(go, 1);
        footer(app, {{Action::Confirm, "Revoir les coups"}, {Action::Back, "Retour"}});
    }

    void drawBar(App& app) {  // barre d'évaluation, entre plateau et panneau
        const int score = attempt_ ? review_->scoreAt(record_.view() - 1) : review_->scoreAt(record_.view());
        evalBar(app, shown_, winChance(score), board_.flipped);
    }

    void drawMoves(App& app) {
        const Theme& t = app.theme();
        board_.draw(app, attempt_ != nullptr && !solved_);
        drawBar(app);
        const ReviewedMove* move = current();
        const SDL_Rect bubble{SidePanel.x, 32, SidePanel.w, 176};
        app.gfx.ring(bubble, 20, 1, mix(t.card, t.muted, 0.22F), t.card);
        if (attempt_) {
            app.gfx.image(std::string("badges/") + (solved_ ? "meilleur" : "tres-bon"), {bubble.x + 20, bubble.y + 20, 48, 48});
            app.gfx.text(solved_ ? "Bien joué" : "À vous de jouer", bubble.x + 84, bubble.y + 28, 26, t.text, Align::Left, true);
            app.gfx.paragraph(message_, bubble.x + 24, bubble.y + 88, bubble.w - 48, 21, t.muted);
        } else if (move == nullptr) {
            app.gfx.text("Position de départ", bubble.x + 24, bubble.y + 24, 26, t.text, Align::Left, true);
            app.gfx.paragraph("Avancez coup par coup, ou sautez d'un moment clé à l'autre avec haut et bas.",
                              bubble.x + 24, bubble.y + 70, bubble.w - 48, 20, t.muted);
        } else {
            const QualityInfo& info = qualityInfo(move->quality);
            const std::string played = app.san(record_.sans()[record_.view() - 1]);
            app.gfx.image(std::string("badges/") + info.key, {bubble.x + 20, bubble.y + 18, 48, 48});
            app.gfx.text(say(info.sentence, {played}), bubble.x + 82, bubble.y + 27, 24, mix({info.r, info.g, info.b, 255}, t.text, 0.25F),
                         Align::Left, true, 330);
            scoreTag(app, {bubble.x + bubble.w - 98, bubble.y + 24, 78, 36}, scoreText(move->after), move->after >= 0);
            app.gfx.paragraph(move->comment, bubble.x + 24, bubble.y + 80, bubble.w - 48, 20, t.text);
            const bool other = move->best && !(*move->best == record_.moves()[record_.view() - 1]) && move->quality != Quality::Theory;
            if (other) {
                app.gfx.image("badges/meilleur", {bubble.x + 22, bubble.y + 134, 26, 26});
                app.gfx.text(say("Meilleur : {0}", {app.san(chess::toSan(record_.at(record_.view() - 1), *move->best))}),
                             bubble.x + 58, bubble.y + 136, 19, t.muted, Align::Left, true);
            }
            if (isError(move->quality) && move->best) {
                const SDL_Rect retry{bubble.x + bubble.w - 188, bubble.y + 126, 170, 40};
                app.gfx.round(retry, 12, t.accent);
                app.gfx.text("Réessayer", retry.x + 85, retry.y + 8, 19, t.onAccent, Align::Center, true);
                app.zone(retry, 2);
            }
        }
        moves_.view = {SidePanel.x, 218, SidePanel.w, 288};
        moves_.draw(app, record_);
        drawGraph(app);
        const SDL_Rect area{SidePanel.x, 606, SidePanel.w, 82};
        if (attempt_) {
            hints(app, area, solved_ ? std::vector<Hint>{{Action::Confirm, "Continuer"}} : std::vector<Hint>{{Action::X, "Indice"}, {Action::Back, "Abandonner"}});
        } else {
            std::vector<Hint> commands{{Action::L, "Reculer"}, {Action::R, "Avancer"}, {Action::X, showBest_ ? "Masquer la flèche" : "Meilleur coup"},
                                       {Action::Y, "Retourner"}, {Action::Back, "Bilan"}};
            if (move != nullptr && isError(move->quality)) commands.insert(commands.begin() + 3, {Action::Minus, "Réessayer"});
            hints(app, area, commands);
        }
    }

    ReviewSetup setup_;
    GameRecord record_;
    std::unique_ptr<GameReview> review_;
    std::unique_ptr<GameRecord> attempt_;
    std::string message_;
    BoardView board_;
    MoveList moves_;
    double shown_ = 50;
    bool ready_ = false, summary_ = true, showBest_ = true, solved_ = false;
};

}  // namespace

std::unique_ptr<Screen> makeReviewScreen(ReviewSetup setup) { return std::make_unique<ReviewScreen>(std::move(setup)); }
