// Choix d'une ouverture et explorateur de variantes.
#include "board_view.hpp"
#include "bots.hpp"
#include "famous_games.hpp"
#include "screens.hpp"
#include "widgets.hpp"

#include <algorithm>

namespace {

using chess::Color;

SDL_Color levelColor(const Theme& theme, const Lesson& lesson) {
    return inkOf(theme, lesson.level[0] == 'F' ? Good : lesson.level[0] == 'M' ? Gold : Danger);
}

// Trois onglets : les leçons de chaque couleur, puis les grands joueurs.
class OpeningsScreen : public Screen {
public:
    void update(App& app, const Input& input) override {
        if (input.action == Action::Back) return app.pop();
        const int chosen = focus_.update(app, input);
        if (chosen == ExplorerId || input.action == Action::X) return app.push(makeExplorerScreen(nullptr));
        if (chosen == ReviseId || input.action == Action::Y) {
            if (const Lesson* lesson = lessonToRevise(app)) return app.push(makeLessonScreen(*lesson, true));
            return app.toast(app.revisions.openings().empty() ? "Jouez d'abord une leçon de mémoire : elle reviendra ici" : "Rien à réviser aujourd'hui");
        }
        if (input.action == Action::L) return open((tab_ + 2) % 3);
        if (input.action == Action::R) return open((tab_ + 1) % 3);
        if (chosen >= TabId && chosen < TabId + 3) return open(chosen - TabId);
        if (chosen < 0) return;
        const FamousPlayer* player = chosen >= PlayerId ? &famousPlayers()[chosen - PlayerId] : nullptr;
        const Lesson& lesson = player != nullptr ? *lessonNamed(player->opening) : openingLessons()[chosen];
        std::vector<std::string> options{"Apprendre pas à pas", "S'entraîner de mémoire"};
        if (player != nullptr) options.insert(options.end(), {"Jouer contre son style", "Sa partie célèbre"});
        app.ask(player != nullptr ? player->name : lesson.name, player != nullptr ? player->story : lesson.idea, options,
                [&app, &lesson, player](int choice) {
                    if (choice == 3) return openFamousGame(app, *famousGameOf(player->key));
                    if (choice == 2) {
                        app.settings.bot = playerKey(player->key, PlayerLevels[1]);
                        return app.push(makeBotsScreen());
                    }
                    app.push(choice == 0 ? makeGuideScreen(lesson) : makeLessonScreen(lesson));
                });
    }

    void draw(App& app) override {
        const Theme& t = app.theme();
        header(app, "Ouvertures", "Chaque leçon explique tous les coups, le plan et le piège à éviter");
        static const char* names[3] = {"Avec les Blancs", "Avec les Noirs", "Grands joueurs"};
        for (int i = 0; i < 3; ++i) {
            const SDL_Rect rect{40 + i * 402, 96, 388, 48};
            const bool on = i == tab_, focused = focus_.id == TabId + i;
            app.gfx.round(rect, 14, on ? t.accent : t.raised);
            if (focused) card(app, rect, true, 14);
            const int x = rect.x + (rect.w - 42 - app.gfx.textWidth(names[i], 20, true)) / 2;
            if (i < 2) sideIcon(app, i == 0 ? Color::White : Color::Black, {x, rect.y + 8, 32, 32});
            else app.gfx.image("rangs/legende", {x, rect.y + 8, 32, 32});
            app.gfx.text(names[i], x + 42, rect.y + 11, 20, focused ? (on ? t.accent : t.text) : on ? t.onAccent : t.text, Align::Left, true);
            app.zone(rect, TabId + i);
        }
        if (tab_ == 2) drawPlayers(app);
        else drawLessons(app);
        const std::size_t due = app.revisions.dueOpenings(today()).size();
        const SDL_Rect revise{844, 576, 388, 78};
        card(app, revise, focus_.id == ReviseId, 18);
        app.gfx.image("progres/revision", {revise.x + 16, revise.y + 13, 52, 52});
        app.gfx.text("Réviser de mémoire", revise.x + 86, revise.y + 12, 22, t.text, Align::Left, true, 286);
        app.gfx.text(due > 0 ? plural(due, "leçon à réviser", "leçons à réviser") : app.revisions.openings().empty() ? tr("Vos leçons reviendront ici") : tr("Rien à réviser aujourd'hui"),
                     revise.x + 86, revise.y + 44, 17, due > 0 ? t.accent : t.muted, Align::Left, due > 0, 286);
        app.zone(revise, ReviseId);
        const SDL_Rect explorer{40, 576, 790, 78};
        card(app, explorer, focus_.id == ExplorerId, 18);
        app.gfx.image("lecons/strategie", {explorer.x + 16, explorer.y + 13, 52, 52});
        app.gfx.text("Explorateur libre", explorer.x + 86, explorer.y + 12, 24, t.text, Align::Left, true);
        app.gfx.text(say("Jouez vos coups : le nom de l'ouverture et {0} variantes s'affichent",
                         {std::to_string(app.openings.size())}),
                     explorer.x + 86, explorer.y + 44, 17, t.muted, Align::Left, false, 690);
        app.zone(explorer, ExplorerId);
        footer(app, {{Action::Confirm, "Ouvrir"}, {Action::L, "Précédent"}, {Action::R, "Suivant"}, {Action::X, "Explorateur"}, {Action::Y, "Réviser"}, {Action::Back, "Retour"}});
    }

private:
    static constexpr int TabId = 400, PlayerId = 500, ExplorerId = 1000, ReviseId = 1001;

