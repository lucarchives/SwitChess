#include "ai.hpp"

#include <algorithm>
#include <chrono>
#include <cstdlib>

namespace chess {
namespace {

constexpr int Infinity = 32000;
constexpr int QuiescenceDepth = 8;
constexpr std::uint8_t Exact = 1, Lower = 2, Upper = 3;

// Tables de cases, vues des Blancs, huitième rangée en premier.
constexpr int PawnTable[64] = {
    0,  0,  0,  0,  0,  0,  0,  0,  50, 50, 50, 50, 50, 50, 50, 50,
    10, 10, 20, 30, 30, 20, 10, 10, 5,  5,  10, 25, 25, 10, 5,  5,
    0,  0,  0,  22, 22, 0,  0,  0,  5,  -5, -8, 0,  0,  -8, -5, 5,
    5,  10, 10, -22, -22, 10, 10, 5, 0,  0,  0,  0,  0,  0,  0,  0};
constexpr int KnightTable[64] = {
    -50, -40, -30, -30, -30, -30, -40, -50, -40, -20, 0,  0,  0,  0,  -20, -40,
    -30, 0,   10,  15,  15,  10,  0,   -30, -30, 5,   15, 20, 20, 15, 5,   -30,
    -30, 0,   15,  20,  20,  15,  0,   -30, -30, 5,   12, 15, 15, 12, 5,   -30,
    -40, -20, 0,   5,   5,   0,   -20, -40, -50, -35, -30, -30, -30, -30, -35, -50};
constexpr int BishopTable[64] = {
    -20, -10, -10, -10, -10, -10, -10, -20, -10, 0,  0,  0,  0,  0,  0,  -10,
    -10, 0,   5,   10,  10,  5,   0,   -10, -10, 5,  5,  10, 10, 5,  5,  -10,
    -10, 0,   10,  10,  10,  10,  0,   -10, -10, 10, 10, 10, 10, 10, 10, -10,
    -10, 8,   0,   0,   0,   0,   8,   -10, -20, -10, -14, -10, -10, -14, -10, -20};
constexpr int RookTable[64] = {
    0,  0, 0, 0, 0, 0, 0, 0,  10, 15, 15, 15, 15, 15, 15, 10, -5, 0, 0, 0, 0, 0, 0, -5,
    -5, 0, 0, 0, 0, 0, 0, -5, -5, 0,  0,  0,  0,  0,  0,  -5, -5, 0, 0, 0, 0, 0, 0, -5,
    -5, 0, 0, 0, 0, 0, 0, -5, 0,  0,  4,  8,  8,  6,  0,  0};
constexpr int QueenTable[64] = {
    -20, -10, -10, -5, -5, -10, -10, -20, -10, 0, 0, 0, 0, 0, 0, -10,
    -10, 0,   5,   5,  5,  5,   0,   -10, -5,  0, 5, 5, 5, 5, 0, -5,
    -5,  0,   5,   5,  5,  5,   0,   -5,  -10, 2, 5, 5, 5, 5, 0, -10,
    -10, 0,   2,   2,  2,  0,   0,   -10, -20, -10, -10, 0, -5, -10, -10, -20};
constexpr int KingTable[64] = {
    -30, -40, -40, -50, -50, -40, -40, -30, -30, -40, -40, -50, -50, -40, -40, -30,
    -30, -40, -40, -50, -50, -40, -40, -30, -30, -40, -40, -50, -50, -40, -40, -30,
    -20, -30, -30, -40, -40, -30, -30, -20, -10, -20, -20, -25, -25, -20, -20, -10,
    10,  10,  -5,  -15, -15, -10, 10,  10,  20,  32,  10,  -5,  0,   5,   34,  20};
constexpr int KingEndTable[64] = {
    -50, -35, -25, -20, -20, -25, -35, -50, -30, -12, -5, 0,  0,  -5, -12, -30,
    -25, -5,  20,  28,  28,  20,  -5,  -25, -25, -5,  28, 38, 38, 28, -5,  -25,
    -25, -5,  28,  38,  38,  28,  -5,  -25, -25, -5,  18, 26, 26, 18, -5,  -25,
    -35, -20, -5,  0,   0,   -5,  -20, -35, -50, -35, -28, -25, -25, -28, -35, -50};
constexpr const int* Tables[7] = {nullptr, PawnTable, KnightTable, BishopTable, RookTable, QueenTable, KingTable};
constexpr int PhaseOf[7] = {0, 0, 1, 1, 2, 4, 0};
constexpr int PassedBonus[8] = {0, 6, 12, 26, 48, 84, 135, 0};

constexpr int KnightSteps[8][2] = {{1, 2}, {2, 1}, {2, -1}, {1, -2}, {-1, -2}, {-2, -1}, {-2, 1}, {-1, 2}};
constexpr int Rays[8][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {1, -1}, {-1, 1}, {-1, -1}};

Color other(Color color) { return color == Color::White ? Color::Black : Color::White; }
int distance(int a, int b) {
    return std::max(std::abs(a % 8 - b % 8), std::abs(a / 8 - b / 8));
}

struct Zobrist {
    std::uint64_t piece[2][7][64], castling[16], file[8], side;
    Zobrist() {
        std::uint64_t state = 0x9E3779B97F4A7C15ULL;
        const auto next = [&state] {  // splitmix64
            std::uint64_t z = (state += 0x9E3779B97F4A7C15ULL);
            z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
            z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
            return z ^ (z >> 31);
        };
        for (auto& color : piece) for (auto& type : color) for (auto& value : type) value = next();
        for (auto& value : castling) value = next();
        for (auto& value : file) value = next();
        side = next();
    }
};
const Zobrist& zobrist() {
    static const Zobrist keys;
    return keys;
}

std::int64_t nowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}

bool capturesSomething(const Position& position, const Move& move) {
    // Une pièce de son propre camp à l'arrivée : c'est un roque de Chess960.
    return (position.squares[move.to].type != PieceType::Empty &&
            position.squares[move.to].color != position.squares[move.from].color) ||
           (move.to == position.enPassantSquare && position.squares[move.from].type == PieceType::Pawn &&
            move.from % 8 != move.to % 8);
}

}  // namespace

