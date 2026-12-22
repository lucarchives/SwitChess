// Partie locale : contre un bot ou à deux.
#include "board_view.hpp"
#include "bot.hpp"
#include "clock.hpp"
#include "live_review.hpp"
#include "online.hpp"
#include "screens.hpp"
#include "widgets.hpp"

#include <algorithm>
#include <cmath>

namespace {

using chess::Color;

class GameScreen : public Screen {
public:
    explicit GameScreen(const GameSetup& setup) : setup_(setup), profile_(botByKey(setup.opponent)), record_(setup.start), clock_(setup.seconds, setup.increment) {
        board_.flipped = !setup.autoRotate && setup.human == Color::Black;
        board_.cursor = board_.flipped ? 52 : 12;
        board_.turning = setup.autoRotate && !setup.bot;
        status_ = record_.status();
        line_ = profile_.hello;
        helped_ = setup.training;  // une partie aidée ne compte pas comme une victoire
        if (setup.training) {
            moves_.badge = [this](std::size_t index) -> const char* {
                const ReviewedMove* move = judging_ ? live_.move(index) : nullptr;
                return move == nullptr ? nullptr : qualityInfo(move->quality).key;
            };
        }
    }

    explicit GameScreen(const SavedGame& saved) : GameScreen(saved.setup) {
        record_ = saved.record;
        clock_.restore(saved.left[0], saved.left[1]);
        status_ = record_.status();
        helped_ = helped_ || saved.helped;
    }

    void update(App& app, const Input& raw) override {
        if (!started_) {
            started_ = true;
            app.audio.play(AudioCue::GameStart);
        }
        Input input = raw;
        if (setup_.training) updateAids(app, input);
        runClock(app);
        const bool over = status_.result != chess::Result::Ongoing;
        if (setup_.twoPads && !yours(app, input, over)) return leave(app, input.player);
        if (input.action == Action::Plus) return leave(app, input.player);
        if (input.action == Action::Back) {
            if (!board_.cancel()) leave(app, input.player);
            return;
        }
        if (browse(record_, input.action)) {
            board_.clearPremoves();
            return refresh(app);
        }
        if (input.action == Action::Y) board_.flipped = !board_.flipped;
        if (input.action == Action::Minus && canResign()) return askResign(app, input.player);
        if (input.action == Action::X) return over ? review(app) : undo(app);
        if (const auto ply = moves_.update(app, input, record_)) {
            board_.clearPremoves();
            record_.goTo(*ply);
        }
        if (over && record_.atEnd()) {
            const int touched = input.tapped ? app.hit(input.x, input.y) : -1;
            if (touched == ReviewZone) return review(app);
            if (input.action == Action::Confirm) return again(app);
        }

        const bool live = record_.atEnd() && !over;
        const bool humanTurn = !setup_.bot || record_.last().sideToMove == setup_.human;
        if (const auto move = board_.update(app, input, live && (humanTurn || board_.premover))) play(app, *move);
        else if (live && !humanTurn) botTurn(app);
        refresh(app);
        if (live && !humanTurn && !board_.premoves().empty() && record_.last().sideToMove == setup_.human) playPremove(app);
    }

