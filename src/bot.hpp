#pragma once

#include "bots.hpp"
#include "game_record.hpp"
#include "threads.hpp"

#include <atomic>
#include <optional>
#include <random>
#include <thread>

// Calcule le coup d'un bot sans bloquer l'affichage.
class Bot {
public:
    static constexpr int MaxMilliseconds = 6000;  // la limite normale est en positions, pas en temps

    ~Bot() { cancel(); }

    bool thinking() const { return thread_.joinable(); }

    void start(const GameRecord& record, const BotProfile& bot, unsigned seed, int milliseconds = MaxMilliseconds) {
        cancel();
        stop_ = false;
        done_ = false;
        if (bot_ != &bot) {
            bot_ = &bot;
            const bool white = record.last().sideToMove == chess::Color::White;
            engine_.setStyles(white ? bot.style : chess::Style{}, white ? chess::Style{} : bot.style);
        }
        std::vector<std::uint64_t> history;
        for (std::size_t i = 0; i < record.size(); ++i) history.push_back(chess::positionHash(record.at(i)));
        engine_.setHistory(std::move(history));
        const BotGame game{record.at(0), record.last(), record.moves()};
        thread_ = std::thread([this, game, seed, milliseconds] {
            useCore(1);
            std::mt19937 random(seed);
            move_ = botMove(engine_, *bot_, game, random, milliseconds, &stop_);
            done_ = true;
        });
    }

    // Coup trouvé, une seule fois ; vide tant que la recherche dure.
    std::optional<chess::Move> poll() {
        if (!thread_.joinable() || !done_) return std::nullopt;
        thread_.join();
        return move_;
    }

    bool ready() const { return done_; }

    void cancel() {
        stop_ = true;
        if (thread_.joinable()) thread_.join();
    }

private:
    chess::Engine engine_{17};
    const BotProfile* bot_ = nullptr;
    std::thread thread_;
    std::atomic<bool> stop_{false};
    std::atomic<bool> done_{false};
    std::optional<chess::Move> move_;
};
