#include "review.hpp"
#include "lang.hpp"

#include "openings.hpp"
#include "strong_engine.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

using chess::Color;
using chess::Move;
using chess::PieceType;
using chess::Position;

namespace {

int signOf(Color color) { return color == Color::White ? 1 : -1; }

// Matériel que le joueur au trait peut gagner tout de suite, et le coup qui le gagne.
int bestCapture(const Position& position, Move* best = nullptr, bool piecesOnly = false) {
    int top = 0;
    for (const Move& move : chess::legalMoves(position)) {
        if (!chess::isCapture(position, move)) continue;
        if (piecesOnly && position.squares[move.to].type <= PieceType::Pawn) continue;
        const int gain = chess::exchangeValue(position, move);
        if (gain > top) {
            top = gain;
            if (best != nullptr) *best = move;
        }
    }
    return top;
}

// Le coup laisse-t-il volontairement une pièce à prendre, sans compensation matérielle immédiate ?
bool isSacrifice(const Position& before, const Move& move) {
    if (move.promotion != PieceType::Empty) return false;
    const PieceType captured = before.squares[move.to].type;
    const int gained = captured == PieceType::Empty ? 0 : chess::pieceValue(captured);
    Position after = before;
    chess::Undo undo;
    chess::makeMove(after, move, undo);
    Move taking;
    const int lost = bestCapture(after, &taking, true);
    if (lost - gained < 110) return false;
    if (taking.to == move.to) return true;
    // Autre pièce : elle ne devait pas être déjà perdue avant le coup.
    Position passed = before;
    passed.sideToMove = after.sideToMove;
    passed.enPassantSquare = -1;
    return !chess::isInCheck(before, before.sideToMove) && bestCapture(passed, nullptr, true) < 180;
}

int phaseOf(const Position& position, std::size_t ply) {
    int officers = 0;
    for (const chess::Piece& piece : position.squares) {
        if (piece.type >= PieceType::Knight && piece.type <= PieceType::Queen) ++officers;
    }
    if (officers <= 6) return 2;
    return ply < 20 && officers >= 12 ? 0 : 1;
}

const char* withArticle(PieceType type) {
    switch (type) {
        case PieceType::Pawn: return "un pion";
        case PieceType::Knight: return "un cavalier";
        case PieceType::Bishop: return "un fou";
        case PieceType::Rook: return "une tour";
        case PieceType::Queen: return "la dame";
        default: return "une pièce";
    }
}

double mean(const std::vector<double>& values) {
    double sum = 0, inverse = 0;
    for (double value : values) {
        sum += value;
        inverse += 1 / std::max(1.0, value);
    }
    // La moyenne harmonique fait peser les grosses erreurs.
    return values.empty() ? -1 : (sum / values.size() + values.size() / inverse) / 2;
}

}  // namespace

const QualityInfo& qualityInfo(Quality quality) {
    static const QualityInfo list[QualityCount] = {
        {"brillant", "Brillants", "{0} est brillant", 38, 190, 176},
        {"tres-bon", "Très bons", "{0} est un très bon coup", 84, 140, 204},
        {"meilleur", "Meilleurs", "{0} est le meilleur coup", 118, 176, 72},
        {"excellent", "Excellents", "{0} est excellent", 136, 186, 92},
        {"bon", "Bons", "{0} est un bon coup", 122, 158, 112},
        {"theorie", "Théorie", "{0} est un coup de théorie", 176, 136, 100},
        {"imprecision", "Imprécisions", "{0} est une imprécision", 240, 190, 64},
        {"erreur", "Erreurs", "{0} est une erreur", 238, 146, 66},
        {"manque", "Coups manqués", "{0} est une occasion manquée", 238, 108, 92},
        {"gaffe", "Gaffes", "{0} est une gaffe", 222, 66, 62},
        {"force", "Forcés", "{0} était le seul coup légal", 140, 150, 160},
    };
    return list[static_cast<int>(quality)];
}