    void draw(App& app) override {
        board_.draw(app);
        const Theme& t = app.theme();
        const bool over = status_.result != chess::Result::Ongoing;
        const Color bottom = board_.flipped ? Color::Black : Color::White;
        const Color above = board_.flipped ? Color::White : Color::Black;
        playerCard(app, {SidePanel.x, 32, SidePanel.w, 76}, info(above, over), record_.shown());
        playerCard(app, {SidePanel.x, 516, SidePanel.w, 76}, info(bottom, over), record_.shown());

        const bool ended = over && record_.atEnd();
        if (setup_.training) return drawTraining(app, ended);
        int y = 118;
        if (setup_.bot) {
            speech(app, {SidePanel.x, y, SidePanel.w, 46}, line_);
            y += 56;
        }
        const SDL_Rect strip{SidePanel.x, y, SidePanel.w, 66};
        app.gfx.round(strip, 16, ended ? t.accent : t.card);
        const std::string opening = openingLabel(app, record_);
        app.gfx.text(statusText(ended), strip.x + 20, strip.y + 9, 22, ended ? t.onAccent : t.text, Align::Left, true, strip.w - 40);
        app.gfx.text(ended ? "A pour rejouer" : !opening.empty() ? opening : setup_.chess960 ? say("Chess960, position {0}", {std::to_string(setup_.startNumber)}) : "Position libre",
                     strip.x + 20, strip.y + 38, 17, ended ? t.onAccent : t.muted, Align::Left, false, strip.w - 40);
        y += 76;
        if (ended) {
            const SDL_Rect go{SidePanel.x, y, SidePanel.w, 56};
            app.gfx.ring(go, 16, 2, t.accent, t.raised);
            app.gfx.image("badges/brillant", {go.x + 18, go.y + 10, 36, 36});
            app.gfx.image("badges/gaffe", {go.x + 46, go.y + 10, 36, 36});
            app.gfx.text("Bilan complet de la partie", go.x + 100, go.y + 14, 22, t.text, Align::Left, true);
            app.zone(go, ReviewZone);
            y += 66;
        }
        moves_.view = {SidePanel.x, y, SidePanel.w, 506 - y};
        moves_.draw(app, record_);
        std::vector<Hint> commands{{Action::X, over ? "Bilan" : "Annuler le coup"}, {Action::Y, "Retourner"}, {Action::Back, "Quitter"},
                                   {Action::L, "Précédent"}, {Action::R, "Suivant"}, {Action::ZR, "Dernier coup"}};
        if (canResign()) commands.insert(commands.begin() + 1, {Action::Minus, "Abandonner la partie"});
        if (ended) commands.insert(commands.begin(), {Action::Confirm, "Rejouer"});
        hints(app, {SidePanel.x, 606, SidePanel.w, 82}, commands);
    }

    const GameRecord* record() const override { return &record_; }
    bool twoPads() const override { return setup_.twoPads; }

private:
    static constexpr int ReviewZone = 500, AidZone = 600, BestZone = 620;

    // Chacun sa manette : seul le joueur au trait déplace le curseur et ses pièces. Le tactile et les
    // autres boutons restent à tous. false : l'adversaire demande à quitter.
    bool yours(App& app, Input& input, bool over) {
        const bool ready = app.padsReady();
        if (ready != padsReady_) {
            padsReady_ = ready;
            app.toast(ready ? "Les deux manettes sont prêtes" : "Manette déconnectée : reconnectez-la, ou jouez au tactile");
        }
        const int turn = record_.last().sideToMove == setup_.human ? 1 : 2;
        if (over || !record_.atEnd() || input.player == 0 || input.player == turn) return true;
        if (input.action == Action::Back) return false;
        if (input.action == Action::Confirm) app.toast(say("C'est au joueur {0} de jouer", {std::to_string(turn)}));
        if (input.action == Action::Confirm || input.direction()) input.action = Action::None;
        return true;
    }

    // --- Pendule
    void runClock(App& app) {
        const Color side = record_.last().sideToMove;
        const bool running = status_.result == chess::Result::Ongoing && record_.size() > 0 && record_.atEnd();
        clock_.tick(app.now(), side, running);
        if (!clock_.on() || !running || clock_.remaining(side) > 0) return;
        const Color other = side == Color::White ? Color::Black : Color::White;
        finish(app, chess::EndReason::Time, chess::canWinOnTime(record_.last(), other) ? winFor(other) : chess::Result::Draw);
    }

    // Fin décidée hors de l'échiquier : temps écoulé ou abandon.
    void finish(App& app, chess::EndReason reason, chess::Result result) {
        bot_.cancel();
        board_.clearPremoves();
        record_.goTo(record_.size());
        status_.reason = reason;
        status_.result = result;
        app.saved.forget(SavedGames::slotOf(setup_));
        archive(app);
        app.audio.play(AudioCue::GameEnd);
        if (setup_.bot && !setup_.training) react(app, false, false);
    }