    void open(int tab) {
        tab_ = tab;
        if (tab == 2) focus_.id = PlayerId;
        else for (int i = static_cast<int>(openingLessons().size()) - 1; i >= 0; --i) if (sideOf(i) == tab) focus_.id = i;
    }

    static int sideOf(int lesson) { return openingLessons()[lesson].side == Color::White ? 0 : 1; }

    void drawLessons(App& app) {
        const Theme& t = app.theme();
        const auto& lessons = openingLessons();
        int n = 0;
        for (int i = 0; i < static_cast<int>(lessons.size()); ++i) {
            if (sideOf(i) != tab_) continue;
            const SDL_Rect rect{40 + n % 3 * 402, 156 + n / 3 * 69, 388, 61};
            ++n;
            card(app, rect, focus_.id == i, 15);
            const auto known = app.revisions.openings().find(lessons[i].name);
            const bool studied = known != app.revisions.openings().end();
            app.gfx.text(lessons[i].name, rect.x + 18, rect.y + 7, 20, t.text, Align::Left, true, studied ? 318 : 354);
            // Verte : sue de mémoire ; dorée : à réviser.
            if (studied) app.gfx.circle(rect.x + rect.w - 24, rect.y + 20, 8, known->second.due <= today() ? Gold : Good);
            app.gfx.text(lessons[i].eco, rect.x + 18, rect.y + 33, 16, t.accent, Align::Left, true);
            app.gfx.text(app.san(firstMoves(lessons[i])), rect.x + 60, rect.y + 33, 16, t.muted, Align::Left, false, 215);
            app.gfx.text(lessons[i].level, rect.x + rect.w - 16, rect.y + 33, 16, levelColor(t, lessons[i]), Align::Right, true);
            app.zone(rect, i);
        }
    }

    void drawPlayers(App& app) {
        const Theme& t = app.theme();
        const auto& players = famousPlayers();
        for (int i = 0; i < static_cast<int>(players.size()); ++i) {
            const SDL_Rect rect{40 + i % 4 * 301, 156 + i / 4 * 103, 289, 95};
            card(app, rect, focus_.id == PlayerId + i, 18);
            app.gfx.portrait(players[i].key, {rect.x + 14, rect.y + 17, 60, 60}, 15);
            app.gfx.text(players[i].name, rect.x + 88, rect.y + 20, 20, t.text, Align::Left, true, 190);
            if (app.gfx.textWidth(players[i].opening, 13, true) <= 190) app.gfx.text(players[i].opening, rect.x + 88, rect.y + 49, 16, t.accent, Align::Left, true, 190);
            else app.gfx.paragraph(players[i].opening, rect.x + 88, rect.y + 47, 192, 14, t.accent, 40);
            app.zone(rect, PlayerId + i);
        }
    }

    static std::string firstMoves(const Lesson& lesson) {
        const std::string line = lesson.line;
        std::size_t at = 0;
        for (int i = 0; i < 5 && at != std::string::npos; ++i) at = line.find(' ', at + 1);
        return line.substr(0, at);
    }

    Focus focus_;
    int tab_ = 0;
};

// Visite guidée : un coup, une explication.
class GuideScreen : public Screen {
public:
    explicit GuideScreen(const Lesson& lesson) : lesson_(lesson) {
        for (const chess::Move& move : chess::parsePgn(lesson.line).moves) record_.play(move);
        record_.goTo(0);
        board_.flipped = lesson.side == Color::Black;
    }