double winChance(int score) {
    if (chess::isMate(score)) return score > 0 ? 100 : 0;
    return 100 / (1 + std::exp(-0.00368208 * score));
}

std::string scoreText(int score) {
    if (std::abs(score) == chess::MateScore) return "#";
    if (chess::isMate(score)) return "M" + std::to_string(std::abs(chess::mateIn(score)));
    char text[16];
    std::snprintf(text, sizeof text, "%+.1f", score / 100.0);
    return text;
}

GameReview::GameReview(const GameRecord& record, const OpeningBook& book, long nodes)
    : record_(record), book_(book), nodes_(nodes), evaluations_(record.size() + 1) {
    worker_ = std::thread([this] { work(); });
}

GameReview::~GameReview() {
    stop_ = true;
    if (worker_.joinable()) worker_.join();
}

float GameReview::progress() const {
    return static_cast<float>(done_) / static_cast<float>(record_.size() + 1);
}

void GameReview::work() {
    for (std::size_t ply = 0; ply < evaluations_.size() && !stop_; ++ply) {
        evaluations_[ply] = evaluate(record_, ply, nodes_, 2500, 2, &stop_);
        ++done_;
    }
}

Evaluation evaluate(const GameRecord& record, std::size_t ply, long nodes, int milliseconds, int lines,
                    const std::atomic<bool>* stop) {
    const Position& position = record.at(ply);
    Evaluation result;
    const int sign = signOf(position.sideToMove);
    const std::vector<Move> legal = chess::legalMoves(position);
    if (legal.empty()) {
        result.score = chess::isInCheck(position, position.sideToMove) ? -sign * chess::MateScore : 0;
        return result;
    }
    if (chess::isInsufficientMaterial(position)) return result;
    strong::Request request;
    request.start = record.at(0);
    request.moves.assign(record.moves().begin(), record.moves().begin() + static_cast<std::ptrdiff_t>(ply));
    request.nodes = nodes;
    request.milliseconds = milliseconds;
    // « Très bon » exige de savoir si le deuxième coup était nettement moins bon : au moins deux lignes.
    request.lines = lines;
    result.lines = strong::analyse(request, stop);
    if (result.lines.empty()) return result;
    result.score = sign * result.lines[0].score;
    result.best = result.lines[0].move;
    if (result.lines.size() > 1) {
        result.second = result.lines[1].score;
        result.hasSecond = true;
    }
    return result;
}

bool GameReview::ready() {
    if (finished_) return true;
    if (done_ < record_.size() + 1) return false;
    worker_.join();
    verdict_ = judge(record_, book_, std::move(evaluations_));
    finished_ = true;
    return true;
}