    // Range la partie finie dans l'historique.
    void archive(App& app) {
        if (archived_ != 0 || record_.size() < 2) return;
        FinishedGame game;
        game.kind = setup_.training ? FinishedGame::Training : setup_.bot ? FinishedGame::Bot : FinishedGame::Hotseat;
        if (setup_.bot) game.opponent = setup_.opponent;
        game.sided = setup_.bot;
        game.human = setup_.human;
        game.seconds = setup_.seconds;
        game.increment = setup_.increment;
        game.chess960 = setup_.chess960;
        game.startNumber = setup_.startNumber;
        game.start = chess::toFen(setup_.start);
        game.result = status_.result;
        game.reason = status_.reason;
        game.helped = helped_ || !(setup_.chess960 || record_.keyAt(0) == chess::positionKey(chess::initialPosition()));
        if (const Opening* opening = openingOf(app, record_)) {
            game.eco = opening->eco;
            game.opening = opening->name;
        }
        for (const chess::Move& move : record_.moves()) game.moves += (game.moves.empty() ? "" : " ") + chess::toUci(move);
        archived_ = app.history.add(std::move(game));
    }

    static chess::Result winFor(Color color) { return color == Color::White ? chess::Result::WhiteWins : chess::Result::BlackWins; }

    // Garde la partie en cours, ou l'oublie quand elle est finie ou revenue au départ.
    void keep(App& app) {
        if (!canResign()) return app.saved.forget(SavedGames::slotOf(setup_));
        app.saved.keep({setup_, record_, {clock_.remaining(Color::White), clock_.remaining(Color::Black)}, helped_, 0});
    }

    // --- Abandon
    bool canResign() const { return record_.size() > 0 && status_.result == chess::Result::Ongoing; }

    // À deux, chaque manette abandonne pour son joueur ; au tactile, c'est le joueur au trait qui abandonne.
    Color winnerIfResigned(int player) const {
        Color loser = record_.last().sideToMove;
        if (setup_.bot || (setup_.twoPads && player == 1)) loser = setup_.human;
        else if (setup_.twoPads && player == 2) return setup_.human;
        return loser == Color::White ? Color::Black : Color::White;
    }

    void askResign(App& app, int player) {
        const Color winner = winnerIfResigned(player);
        app.ask("Abandonner ?", setup_.bot ? say("{0} gagne la partie.", {profile_.name}) : winner == Color::White ? "Les Blancs gagnent la partie." : "Les Noirs gagnent la partie.",
                {"Continuer à jouer", "Abandonner la partie"},
                [this, &app, winner](int choice) { if (choice == 1) finish(app, chess::EndReason::Resignation, winFor(winner)); }, true);
    }

    std::string clockLabel(Color color) const {
        if (!clock_.on()) return {};
        const long left = clock_.remaining(color);
        // Les dixièmes comptent dans les dernières secondes.
        return left >= 10000 ? clockText(left) : "0:0" + std::to_string(left / 1000) + "." + std::to_string(left / 100 % 10);
    }

    // Un bot partage son temps sur la partie, et accélère quand il en manque.
    int botBudget() const {
        if (!clock_.on()) return Bot::MaxMilliseconds;
        const long left = clock_.remaining(record_.last().sideToMove);
        return static_cast<int>(std::clamp(left / 30 + clock_.increment() / 2, 60L, static_cast<long>(Bot::MaxMilliseconds)));
    }
    // Pause avant de jouer, pour laisser voir le coup précédent.
    Uint32 botPause(Uint32 usual) const { return std::min<Uint32>(usual, static_cast<Uint32>(botBudget())); }

    // --- Entraînement
    bool aid(const App& app, TrainAid which) const { return setup_.training && app.settings.trainAids[which]; }
    bool humanToMove() const {
        return record_.atEnd() && status_.result == chess::Result::Ongoing && (!setup_.bot || record_.last().sideToMove == setup_.human);
    }