    void update(App& app, const Input& input) override {
        if (input.action == Action::Back) return app.pop();
        // Sur un coup adverse, l'explorateur s'ouvre juste avant : toutes ses réponses y sont.
        if (input.action == Action::X) return app.push(makeExplorerScreen(&lesson_, record_.view() - (others_.empty() ? 0 : 1)));
        const int touched = input.tapped ? app.hit(input.x, input.y) - ReplyZone : -1;
        if (touched >= 0 && touched < static_cast<int>(others_.size())) {
            const chess::Move reply = others_[touched].move;
            return app.push(makeExplorerScreen(&lesson_, record_.view() - 1, &reply));
        }
        if (input.action == Action::Minus) return app.replace(makeLessonScreen(lesson_));
        if (input.action == Action::Y) board_.flipped = !board_.flipped;
        const bool next = input.action == Action::Confirm || (input.tapped && app.hit(input.x, input.y) == NextZone);
        if (next && record_.atEnd()) return app.replace(makeLessonScreen(lesson_));
        if (next) record_.next();
        else if (browse(record_, input.action)) {}
        else if (const auto ply = others_.empty() ? moves_.update(app, input, record_) : std::nullopt) record_.goTo(*ply);
        board_.show(app, record_);
        findOthers(app);
    }

    void draw(App& app) override {
        const Theme& t = app.theme();
        board_.draw(app, false);
        const std::size_t ply = record_.view(), total = record_.moves().size();
        const SDL_Rect head{SidePanel.x, 32, SidePanel.w, 82};
        app.gfx.round(head, 18, t.card);
        app.gfx.text(lesson_.name, head.x + 22, head.y + 11, 26, t.text, Align::Left, true, 370);
        app.gfx.text(lesson_.level, head.x + head.w - 22, head.y + 16, 18, levelColor(t, lesson_), Align::Right, true);
        app.gfx.text(lesson_.side == Color::White ? "Vous jouez les Blancs" : "Vous jouez les Noirs", head.x + 22, head.y + 46, 17, t.muted);
        app.gfx.text(ply == 0 ? "Introduction" : say("Coup {0} sur {1}", {std::to_string(ply), std::to_string(total)}),
                     head.x + head.w - 22, head.y + 46, 17, t.muted, Align::Right);
        app.gfx.round({head.x + 22, head.y + 72, head.w - 44, 4}, 2, t.raised);
        if (ply > 0) app.gfx.round({head.x + 22, head.y + 72, static_cast<int>((head.w - 44) * ply / total), 4}, 2, t.accent);

        // L'explication : le cœur de l'écran.
        const SDL_Rect box{SidePanel.x, 124, SidePanel.w, ply == total ? 346 : 196};
        app.gfx.shadow(box);
        app.gfx.ring(box, 20, 1, mix(t.card, t.muted, 0.3F), t.card);
        int y = box.y + 18;
        const auto section = [&](const std::string& title, const std::string& text, SDL_Color ink) {
            app.gfx.text(title, box.x + 24, y, 18, ink, Align::Left, true);
            y += 26;
            y += app.gfx.paragraph(text, box.x + 24, y, box.w - 48, 19, t.text) + 8;
        };
        if (ply == 0) {
            section("L'idée", lesson_.idea, t.accent);
            app.gfx.paragraph("Appuyez sur A pour jouer le premier coup. Chaque coup sera expliqué.", box.x + 24, y, box.w - 48, 17, t.muted);
        } else {
            const bool white = ply % 2 == 1;
            const bool mine = white == (lesson_.side == Color::White);
            app.gfx.circle(box.x + 38, y + 17, 13, t.muted);
            app.gfx.circle(box.x + 38, y + 17, 11, white ? SDL_Color{250, 250, 250, 255} : SDL_Color{25, 25, 28, 255});
            app.gfx.text(std::to_string((ply + 1) / 2) + (white ? ". " : "... ") + app.san(record_.sans()[ply - 1]), box.x + 62, y, 28, t.text, Align::Left, true);
            app.gfx.text(mine ? "Votre coup" : "L'adversaire", box.x + box.w - 24, y + 8, 17, mine ? t.accent : t.muted, Align::Right, true);
            y += 46;
            y += app.gfx.paragraph(lesson_.notes[ply - 1], box.x + 24, y, box.w - 48, 21, t.text) + 14;
            if (ply == total) {
                section("Et ensuite ?", lesson_.plan, t.accent);
                section("Piège à éviter", lesson_.trap, inkOf(t, Danger));
            }
        }
        const SDL_Rect next{SidePanel.x, box.y + box.h + 10, SidePanel.w, 54};
        button(app, next, ply == 0 ? "Commencer" : ply == total ? "À vous : jouez-la de mémoire" : "Coup suivant", true, true);
        app.zone(next, NextZone);
        const SDL_Rect rest{SidePanel.x, next.y + 64, SidePanel.w, 596 - next.y - 64};
        if (others_.empty()) {
            moves_.view = rest;
            moves_.draw(app, record_);
        } else {
            drawOthers(app, rest);
        }
        hints(app, {SidePanel.x, 610, SidePanel.w, 78},
              {{Action::L, "Reculer"}, {Action::R, "Avancer"}, {Action::X, "Explorer d'ici"}, {Action::Minus, "S'entraîner"},
               {Action::Y, "Retourner"}, {Action::Back, "Retour"}});
    }

private:
    static constexpr int NextZone = 700, ReplyZone = 710;

