#include "ai.hpp"
#include "chess.hpp"
#include "notation.hpp"
#include "strong_engine.hpp"

#include "../third_party/stockfish/movegen.h"
#include "../third_party/stockfish/position.h"
#include "../third_party/stockfish/thread.h"
#include "../third_party/stockfish/uci.h"

#include <algorithm>
#include <iostream>
#include <random>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

void require(bool condition, const std::string& message) {
    if (!condition) throw std::runtime_error(message);
}

void requirePerft(const std::string& fen, int depth, std::uint64_t expected,
                  const std::string& name) {
    chess::Position position = chess::positionFromFen(fen);
    const std::uint64_t actual = chess::perft(position, depth);
    if (actual != expected) {
        std::string moves;
        for (const chess::Move& move : chess::legalMoves(position)) {
            if (!moves.empty()) moves += ' ';
            moves += chess::squareName(move.from) + chess::squareName(move.to);
            if (move.promotion != chess::PieceType::Empty) {
                moves += chess::pieceSymbol({move.promotion, chess::Color::White});
            }
        }
        throw std::runtime_error(
            name + " perft(" + std::to_string(depth) + "): expected " +
            std::to_string(expected) + ", got " + std::to_string(actual) +
            "; root moves: " + moves);
    }
}

bool hasMove(const std::vector<chess::Move>& moves, int from, int to,
             chess::PieceType promotion = chess::PieceType::Empty) {
    return std::find(moves.begin(), moves.end(), chess::Move{from, to, promotion}) != moves.end();
}

void testPerft() {
    const std::string start = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
    requirePerft(start, 1, 20, "Starting position");
    requirePerft(start, 2, 400, "Starting position");
    requirePerft(start, 3, 8902, "Starting position");
    requirePerft(start, 4, 197281, "Starting position");

    const std::string kiwipete =
        "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1";
    requirePerft(kiwipete, 1, 48, "Kiwipete");
    requirePerft(kiwipete, 2, 2039, "Kiwipete");
    requirePerft(kiwipete, 3, 97862, "Kiwipete");

    const std::string endgame =
        "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1";
    requirePerft(endgame, 3, 2812, "En passant endgame");

    const std::string promotion =
        "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1";
    requirePerft(promotion, 3, 9467, "Promotion and castling position");
}

void testSpecialMoves() {
    chess::Position castle = chess::positionFromFen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1");
    const std::vector<chess::Move> castleMoves = chess::legalMoves(castle);
    require(hasMove(castleMoves, 4, 6), "White kingside castling is missing");
    require(hasMove(castleMoves, 4, 2), "White queenside castling is missing");

    chess::Position attackedCastle =
        chess::positionFromFen("4kr2/8/8/8/8/8/8/4K2R w K - 0 1");
    require(!hasMove(chess::legalMoves(attackedCastle), 4, 6),
            "Castling through an attacked square must be illegal");

    chess::Position enPassant =
        chess::positionFromFen("4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 1");
    const std::vector<chess::Move> enPassantMoves = chess::legalMoves(enPassant);
    require(hasMove(enPassantMoves, 36, 43), "En passant capture is missing");
    chess::Undo undo;
    chess::makeMove(enPassant, {36, 43}, undo);
    require(enPassant.squares[35].type == chess::PieceType::Empty,
            "En passant must remove the captured pawn");
    chess::unmakeMove(enPassant, {36, 43}, undo);
    require(enPassant.squares[35].type == chess::PieceType::Pawn &&
                enPassant.squares[36].type == chess::PieceType::Pawn,
            "Undo must restore an en passant capture");

    chess::Position pinnedEnPassant =
        chess::positionFromFen("k3r3/8/8/3pP3/8/8/8/4K3 w - d6 0 1");
    require(!hasMove(chess::legalMoves(pinnedEnPassant), 36, 43),
            "En passant must not expose the king to check");

    chess::Position promotion =
        chess::positionFromFen("4k3/P7/8/8/8/8/8/4K3 w - - 0 1");
    const std::vector<chess::Move> promotionMoves = chess::legalMoves(promotion);
    require(hasMove(promotionMoves, 48, 56, chess::PieceType::Queen), "Queen promotion missing");
    require(hasMove(promotionMoves, 48, 56, chess::PieceType::Rook), "Rook promotion missing");
    require(hasMove(promotionMoves, 48, 56, chess::PieceType::Bishop), "Bishop promotion missing");
    require(hasMove(promotionMoves, 48, 56, chess::PieceType::Knight), "Knight promotion missing");
}