    void updateAids(App& app, Input& input) {
        const auto toggle = [&](int index) {
            app.settings.trainAids[index] = !app.settings.trainAids[index];
            app.settings.save();
        };
        const int touched = input.tapped ? app.hit(input.x, input.y) : -1;
        if (touched >= AidZone && touched < AidZone + AidCount) toggle(touched - AidZone);
        if (chip_ < 0) {
            if (input.action == Action::Minus) {
                chip_ = 0;
                input.action = Action::None;
            }
        } else if (input.action != Action::None) {
            // À la manette, « - » amène le curseur sur les aides.
            if (input.action == Action::Left) chip_ = (chip_ + AidCount - 1) % AidCount;
            else if (input.action == Action::Right) chip_ = (chip_ + 1) % AidCount;
            else if (input.action == Action::Confirm) toggle(chip_);
            else chip_ = -1;
            input.action = Action::None;
        }
        judging_ = aid(app, AidReview);
        if (setup_.bot && aid(app, AidPremoves)) {
            board_.premover = setup_.human;
        } else {
            board_.clearPremoves();
            board_.premover.reset();
        }
        board_.dots = aid(app, AidMoves);
        live_.update(record_, app.openings, aid(app, AidThreats) && humanToMove());
        if (touched >= BestZone && touched < BestZone + LiveReview::Lines && humanToMove() && aid(app, AidBest)) {
            const Evaluation* now = live_.position(record_.size());
            const std::size_t index = static_cast<std::size_t>(touched - BestZone);
            if (now != nullptr && index < now->lines.size()) play(app, now->lines[index].move);
        }
    }

    void playPremove(App& app) {
        if (const auto move = board_.takePremove(record_.last())) {
            play(app, *move);
            refresh(app);
        } else {
            app.toast("Pré-coup impossible : à vous de jouer");
        }
    }

    // Marques sur l'échiquier, selon les aides choisies.
    void mark(App& app) {
        board_.badge.clear();
        board_.arrow.reset();
        board_.threat.reset();
        const std::size_t view = record_.view();
        if (const ReviewedMove* move = view > 0 && judging_ ? live_.move(view - 1) : nullptr) board_.badge = qualityInfo(move->quality).key;
        const Evaluation* now = live_.position(view);
        if (aid(app, AidBest) && now != nullptr && (humanToMove() || !record_.atEnd())) board_.arrow = now->best;
        const bool danger = aid(app, AidThreats) && record_.atEnd() && status_.result == chess::Result::Ongoing;
        if (!danger) {
            board_.attacked.clear();
            attackedKey_.clear();
            return;
        }
        if (attackedKey_ != record_.keyAt(view)) {
            attackedKey_ = record_.keyAt(view);
            const Color side = setup_.bot ? setup_.human : record_.last().sideToMove;
            board_.attacked = attackedPieces(record_.last(), side == Color::White ? Color::Black : Color::White);
        }
        if (const auto threat = humanToMove() ? live_.threat(view) : std::nullopt) board_.threat = threat->move;
    }

    // Coup commenté : celui affiché, ou le dernier du joueur quand le bot a déjà répondu.
    std::optional<std::size_t> judged() const {
        std::size_t ply = record_.view();
        if (ply > 0 && record_.atEnd() && setup_.bot && status_.result == chess::Result::Ongoing && record_.at(ply - 1).sideToMove != setup_.human) --ply;
        return ply == 0 ? std::nullopt : std::optional(ply - 1);
    }