    // Après un coup de l'adversaire : ses autres réponses les plus répertoriées.
    void findOthers(const App& app) {
        const std::size_t ply = record_.view();
        if (ply == seen_) return;
        seen_ = ply;
        others_.clear();
        const bool white = ply % 2 == 1;
        if (ply == 0 || record_.atEnd() || white == (lesson_.side == Color::White)) return;
        for (const Continuation& option : app.openings.continuations(record_.at(ply - 1))) {
            if (!(option.move == record_.moves()[ply - 1]) && others_.size() < 3) others_.push_back(option);
        }
    }

    void drawOthers(App& app, const SDL_Rect& area) {
        const Theme& t = app.theme();
        app.gfx.round(area, 18, t.card);
        app.gfx.text("L'adversaire peut aussi jouer", area.x + 22, area.y + 11, 17, t.muted, Align::Left, true, area.w - 44);
        for (int i = 0; i < static_cast<int>(others_.size()); ++i) {
            const SDL_Rect rect{area.x + 12, area.y + 40 + i * 52, area.w - 24, 46};
            app.gfx.round(rect, 12, t.raised);
            app.gfx.text(app.san(chess::toSan(record_.at(record_.view() - 1), others_[i].move)), rect.x + 16, rect.y + 10, 20, t.text, Align::Left, true);
            const Opening* named = others_[i].opening;
            std::string name = named == nullptr ? "Vers d'autres variantes" : openingName(named->name);
            // Trop long : on garde l'ouverture et sa variante, sans les sous-variantes.
            while (app.gfx.textWidth(name, 14) > rect.w - 122 && name.find(',') != std::string::npos) name.erase(name.rfind(','));
            app.gfx.text(name, rect.x + 88, rect.y + 13, 16, t.muted, Align::Left, false, rect.w - 122);
            app.gfx.text(">", rect.x + rect.w - 16, rect.y + 11, 18, t.accent, Align::Right, true);
            app.zone(rect, ReplyZone + i);
        }
    }

    const Lesson& lesson_;
    GameRecord record_;
    std::vector<Continuation> others_;
    std::size_t seen_ = static_cast<std::size_t>(-1);
    BoardView board_;
    MoveList moves_;
};

class ExplorerScreen : public Screen {
public:
    // reply : une autre réponse que celle de la leçon, jouée à partir de ply.
    ExplorerScreen(const Lesson* lesson, std::size_t ply, const chess::Move* reply) : lesson_(lesson) {
        if (lesson_ == nullptr) return;
        for (const chess::Move& move : chess::parsePgn(lesson_->line).moves) record_.play(move);
        record_.goTo(ply);
        if (reply != nullptr) play(*reply);
        board_.flipped = lesson_->side == Color::Black;
    }

    void update(App& app, const Input& input) override {
        if (input.action == Action::Back) {
            if (!board_.cancel()) app.pop();
            return;
        }
        if (browse(record_, input.action)) return board_.show(app, record_);
        if (input.action == Action::Y) board_.flipped = !board_.flipped;
        if (input.action == Action::Minus) onBoard_ = !onBoard_;
        if (input.action == Action::X) {
            record_ = GameRecord();
            lesson_ = nullptr;
            list_.reset();
        }
        if (const auto ply = moves_.update(app, input, record_)) record_.goTo(*ply);
        refresh(app);
        const int chosen = list_.update(app, input, static_cast<int>(options_.size()), !onBoard_);
        if (chosen >= 0) play(options_[chosen].move);
        else if (const auto move = board_.update(app, input, true, onBoard_)) play(*move);
        board_.show(app, record_);
        refresh(app);
    }

