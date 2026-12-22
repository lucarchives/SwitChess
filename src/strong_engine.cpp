#include "strong_engine.hpp"

#include "notation.hpp"

#include "../third_party/stockfish/bitboard.h"
#include "../third_party/stockfish/endgame.h"
#include "../third_party/stockfish/position.h"
#include "../third_party/stockfish/search.h"
#include "../third_party/stockfish/thread.h"
#include "../third_party/stockfish/uci.h"

#include <chrono>
#include <mutex>
#include <thread>

namespace PSQT {
void init();
}

namespace strong {
namespace {

std::mutex access;
bool started = false;

void initialize() {
    if (started) return;
    started = true;
    UCI::init(Options);
    PSQT::init();
    Bitboards::init();
    ::Position::init();
    Bitbases::init();
    Endgames::init();
    Options["Threads"] = std::string("2");
    Options["Hash"] = std::string("32");
    Options["Contempt"] = std::string("0");  // évaluation neutre
    Search::clear();
}

int centipawns(Value value) {
    const int score = static_cast<int>(value);
    if (score >= VALUE_MATE_IN_MAX_PLY) return chess::MateScore - (VALUE_MATE - score);
    if (score <= VALUE_MATED_IN_MAX_PLY) return -chess::MateScore + (VALUE_MATE + score);
    return score * 100 / PawnValueEg;
}

}  // namespace

std::vector<chess::RootMove> analyse(const Request& request, const std::atomic<bool>* stop) {
    // Attendre son tour sans ignorer une annulation.
    std::unique_lock<std::mutex> lock(access, std::defer_lock);
    while (!lock.try_lock()) {
        if (stop != nullptr && stop->load()) return {};
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    if (stop != nullptr && stop->load()) return {};
    initialize();
    Options["MultiPV"] = std::to_string(request.lines);
    Options["UCI_LimitStrength"] = std::string(request.elo > 0 ? "true" : "false");
    if (request.elo > 0) Options["UCI_Elo"] = std::to_string(request.elo);

    StateListPtr states(new std::deque<StateInfo>(1));
    ::Position position;
    position.set(chess::toFen(request.start), request.start.chess960, &states->back(), Threads.main());
    for (const chess::Move& move : request.moves) {
        std::string uci = chess::toUci(move);
        const ::Move converted = UCI::to_move(position, uci);
        if (converted == MOVE_NONE) return {};
        states->emplace_back();
        position.do_move(converted, states->back());
    }
    Search::LimitsType limits;
    limits.startTime = now();
    // Pleine puissance : l'itération commencée se termine, sauf si elle s'éternise.
    const bool full = request.elo == 0;
    limits.nodes = full ? request.nodes * 5 : request.nodes;
    Threads.main()->softNodes = full ? static_cast<std::uint64_t>(request.nodes) : 0;
    Threads.main()->completedMoves.clear();
    limits.movetime = request.milliseconds;
    Threads.start_thinking(position, states, limits);
    // Threads.stop passe à vrai quand la recherche se termine d'elle-même.
    while (!Threads.stop) {
        if (stop != nullptr && stop->load()) Threads.stop = true;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    Threads.main()->wait_for_search_finished();
    if (stop != nullptr && stop->load()) return {};

    std::vector<chess::RootMove> result;
    // Force limitée : le coup volontairement imparfait est placé en tête de rootMoves.
    const Search::RootMoves& moves = full && !Threads.main()->completedMoves.empty()
        ? Threads.main()->completedMoves : Threads.main()->rootMoves;
    for (const Search::RootMove& root : moves) {
        if (static_cast<int>(result.size()) == request.lines || root.pv.empty() || root.pv[0] == MOVE_NONE) break;
        const auto move = chess::parseUci(UCI::move(root.pv[0], request.start.chess960));
        if (!move) break;
        const Value value = root.score != -VALUE_INFINITE ? root.score : root.previousScore;
        // Un coup choisi exprès par Stockfish bridé peut ne pas avoir de note : il reste jouable.
        if (value == -VALUE_INFINITE && full) break;
        result.push_back({*move, value == -VALUE_INFINITE ? 0 : centipawns(value)});
    }
    return result;
}

void shutdown() {
    const std::lock_guard<std::mutex> lock(access);
    if (started) Threads.set(0);
    started = false;
}

}  // namespace strong