int pieceValue(PieceType type) {
    static constexpr int values[7] = {0, 100, 320, 335, 500, 950, 20000};
    return values[static_cast<int>(type)];
}

std::uint64_t positionHash(const Position& position) {
    const Zobrist& keys = zobrist();
    std::uint64_t hash = keys.castling[position.castlingRights & 15];
    for (int square = 0; square < 64; ++square) {
        const Piece piece = position.squares[square];
        if (piece.type != PieceType::Empty) {
            hash ^= keys.piece[static_cast<int>(piece.color)][static_cast<int>(piece.type)][square];
        }
    }
    if (position.enPassantSquare >= 0) {
        // La case ne compte que si un pion peut prendre : sinon deux positions égales différeraient.
        const int file = position.enPassantSquare % 8;
        const int rank = position.enPassantSquare / 8 + (position.sideToMove == Color::White ? -1 : 1);
        for (int df : {-1, 1}) {
            if (file + df < 0 || file + df > 7) continue;
            const Piece piece = position.squares[rank * 8 + file + df];
            if (piece.type == PieceType::Pawn && piece.color == position.sideToMove) {
                hash ^= keys.file[file];
                break;
            }
        }
    }
    return position.sideToMove == Color::Black ? hash ^ keys.side : hash;
}

int evaluate(const Position& position, const Style& white, const Style& black) {
    int square[2][16], count[2] = {0, 0}, king[2] = {0, 0}, phase = 0, bishops[2] = {0, 0};
    int pawnFiles[2][10]{};               // décalé de 1 : pas de test de bord
    int front[2][10];                     // rang du pion le moins avancé de chaque colonne
    std::fill(&front[0][0], &front[0][0] + 20, 9);
    int material[2] = {0, 0};
    for (int s = 0; s < 64; ++s) {
        const Piece piece = position.squares[s];
        if (piece.type == PieceType::Empty) continue;
        const int c = static_cast<int>(piece.color);
        if (count[c] < 16) square[c][count[c]++] = s;
        phase += PhaseOf[static_cast<int>(piece.type)];
        if (piece.type == PieceType::King) king[c] = s;
        else material[c] += pieceValue(piece.type);
        if (piece.type == PieceType::Bishop) ++bishops[c];
        if (piece.type == PieceType::Pawn) {
            const int file = s % 8 + 1, rank = c == 0 ? s / 8 : 7 - s / 8;
            ++pawnFiles[c][file];
            front[c][file] = std::min(front[c][file], rank);
        }
    }
    phase = std::min(phase, 24);

    int total[2] = {0, 0};
    for (int c = 0; c < 2; ++c) {
        const Style& style = c == 0 ? white : black;
        const int foe = 1 - c;
        int middle = 0, end = 0, mobility = 0, pawns = 0, attack = 0, attackers = 0, officers = 0;
        for (int i = 0; i < count[c]; ++i) {
            const int s = square[c][i];
            const int type = static_cast<int>(position.squares[s].type);
            const int view = c == 0 ? s ^ 56 : s;  // les tables commencent par la 8e rangée
            const int file = s % 8, rank = s / 8, ahead = c == 0 ? rank : 7 - rank;
            if (type == static_cast<int>(PieceType::King)) {
                middle += KingTable[view];
                end += KingEndTable[view];
                continue;
            }
            const int base = pieceValue(static_cast<PieceType>(type)) + Tables[type][view];
            middle += base;
            end += base;
            if (type == static_cast<int>(PieceType::Pawn)) {
                const int f = file + 1;
                if (pawnFiles[c][f] > 1) pawns -= 9;
                if (pawnFiles[c][f - 1] + pawnFiles[c][f + 1] == 0) pawns -= 13;
                // Passé : aucun pion adverse devant lui sur les trois colonnes.
                bool passed = true;
                for (int k = f - 1; k <= f + 1 && passed; ++k) {
                    if (pawnFiles[foe][k] > 0 && 7 - front[foe][k] > ahead) passed = false;
                }
                if (passed) {
                    pawns += PassedBonus[ahead];
                    end += PassedBonus[ahead] / 2 + (distance(s, king[foe]) - distance(s, king[c])) * ahead;
                }
                continue;
            }
            ++officers;
            int moves = 0, zone = 0;
            const auto reach = [&](int f, int r) {
                const int to = r * 8 + f;
                const Piece target = position.squares[to];
                if (target.type == PieceType::Empty || static_cast<int>(target.color) != c) ++moves;
                if (distance(to, king[foe]) <= 1) ++zone;
                return target.type == PieceType::Empty;
            };
            if (type == static_cast<int>(PieceType::Knight)) {
                middle += style.knights;
                end += style.knights;
                for (const auto& step : KnightSteps) {
                    const int f = file + step[0], r = rank + step[1];
                    if (f >= 0 && f < 8 && r >= 0 && r < 8) reach(f, r);
                }
                mobility += (moves - 4) * 4;
            } else {
                const int first = type == static_cast<int>(PieceType::Bishop) ? 4 : 0;
                const int last = type == static_cast<int>(PieceType::Rook) ? 4 : 8;
                for (int k = first; k < last; ++k) {
                    int f = file + Rays[k][0], r = rank + Rays[k][1];
                    while (f >= 0 && f < 8 && r >= 0 && r < 8 && reach(f, r)) {
                        f += Rays[k][0];
                        r += Rays[k][1];
                    }
                }
                mobility += type == static_cast<int>(PieceType::Bishop) ? (moves - 6) * 4
                          : type == static_cast<int>(PieceType::Rook) ? (moves - 7) * 2 : moves - 13;
                if (type == static_cast<int>(PieceType::Rook) && pawnFiles[c][file + 1] == 0) {
                    mobility += pawnFiles[foe][file + 1] == 0 ? 20 : 10;
                }
            }
            if (zone > 0) {
                static constexpr int weight[7] = {0, 0, 9, 8, 11, 17, 0};
                ++attackers;
                attack += zone * weight[type];
            }
        }
        if (bishops[c] >= 2) middle += 28, end += 40;
        // Une seule pièce n'attaque pas un roi : le danger croît avec le nombre d'attaquants.
        attack = attackers < 2 ? attack / 4 : attack * std::min(attackers, 4) / 3;
        middle += attack * style.attack / 100;
        int shelter = 0;
        for (int f = std::max(1, king[c] % 8); f <= std::min(8, king[c] % 8 + 2); ++f) {
            const int nearest = front[c][f];
            shelter += nearest == 1 ? 12 : nearest == 2 ? 7 : pawnFiles[c][f] == 0 ? -16 : -6;
            if (pawnFiles[foe][f] == 0) shelter -= 8;
        }
        middle += shelter * style.safety / 100;
        const int shared = mobility * style.mobility / 100 + pawns * style.pawns / 100 + (7 - officers) * style.trades;
        total[c] = ((middle + shared) * phase + (end + shared) * (24 - phase)) / 24;
    }
    int score = total[0] - total[1];
    // Finale gagnée : pousser le roi seul vers le bord et approcher le sien.
    if (phase <= 8 && std::abs(material[0] - material[1]) >= 400) {
        const int winner = material[0] > material[1] ? 0 : 1, loser = 1 - winner;
        if (material[loser] <= 335) {
            const int f = king[loser] % 8, r = king[loser] / 8;
            const int edge = std::max(3 - f, f - 4) + std::max(3 - r, r - 4);
            const int bonus = edge * 14 + (14 - 2 * distance(king[0], king[1])) * 6;
            score += winner == 0 ? bonus : -bonus;
        }
    }
    return (position.sideToMove == Color::White ? score : -score) + 10;
}

