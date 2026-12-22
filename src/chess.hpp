#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace chess {

enum class Color : std::uint8_t { White, Black };
enum class PieceType : std::uint8_t { Empty, Pawn, Knight, Bishop, Rook, Queen, King };

struct Piece {
    PieceType type = PieceType::Empty;
    Color color = Color::White;
};

struct Move {
    int from = -1;
    int to = -1;
    PieceType promotion = PieceType::Empty;

    bool operator==(const Move& other) const;
};

struct Position {
    std::array<Piece, 64> squares{};
    Color sideToMove = Color::White;
    std::uint8_t castlingRights = 0;
    int enPassantSquare = -1;
    int halfmoveClock = 0;
    int fullmoveNumber = 1;
    // Tours du roque : petit et grand blancs, petit et grand noirs. En Chess960 elles varient, et le
    // roque se note « le roi prend sa tour » : son arrivée peut être celle d'un coup de roi ordinaire.
    std::array<std::uint8_t, 4> castlingRooks{7, 0, 63, 56};
    bool chess960 = false;
};

struct Castling {
    int kingTo = -1, rookFrom = -1, rookTo = -1;
};

struct Undo {
    Piece captured;
    int capturedSquare = -1;
    Castling castling;  // kingTo < 0 : pas un roque
    std::uint8_t castlingRights = 0;
    int enPassantSquare = -1;
    int halfmoveClock = 0;
    int fullmoveNumber = 1;
    Color sideToMove = Color::White;
};

enum class Result { Ongoing, WhiteWins, BlackWins, Draw };
enum class EndReason { None, Checkmate, Stalemate, Material, FiftyMoves, Repetition, Time, Resignation };

struct GameStatus {
    Result result = Result::Ongoing;
    EndReason reason = EndReason::None;
    bool inCheck = false;
    std::string message;
};

Position initialPosition();
// Une des 960 positions de départ, numérotées de 0 à 959 (518 : la position classique).
constexpr int StandardStart = 518;
Position chess960Position(int number);
// Cases du roque que serait ce coup de roi, ou kingTo < 0.
Castling castlingOf(const Position& position, const Move& move);
Position positionFromFen(const std::string& fen);
std::vector<Move> legalMoves(const Position& position);
// Coups sans vérification de l'échec au roi ; réutilise la mémoire de moves.
void pseudoLegalMoves(const Position& position, std::vector<Move>& moves);
std::vector<Move> legalMovesFrom(const Position& position, int square);
// Coups qu'une pièce pourrait jouer plus tard : les autres pièces, qui auront pu bouger, ne bloquent pas.
std::vector<Move> premovesFrom(const Position& position, int square);
bool isSquareAttacked(const Position& position, int square, Color byColor);
bool isInCheck(const Position& position, Color color);
void makeMove(Position& position, const Move& move, Undo& undo);
void unmakeMove(Position& position, const Move& move, const Undo& undo);
std::uint64_t perft(Position& position, int depth);
std::string positionKey(const Position& position);
bool isInsufficientMaterial(const Position& position);
// Au temps, un camp réduit à son roi et au plus une pièce mineure ne gagne pas : la partie est nulle.
bool canWinOnTime(const Position& position, Color color);
GameStatus gameStatus(const Position& position, const std::vector<std::string>& history);
std::string squareName(int square);
char pieceSymbol(Piece piece);

}  // namespace chess
