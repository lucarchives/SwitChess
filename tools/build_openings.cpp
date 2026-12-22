// Convertit les TSV de lichess-org/chess-openings (CC0) en coups UCI vérifiés.
// usage: build_openings sortie.tsv a.tsv b.tsv ...
#include "notation.hpp"

#include <fstream>
#include <iostream>

int main(int argc, char** argv) {
    if (argc < 3) return 2;
    std::ofstream output(argv[1]);
    int count = 0;
    for (int i = 2; i < argc; ++i) {
        std::ifstream input(argv[i]);
        std::string line;
        std::getline(input, line);
        while (std::getline(input, line)) {
            const std::size_t first = line.find('\t');
            const std::size_t second = line.find('\t', first + 1);
            if (second == std::string::npos) continue;
            const chess::PgnGame game = chess::parsePgn(line.substr(second + 1));
            if (!game.valid || game.moves.empty()) {
                std::cerr << "Ligne illisible : " << line << '\n';
                return 1;
            }
            output << line.substr(0, second) << '\t';
            for (const chess::Move& move : game.moves) output << chess::toUci(move) << ' ';
            output << '\n';
            ++count;
        }
    }
    std::cout << count << " ouvertures\n";
}