int exchangeValue(const Position& position, const Move& move) {
    int value = capturesSomething(position, move) ? std::max(100, pieceValue(position.squares[move.to].type)) : 0;
    if (move.promotion != PieceType::Empty) value += pieceValue(move.promotion) - 100;
    Position next = position;
    Undo undo;
    makeMove(next, move, undo);
    // L'adversaire reprend avec sa pièce la moins chère, ou s'abstient.
    const Move* reply = nullptr;
    int cheapest = Infinity;
    const std::vector<Move> replies = legalMoves(next);
    for (const Move& candidate : replies) {
        if (candidate.to != move.to) continue;
        const int cost = pieceValue(next.squares[candidate.from].type);
        if (cost < cheapest) {
            cheapest = cost;
            reply = &candidate;
        }
    }
    return reply == nullptr ? value : value - std::max(0, exchangeValue(next, *reply));
}

Engine::Engine(int tableBits) : table_(std::size_t{1} << tableBits) {}

void Engine::setStyles(const Style& white, const Style& black) {
    white_ = white;
    black_ = black;
    std::fill(table_.begin(), table_.end(), Entry{});
}

bool Engine::expired() {
    if (aborted_) return true;
    if (limits_.nodes > 0 && nodes_ >= limits_.nodes) aborted_ = true;
    if ((nodes_ & 511) == 0) {
        if (stop_ != nullptr && stop_->load(std::memory_order_relaxed)) aborted_ = true;
        if (deadline_ > 0 && nowMs() >= deadline_) aborted_ = true;
    }
    return aborted_;
}

