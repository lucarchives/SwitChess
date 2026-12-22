#pragma once

#include "chess.hpp"
#include "notation.hpp"

#include <string>
#include <vector>

// Une partie complète : positions, coups, notation, et position affichée.
class GameRecord {
public:
    explicit GameRecord(const chess::Position& start = chess::initialPosition())
        : positions_{start}, keys_{chess::positionKey(start)} {}

    // Le coup doit être légal dans la dernière position.
    void play(const chess::Move& move) {
        sans_.push_back(chess::toSan(last(), move));
        chess::Position next = last();
        chess::Undo undo;
        chess::makeMove(next, move, undo);
        moves_.push_back(move);
        positions_.push_back(next);
        keys_.push_back(chess::positionKey(next));
        view_ = moves_.size();
    }

    void undo() {
        if (moves_.empty()) return;
        moves_.pop_back();
        sans_.pop_back();
        positions_.pop_back();
        keys_.pop_back();
        view_ = moves_.size();
    }

    // Supprime les coups qui suivent la position affichée.
    void truncateToView() {
        while (moves_.size() > view_) {
            const std::size_t keep = view_;
            undo();
            view_ = keep;
        }
    }

    bool goTo(std::size_t ply) {
        if (ply > moves_.size() || ply == view_) return false;
        view_ = ply;
        return true;
    }
    bool previous() { return view_ > 0 && goTo(view_ - 1); }
    bool next() { return goTo(view_ + 1); }

    std::size_t view() const { return view_; }
    std::size_t size() const { return moves_.size(); }
    bool atEnd() const { return view_ == moves_.size(); }
    const chess::Position& last() const { return positions_.back(); }
    const chess::Position& shown() const { return positions_[view_]; }
    const chess::Position& at(std::size_t ply) const { return positions_[ply]; }
    const std::string& keyAt(std::size_t ply) const { return keys_[ply]; }
    const std::vector<chess::Move>& moves() const { return moves_; }
    const std::vector<std::string>& sans() const { return sans_; }
    chess::GameStatus status() const { return chess::gameStatus(last(), keys_); }

private:
    std::vector<chess::Position> positions_;
    std::vector<chess::Move> moves_;
    std::vector<std::string> sans_;
    std::vector<std::string> keys_;
    std::size_t view_ = 0;
};
