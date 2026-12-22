#include "live_review.hpp"

#include <algorithm>

namespace {

constexpr long Nodes = 60000;
constexpr int Milliseconds = 1200;

}  // namespace

chess::Position passed(const chess::Position& position) {
    chess::Position other = position;
    other.sideToMove = position.sideToMove == chess::Color::White ? chess::Color::Black : chess::Color::White;
    other.enPassantSquare = -1;
    return other;
}

std::vector<int> attackedPieces(const chess::Position& position, chess::Color by) {
    std::vector<int> squares;
    // Un joueur en échec ne peut pas passer son tour : la menace, c'est l'échec lui-même.
    if (position.sideToMove != by && chess::isInCheck(position, position.sideToMove)) return squares;
    const chess::Position view = position.sideToMove == by ? position : passed(position);
    for (const chess::Move& move : chess::legalMoves(view)) {
        if (view.squares[move.to].type == chess::PieceType::Empty || chess::exchangeValue(view, move) < 50) continue;
        if (std::find(squares.begin(), squares.end(), move.to) == squares.end()) squares.push_back(move.to);
    }
    return squares;
}

const Evaluation* LiveReview::position(std::size_t ply) const {
    return ply < slots_.size() && slots_[ply].evaluation ? &*slots_[ply].evaluation : nullptr;
}

std::optional<chess::RootMove> LiveReview::threat(std::size_t ply) const {
    if (!threatKnown(ply) || position(ply) == nullptr) return std::nullopt;
    const Evaluation& threat = *slots_[ply].threat;
    if (threat.lines.empty()) return std::nullopt;
    const chess::RootMove& best = threat.lines[0];
    if (chess::isMate(best.score) && best.score > 0) return best;
    // Passer son tour coûte toujours environ un pion : seule une vraie perte est une menace, et un
    // coup qui ne prend rien doit faire encore plus mal.
    const int now = record_.at(ply).sideToMove == chess::Color::White ? -position(ply)->score : position(ply)->score;
    const bool capture = chess::isCapture(passed(record_.at(ply)), best.move);
    return best.score - now >= (capture ? 180 : 280) ? std::optional(best) : std::nullopt;
}

void LiveReview::update(const GameRecord& record, const OpeningBook& book, bool threat) {
    std::size_t common = 0;
    const std::size_t shared = std::min(record.size(), record_.size());
    const bool sameStart = record.keyAt(0) == record_.keyAt(0);
    while (sameStart && common < shared && record.moves()[common] == record_.moves()[common]) ++common;
    if (!sameStart || common < record_.size() || record.size() > record_.size()) {
        const bool shortened = !sameStart || common < record_.size();
        if (shortened && (!sameStart || job_ > common)) cancel();
        slots_.resize(sameStart ? common + 1 : 0);
        slots_.resize(record.size() + 1);
        record_ = record;
        if (shortened) refresh(book);
    }
    if (worker_.joinable() && done_) {
        worker_.join();
        (jobIsThreat_ ? slots_[job_].threat : slots_[job_].evaluation) = std::move(result_);
        if (!jobIsThreat_) refresh(book);
    }
    if (worker_.joinable()) return;
    // D'abord la position actuelle, puis la menace, puis les positions sautées.
    const std::size_t last = record_.size();
    if (!slots_[last].evaluation) return start(last, false);
    const chess::Position& now = record_.last();
    if (threat && !slots_[last].threat && !chess::isInCheck(now, now.sideToMove)) return start(last, true);
    for (std::size_t ply = last; ply-- > 0;) {
        if (!slots_[ply].evaluation) return start(ply, false);
    }
}

void LiveReview::start(std::size_t ply, bool threat) {
    job_ = ply;
    jobIsThreat_ = threat;
    stop_ = done_ = false;
    const GameRecord record = threat ? GameRecord(passed(record_.at(ply))) : record_;
    worker_ = std::thread([this, record, ply = threat ? 0 : ply, threat] {
        result_ = evaluate(record, ply, Nodes, Milliseconds, threat ? 1 : Lines, &stop_);
        done_ = true;
    });
}

void LiveReview::cancel() {
    stop_ = true;
    if (worker_.joinable()) worker_.join();
}

void LiveReview::refresh(const OpeningBook& book) {
    std::vector<Evaluation> known;
    for (const Slot& slot : slots_) {
        if (!slot.evaluation) break;
        known.push_back(*slot.evaluation);
    }
    verdict_ = judge(record_, book, std::move(known));
}