void Engine::order(std::vector<Move>& moves, std::vector<int>& scores, const Move& first, int ply) const {
    const int side = static_cast<int>(position_.sideToMove);
    scores.resize(moves.size());
    for (std::size_t i = 0; i < moves.size(); ++i) {
        const Move& move = moves[i];
        int score = 0;
        if (move == first) {
            score = 1 << 30;
        } else if (capturesSomething(position_, move)) {
            const int victim = std::max(100, pieceValue(position_.squares[move.to].type));
            score = (1 << 24) + victim * 16 - pieceValue(position_.squares[move.from].type) / 16;
        } else if (move.promotion == PieceType::Queen) {
            score = (1 << 24) + 900 * 16;
        } else if (move == killers_[ply][0]) {
            score = 1 << 23;
        } else if (move == killers_[ply][1]) {
            score = (1 << 23) - 1;
        } else {
            score = quiet_[side][move.from * 64 + move.to];
        }
        scores[i] = score;
    }
}

namespace {
// Tri par sélection : une coupure évite souvent de trier la fin.
void bringBest(std::vector<Move>& moves, std::vector<int>& scores, std::size_t index) {
    std::size_t best = index;
    for (std::size_t i = index + 1; i < moves.size(); ++i) {
        if (scores[i] > scores[best]) best = i;
    }
    std::swap(moves[index], moves[best]);
    std::swap(scores[index], scores[best]);
}
}  // namespace

