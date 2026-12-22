#include "board_view.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace {

constexpr Uint32 SlideMs = 170;
constexpr chess::PieceType promotions[4] = {
    chess::PieceType::Queen, chess::PieceType::Rook, chess::PieceType::Bishop, chess::PieceType::Knight};

AudioCue cueOf(const std::string& san) {
    const auto has = [&](char c) { return san.find(c) != std::string::npos; };
    if (has('#')) return AudioCue::GameEnd;
    if (has('+')) return AudioCue::Check;
    if (has('=')) return AudioCue::Promotion;
    if (san.rfind("O-O", 0) == 0) return AudioCue::Castle;
    return has('x') ? AudioCue::Capture : AudioCue::Move;
}

}  // namespace

void BoardView::show(App& app, const GameRecord& record) {
    const std::size_t view = record.view();
    const std::string& key = record.keyAt(view);
    if (key == key_) return;
    slides_.clear();
    if (view > 0 && key_ == record.keyAt(view - 1)) {
        if (!dropped_) slide(record.at(view - 1), record.moves()[view - 1], false, app.now());
        app.audio.play(cueOf(record.sans()[view - 1]));
    } else if (view < record.size() && key_ == record.keyAt(view + 1)) {
        slide(record.at(view), record.moves()[view], true, app.now());
    }
    dropped_ = false;
    key_ = key;
    // L'adversaire a joué pendant que le joueur tenait une pièce : il la garde en main.
    const int kept = selected_, pressed = pressedSquare_;
    const bool dragged = dragging_;
    position_ = record.shown();
    lastFrom_ = view > 0 ? record.moves()[view - 1].from : -1;
    lastTo_ = view > 0 ? record.moves()[view - 1].to : -1;
    if (view > 0) {
        const int castled = chess::castlingOf(record.at(view - 1), record.moves()[view - 1]).kingTo;
        if (castled >= 0) lastTo_ = castled;
    }
    check_ = chess::isInCheck(position_, position_.sideToMove);
    selected_ = promotionTo_ = pressedSquare_ = hint = -1;
    dragging_ = false;
    targets_.clear();
    if (premover && kept >= 0) {
        const chess::Piece piece = board().squares[kept];
        if (piece.type != chess::PieceType::Empty && piece.color == *premover) {
            select(kept);
            pressedSquare_ = pressed;
            dragging_ = dragged;
        }
    }
}

chess::Position BoardView::board() const {
    chess::Position result = position_;
    if (!premoving()) return result;
    for (const chess::Move& move : premoves_) {
        result.sideToMove = *premover;
        chess::Undo undo;
        chess::makeMove(result, move, undo);
    }
    return result;
}

void BoardView::clearPremoves() {
    if (premoves_.empty()) return;
    premoves_.clear();
    selected_ = promotionTo_ = pressedSquare_ = -1;
    dragging_ = false;
    targets_.clear();
}

std::optional<chess::Move> BoardView::takePremove(const chess::Position& position) {
    if (premoves_.empty()) return std::nullopt;
    const chess::Move move = premoves_.front();
    const std::vector<chess::Move> legal = chess::legalMovesFrom(position, move.from);
    if (std::find(legal.begin(), legal.end(), move) == legal.end()) {
        clearPremoves();
        return std::nullopt;
    }
    premoves_.erase(premoves_.begin());
    dropped_ = true;  // la pièce est déjà affichée à l'arrivée
    return move;
}

void BoardView::slide(const chess::Position& before, const chess::Move& move, bool backwards, Uint32 now) {
    const auto add = [&](chess::Piece piece, int from, int to) {
        if (backwards) std::swap(from, to);
        slides_.push_back({piece, from, to});
    };
    chess::Piece piece = before.squares[move.from];
    const chess::Castling castling = chess::castlingOf(before, move);
    if (move.promotion != chess::PieceType::Empty && !backwards) piece.type = move.promotion;
    if (castling.kingTo >= 0) {
        add(piece, move.from, castling.kingTo);
        add(before.squares[castling.rookFrom], castling.rookFrom, castling.rookTo);
    } else {
        add(piece, move.from, move.to);
    }
    slideAt_ = now;
}

bool BoardView::animating(const App& app) const {
    return !slides_.empty() && app.now() - slideAt_ < SlideMs;
}