namespace {

std::string comment(const GameRecord& record, const Verdict& verdict, const std::string& opening, std::size_t index) {
    const ReviewedMove& move = verdict.moves[index];
    const Position& before = record.at(index);
    const Position& after = record.at(index + 1);
    const Move& played = record.moves()[index];
    const int sign = signOf(before.sideToMove);
    const int mover = sign * move.after, had = sign * move.before;
    if (record.sans()[index].back() == '#') return "Échec et mat !";
    switch (move.quality) {
        case Quality::Theory:
            return opening.empty() ? "Coup connu des livres d'ouvertures." : say("{0}.", {opening});
        case Quality::Forced: return "Il n'y avait pas d'autre choix.";
        case Quality::Brilliant: {
            Move taking;
            bestCapture(after, &taking, true);
            const std::string piece = taking.to >= 0 ? withArticle(after.squares[taking.to].type) : "du matériel";
            return say("Offre {0}, et la position le justifie.", {piece});
        }
        case Quality::Great:
            return had > 150 ? "Le seul coup qui garde tout l'avantage." : "Le seul coup qui tient vraiment la position.";
        case Quality::Best:
        case Quality::Excellent:
        case Quality::Good:
            if (chess::isMate(mover) && mover > 0) return say("Le mat est en vue, en {0}.", {std::to_string(chess::mateIn(mover))});
            if (const int gain = chess::isCapture(before, played) ? chess::exchangeValue(before, played) : 0; gain >= 280) {
                return say("Gagne {0}.", {withArticle(before.squares[played.to].type)});
            }
            return move.quality == Quality::Good ? "Solide, même s'il existait un peu mieux." : "Rien à redire.";
        default: break;
    }
    // Erreurs : dire ce qui a été manqué, sinon ce que la réponse adverse gagne.
    if (chess::isMate(had) && had > 0 && !(chess::isMate(mover) && mover > 0)) {
        return say("Un mat en {0} était possible.", {std::to_string(chess::mateIn(had))});
    }
    if (chess::isMate(mover) && mover < 0) {
        return say("Permet un mat en {0}.", {std::to_string(-chess::mateIn(mover))});
    }
    const std::optional<Move>& reply = verdict.evaluations[index + 1].best;
    const int paid = reply && reply->to == played.to ? chess::pieceValue(before.squares[played.to].type) : 0;  // simple échange
    if (reply && chess::isCapture(after, *reply) && chess::exchangeValue(after, *reply) - paid >= 180) {
        const PieceType lost = after.squares[reply->to].type;
        return say("Laisse {0} en prise en {1}.", {withArticle(lost == PieceType::Empty ? PieceType::Pawn : lost), chess::squareName(reply->to)});
    }
    if (move.best && chess::isCapture(before, *move.best) && chess::exchangeValue(before, *move.best) >= 180) {
        const PieceType target = before.squares[move.best->to].type;
        return say("On pouvait gagner {0} en {1}.", {withArticle(target == PieceType::Empty ? PieceType::Pawn : target), chess::squareName(move.best->to)});
    }
    if (had > 150 && mover < 80) return "L'avantage s'envole.";
    if (had > -80 && mover < -150) return "L'adversaire prend l'avantage.";
    return move.quality == Quality::Inaccuracy ? "La position devient un peu plus difficile." : "La position se dégrade nettement.";
}

}  // namespace