int Engine::quiescence(int alpha, int beta, int ply, int remaining) {
    ++nodes_;
    if (expired()) return 0;
    const bool inCheck = isInCheck(position_, position_.sideToMove);
    const int still = evaluate(position_, white_, black_);
    if (ply >= MaxPly + 14 || remaining <= 0) return still;
    int best = inCheck ? -MateScore + ply : still;
    if (!inCheck) {
        if (best >= beta) return best;
        alpha = std::max(alpha, best);
    }
    std::vector<Move>& moves = moves_[ply];
    pseudoLegalMoves(position_, moves);
    if (!inCheck) {
        moves.erase(std::remove_if(moves.begin(), moves.end(), [&](const Move& move) {
            if (move.promotion != PieceType::Empty) return move.promotion != PieceType::Queen;
            if (!capturesSomething(position_, move)) return true;
            // Prise qui ne peut pas ramener le score dans la fenêtre.
            return still + std::max(100, pieceValue(position_.squares[move.to].type)) + 200 < alpha;
        }), moves.end());
    }
    order(moves, scores_[ply], {}, ply);
    const Color side = position_.sideToMove;
    for (std::size_t i = 0; i < moves.size(); ++i) {
        bringBest(moves, scores_[ply], i);
        const Move move = moves[i];
        Undo undo;
        makeMove(position_, move, undo);
        if (isInCheck(position_, side)) {
            unmakeMove(position_, move, undo);
            continue;
        }
        const int score = -quiescence(-beta, -alpha, ply + 1, remaining - 1);
        unmakeMove(position_, move, undo);
        if (aborted_) return 0;
        best = std::max(best, score);
        alpha = std::max(alpha, score);
        if (alpha >= beta) break;
    }
    return best;
}

int Engine::search(int depth, int alpha, int beta, int ply, bool allowNull) {
    const bool inCheck = isInCheck(position_, position_.sideToMove);
    if (inCheck) ++depth;
    if (depth <= 0 || ply >= MaxPly) return quiescence(alpha, beta, ply, QuiescenceDepth);
    ++nodes_;
    if (expired()) return 0;
    if (position_.halfmoveClock >= 100 || isInsufficientMaterial(position_)) return 0;

    const std::uint64_t hash = positionHash(position_);
    if (std::find(path_.begin(), path_.end(), hash) != path_.end() ||
        std::find(history_.begin(), history_.end(), hash) != history_.end()) return 0;

    Entry& entry = table_[hash & (table_.size() - 1)];
    const auto key = static_cast<std::uint32_t>(hash >> 32);
    Move first;
    if (entry.key == key && entry.depth >= 0) {
        first = {entry.from, entry.to, static_cast<PieceType>(entry.promotion)};
        int score = entry.score;
        // Les mats sont enregistrés par rapport à la position, pas à la racine.
        if (isMate(score)) score += score > 0 ? -ply : ply;
        if (entry.depth >= depth && beta - alpha == 1 &&
            (entry.bound == Exact || (entry.bound == Lower && score >= beta) ||
             (entry.bound == Upper && score <= alpha))) return score;
    }

    const Color side = position_.sideToMove;
    path_.push_back(hash);
    if (allowNull && !inCheck && depth >= 3 && beta - alpha == 1 && !isMate(beta) &&
        evaluate(position_, white_, black_) >= beta) {
        const bool officers = std::any_of(position_.squares.begin(), position_.squares.end(), [&](const Piece& piece) {
            return piece.color == side && piece.type >= PieceType::Knight && piece.type <= PieceType::Queen;
        });
        if (officers) {  // sans pièces, passer son tour peut être le meilleur coup (zugzwang)
            const int enPassant = position_.enPassantSquare;
            position_.enPassantSquare = -1;
            position_.sideToMove = other(side);
            const int score = -search(depth - 3, -beta, -beta + 1, ply + 1, false);
            position_.sideToMove = side;
            position_.enPassantSquare = enPassant;
            if (aborted_ || score >= beta) {
                path_.pop_back();
                return aborted_ ? 0 : isMate(score) ? beta : score;
            }
        }
    }

    std::vector<Move>& moves = moves_[ply];
    pseudoLegalMoves(position_, moves);
    order(moves, scores_[ply], first, ply);
    const int original = alpha;
    int best = -Infinity, searched = 0;
    Move bestMove;
    for (std::size_t i = 0; i < moves.size(); ++i) {
        bringBest(moves, scores_[ply], i);
        const Move move = moves[i];
        const bool quiet = !capturesSomething(position_, move) && move.promotion == PieceType::Empty;
        Undo undo;
        makeMove(position_, move, undo);
        if (isInCheck(position_, side)) {
            unmakeMove(position_, move, undo);
            continue;
        }
        ++searched;
        int score;
        if (searched == 1) {
            score = -search(depth - 1, -beta, -alpha, ply + 1, true);
        } else {
            const int reduction = quiet && !inCheck && depth >= 3 && searched > 4 ? (searched > 14 ? 2 : 1) : 0;
            score = -search(depth - 1 - reduction, -alpha - 1, -alpha, ply + 1, true);
            if (score > alpha && reduction > 0) score = -search(depth - 1, -alpha - 1, -alpha, ply + 1, true);
            if (score > alpha && score < beta) score = -search(depth - 1, -beta, -alpha, ply + 1, true);
        }
        unmakeMove(position_, move, undo);
        if (aborted_) {
            path_.pop_back();
            return 0;
        }
        if (score > best) {
            best = score;
            bestMove = move;
        }
        alpha = std::max(alpha, score);
        if (alpha >= beta) {
            if (quiet) {
                if (!(killers_[ply][0] == move)) killers_[ply] = {move, killers_[ply][0]};
                int& value = quiet_[static_cast<int>(side)][move.from * 64 + move.to];
                value = std::min(value + depth * depth, 1 << 20);
            }
            break;
        }
    }
    path_.pop_back();
    if (searched == 0) return inCheck ? -MateScore + ply : 0;
    int stored = best;
    if (isMate(stored)) stored += stored > 0 ? ply : -ply;
    entry = {key, static_cast<std::int16_t>(stored), static_cast<std::uint8_t>(bestMove.from),
             static_cast<std::uint8_t>(bestMove.to), static_cast<std::uint8_t>(bestMove.promotion),
             static_cast<std::int8_t>(std::min(depth, 100)),
             best >= beta ? Lower : best > original ? Exact : Upper};
    return best;
}

