#include "online.hpp"
#include "lang.hpp"
#include "app.hpp"
#include "screens.hpp"
#include "widgets.hpp"

#include <algorithm>
#include <cstdio>
#include <sstream>
#include <stdexcept>

using lichess::JsonValue;

namespace {

std::string text(const JsonValue& value, const char* key) {
    const JsonValue* field = value.find(key);
    return field == nullptr ? std::string{} : field->stringOr();
}

int integer(const JsonValue& value, const char* key, int fallback) {
    const JsonValue* field = value.find(key);
    return field == nullptr ? fallback : field->intOr(fallback);
}

bool flag(const JsonValue& value, const char* key, bool fallback = false) {
    const JsonValue* field = value.find(key);
    return field == nullptr ? fallback : field->boolOr(fallback);
}

std::string playerName(const JsonValue& player) {
    std::string name = text(player, "name");
    if (name.empty()) name = text(player, "id");
    if (name.empty() && player.find("aiLevel") != nullptr) {
        name = say("Stockfish niveau {0}", {std::to_string(integer(player, "aiLevel", 0))});
    }
    return name.empty() ? "Anonyme" : name;
}

}  // namespace

bool OnlineGame::rebuild(const std::string& moves, std::string& error) {
    chess::Position start = chess::initialPosition();
    if (!initialFen_.empty() && initialFen_ != "startpos") {
        try {
            start = chess::positionFromFen(initialFen_);
        } catch (const std::exception&) {
            error = "Position de départ non prise en charge";
            return false;
        }
    }
    if (record.keyAt(0) != chess::positionKey(start)) record = GameRecord(start);
    std::vector<chess::Move> list;
    std::istringstream input(moves);
    std::string uci;
    while (input >> uci) {
        const auto move = chess::parseUci(uci);
        if (!move) {
            error = "Coup Lichess illisible";
            return false;
        }
        list.push_back(*move);
    }
    std::size_t common = 0;
    while (common < list.size() && common < record.size() && list[common] == record.moves()[common]) ++common;
    while (record.size() > common) record.undo();
    for (std::size_t i = common; i < list.size(); ++i) {
        if (!chess::isLegal(record.last(), list[i])) {
            error = "Partie Lichess impossible à synchroniser (variante ?)";
            return false;
        }
        record.play(list[i]);
    }
    moveCount = list.size();
    return true;
}

bool OnlineGame::sync(const JsonValue& event, bool full, std::uint32_t now, std::string& error) {
    if (full) {
        initialFen_ = text(event, "initialFen");
        const JsonValue* white = event.find("white");
        const JsonValue* black = event.find("black");
        if (white != nullptr && black != nullptr) {
            const JsonValue& mine = side == chess::Color::White ? *white : *black;
            const JsonValue& other = side == chess::Color::White ? *black : *white;
            const auto info = [](const JsonValue& p) {
                const int rating = integer(p, "rating", 0);
                return rating > 0 ? std::to_string(rating) : std::string{};
            };
            player = playerName(mine);
            opponent = playerName(other);
            playerInfo = info(mine);
            opponentInfo = info(other);
        }
    }
    const JsonValue* state = full ? event.find("state") : &event;
    if (state == nullptr) {
        error = "Mise à jour Lichess incomplète";
        return false;
    }
    const std::string moves = text(*state, "moves");
    if (!rebuild(moves, error)) return false;
    moves_ = moves;
    pending = false;
    whiteMs = integer(*state, "wtime", -1);
    blackMs = integer(*state, "btime", -1);
    clockAt = now;
    status = text(*state, "status");
    winner = text(*state, "winner");
    opponentOffersDraw = flag(*state, side == chess::Color::White ? "bdraw" : "wdraw");
    synced = true;
    finished = !status.empty() && status != "started" && status != "created";
    return true;
}

void OnlineGame::rollback() {
    if (!pending) return;
    std::string ignored;
    rebuild(moves_, ignored);
    pending = false;
}

long OnlineGame::remaining(chess::Color color, std::uint32_t now) const {
    const long base = color == chess::Color::White ? whiteMs : blackMs;
    if (base < 0) return -1;
    const chess::Color turn = moveCount % 2 == 0 ? record.at(0).sideToMove
        : record.at(0).sideToMove == chess::Color::White ? chess::Color::Black : chess::Color::White;
    const bool running = clockRunning() && turn == color;
    return std::max(0L, base - (running ? static_cast<long>(now - clockAt) : 0L));
}

std::string OnlineGame::endMessage() const {
    const std::string mine = side == chess::Color::White ? "white" : "black";
    const std::string result = winner.empty() ? "Partie nulle" : winner == mine ? "Victoire" : "Défaite";
    if (status == "aborted" || status == "noStart") return "Partie annulée";
    const char* reason = status == "mate" ? "échec et mat" : status == "resign" ? "abandon" : status == "stalemate" ? "pat"
        : status == "outoftime" || status == "timeout" ? "temps écoulé" : nullptr;
    return reason == nullptr ? result : say("{0}, {1}", {result, reason});
}

std::string clockText(long milliseconds) {
    if (milliseconds < 0) return {};
    const long seconds = milliseconds / 1000;
    char buffer[32];
    if (seconds >= 86400) std::snprintf(buffer, sizeof buffer, "%s", say("{0} j", {std::to_string(seconds / 86400)}).c_str());
    else if (seconds >= 3600) std::snprintf(buffer, sizeof buffer, "%ld:%02ld:%02ld", seconds / 3600, seconds / 60 % 60, seconds % 60);
    else std::snprintf(buffer, sizeof buffer, "%ld:%02ld", seconds / 60, seconds % 60);
    return buffer;
}