    void drawVerdict(App& app, const SDL_Rect& box) {
        const Theme& t = app.theme();
        app.gfx.ring(box, 18, 1, mix(t.card, t.muted, 0.22F), t.card);
        const auto index = judged();
        if (!index) {
            app.gfx.text("Bilan en direct", box.x + 20, box.y + 14, 22, t.text, Align::Left, true);
            app.gfx.paragraph("Jouez : chaque coup sera jugé et expliqué ici.", box.x + 20, box.y + 50, box.w - 40, 18, t.muted);
            return;
        }
        const std::string played = app.san(record_.sans()[*index]);
        const ReviewedMove* move = live_.move(*index);
        if (move == nullptr) {
            app.gfx.text(played, box.x + 20, box.y + 14, 22, t.text, Align::Left, true);
            app.gfx.text("Analyse en cours...", box.x + 20, box.y + 50, 18, t.muted);
            return;
        }
        const QualityInfo& info = qualityInfo(move->quality);
        app.gfx.image(std::string("badges/") + info.key, {box.x + 16, box.y + 12, 38, 38});
        app.gfx.text(say(info.sentence, {played}), box.x + 66, box.y + 18, 21, mix({info.r, info.g, info.b, 255}, t.text, 0.25F), Align::Left, true, 350);
        scoreTag(app, {box.x + box.w - 94, box.y + 14, 78, 34}, scoreText(move->after), move->after >= 0);
        const bool better = isError(move->quality) && move->best;
        app.gfx.text(move->comment, box.x + 20, box.y + 58, 18, t.text, Align::Left, false, box.w - 40);
        if (better) {
            app.gfx.text(say(humanToMove() ? "Meilleur : {0}. X pour l'annuler." : "Meilleur : {0}", {app.san(chess::toSan(record_.at(*index), *move->best))}),
                         box.x + 20, box.y + 82, 17, t.muted, Align::Left, true, box.w - 40);
        }
    }

    void drawBest(App& app, int y) {
        const Theme& t = app.theme();
        const Evaluation* now = live_.position(record_.view());
        const bool visible = humanToMove() || !record_.atEnd();
        const int width = (SidePanel.w - 16) / LiveReview::Lines;
        for (int i = 0; i < LiveReview::Lines; ++i) {
            const SDL_Rect rect{SidePanel.x + i * (width + 8), y, width, 46};
            app.gfx.round(rect, 14, t.card);
            if (!visible || now == nullptr || i >= static_cast<int>(now->lines.size())) {
                app.gfx.text(visible && now == nullptr ? "..." : "-", rect.x + width / 2, rect.y + 10, 19, t.muted, Align::Center);
                continue;
            }
            const chess::RootMove& line = now->lines[i];
            const int score = record_.shown().sideToMove == Color::White ? line.score : -line.score;
            app.gfx.text(app.san(chess::toSan(record_.shown(), line.move)), rect.x + 14, rect.y + 11, 20, i == 0 ? t.accent : t.text, Align::Left, true, 92);
            app.gfx.text(scoreText(score), rect.x + width - 12, rect.y + 13, 17, t.muted, Align::Right, true);
            app.zone(rect, BestZone + i);
        }
    }

    std::pair<std::string, SDL_Color> situation(App& app, bool ended) const {
        const Theme& t = app.theme();
        if (ended || !record_.atEnd()) return {statusText(ended), ended ? t.onAccent : t.text};
        if (!board_.premoves().empty()) {
            std::string text;
            for (std::size_t i = 0; i < board_.premoves().size(); ++i) {
                const chess::Move& move = board_.premoves()[i];
                text += (i == 0 ? "" : ", ") + chess::squareName(move.from) + "-" + chess::squareName(move.to);
            }
            return {say(board_.premoves().size() > 1 ? "Pré-coups : {0}  (B annule)" : "Pré-coup : {0}  (B annule)", {text}), inkOf(t, {96, 160, 245, 255})};
        }
        if (status_.inCheck || !humanToMove()) return {statusText(false), t.text};
        if (!aid(app, AidThreats)) return {statusText(false), t.text};
        if (const auto threat = live_.threat(record_.size())) {
            const std::string san = app.san(chess::toSan(passed(record_.last()), threat->move));
            const std::string text = !chess::isMate(threat->score) ? say("Menace : {0}", {san})
                : say("Menace : {0}, mat en {1}", {san, std::to_string(std::max(1, chess::mateIn(threat->score)))});
            return {text, inkOf(t, Danger)};
        }
        if (!board_.attacked.empty()) return {say("Pièce attaquée en {0}", {chess::squareName(board_.attacked.front())}), inkOf(t, Danger)};
        return {live_.threatKnown(record_.size()) ? say("{0}, {1}", {statusText(false), "aucune menace"}) : statusText(false), t.text};
    }

