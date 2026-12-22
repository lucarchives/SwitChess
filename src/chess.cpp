#include "chess.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <sstream>
#include <stdexcept>

namespace chess {
namespace {

constexpr std::uint8_t WhiteKingSide = 1;
constexpr std::uint8_t WhiteQueenSide = 2;
constexpr std::uint8_t BlackKingSide = 4;
constexpr std::uint8_t BlackQueenSide = 8;

bool onBoard(int file, int rank) {
    return file >= 0 && file < 8 && rank >= 0 && rank < 8;
}

int makeSquare(int file, int rank) {
    return rank * 8 + file;
}

Color opposite(Color color) {
    return color == Color::White ? Color::Black : Color::White;
}

PieceType typeFromSymbol(char symbol) {
    switch (static_cast<char>(std::tolower(static_cast<unsigned char>(symbol)))) {
        case 'p': return PieceType::Pawn;
        case 'n': return PieceType::Knight;
        case 'b': return PieceType::Bishop;
        case 'r': return PieceType::Rook;
        case 'q': return PieceType::Queen;
        case 'k': return PieceType::King;
        default: throw std::invalid_argument("Invalid piece in FEN");
    }
}

void addPawnMove(std::vector<Move>& moves, int from, int to, int promotionRank) {
    if (to / 8 == promotionRank) {
        moves.push_back({from, to, PieceType::Queen});
        moves.push_back({from, to, PieceType::Rook});
        moves.push_back({from, to, PieceType::Bishop});
        moves.push_back({from, to, PieceType::Knight});
    } else {
        moves.push_back({from, to, PieceType::Empty});
    }
}

// side : 0 petit et 1 grand roque blancs, 2 et 3 noirs. Les cases d'arrivée ne varient jamais.
Castling castlingSquares(const Position& position, int side) {
    const int rank = side < 2 ? 0 : 7;
    const bool kingSide = side % 2 == 0;
    return {makeSquare(kingSide ? 6 : 2, rank), position.castlingRooks[side], makeSquare(kingSide ? 5 : 3, rank)};
}

void addCastling(const Position& position, std::vector<Move>& moves, int king) {
    const Color color = position.squares[king].color;
    const int first = color == Color::White ? 0 : 2;
    for (int side = first; side < first + 2; ++side) {
        if (!(position.castlingRights & (1 << side))) continue;
        const Castling castling = castlingSquares(position, side);
        const Piece rook = position.squares[castling.rookFrom];
        if (rook.type != PieceType::Rook || rook.color != color) continue;
        // Tout le trajet du roi et de la tour doit être libre, et le roi ne passe par aucun échec.
        bool possible = true;
        const auto [low, high] = std::minmax({king, castling.kingTo, castling.rookFrom, castling.rookTo});
        for (int square = low; square <= high && possible; ++square) {
            possible = square == king || square == castling.rookFrom || position.squares[square].type == PieceType::Empty;
        }
        const int step = castling.kingTo > king ? 1 : -1;
        for (int square = king; possible; square += step) {
            possible = !isSquareAttacked(position, square, opposite(color));
            if (square == castling.kingTo) break;
        }
        if (possible) moves.push_back({king, position.chess960 ? castling.rookFrom : castling.kingTo, PieceType::Empty});
    }
}

// KQkq désigne la tour la plus proche du bord, comme en X-FEN ; une lettre de colonne la nomme.
void readCastlingRight(Position& position, char right) {
    const bool white = std::isupper(static_cast<unsigned char>(right)) != 0;
    const char letter = static_cast<char>(std::toupper(static_cast<unsigned char>(right)));
    const int home = white ? 0 : 56;
    const auto holds = [&](int file, PieceType type) {
        const Piece piece = position.squares[home + file];
        return piece.type == type && piece.color == (white ? Color::White : Color::Black);
    };
    int king = 0;
    while (king < 8 && !holds(king, PieceType::King)) ++king;
    int side = white ? 0 : 2, rook = -1;
    if (letter == 'K' || letter == 'Q') {
        side += letter == 'Q' ? 1 : 0;
        for (int file = 0; king < 8 && file < 8; ++file) {
            const int candidate = letter == 'K' ? 7 - file : file;
            if (candidate == king) break;
            if (holds(candidate, PieceType::Rook)) {
                rook = candidate;
                break;
            }
        }
    } else {
        rook = letter - 'A';
        if (letter < 'A' || letter > 'H' || king == 8 || !holds(rook, PieceType::Rook)) {
            throw std::invalid_argument("Invalid FEN castling rights");
        }
        side += rook < king ? 1 : 0;
        position.chess960 = true;
    }
    position.castlingRights |= static_cast<std::uint8_t>(1 << side);
    if (rook < 0) return;  // droit sans tour : sans effet
    position.castlingRooks[side] = static_cast<std::uint8_t>(home + rook);
    if (king != 4 || rook != (side % 2 == 0 ? 7 : 0)) position.chess960 = true;
}

}  // namespace

void pseudoLegalMoves(const Position& position, std::vector<Move>& moves) {
    moves.clear();
    const Color side = position.sideToMove;
    const Color enemy = opposite(side);
    const int pawnDirection = side == Color::White ? 1 : -1;
    const int homeRank = side == Color::White ? 0 : 7;
    const int pawnStartRank = side == Color::White ? 1 : 6;
    const int promotionRank = side == Color::White ? 7 : 0;

    for (int from = 0; from < 64; ++from) {
        const Piece piece = position.squares[from];
        if (piece.type == PieceType::Empty || piece.color != side) continue;

        const int file = from % 8;
        const int rank = from / 8;
        if (piece.type == PieceType::Pawn) {
            const int nextRank = rank + pawnDirection;
            if (onBoard(file, nextRank) && position.squares[makeSquare(file, nextRank)].type == PieceType::Empty) {
                addPawnMove(moves, from, makeSquare(file, nextRank), promotionRank);
                const int doubleRank = rank + 2 * pawnDirection;
                if (rank == pawnStartRank &&
                    position.squares[makeSquare(file, doubleRank)].type == PieceType::Empty) {
                    moves.push_back({from, makeSquare(file, doubleRank), PieceType::Empty});
                }
            }

            for (int fileDelta : {-1, 1}) {
                const int targetFile = file + fileDelta;
                const int targetRank = rank + pawnDirection;
                if (!onBoard(targetFile, targetRank)) continue;
                const int to = makeSquare(targetFile, targetRank);
                const Piece target = position.squares[to];
                if ((target.type != PieceType::Empty && target.color == enemy &&
                     target.type != PieceType::King) ||
                    to == position.enPassantSquare) {
                    addPawnMove(moves, from, to, promotionRank);
                }
            }
            continue;
        }

        if (piece.type == PieceType::Knight || piece.type == PieceType::King) {
            const int knightOffsets[8][2] = {
                {1, 2}, {2, 1}, {2, -1}, {1, -2},
                {-1, -2}, {-2, -1}, {-2, 1}, {-1, 2}};
            const int kingOffsets[8][2] = {
                {1, 1}, {1, 0}, {1, -1}, {0, 1},
                {0, -1}, {-1, 1}, {-1, 0}, {-1, -1}};
            const int (*offsets)[2] =
                piece.type == PieceType::Knight ? knightOffsets : kingOffsets;
            for (int i = 0; i < 8; ++i) {
                const int df = offsets[i][0];
                const int dr = offsets[i][1];
                const int targetFile = file + df;
                const int targetRank = rank + dr;
                if (!onBoard(targetFile, targetRank)) continue;
                const Piece target = position.squares[makeSquare(targetFile, targetRank)];
                if (target.type == PieceType::Empty ||
                    (target.color == enemy && target.type != PieceType::King)) {
                    moves.push_back({from, makeSquare(targetFile, targetRank), PieceType::Empty});
                }
            }
            if (piece.type == PieceType::King && rank == homeRank && (position.chess960 || file == 4)) {
                addCastling(position, moves, from);
            }
            continue;
        }

        const bool diagonal = piece.type == PieceType::Bishop || piece.type == PieceType::Queen;
        const bool straight = piece.type == PieceType::Rook || piece.type == PieceType::Queen;
        for (int df = -1; df <= 1; ++df) {
            for (int dr = -1; dr <= 1; ++dr) {
                if ((df == 0 && dr == 0) || (df != 0 && dr != 0 && !diagonal) ||
                    ((df == 0 || dr == 0) && !straight)) {
                    continue;
                }
                for (int distance = 1; distance < 8; ++distance) {
                    const int targetFile = file + df * distance;
                    const int targetRank = rank + dr * distance;
                    if (!onBoard(targetFile, targetRank)) break;
                    const int to = makeSquare(targetFile, targetRank);
                    const Piece target = position.squares[to];
                    if (target.type == PieceType::Empty) {
                        moves.push_back({from, to, PieceType::Empty});
                    } else {
                        if (target.color == enemy && target.type != PieceType::King) {
                            moves.push_back({from, to, PieceType::Empty});
                        }
                        break;
                    }
                }
            }
        }
    }
}

bool Move::operator==(const Move& other) const {
    return from == other.from && to == other.to && promotion == other.promotion;
}

Castling castlingOf(const Position& position, const Move& move) {
    const Piece piece = position.squares[move.from];
    if (piece.type != PieceType::King) return {};
    const int first = piece.color == Color::White ? 0 : 2;
    if (!position.chess960) {
        const int delta = move.to - move.from;
        return delta == 2 || delta == -2 ? castlingSquares(position, first + (delta < 0 ? 1 : 0)) : Castling{};
    }
    const Piece target = position.squares[move.to];
    if (target.type != PieceType::Rook || target.color != piece.color) return {};
    for (int side = first; side < first + 2; ++side) {
        if ((position.castlingRights & (1 << side)) && position.castlingRooks[side] == move.to) return castlingSquares(position, side);
    }
    return {};
}

Position chess960Position(int number) {
    if (number < 0 || number >= 960) throw std::invalid_argument("Invalid Chess960 position");
    std::string row(8, ' ');
    const auto place = [&row](int index, char symbol) {
        for (char& square : row) {
            if (square == ' ' && index-- == 0) {
                square = symbol;
                return;
            }
        }
    };
    // Numérotation de Scharnagl : les fous, la dame, les cavaliers, puis tour, roi, tour.
    row[number % 4 * 2 + 1] = 'B';
    row[number / 4 % 4 * 2] = 'B';
    place(number / 16 % 6, 'Q');
    static constexpr int knights[10][2] = {{0, 1}, {0, 2}, {0, 3}, {0, 4}, {1, 2}, {1, 3}, {1, 4}, {2, 3}, {2, 4}, {3, 4}};
    const auto& pair = knights[number / 96];
    place(pair[1], 'N');  // le second d'abord : le premier garde son rang
    place(pair[0], 'N');
    for (const char symbol : {'R', 'K', 'R'}) place(0, symbol);
    std::string black = row, rights = "KQkq";
    for (char& symbol : black) symbol = static_cast<char>(std::tolower(symbol));
    return positionFromFen(black + "/pppppppp/8/8/8/8/PPPPPPPP/" + row + " w " + rights + " - 0 1");
}

Position initialPosition() {
    return positionFromFen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
}

Position positionFromFen(const std::string& fen) {
    Position position;
    std::istringstream input(fen);
    std::string board;
    std::string side;
    std::string castling;
    std::string enPassant;
    if (!(input >> board >> side >> castling >> enPassant >>
          position.halfmoveClock >> position.fullmoveNumber)) {
        throw std::invalid_argument("FEN must include all six fields");
    }

    int rank = 7;
    int file = 0;
    for (char symbol : board) {
        if (symbol == '/') {
            if (file != 8 || rank == 0) throw std::invalid_argument("Invalid FEN board");
            --rank;
            file = 0;
        } else if (symbol >= '1' && symbol <= '8') {
            file += symbol - '0';
        } else {
            if (file >= 8 || rank < 0) throw std::invalid_argument("Invalid FEN board");
            position.squares[makeSquare(file++, rank)] = {
                typeFromSymbol(symbol),
                std::isupper(static_cast<unsigned char>(symbol)) ? Color::White : Color::Black};
        }
        if (file > 8) throw std::invalid_argument("Invalid FEN board");
    }
    if (rank != 0 || file != 8) throw std::invalid_argument("Invalid FEN board");

    if (side == "w") position.sideToMove = Color::White;
    else if (side == "b") position.sideToMove = Color::Black;
    else throw std::invalid_argument("Invalid FEN side to move");

    if (castling != "-") {
        for (char right : castling) readCastlingRight(position, right);
    }
    if (enPassant != "-") {
        if (enPassant.size() != 2 || enPassant[0] < 'a' || enPassant[0] > 'h' ||
            enPassant[1] < '1' || enPassant[1] > '8') {
            throw std::invalid_argument("Invalid FEN en passant square");
        }
        position.enPassantSquare =
            makeSquare(enPassant[0] - 'a', enPassant[1] - '1');
    }
    if (position.halfmoveClock < 0 || position.fullmoveNumber < 1) {
        throw std::invalid_argument("Invalid FEN move counters");
    }

    int whiteKings = 0;
    int blackKings = 0;
    for (const Piece& piece : position.squares) {
        if (piece.type == PieceType::King) {
            if (piece.color == Color::White) ++whiteKings;
            else ++blackKings;
        }
    }
    if (whiteKings != 1 || blackKings != 1) throw std::invalid_argument("FEN must contain both kings");
    return position;
}

std::vector<Move> premovesFrom(const Position& position, int square) {
    std::vector<Move> moves;
    const Piece piece = position.squares[square];
    if (piece.type == PieceType::Empty) return moves;
    const bool white = piece.color == Color::White;
    const int file = square % 8, rank = square / 8;
    for (int to = 0; to < 64; ++to) {
        const int dx = std::abs(to % 8 - file), dy = std::abs(to / 8 - rank);
        if (dx + dy == 0) continue;
        const bool line = dx == 0 || dy == 0, diagonal = dx == dy;
        const int ahead = (to / 8 - rank) * (white ? 1 : -1);
        bool possible = false;
        switch (piece.type) {
            case PieceType::Pawn: possible = (ahead == 1 && dx <= 1) || (ahead == 2 && dx == 0 && rank == (white ? 1 : 6)); break;
            case PieceType::Knight: possible = dx * dy == 2; break;
            case PieceType::Bishop: possible = diagonal; break;
            case PieceType::Rook: possible = line; break;
            case PieceType::Queen: possible = line || diagonal; break;
            case PieceType::King: {
                const std::uint8_t right = white ? (to > square ? WhiteKingSide : WhiteQueenSide) : (to > square ? BlackKingSide : BlackQueenSide);
                possible = std::max(dx, dy) == 1 ||
                           (position.chess960 ? castlingOf(position, {square, to}).kingTo >= 0
                                              : dy == 0 && dx == 2 && (position.castlingRights & right) != 0);
                break;
            }
            default: break;
        }
        if (!possible) continue;
        if (piece.type == PieceType::Pawn && (to / 8 == 0 || to / 8 == 7)) {
            for (const PieceType type : {PieceType::Queen, PieceType::Rook, PieceType::Bishop, PieceType::Knight}) moves.push_back({square, to, type});
        } else {
            moves.push_back({square, to, PieceType::Empty});
        }
    }
    return moves;
}

bool isSquareAttacked(const Position& position, int square, Color byColor) {
    if (square < 0 || square >= 64) return false;
    const int file = square % 8;
    const int rank = square / 8;

    const int pawnSourceRank = rank + (byColor == Color::White ? -1 : 1);
    for (int df : {-1, 1}) {
        const int sourceFile = file + df;
        if (onBoard(sourceFile, pawnSourceRank)) {
            const Piece piece = position.squares[makeSquare(sourceFile, pawnSourceRank)];
            if (piece.type == PieceType::Pawn && piece.color == byColor) return true;
        }
    }

    const int knightOffsets[8][2] = {
        {1, 2}, {2, 1}, {2, -1}, {1, -2},
        {-1, -2}, {-2, -1}, {-2, 1}, {-1, 2}};
    for (const auto& offset : knightOffsets) {
        const int sourceFile = file + offset[0];
        const int sourceRank = rank + offset[1];
        if (onBoard(sourceFile, sourceRank)) {
            const Piece piece = position.squares[makeSquare(sourceFile, sourceRank)];
            if (piece.type == PieceType::Knight && piece.color == byColor) return true;
        }
    }

    for (int df = -1; df <= 1; ++df) {
        for (int dr = -1; dr <= 1; ++dr) {
            if (df == 0 && dr == 0) continue;
            const int sourceFile = file + df;
            const int sourceRank = rank + dr;
            if (onBoard(sourceFile, sourceRank)) {
                const Piece piece = position.squares[makeSquare(sourceFile, sourceRank)];
                if (piece.type == PieceType::King && piece.color == byColor) return true;
            }

            for (int distance = 1; distance < 8; ++distance) {
                const int rayFile = file + df * distance;
                const int rayRank = rank + dr * distance;
                if (!onBoard(rayFile, rayRank)) break;
                const Piece piece = position.squares[makeSquare(rayFile, rayRank)];
                if (piece.type == PieceType::Empty) continue;
                const bool diagonal = df != 0 && dr != 0;
                if (piece.color == byColor &&
                    (piece.type == PieceType::Queen ||
                     (diagonal && piece.type == PieceType::Bishop) ||
                     (!diagonal && piece.type == PieceType::Rook))) {
                    return true;
                }
                break;
            }
        }
    }
    return false;
}

bool isInCheck(const Position& position, Color color) {
    for (int square = 0; square < 64; ++square) {
        const Piece piece = position.squares[square];
        if (piece.type == PieceType::King && piece.color == color) {
            return isSquareAttacked(position, square, opposite(color));
        }
    }
    return false;
}

std::vector<Move> legalMoves(const Position& position) {
    std::vector<Move> legal, moves;
    pseudoLegalMoves(position, moves);
    for (const Move& move : moves) {
        Position next = position;
        Undo undo;
        makeMove(next, move, undo);
        if (!isInCheck(next, opposite(next.sideToMove))) legal.push_back(move);
    }
    return legal;
}

std::vector<Move> legalMovesFrom(const Position& position, int square) {
    std::vector<Move> moves;
    for (const Move& move : legalMoves(position)) {
        if (move.from == square) moves.push_back(move);
    }
    return moves;
}

void makeMove(Position& position, const Move& move, Undo& undo) {
    const Piece moving = position.squares[move.from];
    undo.capturedSquare = move.to;
    if (moving.type == PieceType::Pawn && move.to == position.enPassantSquare &&
        position.squares[move.to].type == PieceType::Empty &&
        move.from % 8 != move.to % 8) {
        undo.capturedSquare = move.to + (moving.color == Color::White ? -8 : 8);
    }
    undo.captured = position.squares[undo.capturedSquare];
    undo.castlingRights = position.castlingRights;
    undo.enPassantSquare = position.enPassantSquare;
    undo.halfmoveClock = position.halfmoveClock;
    undo.fullmoveNumber = position.fullmoveNumber;
    undo.sideToMove = position.sideToMove;

    undo.castling = castlingOf(position, move);
    position.squares[move.from] = {};
    if (undo.castling.kingTo >= 0) {
        // Roi et tour peuvent échanger leurs cases : tout enlever avant de poser.
        undo.captured = {};
        position.squares[undo.castling.rookFrom] = {};
        position.squares[undo.castling.kingTo] = moving;
        position.squares[undo.castling.rookTo] = {PieceType::Rook, moving.color};
    } else {
        position.squares[undo.capturedSquare] = {};
        position.squares[move.to] = {
            move.promotion == PieceType::Empty ? moving.type : move.promotion,
            moving.color};
    }

    if (moving.type == PieceType::King) {
        if (moving.color == Color::White) {
            position.castlingRights &= static_cast<std::uint8_t>(~(WhiteKingSide | WhiteQueenSide));
        } else {
            position.castlingRights &= static_cast<std::uint8_t>(~(BlackKingSide | BlackQueenSide));
        }
    }
    const auto clearRookRight = [&position](int square) {
        for (int side = 0; side < 4; ++side) {
            if (position.castlingRooks[side] == square) position.castlingRights &= static_cast<std::uint8_t>(~(1 << side));
        }
    };
    if (moving.type == PieceType::Rook) clearRookRight(move.from);
    if (undo.captured.type == PieceType::Rook) clearRookRight(undo.capturedSquare);

    position.enPassantSquare = -1;
    if (moving.type == PieceType::Pawn && std::abs(move.to - move.from) == 16) {
        position.enPassantSquare = (move.from + move.to) / 2;
    }
    position.halfmoveClock =
        moving.type == PieceType::Pawn || undo.captured.type != PieceType::Empty
            ? 0
            : position.halfmoveClock + 1;
    if (position.sideToMove == Color::Black) ++position.fullmoveNumber;
    position.sideToMove = opposite(position.sideToMove);
}

void unmakeMove(Position& position, const Move& move, const Undo& undo) {
    if (undo.castling.kingTo >= 0) {
        position.squares[undo.castling.kingTo] = {};
        position.squares[undo.castling.rookTo] = {};
        position.squares[move.from] = {PieceType::King, undo.sideToMove};
        position.squares[undo.castling.rookFrom] = {PieceType::Rook, undo.sideToMove};
    } else {
        const Piece moved = position.squares[move.to];
        position.squares[move.from] = {
            move.promotion == PieceType::Empty ? moved.type : PieceType::Pawn,
            undo.sideToMove};
        position.squares[move.to] = {};
        position.squares[undo.capturedSquare] = undo.captured;
    }
    position.castlingRights = undo.castlingRights;
    position.enPassantSquare = undo.enPassantSquare;
    position.halfmoveClock = undo.halfmoveClock;
    position.fullmoveNumber = undo.fullmoveNumber;
    position.sideToMove = undo.sideToMove;
}

std::uint64_t perft(Position& position, int depth) {
    if (depth <= 0) return 1;
    std::uint64_t nodes = 0;
    for (const Move& move : legalMoves(position)) {
        Undo undo;
        makeMove(position, move, undo);
        nodes += perft(position, depth - 1);
        unmakeMove(position, move, undo);
    }
    return nodes;
}

std::string positionKey(const Position& position) {
    std::string key;
    key.reserve(70);
    for (const Piece& piece : position.squares) {
        key.push_back(pieceSymbol(piece));
    }
    key.push_back(position.sideToMove == Color::White ? 'w' : 'b');
    key.push_back(static_cast<char>('0' + position.castlingRights));

    int legalEnPassant = -1;
    if (position.enPassantSquare >= 0) {
        const int targetFile = position.enPassantSquare % 8;
        const int targetRank = position.enPassantSquare / 8;
        const int sourceRank = targetRank + (position.sideToMove == Color::White ? -1 : 1);
        for (int df : {-1, 1}) {
            const int sourceFile = targetFile + df;
            if (!onBoard(sourceFile, sourceRank)) continue;
            const int from = makeSquare(sourceFile, sourceRank);
            const Piece piece = position.squares[from];
            if (piece.type != PieceType::Pawn || piece.color != position.sideToMove) continue;
            const Move move{from, position.enPassantSquare, PieceType::Empty};
            Position next = position;
            Undo undo;
            makeMove(next, move, undo);
            if (!isInCheck(next, position.sideToMove)) {
                legalEnPassant = position.enPassantSquare;
                break;
            }
        }
    }
    key += legalEnPassant < 0 ? "-" : squareName(legalEnPassant);
    return key;
}

bool isInsufficientMaterial(const Position& position) {
    int knights = 0;
    int bishops = 0;
    int bishopsSquareColor = -1;
    bool bishopsOnSameColor = true;
    for (int square = 0; square < 64; ++square) {
        const Piece piece = position.squares[square];
        if (piece.type == PieceType::Empty || piece.type == PieceType::King) continue;
        if (piece.type == PieceType::Knight) {
            ++knights;
        } else if (piece.type == PieceType::Bishop) {
            ++bishops;
            const int squareColor = (square % 8 + square / 8) % 2;
            if (bishopsSquareColor == -1) bishopsSquareColor = squareColor;
            else if (bishopsSquareColor != squareColor) bishopsOnSameColor = false;
        } else {
            return false;
        }
    }
    const int minorPieces = knights + bishops;
    if (minorPieces <= 1) return true;
    if (bishops == minorPieces && bishopsOnSameColor) return true;
    if (bishops == 0 && knights == 2 && minorPieces == 2) {
        int whiteKnights = 0;
        int blackKnights = 0;
        for (const Piece& piece : position.squares) {
            if (piece.type == PieceType::Knight) {
                if (piece.color == Color::White) ++whiteKnights;
                else ++blackKnights;
            }
        }
        return whiteKnights == 2 || blackKnights == 2;
    }
    return false;
}

bool canWinOnTime(const Position& position, Color color) {
    int minors = 0;
    for (const Piece& piece : position.squares) {
        if (piece.color != color || piece.type == PieceType::Empty || piece.type == PieceType::King) continue;
        if (piece.type != PieceType::Knight && piece.type != PieceType::Bishop) return true;
        ++minors;
    }
    return minors > 1;
}

GameStatus gameStatus(const Position& position, const std::vector<std::string>& history) {
    GameStatus status;
    status.inCheck = isInCheck(position, position.sideToMove);
    status.message = position.sideToMove == Color::White ? "White to move" : "Black (Bot) to move";
    const std::vector<Move> moves = legalMoves(position);
    if (moves.empty()) {
        if (status.inCheck) {
            status.reason = EndReason::Checkmate;
            status.result = position.sideToMove == Color::White ? Result::BlackWins : Result::WhiteWins;
            status.message = position.sideToMove == Color::White
                ? "Checkmate - Black wins"
                : "Checkmate - White wins";
        } else {
            status.result = Result::Draw;
            status.message = "Draw - stalemate";
            status.reason = EndReason::Stalemate;
        }
        return status;
    }
    if (isInsufficientMaterial(position)) {
        status.result = Result::Draw;
        status.message = "Draw - insufficient material";
        status.reason = EndReason::Material;
        return status;
    }
    if (position.halfmoveClock >= 100) {
        status.result = Result::Draw;
        status.message = "Draw - 50-move rule";
        status.reason = EndReason::FiftyMoves;
        return status;
    }
    const std::string current = positionKey(position);
    if (std::count(history.begin(), history.end(), current) >= 3) {
        status.result = Result::Draw;
        status.message = "Draw - threefold repetition";
        status.reason = EndReason::Repetition;
    }
    return status;
}

std::string squareName(int square) {
    if (square < 0 || square >= 64) throw std::invalid_argument("Invalid square");
    std::string name;
    name.push_back(static_cast<char>('a' + square % 8));
    name.push_back(static_cast<char>('1' + square / 8));
    return name;
}

char pieceSymbol(Piece piece) {
    if (piece.type == PieceType::Empty) return '.';
    char symbol = '?';
    switch (piece.type) {
        case PieceType::Pawn: symbol = 'p'; break;
        case PieceType::Knight: symbol = 'n'; break;
        case PieceType::Bishop: symbol = 'b'; break;
        case PieceType::Rook: symbol = 'r'; break;
        case PieceType::Queen: symbol = 'q'; break;
        case PieceType::King: symbol = 'k'; break;
        case PieceType::Empty: break;
    }
    return piece.color == Color::White ? static_cast<char>(std::toupper(symbol)) : symbol;
}

}  // namespace chess
