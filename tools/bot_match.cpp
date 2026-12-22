// Fait jouer les bots voisins entre eux pour vérifier que leur force progresse.
// usage: bot_match parties [écart] [premier dernier] [elo_stockfish]
// Avec elo_stockfish (1350 à 2850), chaque bot affronte Stockfish limité à cette force.
// Un sixième argument (1200, 1600, 2000 ou 2600) remplace les bots par les grands joueurs de cette force.
#include "bots.hpp"
#include "game_record.hpp"
#include "strong_engine.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <thread>

namespace {

// 1 si les Blancs gagnent, 0,5 en cas de nulle.
double play(const BotProfile& white, const BotProfile& black, unsigned seed) {
    std::mt19937 random(seed);
    chess::Engine engines[2]{chess::Engine(16), chess::Engine(16)};
    engines[0].setStyles(white.style, {});
    engines[1].setStyles({}, black.style);
    GameRecord record;
    std::vector<std::uint64_t> history;
    while (record.status().result == chess::Result::Ongoing && record.size() < 240) {
        const int side = static_cast<int>(record.last().sideToMove);
        const BotProfile& bot = side == 0 ? white : black;
        std::optional<chess::Move> move = repertoireMove(bot, record.moves(), random);
        if (!move && record.size() < 4) {  // sans livre ici : un début varié remplace le hasard
            const auto moves = chess::legalMoves(record.last());
            move = moves[random() % moves.size()];
        }
        history.push_back(chess::positionHash(record.last()));
        engines[side].setHistory(history);
        if (!move) move = botMove(engines[side], bot, {record.at(0), record.last(), record.moves()}, random, 0, nullptr);
        record.play(*move);
    }
    const chess::Result result = record.status().result;
    if (result == chess::Result::WhiteWins) return 1;
    if (result == chess::Result::BlackWins) return 0;
    if (result == chess::Result::Draw) return 0.5;
    const int score = chess::evaluate(record.last(), {}, {}) * (record.last().sideToMove == chess::Color::White ? 1 : -1);
    return score > 300 ? 1 : score < -300 ? 0 : 0.5;
}

}  // namespace

int main(int argc, char** argv) {
    std::vector<BotProfile> list;
    if (argc > 6) for (const BotProfile& bot : players()) { if (bot.elo == std::atoi(argv[6])) list.push_back(bot); }
    else list = bots();
    const int games = argc > 1 ? std::atoi(argv[1]) : 20;
    const std::size_t gap = argc > 2 ? std::atoi(argv[2]) : 1;
    const std::size_t first = argc > 3 ? std::atoi(argv[3]) : 0;
    const std::size_t last = argc > 4 ? std::atoi(argv[4]) : list.size() - 1;
    const int reference = argc > 5 ? std::atoi(argv[5]) : 0;
    BotProfile anchor = bots().back();
    anchor.key = "stockfish";
    anchor.elo = reference;
    anchor.nodes = reference > 2200 ? 150000 : 6000;  // bridé, il lui faut de la profondeur pour tenir son rang
    if (const char* nodes = std::getenv("NOEUDS")) for (BotProfile& bot : list) bot.nodes = std::atol(nodes);
    const auto rival = [&](std::size_t i) -> const BotProfile& { return reference > 0 ? anchor : list[i + gap]; };
    struct Job { std::size_t bot; int game; };
    std::vector<Job> jobs;
    for (std::size_t i = first; i + (reference > 0 ? 0 : gap) <= last; ++i) for (int g = 0; g < games; ++g) jobs.push_back({i, g});
    std::vector<double> points(list.size());
    std::atomic<std::size_t> next{0};
    std::mutex mutex;
    double total = 0;
    std::vector<std::thread> workers;
    for (int k = 0; k < 6; ++k) {
        workers.emplace_back([&] {
            for (std::size_t j = next++; j < jobs.size(); j = next++) {
                const BotProfile &weak = list[jobs[j].bot], &strong = rival(jobs[j].bot);
                const bool swap = jobs[j].game % 2 == 1;
                const double white = play(swap ? strong : weak, swap ? weak : strong, static_cast<unsigned>(j * 7919 + 11));
                const std::lock_guard<std::mutex> lock(mutex);
                points[jobs[j].bot] += swap ? white : 1 - white;
            }
        });
    }
    for (std::thread& worker : workers) worker.join();
    strong::shutdown();
    for (std::size_t i = first; i + (reference > 0 ? 0 : gap) <= last; ++i) {
        total += points[i];
        const double score = std::min(0.98, std::max(0.02, points[i] / games));
        std::printf("%-8s %4d contre %-8s %4d : %3.0f %% pour le second, écart mesuré %+4.0f, annoncé %+d\n", list[i].key, list[i].elo,
                    rival(i).key, rival(i).elo, 100 * points[i] / games,
                    400 * std::log10(score / (1 - score)), rival(i).elo - list[i].elo);
    }
    if (reference > 0) std::printf("ensemble : %.0f points perdus sur %zu\n", total, jobs.size());
}