    void drawTraining(App& app, bool ended) {
        const Theme& t = app.theme();
        if (judging_) {
            if (const Evaluation* now = live_.position(record_.view())) target_ = winChance(now->score);
            evalBar(app, chance_, target_, board_.flipped);
        }
        int y = 118;
        if (judging_) {
            drawVerdict(app, {SidePanel.x, y, SidePanel.w, 110});
            y += 118;
        }
        if (ended) {
            const SDL_Rect go{SidePanel.x, y, SidePanel.w, 46};
            button(app, go, "Bilan complet de la partie", true);
            app.zone(go, ReviewZone);
            y += 54;
        } else if (aid(app, AidBest)) {
            drawBest(app, y);
            y += 54;
        }
        const auto [text, color] = situation(app, ended);
        const SDL_Rect strip{SidePanel.x, y, SidePanel.w, 42};
        app.gfx.round(strip, 14, ended ? t.accent : t.card);
        app.gfx.text(text, strip.x + 18, strip.y + 9, 19, color, Align::Left, true, strip.w - 36);
        y += 50;
        moves_.view = {SidePanel.x, y, SidePanel.w, 458 - y};
        moves_.draw(app, record_);
        static const char* names[AidCount] = {"Bilan", "Coups", "Menaces", "Conseils", "Pré-coups"};
        const int width = (SidePanel.w - 4 * 6) / AidCount;
        for (int i = 0; i < AidCount; ++i) {
            const SDL_Rect rect{SidePanel.x + i * (width + 6), 466, width, 40};
            const bool on = app.settings.trainAids[i];
            if (chip_ == i) app.gfx.round({rect.x - 3, rect.y - 3, rect.w + 6, rect.h + 6}, 15, t.text);
            app.gfx.round(rect, 12, on ? t.accent : t.raised);
            app.gfx.text(names[i], rect.x + width / 2, rect.y + 10, 16, on ? t.onAccent : t.muted, Align::Center, true, width - 8);
            app.zone(rect, AidZone + i);
        }
        const bool over = status_.result != chess::Result::Ongoing;
        std::vector<Hint> commands{{Action::X, over ? "Bilan" : "Annuler le coup"}, {Action::Minus, "Aides"}, {Action::Y, "Retourner"},
                                   {Action::Back, "Quitter"}, {Action::L, "Précédent"}, {Action::R, "Suivant"}};
        if (ended) commands.insert(commands.begin(), {Action::Confirm, "Rejouer"});
        hints(app, {SidePanel.x, 606, SidePanel.w, 82}, commands);
    }

    PlayerInfo info(Color color, bool over) const {
        PlayerInfo player;
        player.color = color;
        player.active = !over && record_.shown().sideToMove == color;
        if (!setup_.bot) {
            player.name = color == Color::White ? "Blancs" : "Noirs";
            if (!setup_.training) player.detail = color == setup_.human ? "Joueur 1" : "Joueur 2";
        } else if (color == setup_.human) {
            player.name = "Vous";
        } else {
            player.name = profile_.name;
            player.detail = std::to_string(profile_.elo);
            player.bot = profile_.key;
        }
        player.clock = clockLabel(color);
        player.hurry = clock_.on() && clock_.remaining(color) < 20000;
        if (judging_) {
            const double accuracy = live_.side(color).accuracy;
            const std::string percent = std::to_string(std::lround(accuracy));
            if (accuracy > 0) player.detail = player.detail.empty() ? say("Précision {0}", {percent}) : say("{0}, précision {1}", {player.detail, percent});
        }
        return player;
    }