    void draw(App& app) override {
        const Theme& t = app.theme();
        refresh(app);
        board_.draw(app, onBoard_);
        const SDL_Rect head{SidePanel.x, 32, SidePanel.w, 104};
        app.gfx.round(head, 18, t.card);
        const Opening* opening = openingOf(app, record_);
        const std::string name = opening == nullptr ? "Position de départ" : openingName(opening->name);
        app.gfx.text(opening == nullptr ? lesson_ != nullptr ? lesson_->name : "Explorateur" : opening->eco,
                     head.x + 22, head.y + 13, 18, t.accent, Align::Left, true);
        app.gfx.text(name, head.x + 22, head.y + 38, 25, t.text, Align::Left, true, head.w - 44);
        app.gfx.text(options_.empty() ? "Fin des coups connus : à vous d'inventer la suite"
                                      : say("{0}. Le nombre à droite : ses variantes", {plural(options_.size(), "réponse connue", "réponses connues")}),
                     head.x + 22, head.y + 72, 17, t.muted);
        int top = 146;
        if (lesson_ != nullptr) {
            const SDL_Rect idea{SidePanel.x, top, SidePanel.w, 72};
            app.gfx.round(idea, 16, t.raised);
            app.gfx.paragraph(lesson_->idea, idea.x + 22, idea.y + 12, idea.w - 44, 18, t.text);
            top += 82;
        }
        list_.view = {SidePanel.x, top, SidePanel.w - 14, 424 - top};
        list_.itemHeight = 54;
        app.gfx.clip(&list_.view);
        for (int i = 0; i < static_cast<int>(options_.size()); ++i) {
            if (!list_.visible(i)) continue;
            const SDL_Rect rect = list_.item(i);
            const bool focused = !onBoard_ && i == list_.focus;
            app.gfx.round(rect, 12, focused ? t.accent : t.card);
            const SDL_Color ink = focused ? t.onAccent : t.text;
            const SDL_Color soft = focused ? t.onAccent : t.muted;
            app.gfx.text(app.san(chess::toSan(record_.shown(), options_[i].move)), rect.x + 18, rect.y + 10, 21, ink, Align::Left, true);
            const Opening* named = options_[i].opening;
            app.gfx.text(named == nullptr ? "Vers d'autres variantes" : openingName(named->name),
                         rect.x + 96, rect.y + 13, 17, soft, Align::Left, false, rect.w - 220);
            app.gfx.text(plural(options_[i].lines, "variante", "variantes"),
                         rect.x + rect.w - 16, rect.y + 13, 17, soft, Align::Right, true);
        }
        app.gfx.clip(nullptr);
        list_.drawBar(app, static_cast<int>(options_.size()));
        if (options_.empty()) {
            app.gfx.text("Aucun coup connu à partir d'ici", SidePanel.x + SidePanel.w / 2, top + 30, 19, t.muted, Align::Center);
        }
        moves_.view = {SidePanel.x, 434, SidePanel.w, 162};
        moves_.draw(app, record_);
        hints(app, {SidePanel.x, 610, SidePanel.w, 78},
              {{Action::L, "Reculer"}, {Action::R, "Avancer"}, {Action::Minus, onBoard_ ? "Liste" : "Plateau"},
               {Action::X, "Départ"}, {Action::Y, "Retourner"}, {Action::Back, "Retour"}});
    }

private:
    void play(const chess::Move& move) {
        if (!record_.atEnd() && record_.moves()[record_.view()] == move) {
            record_.next();
            return;
        }
        record_.truncateToView();
        record_.play(move);
    }

    void refresh(const App& app) {
        const std::string& key = record_.keyAt(record_.view());
        if (key == key_) return;
        key_ = key;
        options_ = app.openings.continuations(record_.shown());
        list_.reset();
        // Dans une leçon, la suite de la variante est présélectionnée.
        for (int i = 0; !record_.atEnd() && i < static_cast<int>(options_.size()); ++i) {
            if (options_[i].move == record_.moves()[record_.view()]) list_.focus = i;
        }
        if (!options_.empty() && list_.view.h > 0) list_.ensureVisible(static_cast<int>(options_.size()));
    }

    const Lesson* lesson_;
    GameRecord record_;
    BoardView board_;
    MoveList moves_;
    ScrollList list_;
    std::vector<Continuation> options_;
    std::string key_;
    bool onBoard_ = false;
};

}  // namespace

std::unique_ptr<Screen> makeOpeningsScreen() { return std::make_unique<OpeningsScreen>(); }
std::unique_ptr<Screen> makeGuideScreen(const Lesson& lesson) { return std::make_unique<GuideScreen>(lesson); }
std::unique_ptr<Screen> makeExplorerScreen(const Lesson* lesson, std::size_t ply, const chess::Move* reply) {
    return std::make_unique<ExplorerScreen>(lesson, ply, reply);
}