Analysis Engine::analyse(const Position& position, const Limits& limits,
                         const std::atomic<bool>* stop, const Move* excluded) {
    Analysis result;
    position_ = position;
    limits_ = limits;
    stop_ = stop;
    nodes_ = 0;
    deadline_ = limits.milliseconds > 0 ? nowMs() + limits.milliseconds : 0;
    aborted_ = stop != nullptr && stop->load();
    if (aborted_) return result;
    for (auto& pair : killers_) pair = {Move{}, Move{}};
    for (auto& side : quiet_) for (int& value : side) value /= 8;
    path_.assign(1, positionHash(position));

    std::vector<Move> moves = legalMoves(position);
    if (excluded != nullptr) moves.erase(std::remove(moves.begin(), moves.end(), *excluded), moves.end());
    if (moves.empty()) return result;
    std::vector<int> scores;
    order(moves, scores, {}, 0);
    std::vector<RootMove> current;
    for (std::size_t i = 0; i < moves.size(); ++i) {
        bringBest(moves, scores, i);
        current.push_back({moves[i], 0});
    }

    for (int depth = 1; depth <= limits.depth; ++depth) {
        int best = -Infinity;
        for (RootMove& root : current) {
            Undo undo;
            makeMove(position_, root.move, undo);
            // La fenêtre descend sous best - window pour que les notes utiles soient exactes.
            const int alpha = best == -Infinity ? -Infinity : std::max(-Infinity, best - limits.window - 1);
            int score = best == -Infinity || limits.window > 0
                ? -search(depth - 1, -Infinity, -alpha, 1, true)
                : -search(depth - 1, -best - 1, -best, 1, true);
            if (limits.window == 0 && best != -Infinity && score > best && !aborted_) {
                score = -search(depth - 1, -Infinity, -best, 1, true);
            }
            unmakeMove(position_, root.move, undo);
            if (aborted_) break;
            root.score = score;
            best = std::max(best, score);
        }
        if (aborted_) break;  // une profondeur incomplète n'est pas comparable
        std::stable_sort(current.begin(), current.end(),
                         [](const RootMove& a, const RootMove& b) { return a.score > b.score; });
        result.moves = current;
        result.depth = depth;
        if (isMate(best) && MateScore - std::abs(best) <= depth) break;
    }
    result.nodes = nodes_;
    // Interrompu par l'écran : ne rien jouer. Limite atteinte dès la profondeur 1 : premier coup trié.
    if (stop != nullptr && stop->load()) result.moves.clear();
    else if (result.moves.empty()) result.moves = {current.front()};
    return result;
}

}  // namespace chess