    std::string statusText(bool ended) const {
        if (ended) return endText(status_);
        if (!record_.atEnd()) {
            return say("Coup {0} sur {1}, partie en pause", {std::to_string(record_.view()), std::to_string(record_.size())});
        }
        const bool white = record_.last().sideToMove == Color::White;
        std::string turn = white ? "Trait aux Blancs" : "Trait aux Noirs";
        if (setup_.bot) turn = record_.last().sideToMove == setup_.human ? "À vous de jouer" : say("{0} réfléchit...", {profile_.name});
        return status_.inCheck ? say("Échec ! {0}", {turn}) : turn;
    }

    void refresh(App& app) {
        if (setup_.autoRotate && !setup_.bot && record_.atEnd() && !board_.animating(app)) {
            board_.flipped = record_.last().sideToMove == Color::Black;
        }
        board_.show(app, record_);
        if (setup_.training) mark(app);
    }

    void play(App& app, const chess::Move& move) {
        const bool capture = chess::isCapture(record_.last(), move);
        const bool byBot = setup_.bot && record_.last().sideToMove != setup_.human;
        clock_.played(record_.last().sideToMove, record_.size() == 0);
        record_.play(move);
        status_ = record_.status();
        turnAt_ = app.now();
        keep(app);
        if (status_.result != chess::Result::Ongoing) archive(app);
        // Le mat a déjà son propre son.
        if (status_.result == chess::Result::Draw) app.toast(endText(status_));
        if (setup_.bot && !setup_.training) react(app, byBot, capture);
    }

    void react(App& app, bool byBot, bool capture) {
        if (status_.result == chess::Result::Draw) {
            line_ = "Partie nulle. On remet ça ?";
        } else if (status_.result != chess::Result::Ongoing) {
            const bool humanWon = (status_.result == chess::Result::WhiteWins) == (setup_.human == Color::White);
            line_ = humanWon ? profile_.loses : profile_.wins;
            // Seule une victoire depuis un vrai départ et sans annulation compte.
            if (!humanWon || helped_ || !(setup_.chess960 || record_.keyAt(0) == chess::positionKey(chess::initialPosition()))) return;
            if (app.settings.beatenBots.insert(profile_.key).second) {
                app.toast(say("Nouveau bot battu : {0} !", {profile_.name}));
                app.settings.save();
            }
        } else if (byBot && status_.inCheck) {
            line_ = profile_.check;
        } else if (byBot && capture) {
            line_ = profile_.capture;
        }
    }

    void botTurn(App& app) {
        if (!bot_.thinking()) {
            // Son répertoire d'abord, puis le livre général pour les plus forts.
            if (app.now() - turnAt_ < (setup_.training ? 1500U : botPause(500))) return;
            const bool standard = record_.keyAt(0) == chess::positionKey(chess::initialPosition());
            if (standard) {
                if (const auto move = repertoireMove(profile_, record_.moves(), app.random)) return play(app, *move);
            }
            if (!setup_.chess960 && static_cast<int>(record_.size()) < profile_.bookPlies) {
                if (const auto move = app.openings.pick(record_.last(), app.random)) return play(app, *move);
            }
            bot_.start(record_, profile_, app.random(), botBudget());
            return;
        }
        // À l'entraînement, laisser le temps de préparer un coup.
        if (app.now() - turnAt_ < (setup_.training ? 1500U : botPause(800)) || !bot_.ready()) return;
        if (const auto move = bot_.poll()) play(app, *move);
    }

