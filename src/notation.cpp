#include "notation.hpp"

#include <algorithm>
#include <cctype>
#include <stdexcept>

namespace chess {

bool isCapture(const Position& position, const Move& move) {
    return (position.squares[move.to].type != PieceType::Empty &&
            position.squares[move.to].color != position.squares[move.from].color) ||
           (position.squares[move.from].type == PieceType::Pawn &&
            move.from % 8 != move.to % 8);
}

bool isLegal(const Position& position, const Move& move) {
    const std::vector<Move> moves = legalMoves(position);
    return std::find(moves.begin(), moves.end(), move) != moves.end();
}

std::string toSan(const Position& position, const Move& move) {
    const Piece piece = position.squares[move.from];
    std::string san;
    if (castlingOf(position, move).kingTo >= 0) {
        san = move.to > move.from ? "O-O" : "O-O-O";
    } else {
        const bool capture = isCapture(position, move);
        if (piece.type == PieceType::Pawn) {
            if (capture) san += static_cast<char>('a' + move.from % 8);
        } else {
            san += pieceSymbol({piece.type, Color::White});
            bool ambiguous = false, sameFile = false, sameRank = false;
            for (const Move& other : legalMoves(position)) {
                if (other.to != move.to || other.from == move.from ||
                    position.squares[other.from].type != piece.type) continue;
                ambiguous = true;
                if (other.from % 8 == move.from % 8) sameFile = true;
                if (other.from / 8 == move.from / 8) sameRank = true;
            }
            if (ambiguous) {
                if (!sameFile || sameRank) san += static_cast<char>('a' + move.from % 8);
                if (sameFile) san += static_cast<char>('1' + move.from / 8);
            }
        }
        if (capture) san += 'x';
        san += squareName(move.to);
        if (move.promotion != PieceType::Empty) {
            san += '=';
            san += pieceSymbol({move.promotion, Color::White});
        }
    }
    Position next = position;
    Undo undo;
    makeMove(next, move, undo);
    if (isInCheck(next, next.sideToMove)) san += legalMoves(next).empty() ? '#' : '+';
    return san;
}

std::optional<Move> parseSan(const Position& position, std::string san) {
    while (!san.empty() && std::string("+#!?").find(san.back()) != std::string::npos) {
        san.pop_back();
    }
    const std::vector<Move> moves = legalMoves(position);
    std::string castle = san;
    std::replace(castle.begin(), castle.end(), '0', 'O');
    if (castle == "O-O" || castle == "O-O-O") {
        const int file = castle == "O-O" ? 6 : 2;
        for (const Move& move : moves) {
            const int kingTo = castlingOf(position, move).kingTo;
            if (kingTo >= 0 && kingTo % 8 == file) return move;
        }
        return std::nullopt;
    }

    PieceType promotion = PieceType::Empty;
    const auto typeOf = [](char symbol) {
        switch (symbol) {
            case 'N': return PieceType::Knight;
            case 'B': return PieceType::Bishop;
            case 'R': return PieceType::Rook;
            case 'Q': return PieceType::Queen;
            case 'K': return PieceType::King;
            default: return PieceType::Empty;
        }
    };
    if (san.size() > 2 && typeOf(san.back()) != PieceType::Empty) {
        promotion = typeOf(san.back());
        san.pop_back();
        if (san.back() == '=') san.pop_back();
    }
    if (san.size() < 2) return std::nullopt;
    const char file = san[san.size() - 2];
    const char rank = san[san.size() - 1];
    if (file < 'a' || file > 'h' || rank < '1' || rank > '8') return std::nullopt;
    const int to = (rank - '1') * 8 + file - 'a';
    san.resize(san.size() - 2);
    PieceType type = PieceType::Pawn;
    if (!san.empty() && typeOf(san.front()) != PieceType::Empty) {
        type = typeOf(san.front());
        san.erase(san.begin());
    }
    int fromFile = -1, fromRank = -1;
    for (char symbol : san) {
        if (symbol >= 'a' && symbol <= 'h') fromFile = symbol - 'a';
        else if (symbol >= '1' && symbol <= '8') fromRank = symbol - '1';
        else if (symbol != 'x' && symbol != '-') return std::nullopt;
    }
    std::optional<Move> found;
    for (const Move& move : moves) {
        if (move.to != to || move.promotion != promotion ||
            position.squares[move.from].type != type ||
            castlingOf(position, move).kingTo >= 0 ||
            (fromFile >= 0 && move.from % 8 != fromFile) ||
            (fromRank >= 0 && move.from / 8 != fromRank)) continue;
        if (found) return std::nullopt;
        found = move;
    }
    return found;
}

std::string toFen(const Position& position) {
    std::string fen;
    for (int rank = 7; rank >= 0; --rank) {
        int empty = 0;
        for (int file = 0; file < 8; ++file) {
            const Piece piece = position.squares[rank * 8 + file];
            if (piece.type == PieceType::Empty) {
                ++empty;
                continue;
            }
            if (empty > 0) fen += std::to_string(empty);
            empty = 0;
            fen += pieceSymbol(piece);
        }
        if (empty > 0) fen += std::to_string(empty);
        if (rank > 0) fen += '/';
    }
    fen += position.sideToMove == Color::White ? " w " : " b ";
    for (int i = 0; i < 4; ++i) {
        if (!(position.castlingRights & (1 << i))) continue;
        // Chess960 : colonne de la tour, sans ambiguïté.
        fen += position.chess960 ? static_cast<char>((i < 2 ? 'A' : 'a') + position.castlingRooks[i] % 8) : "KQkq"[i];
    }
    if (fen.back() == ' ') fen += '-';
    fen += ' ' + (position.enPassantSquare < 0 ? std::string("-") : squareName(position.enPassantSquare));
    return fen + ' ' + std::to_string(position.halfmoveClock) + ' ' + std::to_string(position.fullmoveNumber);
}

std::string toUci(const Move& move) {
    std::string uci = squareName(move.from) + squareName(move.to);
    if (move.promotion != PieceType::Empty) {
        uci += pieceSymbol({move.promotion, Color::Black});
    }
    return uci;
}

std::optional<Move> parseUci(const std::string& uci) {
    if (uci.size() != 4 && uci.size() != 5) return std::nullopt;
    for (int i : {0, 2}) {
        if (uci[i] < 'a' || uci[i] > 'h' || uci[i + 1] < '1' || uci[i + 1] > '8') {
            return std::nullopt;
        }
    }
    Move move;
    move.from = (uci[1] - '1') * 8 + uci[0] - 'a';
    move.to = (uci[3] - '1') * 8 + uci[2] - 'a';
    if (uci.size() == 5) {
        switch (uci[4]) {
            case 'q': move.promotion = PieceType::Queen; break;
            case 'r': move.promotion = PieceType::Rook; break;
            case 'b': move.promotion = PieceType::Bishop; break;
            case 'n': move.promotion = PieceType::Knight; break;
            default: return std::nullopt;
        }
    }
    return move;
}

std::string PgnGame::tag(const std::string& name) const {
    const auto found = tags.find(name);
    return found == tags.end() ? std::string{} : found->second;
}

PgnGame parsePgn(const std::string& text) {
    PgnGame game;
    std::size_t i = 0;
    const auto skipSpace = [&] {
        while (i < text.size() && std::isspace(static_cast<unsigned char>(text[i]))) ++i;
    };
    skipSpace();
    while (i < text.size() && text[i] == '[') {
        const std::size_t space = text.find(' ', i);
        const std::size_t open = text.find('"', i);
        if (space == std::string::npos || open == std::string::npos) break;
        std::string value;
        std::size_t j = open + 1;
        for (; j < text.size() && text[j] != '"'; ++j) {
            if (text[j] == '\\' && j + 1 < text.size()) ++j;
            value += text[j];
        }
        if (space < open) game.tags[text.substr(i + 1, space - i - 1)] = value;
        i = text.find(']', j);
        if (i == std::string::npos) return game;
        ++i;
        skipSpace();
    }
    const std::string fen = game.tag("FEN");
    if (!fen.empty()) {
        try {
            game.start = positionFromFen(fen);
        } catch (const std::exception&) {
            game.valid = false;
            return game;
        }
    }

    Position position = game.start;
    int variationDepth = 0;
    while (i < text.size()) {
        const char c = text[i];
        if (std::isspace(static_cast<unsigned char>(c))) { ++i; continue; }
        if (c == '{') {
            const std::size_t end = text.find('}', i);
            if (end == std::string::npos) break;
            i = end + 1;
            continue;
        }
        if (c == ';') {
            const std::size_t end = text.find('\n', i);
            if (end == std::string::npos) break;
            i = end + 1;
            continue;
        }
        if (c == '(') { ++variationDepth; ++i; continue; }
        if (c == ')') { variationDepth = std::max(0, variationDepth - 1); ++i; continue; }
        std::size_t end = i;
        while (end < text.size() && !std::isspace(static_cast<unsigned char>(text[end])) &&
               std::string("{}();").find(text[end]) == std::string::npos) ++end;
        if (end == i) { ++i; continue; }
        std::string token = text.substr(i, end - i);
        i = end;
        if (variationDepth > 0 || token[0] == '$') continue;
        if (token == "1-0" || token == "0-1" || token == "1/2-1/2" || token == "*") break;
        // Numéro de coup, éventuellement collé : "12." "12..." "12.e4".
        std::size_t digits = 0;
        while (digits < token.size() && std::isdigit(static_cast<unsigned char>(token[digits]))) ++digits;
        if (digits == token.size()) continue;
        if (digits > 0 && token[digits] == '.') token.erase(0, digits);
        token.erase(0, std::min(token.find_first_not_of('.'), token.size()));
        if (token.empty()) continue;
        const std::optional<Move> move = parseSan(position, token);
        if (!move) {
            game.valid = false;
            break;
        }
        Undo undo;
        makeMove(position, *move, undo);
        game.moves.push_back(*move);
    }
    return game;
}

}  // namespace chess