int BoardView::squareAt(int x, int y) const {
    const int size = rect.w / 8;
    if (x < rect.x || y < rect.y || x >= rect.x + size * 8 || y >= rect.y + size * 8) return -1;
    int file = (x - rect.x) / size, rank = 7 - (y - rect.y) / size;
    if (flipped) {
        file = 7 - file;
        rank = 7 - rank;
    }
    return rank * 8 + file;
}

SDL_Rect BoardView::squareRect(int square) const {
    const int size = rect.w / 8;
    int file = square % 8, rank = square / 8;
    if (flipped) {
        file = 7 - file;
        rank = 7 - rank;
    }
    return {rect.x + file * size, rect.y + (7 - rank) * size, size, size};
}

SDL_Rect BoardView::promotionRect(int index) const {
    return {rect.x + rect.w / 2 - 230 + index * 116, rect.y + rect.h / 2 - 40, 112, 112};
}

void BoardView::select(int square) {
    selected_ = square;
    targets_ = premoving() ? chess::premovesFrom(board(), square) : chess::legalMovesFrom(position_, square);
}

bool BoardView::cancel() {
    dragging_ = false;
    if (promotionTo_ >= 0) {
        promotionTo_ = -1;
        return true;
    }
    if (selected_ < 0) {
        const bool planned = !premoves_.empty();
        clearPremoves();
        return planned;
    }
    selected_ = -1;
    targets_.clear();
    return true;
}

std::optional<chess::Move> BoardView::attempt(int square) {
    for (const chess::Move& move : targets_) {
        if (move.to != square) continue;
        if (move.promotion != chess::PieceType::Empty) {
            promotionTo_ = square;
            promotionFocus_ = 0;
            return std::nullopt;
        }
        return move;
    }
    // Chess960 : on roque en touchant sa tour, ou l'arrivée du roi si aucun autre coup n'y mène.
    for (const chess::Move& move : targets_) {
        if (chess::castlingOf(board(), move).kingTo == square) return move;
    }
    return std::nullopt;
}

std::optional<chess::Move> BoardView::update(App& app, const Input& input, bool canMove, bool keys) {
    const std::optional<chess::Move> move = choose(app, input, canMove, keys);
    if (!move || !premoving()) return move;
    premoves_.push_back(*move);
    selected_ = -1;
    targets_.clear();
    dropped_ = false;
    app.audio.play(AudioCue::Move);
    return std::nullopt;
}

std::optional<chess::Move> BoardView::choose(App& app, const Input& input, bool canMove, bool keys) {
    if (!canMove && (selected_ >= 0 || promotionTo_ >= 0)) {
        if (promotionTo_ >= 0) cancel();
        if (selected_ >= 0) cancel();
    }
    const auto promoted = [&](int index) -> std::optional<chess::Move> {
        const chess::Move move{selected_, promotionTo_, promotions[index]};
        promotionTo_ = -1;
        return move;
    };
    if (promotionTo_ >= 0) {
        if (input.action == Action::Left || input.action == Action::Up) promotionFocus_ = (promotionFocus_ + 3) % 4;
        if (input.action == Action::Right || input.action == Action::Down) promotionFocus_ = (promotionFocus_ + 1) % 4;
        if (input.action == Action::Confirm) return promoted(promotionFocus_);
        if (input.tapped) {
            const SDL_Point point{input.x, input.y};
            for (int i = 0; i < 4; ++i) {
                const SDL_Rect choice = promotionRect(i);
                if (SDL_PointInRect(&point, &choice)) return promoted(i);
            }
            promotionTo_ = -1;
        }
        return std::nullopt;
    }

    if (keys && input.direction()) {
        int file = cursor % 8, rank = cursor / 8;
        const int sign = flipped ? -1 : 1;
        if (input.action == Action::Up) rank += sign;
        if (input.action == Action::Down) rank -= sign;
        if (input.action == Action::Left) file -= sign;
        if (input.action == Action::Right) file += sign;
        cursor = std::clamp(rank, 0, 7) * 8 + std::clamp(file, 0, 7);
    }
    if (!canMove) return std::nullopt;
    if (animating(app)) {
        // Jouer vite ne doit perdre aucun geste : il termine l'animation. Sauf si le plateau va tourner.
        if (turning) return std::nullopt;
        if (input.pressed || (keys && input.action == Action::Confirm)) slides_.clear();
    }

    const chess::Position shown = board();
    const chess::Color mover = premoving() ? *premover : position_.sideToMove;
    const auto target = [&](int square) {
        return std::any_of(targets_.begin(), targets_.end(), [&](const chess::Move& move) { return move.to == square; });
    };
    // Un coup peut viser une de ses propres pièces : roque en Chess960, ou reprise prévue après un échange.
    const auto own = [&](int square) {
        const chess::Piece piece = shown.squares[square];
        return piece.type != chess::PieceType::Empty && piece.color == mover && !(selected_ >= 0 && selected_ != square && target(square));
    };
    if (keys && input.action == Action::Confirm) {
        if (selected_ == cursor) {
            cancel();
        } else if (own(cursor)) {
            select(cursor);
        } else if (selected_ >= 0) {
            const std::optional<chess::Move> move = attempt(cursor);
            if (!move && promotionTo_ < 0) cancel();
            return move;
        }
    }

    const int square = squareAt(input.x, input.y);
    if (input.held || input.released) {
        dragX_ = input.x;
        dragY_ = input.y;
    }
    if (input.pressed) {
        pressedSquare_ = square;
        dragging_ = false;
        if (square >= 0 && own(square)) {
            cursor = square;
            wasSelected_ = selected_ == square;
            select(square);
            dragging_ = true;
        } else if (square >= 0 && selected_ < 0) {
            clearPremoves();  // toucher une case vide annule les pré-coups
        }
    }
    if (input.released && pressedSquare_ >= 0) {
        const int from = pressedSquare_;
        const bool dragged = dragging_;
        pressedSquare_ = -1;
        dragging_ = false;
        if (square < 0 || selected_ < 0) return std::nullopt;
        if (dragged && square == from) {
            if (wasSelected_) cancel();
        } else if (dragged || square == from) {
            cursor = square;
            const std::optional<chess::Move> move = attempt(square);
            if (move) dropped_ = dragged;
            else if (!dragged && promotionTo_ < 0) cancel();
            return move;
        }
    }
    return std::nullopt;
}