Verdict judge(const GameRecord& record, const OpeningBook& book, std::vector<Evaluation> evaluations) {
    Verdict verdict;
    if (evaluations.empty()) return verdict;
    verdict.evaluations = std::move(evaluations);
    verdict.moves.resize(verdict.evaluations.size() - 1);
    std::vector<bool> theory;
    std::vector<std::string> openings;
    bool known = record.keyAt(0) == chess::positionKey(chess::initialPosition());
    for (std::size_t i = 0; i < verdict.moves.size(); ++i) {
        if (known) {
            const auto next = book.continuations(record.at(i));
            known = std::any_of(next.begin(), next.end(), [&](const Continuation& c) { return c.move == record.moves()[i]; });
        }
        theory.push_back(known);
        const Opening* opening = known ? book.find(record.at(i + 1)) : nullptr;
        openings.push_back(opening == nullptr ? std::string{} : openingName(opening->name));
    }
    std::vector<int> first;  // évaluations avant correction : ce qu'on pouvait voir sur le moment
    for (const Evaluation& evaluation : verdict.evaluations) first.push_back(evaluation.score);
    // La position suivante est analysée un coup plus loin : elle corrige la précédente. Le camp au
    // trait obtient au moins ce que donne le coup joué, et exactement cela si c'était le meilleur.
    for (std::size_t i = verdict.moves.size(); i-- > 0;) {
        Evaluation& here = verdict.evaluations[i];
        int next = verdict.evaluations[i + 1].score;
        if (chess::isMate(next)) next += next > 0 ? -1 : 1;  // un demi-coup de plus avant le mat
        const int sign = signOf(record.at(i).sideToMove);
        const bool best = here.best && *here.best == record.moves()[i];
        if (best || sign * next > sign * here.score) here.score = next;
    }
    std::vector<double> all[2], phases[2][3];
    for (std::size_t i = 0; i < verdict.moves.size(); ++i) {
        const Position& position = record.at(i);
        const Move& played = record.moves()[i];
        const Color color = position.sideToMove;
        const int sign = signOf(color);
        ReviewedMove& move = verdict.moves[i];
        move.before = verdict.evaluations[i].score;
        move.after = verdict.evaluations[i + 1].score;
        move.best = verdict.evaluations[i].best;
        const double before = winChance(sign * move.before), after = winChance(sign * move.after);
        const bool best = move.best && *move.best == played;
        const double seen = winChance(sign * first[i]);
        // La base d'ouvertures nomme aussi des pièges (mat du sot) : une gaffe, ou un mat, n'est pas de la théorie.
        if (before - after >= 20 || record.sans()[i].back() == '#') theory[i] = false;
        move.loss = best || theory[i] ? 0 : std::max(0.0, before - after);
        // Un petit écart entre deux analyses n'est souvent que du bruit : si la première comparait déjà
        // ce coup au meilleur, son écart à elle fait foi.
        if (move.loss > 5 && move.loss <= 10) {
            for (const chess::RootMove& line : verdict.evaluations[i].lines) {
                if (line.move == played) move.loss = std::min(move.loss, std::max(0.0, winChance(verdict.evaluations[i].lines.front().score) - winChance(line.score)));
            }
        }
        move.accuracy = std::clamp(103.1668 * std::exp(-0.04354 * move.loss) - 3.1669, 0.0, 100.0);

        const bool recapture = i > 0 && record.moves()[i - 1].to == played.to && chess::isCapture(record.at(i - 1), record.moves()[i - 1]);
        // L'adversaire venait de se tromper, et rien n'a été perdu : seulement l'occasion.
        const bool chance = i > 0 && isError(verdict.moves[i - 1].quality) && verdict.moves[i - 1].loss >= 10 && after >= 40;
        // Dans une position déjà gagnée, seul un sacrifice qui force le mat reste remarquable.
        const bool onlyMate = best && verdict.evaluations[i].hasSecond && chess::isMate(sign * first[i + 1]) && !chess::isMate(verdict.evaluations[i].second);
        const std::size_t choices = chess::legalMoves(position).size();
        if (theory[i]) move.quality = Quality::Theory;
        else if (choices == 1) move.quality = Quality::Forced;
        else if (record.sans()[i].back() == '#') move.quality = Quality::Best;
        else if (move.loss <= 2 && after >= 45 && (seen < 97 || onlyMate) && isSacrifice(position, played)) move.quality = Quality::Brilliant;
        else if (best && verdict.evaluations[i].hasSecond && !recapture && after >= 40 &&
                 seen - winChance(verdict.evaluations[i].second) >= 12) move.quality = Quality::Great;
        else if (best || move.loss < 0.3) move.quality = Quality::Best;
        else if (move.loss <= 2) move.quality = Quality::Excellent;
        else if (move.loss <= 5) move.quality = Quality::Good;
        else if (move.loss >= 10 && chance) move.quality = Quality::Miss;
        else if (move.loss <= 10) move.quality = Quality::Inaccuracy;
        else if (move.loss <= 20) move.quality = Quality::Mistake;
        else move.quality = Quality::Blunder;

        SideReview& side = verdict.sides[static_cast<int>(color)];
        ++side.count[static_cast<int>(move.quality)];
        all[static_cast<int>(color)].push_back(move.accuracy);
        phases[static_cast<int>(color)][phaseOf(position, i)].push_back(move.accuracy);
        move.comment = comment(record, verdict, openings[i], i);
    }
    for (int c = 0; c < 2; ++c) {
        verdict.sides[c].accuracy = std::max(0.0, mean(all[c]));
        for (int p = 0; p < 3; ++p) verdict.sides[c].phase[p] = mean(phases[c][p]);
    }
    return verdict;
}
