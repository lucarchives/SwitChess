#pragma once

#include "chess.hpp"

#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

// Pendule d'une partie locale : elle part au premier coup, et s'arrête quand la partie n'est plus à l'écran.
class GameClock {
public:
    // En secondes ; seconds nul : pas de pendule.
    GameClock(int seconds, int increment) : on_(seconds > 0), increment_(increment * 1000L), left_{seconds * 1000L, seconds * 1000L} {}

    bool on() const { return on_; }
    long remaining(chess::Color color) const { return left_[static_cast<int>(color)]; }
    long increment() const { return increment_; }

    // running : une partie en cours, au moins un coup joué, position actuelle affichée.
    void tick(std::uint32_t now, chess::Color side, bool running) {
        const std::uint32_t elapsed = ticking_ ? now - last_ : 0;
        last_ = now;
        ticking_ = running;
        // Un long trou, c'est un dialogue, un autre écran ou la console en veille.
        if (!on_ || !running || elapsed > 1000) return;
        long& left = left_[static_cast<int>(side)];
        left = std::max(0L, left - static_cast<long>(elapsed));
    }

    // Reprise d'une partie quittée.
    void restore(long white, long black) {
        left_[0] = white;
        left_[1] = black;
        before_ = {white, black};
    }

    // À chaque coup ; first : le premier de la partie, joué sans être chronométré.
    void played(chess::Color color, bool first) {
        history_.push_back(before_);
        if (on_ && !first) left_[static_cast<int>(color)] += increment_;
        before_ = {left_[0], left_[1]};
    }

    // Reprendre un coup rend aussi le temps passé depuis.
    void undo() {
        if (history_.empty()) return;
        before_ = history_.back();
        history_.pop_back();
        left_[0] = before_.first;
        left_[1] = before_.second;
        ticking_ = false;
    }

private:
    using Times = std::pair<long, long>;

    bool on_;
    long increment_;
    long left_[2];
    Times before_{left_[0], left_[1]};  // au début du coup en cours
    std::vector<Times> history_;
    std::uint32_t last_ = 0;
    bool ticking_ = false;
};