void testStatusAndRepetition() {
    chess::Position mate = chess::positionFromFen("7k/6Q1/6K1/8/8/8/8/8 b - - 0 1");
    require(chess::gameStatus(mate, {}).result == chess::Result::WhiteWins,
            "Checkmate must be reported as a white win");

    chess::Position stalemate = chess::positionFromFen("7k/5Q2/6K1/8/8/8/8/8 b - - 0 1");
    require(chess::gameStatus(stalemate, {}).message == "Draw - stalemate",
            "Stalemate must be reported as a draw");

    chess::Position bareKings = chess::positionFromFen("4k3/8/8/8/8/8/8/4K3 w - - 0 1");
    require(chess::gameStatus(bareKings, {}).result == chess::Result::Draw,
            "Bare kings must be drawn for insufficient material");

    chess::Position fiftyMove =
        chess::positionFromFen("r3k3/8/8/8/8/8/8/4K3 w - - 100 1");
    require(chess::gameStatus(fiftyMove, {}).message == "Draw - 50-move rule",
            "The 50-move draw must be reported");

    chess::Position repeated = chess::initialPosition();
    const std::string key = chess::positionKey(repeated);
    require(chess::gameStatus(repeated, {key, key, key}).result == chess::Result::Draw,
            "Threefold repetition must be reported as a draw");
}

void testBot() {
    chess::Position position =
        chess::positionFromFen("k7/4r3/8/8/4Q3/8/8/4K3 w - - 0 1");
    const std::vector<chess::Move> legal = chess::legalMoves(position);
    chess::Engine engine;
    const chess::Analysis analysis = engine.analyse(position, {});
    require(!analysis.moves.empty(), "Bot must choose a move when legal moves exist");
    const chess::Move* chosen = &analysis.moves.front().move;
    require(std::find(legal.begin(), legal.end(), *chosen) != legal.end(),
            "Bot must always choose a legal move");
    require(chosen->from == 28 && chosen->to == 52,
            "Bot should take the available rook for material");

    chess::Position finished = chess::positionFromFen("7k/6Q1/6K1/8/8/8/8/8 b - - 0 1");
    require(engine.analyse(finished, {}).moves.empty(),
            "Bot must not return a move when the game is over");
}