void BoardView::draw(App& app, bool showCursor) {
    Gfx& gfx = app.gfx;
    const chess::Position shown = board();
    const Theme& t = app.theme();
    const int size = rect.w / 8;
    gfx.shadow(rect);
    gfx.round({rect.x - 6, rect.y - 6, rect.w + 12, rect.h + 12}, 10, t.raised);
    gfx.board(rect);
    for (const int square : {lastFrom_, lastTo_}) {
        if (square >= 0) gfx.fill(squareRect(square), {250, 214, 70, 118});
    }
    for (const int square : marked) gfx.fill(squareRect(square), {70, 150, 240, 120});
    for (const int square : attacked) gfx.fill(squareRect(square), withAlpha(Danger, 120));
    if (premoving()) {
        for (const chess::Move& move : premoves_) {
            for (const int square : {move.from, move.to}) gfx.fill(squareRect(square), {70, 130, 235, 150});
        }
    }
    if (selected_ >= 0) gfx.fill(squareRect(selected_), withAlpha(t.accent, 150));
    if (hint >= 0) gfx.fill(squareRect(hint), {70, 150, 240, 150});
    if (wrong >= 0) gfx.fill(squareRect(wrong), withAlpha(Danger, 170));
    if (check_) {
        for (int square = 0; square < 64; ++square) {
            const chess::Piece piece = position_.squares[square];
            if (piece.type != chess::PieceType::King || piece.color != position_.sideToMove) continue;
            const SDL_Rect cell = squareRect(square);
            for (int i = 0; i < 4; ++i) {
                gfx.circle(cell.x + size / 2, cell.y + size / 2, size / 2 - i * 7, withAlpha(Danger, 80));
            }
        }
    }
    if (app.settings.coordinates) {
        for (int i = 0; i < 8; ++i) {
            const bool lightRank = i % 2 == 0, lightFile = i % 2 == 1;
            const char rank = static_cast<char>(flipped ? '1' + i : '8' - i);
            const char file = static_cast<char>(flipped ? 'h' - i : 'a' + i);
            gfx.text(std::string(1, rank), rect.x + 4, rect.y + i * size + 1, 15,
                     lightRank ? gfx.darkSquare() : gfx.lightSquare(), Align::Left, true);
            gfx.text(std::string(1, file), rect.x + (i + 1) * size - 4, rect.y + rect.h - 20, 15,
                     lightFile ? gfx.darkSquare() : gfx.lightSquare(), Align::Right, true);
        }
    }
    const int inset = size / 20;
    const bool sliding = animating(app);
    for (int square = 0; square < 64; ++square) {
        const chess::Piece piece = shown.squares[square];
        if (piece.type == chess::PieceType::Empty) continue;
        if (sliding && std::any_of(slides_.begin(), slides_.end(),
                                   [&](const Slide& s) { return s.to == square; })) continue;
        const SDL_Rect cell = squareRect(square);
        gfx.piece(piece, {cell.x + inset, cell.y + inset, size - 2 * inset, size - 2 * inset},
                  dragging_ && square == selected_ ? 90 : 255);
    }
    if (promotionTo_ < 0 && dots.value_or(app.settings.legalMoves)) {
        for (const chess::Move& move : targets_) {
            const SDL_Rect cell = squareRect(move.to);
            const int x = cell.x + size / 2, y = cell.y + size / 2;
            const bool castling = chess::castlingOf(shown, move).kingTo >= 0;
            if (chess::isCapture(shown, move) || shown.squares[move.to].type != chess::PieceType::Empty) {
                for (const auto& [dx, dy] : {std::pair{0, 0}, {1, 0}, {0, 1}, {1, 1}}) {
                    gfx.circle(cell.x + 11 + dx * (size - 22), cell.y + 11 + dy * (size - 22), 8,
                               withAlpha(castling ? t.accent : Danger, 215));
                }
            } else {
                gfx.circle(x, y, size / 7, {20, 30, 25, 95});
            }
        }
    }
    if (sliding) {
        const float t01 = (app.now() - slideAt_) / static_cast<float>(SlideMs);
        const float eased = t01 * t01 * (3 - 2 * t01);
        for (const Slide& s : slides_) {
            const SDL_Rect a = squareRect(s.from), b = squareRect(s.to);
            gfx.piece(s.piece, {a.x + inset + static_cast<int>((b.x - a.x) * eased),
                                a.y + inset + static_cast<int>((b.y - a.y) * eased),
                                size - 2 * inset, size - 2 * inset});
        }
    }
    const float half = size / 2.0F;
    for (const chess::Move& move : arrows) {
        const SDL_Rect a = squareRect(move.from), b = squareRect(move.to);
        gfx.arrow(a.x + half, a.y + half, b.x + half, b.y + half, 15, {242, 160, 60, 215});
    }
    for (const auto& [move, color] : {std::pair{threat, SDL_Color{226, 74, 68, 205}}, {arrow, SDL_Color{118, 190, 72, 215}}}) {
        if (!move) continue;
        const SDL_Rect a = squareRect(move->from), b = squareRect(move->to);
        gfx.arrow(a.x + half, a.y + half, b.x + half, b.y + half, 17, color);
    }
    if (!badge.empty() && lastTo_ >= 0 && !sliding) {
        const SDL_Rect cell = squareRect(lastTo_);
        // Au coin de la case, sans sortir du plateau.
        const int x = std::min(cell.x + size - 24, rect.x + rect.w - 40), y = std::max(cell.y - 16, rect.y);
        gfx.image("badges/" + badge, {x, y, 40, 40});
    }
    if (showCursor && promotionTo_ < 0) {
        const SDL_Rect cell = squareRect(cursor);
        for (const SDL_Rect& side : {SDL_Rect{cell.x, cell.y, size, 4}, {cell.x, cell.y + size - 4, size, 4},
                                     {cell.x, cell.y + 4, 4, size - 8}, {cell.x + size - 4, cell.y + 4, 4, size - 8}}) {
            gfx.fill(side, Gold);
        }
    }
    if (dragging_ && selected_ >= 0) {
        const int big = size * 5 / 4;
        gfx.piece(shown.squares[selected_], {dragX_ - big / 2, dragY_ - big * 3 / 4, big, big});
    }
    if (promotionTo_ >= 0) {
        gfx.fill(rect, {0, 0, 0, 120});
        const SDL_Rect box{rect.x + rect.w / 2 - 250, rect.y + rect.h / 2 - 96, 500, 188};
        gfx.shadow(box);
        gfx.round(box, 18, t.card);
        gfx.text("Promouvoir en", box.x + box.w / 2, box.y + 14, 23, t.text, Align::Center, true);
        for (int i = 0; i < 4; ++i) {
            const SDL_Rect choice = promotionRect(i);
            gfx.round(choice, 14, i == promotionFocus_ ? t.accent : gfx.darkSquare());
            gfx.piece({promotions[i], premoving() ? *premover : position_.sideToMove}, {choice.x + 10, choice.y + 10, 92, 92});
        }
    }
}