void Online::open(App& app, const std::string& id) {
    std::string player = app.lichess->username();
    game = OnlineGame{};
    game.id = id;
    game.player = std::move(player);
    for (const Listed& listed : games) {
        if (listed.id == id) game.opponent = listed.opponent;
    }
    expecting = false;
    app.lichess->setActiveGame({});
    app.lichess->setActiveGame(id);
    app.push(makeOnlineGameScreen());
}

void Online::archive(App& app) const {
    if (game.id.empty() || game.record.size() < 2 || game.status == "aborted" || game.status == "noStart") return;
    FinishedGame kept;
    kept.kind = FinishedGame::Lichess;
    kept.reference = game.id;
    kept.opponent = game.opponent;
    kept.human = game.side;
    kept.start = chess::toFen(game.record.at(0));
    kept.result = game.winner.empty() ? chess::Result::Draw : game.winner == "white" ? chess::Result::WhiteWins : chess::Result::BlackWins;
    kept.reason = game.status == "mate" ? chess::EndReason::Checkmate : game.status == "stalemate" ? chess::EndReason::Stalemate
        : game.status == "outoftime" || game.status == "timeout" ? chess::EndReason::Time
        : game.status == "resign" ? chess::EndReason::Resignation : chess::EndReason::None;
    if (const Opening* opening = openingOf(app, game.record)) {
        kept.eco = opening->eco;
        kept.opening = opening->name;
    }
    for (const chess::Move& move : game.record.moves()) kept.moves += (kept.moves.empty() ? "" : " ") + chess::toUci(move);
    app.history.add(std::move(kept));
}

void Online::leave(App& app) {
    app.lichess->setActiveGame({});
    game = OnlineGame{};
}

void Online::process(App& app) {
    using lichess::EventType;
    for (const lichess::Event& event : app.lichess->takeEvents()) {
        JsonValue json;
        std::string error;
        const bool parsed = !event.json.empty() && lichess::parseJson(event.json, json, error);
        switch (event.type) {
            case EventType::Error:
                game.rollback();
                notice = event.message;
                if (event.httpStatus != 0 || app.top() == nullptr || app.top()->acceptsOnlineGame() ||
                    !game.id.empty()) app.toast(event.message);
                break;
            case EventType::Status:
            case EventType::Account:
                notice = event.message;
                break;
            case EventType::ChallengeChanged:
                notice = event.message;
                app.toast(event.message);
                break;
            case EventType::OperationSucceeded:
                break;
            case EventType::GameStarted: {
                const JsonValue* data = parsed ? json.find("game") : nullptr;
                Listed listed{event.id, "Adversaire", false};
                if (data != nullptr) {
                    listed.myTurn = flag(*data, "isMyTurn");
                    if (const JsonValue* opponent = data->find("opponent")) {
                        const std::string name = text(*opponent, "username");
                        if (!name.empty()) listed.opponent = name;
                    }
                }
                const auto known = std::find_if(games.begin(), games.end(),
                    [&](const Listed& item) { return item.id == event.id; });
                if (known == games.end()) games.push_back(listed);
                else *known = listed;
                // Le client suit la dernière partie annoncée ; on garde celle affichée.
                if (!game.id.empty() && !game.finished) {
                    if (game.id != event.id) app.lichess->setActiveGame(game.id);
                } else if (expecting && app.top() != nullptr && app.top()->acceptsOnlineGame()) {
                    open(app, event.id);
                } else {
                    app.lichess->setActiveGame({});
                    app.toast(say("Partie Lichess en cours contre {0}", {listed.opponent}));
                }
                break;
            }
            case EventType::GameFull:
            case EventType::GameState: {
                if (!parsed) break;
                const std::string type = text(json, "type");
                if (type == "gameFinish") {
                    games.erase(std::remove_if(games.begin(), games.end(),
                        [&](const Listed& item) { return item.id == event.id; }), games.end());
                    if (event.id != game.id || game.finished) break;
                    const JsonValue* data = json.find("game");
                    if (data != nullptr) {
                        game.winner = text(*data, "winner");
                        if (const JsonValue* state = data->find("status")) {
                            game.status = state->type == JsonValue::Type::Object
                                ? text(*state, "name") : state->stringOr();
                        }
                    }
                    game.finished = true;
                    archive(app);
                    app.audio.play(AudioCue::GameEnd);
                    break;
                }
                if (event.id != game.id) break;
                const bool full = event.type == EventType::GameFull;
                if (full) {
                    // Notre camp se déduit du nom de compte.
                    const JsonValue* black = json.find("black");
                    const std::string name = app.lichess->username();
                    if (black != nullptr && (chesscom::sameUser(text(*black, "name"), name) ||
                                             chesscom::sameUser(text(*black, "id"), name))) {
                        game.side = chess::Color::Black;
                    }
                }
                const bool wasFinished = game.finished;
                const bool wasOffered = game.opponentOffersDraw;
                if (!game.sync(json, full, app.now(), error)) app.toast(error);
                if (game.finished && !wasFinished) {
                    archive(app);
                    app.audio.play(AudioCue::GameEnd);
                }
                if (game.opponentOffersDraw && !wasOffered) app.toast("L'adversaire propose la nulle (X pour répondre)");
                break;
            }
            case EventType::OpponentGone:
                game.opponentGone = parsed && flag(json, "gone", true);
                app.toast(event.message);
                break;
        }
    }
}