void testChess960() {
    // Valeurs de référence publiées pour le Chess960.
    requirePerft("bqnb1rkr/pp3ppp/3ppn2/2p5/5P2/P2P4/NPP1P1PP/BQ1BNRKR w HFhf - 2 9", 3, 12189, "Chess960 A");
    requirePerft("2nnrbkr/p1qppppp/8/1ppb4/6PP/3PP3/PPP2P2/BQNNRBKR w HEhe - 1 9", 3, 18002, "Chess960 B");
    requirePerft("b1q1rrkb/pppppppp/3nn3/8/P7/1PPP4/4PPPP/BQNNRKRB w GE - 1 9", 3, 10471, "Chess960 C");

    std::set<std::string> starts;
    for (int number = 0; number < 960; ++number) starts.insert(chess::positionKey(chess::chess960Position(number)));
    require(starts.size() == 960, "The 960 starting positions must differ");
    require(chess::toFen(chess::chess960Position(chess::StandardStart)) == chess::toFen(chess::initialPosition()),
            "Position 518 is the classical one");

    // Roi en b1, tour en a1 : le grand roque part de la gauche, et la tour échange avec le roi.
    chess::Position close = chess::positionFromFen("rk5r/8/8/8/8/8/8/RK5R w KQkq - 0 1");
    require(close.chess960, "A king away from e1 means Chess960");
    const std::vector<chess::Move> moves = chess::legalMoves(close);
    require(hasMove(moves, 1, 0) && hasMove(moves, 1, 7), "Castling is noted as king takes own rook");
    require(chess::toSan(close, {1, 0}) == "O-O-O" && chess::toSan(close, {1, 7}) == "O-O", "Chess960 castling notation");
    require(chess::parseSan(close, "O-O-O") == chess::Move{1, 0}, "Reading Chess960 castling");
    require(!chess::isCapture(close, {1, 0}), "Castling is not a capture");
    chess::Undo undo;
    chess::makeMove(close, {1, 0}, undo);
    require(chess::toFen(close) == "rk5r/8/8/8/8/8/8/2KR3R b ha - 1 1", "Queenside castling squares: " + chess::toFen(close));
    // Dame a1 démasquée quand la tour b1 quitte la colonne : roque interdit.
    const chess::Position masked = chess::positionFromFen("4k3/8/8/8/8/8/8/qRK5 w B - 0 1");
    require(!hasMove(chess::legalMoves(masked), 2, 1), "Castling must not uncover a check");

    // Parties au hasard : mêmes coups légaux que Stockfish, FEN et annulation fidèles.
    strong::Request wake;
    wake.nodes = 1;
    strong::analyse(wake);
    std::mt19937 random(960);
    int castles = 0;
    for (int game = 0; game < 150; ++game) {
        chess::Position position = chess::chess960Position(static_cast<int>(random() % 960));
        for (int ply = 0; ply < 60; ++ply) {
            const std::string fen = chess::toFen(position);
            StateInfo state;
            ::Position reference;
            reference.set(fen, position.chess960, &state, Threads.main());
            std::set<std::string> expected, actual;
            for (const auto& move : MoveList<LEGAL>(reference)) expected.insert(UCI::move(move, position.chess960));
            const std::vector<chess::Move> legal = chess::legalMoves(position);
            for (const chess::Move& move : legal) actual.insert(chess::toUci(move));
            require(expected == actual, "Legal moves differ from Stockfish: " + fen);
            if (legal.empty()) break;
            require(chess::toFen(chess::positionFromFen(fen)) == fen, "FEN round trip: " + fen);
            const chess::Move* chosen = &legal[random() % legal.size()];
            for (const chess::Move& move : legal) {
                chess::Position next = position;
                chess::Undo back;
                chess::makeMove(next, move, back);
                chess::unmakeMove(next, move, back);
                require(chess::toFen(next) == fen, "Undo: " + fen + " " + chess::toUci(move));
                if (chess::castlingOf(position, move).kingTo < 0) continue;
                require(chess::parseSan(position, chess::toSan(position, move)) == move, "Castling round trip: " + fen);
                chosen = &move;
                ++castles;
            }
            const chess::Move played = *chosen;
            chess::makeMove(position, played, undo);
        }
    }
    require(castles > 100, "Random games must include castling");

    chess::Engine engine;
    chess::Limits limits;
    limits.depth = 3;
    require(!engine.analyse(chess::chess960Position(1), limits).moves.empty(), "Bot plays Chess960");
}

void testTimeout() {
    const auto wins = [](const char* fen) { return chess::canWinOnTime(chess::positionFromFen(fen), chess::Color::White); };
    require(!wins("4k2q/8/8/8/8/8/8/4K3 w - - 0 1"), "A bare king cannot win on time");
    require(!wins("4k2q/8/8/8/8/8/8/4KB2 w - - 0 1"), "A lone bishop cannot win on time");
    require(wins("4k2q/8/8/8/8/8/P7/4K3 w - - 0 1"), "A pawn can win on time");
    require(wins("4k2q/8/8/8/8/8/8/3NKB2 w - - 0 1"), "Two minor pieces can win on time");
}

}  // namespace

int main() {
    try {
        testPerft();
        testSpecialMoves();
        testStatusAndRepetition();
        testBot();
        testChess960();
        testTimeout();
        strong::shutdown();
    } catch (const std::exception& error) {
        std::cerr << "Chess test failed: " << error.what() << '\n';
        return 1;
    }
    std::cout << "All offline chess tests passed.\n";
    return 0;
}