    void undo(App& app) {
        if (record_.size() == 0) return app.toast("Aucun coup à annuler");
        // Le bot a commencé et le joueur n'a encore rien joué.
        const bool botOpened = setup_.bot && record_.at(0).sideToMove != setup_.human;
        if (botOpened && record_.size() == 1) return app.toast("Aucun coup à annuler");
        bot_.cancel();
        bot_.poll();
        board_.clearPremoves();
        const auto back = [this] {
            record_.undo();
            clock_.undo();
        };
        back();
        if (setup_.bot && record_.last().sideToMove != setup_.human && record_.size() > 0) back();
        helped_ = true;
        status_ = record_.status();
        turnAt_ = app.now();
        keep(app);
        refresh(app);
    }

    void again(App& app) {
        GameSetup next = setup_;
        drawStart(app, next);
        // Couleur tirée au sort à chaque partie ; sinon on échange, sauf à l'entraînement.
        if (next.randomSide) next.human = app.random() % 2 == 0 ? Color::White : Color::Black;
        else if (!next.training) next.human = next.human == Color::White ? Color::Black : Color::White;
        app.replace(makeGameScreen(next));
    }

    void review(App& app) {
        ReviewSetup::Player white{"Blancs", "", ""}, black{"Noirs", "", ""};
        if (setup_.bot) {
            ReviewSetup::Player& human = setup_.human == Color::White ? white : black;
            ReviewSetup::Player& bot = setup_.human == Color::White ? black : white;
            human.name = "Vous";
            bot = {profile_.name, std::to_string(profile_.elo), profile_.key};
        }
        ReviewSetup review{record_, white, black, endText(status_), !setup_.autoRotate && setup_.human == Color::Black};
        review.game = archived_;
        if (setup_.bot) review.mine = setup_.human;
        review.opponent = setup_.bot ? profile_.name : "";
        review.date = todayText();
        app.push(makeReviewScreen(std::move(review)));
    }

    void leave(App& app, int player) {
        if (!canResign()) return app.pop();
        app.ask("Quitter la partie ?", "Vous pourrez la reprendre plus tard.",
                {"Continuer à jouer", "Quitter", "Abandonner la partie"}, [this, &app, player](int choice) {
                    if (choice == 1) {
                        keep(app);
                        app.pop();
                    }
                    if (choice == 2) askResign(app, player);
                }, true);
    }

    bool padsReady_ = true;
    GameSetup setup_;
    const BotProfile& profile_;
    GameRecord record_;
    GameClock clock_;
    chess::GameStatus status_;
    BoardView board_;
    MoveList moves_;
    LiveReview live_;
    Bot bot_;
    std::string attackedKey_;
    double chance_ = 50, target_ = 50;
    int chip_ = -1;
    bool judging_ = false;
    std::string line_;
    Uint32 turnAt_ = 0;
    int archived_ = 0;  // numéro dans l'historique
    bool started_ = false, helped_ = false;
};

}  // namespace

std::unique_ptr<Screen> makeGameScreen(const GameSetup& setup) { return std::make_unique<GameScreen>(setup); }

void resumeGame(App& app, SavedGame game) {
    if (game.setup.twoPads && !app.pairPads()) {
        game.setup.twoPads = false;  // on continue au tactile, ou avec une seule manette
        app.toast("Manette déconnectée : reconnectez-la, ou jouez au tactile");
    }
    app.push(std::make_unique<GameScreen>(game));
}

void resumeOr(App& app, const GameSetup& mode, std::function<void()> fresh) {
    const SavedGames::Slot slot = SavedGames::slotOf(mode);
    const auto& saved = app.saved.at(slot);
    if (!saved) return fresh();
    const std::string turn = std::to_string((saved->record.size() + 1) / 2);
    const std::string where = saved->setup.bot ? say("Contre {0}, au coup {1}.", {botByKey(saved->setup.opponent).name, turn}) : say("Vous en étiez au coup {0}.", {turn});
    app.ask("Reprendre la partie ?", where + " " + tr("Une nouvelle partie la remplacera."), {"Reprendre", "Nouvelle partie"},
            [&app, slot, fresh = std::move(fresh)](int choice) {
                if (choice == 1) {
                    app.saved.forget(slot);
                    return fresh();
                }
                resumeGame(app, *app.saved.at(slot));
            });
}
