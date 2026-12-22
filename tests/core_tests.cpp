// Notation, données embarquées, bot et analyse des réponses chess.com.
#include "clock.hpp"
#include "lang.hpp"
#include "ai.hpp"
#include "bots.hpp"
#include "chesscom.hpp"
#include "game_record.hpp"
#include "online.hpp"
#include "openings.hpp"
#include "puzzles.hpp"
#include "puzzle_path.hpp"
#include "courses.hpp"
#include "joycon.hpp"
#include "practice.hpp"
#include "live_review.hpp"
#include "review.hpp"
#include "saved_game.hpp"
#include "settings.hpp"
#include "strong_engine.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <algorithm>
#include <cstdlib>
#include <sstream>
#include <set>
#include <stdexcept>

namespace {

const std::string source = SOURCE_DIR;

void require(bool condition, const std::string& message) {
    if (!condition) throw std::runtime_error(message);
}

void testSavedGames() {
    const auto folder = std::filesystem::temp_directory_path() / "switchess-parties";
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    unsigned seed = 7;
    const auto next = [&seed] { return seed = seed * 1103515245U + 12345U, (seed >> 16) & 0x7FFF; };
    for (int round = 0; round < 60; ++round) {
        SavedGame game;
        game.setup.bot = round % 3 != 1;
        game.setup.training = round % 3 == 2;
        game.setup.opponent = "nora";
        game.setup.human = round % 2 == 0 ? chess::Color::Black : chess::Color::White;
        game.setup.seconds = 180;
        game.setup.increment = 2;
        game.setup.chess960 = round % 2 == 1;
        game.setup.startNumber = static_cast<int>(next() % 960);
        if (game.setup.chess960) game.setup.start = chess::chess960Position(game.setup.startNumber);
        else if (round % 4 == 0) game.setup.start = chess::positionFromFen("r3k2r/pppq1ppp/2n2n2/3pp3/3PP3/2N2N2/PPPQ1PPP/R3K2R b KQkq - 4 8");
        game.left[0] = 61234;
        game.left[1] = 987;
        game.helped = round % 5 == 0;
        game.record = GameRecord(game.setup.start);
        for (int ply = 0; ply < 60; ++ply) {
            const auto legal = chess::legalMoves(game.record.last());
            game.record.play(legal[next() % legal.size()]);
            if (game.record.status().result == chess::Result::Ongoing) continue;
            game.record.undo();
            break;
        }
        const auto slot = SavedGames::slotOf(game.setup);
        SavedGames written, reread;
        written.load(folder.string());
        written.keep(game);
        reread.load(folder.string());
        const auto& back = reread.at(slot);
        require(back.has_value(), "partie relue");
        require(back->record.sans() == game.record.sans() && back->record.keyAt(back->record.size()) == game.record.keyAt(game.record.size()), "mêmes coups et même position");
        require(back->left[0] == 61234 && back->left[1] == 987 && back->helped == game.helped && back->setup.human == game.setup.human
                && back->setup.seconds == 180 && back->setup.increment == 2 && back->setup.opponent == "nora", "mêmes réglages");
        reread.forget(slot);
        reread.load(folder.string());
        require(!reread.at(slot), "partie oubliée");
    }
    for (const char* broken : {"", "bot=1\ncoups=e2e4", "bot=1\nsecondes=abc\nfin=1\n", "bot=1\ndepart=rien\ncoups=e2e4\nfin=1\n",
                               "bot=1\ndepart=rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1\ncoups=e2e5\nfin=1\n"}) {
        std::ofstream(folder / "partie_bot.txt") << broken;
        SavedGames games;
        games.load(folder.string());
        require(!games.at(SavedGames::Bot), "fichier abîmé ignoré");
    }
    std::filesystem::remove_all(folder);
}

void testSan() {
    const auto san = [](const std::string& fen, const std::string& uci) {
        return chess::toSan(chess::positionFromFen(fen), *chess::parseUci(uci));
    };
    require(san("4k3/8/8/8/8/8/8/R3K2R w KQ - 0 1", "e1g1") == "O-O", "petit roque");
    require(san("4k3/8/8/8/8/8/8/R3K2R w KQ - 0 1", "e1c1") == "O-O-O", "grand roque");
    require(san("4k3/8/8/8/8/8/4K3/R6R w - - 0 1", "a1d1") == "Rad1", "colonne ambiguë");
    require(san("4k3/8/8/R7/8/8/4K3/R7 w - - 0 1", "a1a3") == "R1a3", "rangée ambiguë");
    require(san("4k3/8/8/8/Q6Q/8/4K3/Q7 w - - 0 1", "a4d4") == "Q4d4" ||
            san("4k3/8/8/8/Q6Q/8/4K3/Q7 w - - 0 1", "a4d4") == "Qa4d4", "double ambiguïté");
    require(san("3rk3/2P5/8/8/8/8/8/4K3 w - - 0 1", "c7d8q") == "cxd8=Q+", "promotion avec prise");
    require(san("6k1/5ppp/8/8/8/8/8/R3K3 w - - 0 1", "a1a8") == "Ra8#", "mat");
    // Aller-retour sur tous les coups légaux de positions variées.
    for (const char* fen : {"r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
                            "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1",
                            "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1",
                            "k7/8/8/8/Q6Q/8/8/K6Q w - - 0 1"}) {
        const chess::Position position = chess::positionFromFen(fen);
        for (const chess::Move& move : chess::legalMoves(position)) {
            const std::string text = chess::toSan(position, move);
            const auto parsed = chess::parseSan(position, text);
            require(parsed && *parsed == move, std::string("aller-retour SAN ") + text + " dans " + fen);
        }
    }
    require(localSan("Nbxd2+") == "Cbxd2+" && localSan("e8=Q") == "e8=D" &&
            localSan("O-O-O") == "O-O-O" && localSan("Rab1") == "Tab1", "notation française");
}

void testPgn() {
    const chess::PgnGame game = chess::parsePgn(
        "[White \"A \\\"B\\\"\"]\n[Result \"1-0\"]\n\n1. e4 {[%clk 0:03:00]} 1... e5 {x (y)} 2. Nf3 $1 (2. f4 exf4 (2... d5)) "
        "2... Nc6 3.Bb5 a6 ; fin de ligne\n4. Ba4 1-0");
    require(game.valid && game.moves.size() == 7, "PGN annoté : " + std::to_string(game.moves.size()));
    require(game.tag("White") == "A \"B\"", "étiquette échappée");
    require(!chess::parsePgn("1. e4 e5 2. Qh8").valid, "un coup illégal doit être signalé");
    require(!chess::parsePgn("[FEN \"n'importe quoi\"]\n\n1. e4").valid, "FEN invalide");
    require(chess::parsePgn("").moves.empty() && chess::parsePgn("[Cassé").moves.empty(), "PGN tronqué");
}

void testRecord() {
    GameRecord record;
    for (const chess::Move& move : chess::parsePgn("1. f3 e5 2. g4 Qh4#").moves) record.play(move);
    require(record.status().reason == chess::EndReason::Checkmate, "mat du lion");
    record.goTo(1);
    record.truncateToView();
    require(record.size() == 1 && record.atEnd(), "troncature");
    record.undo();
    record.undo();
    require(record.size() == 0 && record.keyAt(0) == chess::positionKey(chess::initialPosition()), "annulation");
}

void testOpenings() {
    OpeningBook book;
    std::string error;
    require(book.load(source + "/assets/data/openings.tsv", error), error);
    require(book.size() > 3500, "ouvertures manquantes");
    for (const Opening& opening : book.openings()) {
        chess::Position position = chess::initialPosition();
        for (const chess::Move& move : opening.moves) {
            require(chess::isLegal(position, move), "coup illégal dans " + opening.name);
            chess::Undo undo;
            chess::makeMove(position, move, undo);
        }
    }
    std::set<std::string> firsts;
    std::mt19937 random(1);
    for (int i = 0; i < 100; ++i) firsts.insert(chess::toUci(*book.pick(chess::initialPosition(), random)));
    require(firsts.count("e2e4") && firsts.count("d2d4") && !firsts.count("g2g4"), "livre du bot");
    require(openingLessons().size() == 36, "36 leçons attendues");
    for (const FamousPlayer& player : famousPlayers()) {
        const Lesson* lesson = lessonNamed(player.opening);
        require(lesson != nullptr, std::string("ouverture sans leçon : ") + player.name);
        // Le bot joue vraiment l'ouverture annoncée.
        const BotProfile& bot = botByKey(playerKey(player.key, 1600));
        const auto expected = chess::parsePgn(lesson->line).moves;
        std::size_t shared = 0;
        for (const auto* lines : {&bot.white, &bot.black}) for (const char* line : *lines) {
            const auto moves = chess::parsePgn(line).moves;
            std::size_t n = 0;
            while (n < std::min(moves.size(), expected.size()) && moves[n] == expected[n]) ++n;
            shared = std::max(shared, n);
        }
        require(shared >= 5, std::string("ouverture absente du répertoire : ") + player.name + " " + std::to_string(shared));
    }
    for (const Lesson& lesson : openingLessons()) {
        const chess::PgnGame line = chess::parsePgn(lesson.line);
        require(line.valid && line.moves.size() >= 8, std::string("leçon illisible : ") + lesson.name);
        require(lesson.notes.size() == line.moves.size(), std::string("une explication par coup : ") + lesson.name);
        GameRecord record;
        const Opening* found = nullptr;
        for (const chess::Move& move : line.moves) {
            record.play(move);
            if (const Opening* opening = book.find(record.last())) found = opening;
        }
        require(found != nullptr, std::string("leçon hors du répertoire : ") + lesson.name);
        require(found->eco == lesson.eco, std::string(lesson.name) + " : ECO " + found->eco + " (" + found->name + "), leçon " + lesson.eco);
    }
    require(openingName("Sicilian Defense: Najdorf Variation") == "Défense sicilienne : Najdorf", "nom français");
    require(openingName("Queen's Gambit Declined") == "Gambit dame refusé", "gambit refusé");
}

void testPath() {
    Settings s;
    require(currentLevel(s) == 0 && levelOpen(s, 0) && !levelOpen(s, 1) && !levelOpen(s, 10), "départ du parcours");
    s.setLevelStars(0, starsFor(3));
    require(s.levelStars(0) == 1 && levelOpen(s, 1) && currentLevel(s) == 1, "niveau débloqué");
    s.setLevelStars(0, 3);
    s.setLevelStars(0, 1);
    require(s.levelStars(0) == 3 && starsFor(2) == 0 && starsFor(5) == 3, "meilleur résultat gardé");
    s.puzzleRating = 1500;
    s.puzzlesSolved = 20;
    require(levelOpen(s, 40) && !levelOpen(s, 41) && !levelOpen(s, 50), "rangs à portée ouverts");
    require(levelName(23) == "Bronze, niveau 4", "nom du niveau");
    // Chaque niveau trouve cinq problèmes proches de sa difficulté, même en enchaînant tout.
    PuzzleSet set;
    std::string error;
    require(set.load(std::string(SOURCE_DIR) + "/assets/data/puzzles.txt", error), error);
    std::mt19937 random(3);
    std::unordered_set<std::string> solved;
    for (int level = 0; level < LevelCount; ++level) {
        for (int i = 0; i < PuzzlesPerLevel; ++i) {
            Puzzle puzzle;
            require(set.pick("", levelRating(level), solved, random, puzzle) && std::abs(puzzle.rating - levelRating(level)) <= 100, "difficulté : " + levelName(level));
            require(solved.insert(puzzle.id).second, "problème répété");
        }
    }
}

void testPuzzles() {
    PuzzleSet set;
    std::string error;
    require(set.load(source + "/assets/data/puzzles.txt", error), error);
    Puzzle puzzle;
    for (std::size_t i = 0; i < set.size(); ++i) {
        require(set.read(i, puzzle), "problème illisible, ligne " + std::to_string(i + 1));
        require(puzzle.moves.size() % 2 == 0, "la solution doit finir par le joueur : " + puzzle.id);
        if (!puzzle.hasTheme("mateIn1") && !puzzle.hasTheme("mateIn2") && !puzzle.hasTheme("mateIn3")) continue;
        GameRecord record(puzzle.start);
        for (const chess::Move& move : puzzle.moves) record.play(move);
        require(record.status().reason == chess::EndReason::Checkmate, "pas de mat final : " + puzzle.id);
    }
    std::mt19937 random(3);
    std::unordered_set<std::string> solved;
    for (const PuzzleTheme& theme : puzzleThemes()) {
        for (int rating : {400, 1500, 3000}) {
            require(set.pick(theme.key, rating, solved, random, puzzle), std::string("thème vide : ") + theme.name);
            require(theme.key[0] == 0 || puzzle.hasTheme(theme.key), "mauvais thème");
        }
    }
    require(set.pick("fork", 1500, solved, random, puzzle) && std::abs(puzzle.rating - 1500) <= 100, "niveau du problème");
    require(ratingChange(1500, 1500, true) == 16 && ratingChange(1500, 1500, false) == -16, "Elo");
    require(ratingChange(3000, 400, true) == 1 && ratingChange(400, 2800, false) == -1, "Elo minimal");
}

void testBot() {
    std::mt19937 random(5);
    require(bots().size() == botTiers().size() * BotsPerTier, "trois bots par catégorie");
    for (std::size_t i = 0; i < bots().size(); ++i) {
        const BotProfile& bot = bots()[i];
        require(i == 0 || bot.elo > bots()[i - 1].elo, "Elo croissant");
        require(std::filesystem::exists(std::string(SOURCE_DIR) + "/assets/images/bots/" + bot.key + ".png"), std::string("portrait : ") + bot.key);
        for (const auto* lines : {&bot.white, &bot.black}) {
            for (const char* line : *lines) require(chess::parsePgn(line).valid, std::string("répertoire de ") + bot.name + " : " + line);
        }
    }
    require(players().size() == famousPlayers().size() * 4 && botByKey("tal@2000").elo == 2000 && beatenCount({"leo", "tal@1200"}) == 1, "grands joueurs");
    for (const BotProfile& bot : players()) {
        const std::string key = bot.key;
        require(std::filesystem::exists(std::string(SOURCE_DIR) + "/assets/images/bots/" + key.substr(0, key.find('@')) + ".png"), "portrait : " + key);
        for (const auto* lines : {&bot.white, &bot.black}) {
            for (const char* line : *lines) require(chess::parsePgn(line).valid, "répertoire de " + key + " : " + line);
        }
    }
    chess::Engine engine;
    engine.setStyles({}, {});
    const chess::Position mate = chess::positionFromFen("6k1/5ppp/8/8/8/8/8/R3K3 w - - 0 1");
    const chess::Position mirrored = chess::positionFromFen("r3k3/8/8/8/8/8/5PPP/6K1 b - - 0 1");
    require(chess::evaluate(mate, {}, {}) == chess::evaluate(mirrored, {}, {}), "évaluation symétrique");
    for (const char* key : {"nora", "clara", "ada", "caissa", "tal@1200", "carlsen@2600"}) {
        for (int i = 0; i < 4; ++i) {
            const auto move = botMove(engine, botByKey(key), {mate, mate, {}}, random, 0, nullptr);
            require(move && (chess::toUci(*move) == "a1a8" || std::string(key) == "ada"), std::string(key) + " doit voir le mat");
        }
    }
    std::set<std::string> moves;
    const chess::Position start = chess::initialPosition();
    for (int i = 0; i < 20; ++i) moves.insert(chess::toUci(*botMove(engine, botByKey("leo"), {start, start, {}}, random, 0, nullptr)));
    require(moves.size() > 4, "un débutant doit varier");
    require(chess::toUci(*repertoireMove(botByKey("mina"), chess::parsePgn("e4 e5").moves, random)) == "d1h5", "répertoire");
    require(!repertoireMove(botByKey("mina"), chess::parsePgn("e4 e5 Nf3 Nc6").moves, random), "hors répertoire");
    const std::atomic<bool> stop{true};
    require(!botMove(engine, botByKey("leo"), {mate, mate, {}}, random, 0, &stop) &&
            !botMove(engine, botByKey("caissa"), {mate, mate, {}}, random, 0, &stop), "arrêt de la recherche");
    const chess::Position trade = chess::positionFromFen("4k3/8/3p4/4n3/8/5N2/8/4K3 w - - 0 1");
    require(chess::exchangeValue(trade, *chess::parseUci("f3e5")) == 0, "échange de cavaliers défendu");
}

void testReview() {
    OpeningBook book;
    std::string error;
    require(book.load(std::string(SOURCE_DIR) + "/assets/data/openings.tsv", error), error);
    const auto review = [&](const char* pgn, auto check) {
        GameRecord record;
        for (const chess::Move& move : chess::parsePgn(pgn).moves) record.play(move);
        GameReview result(record, book);
        while (!result.ready()) std::this_thread::sleep_for(std::chrono::milliseconds(5));
        check(result);
    };
    review("e4 e5 Nf3 d6 d4 Bg4 dxe5 Bxf3 Qxf3 dxe5 Bc4 Nf6 Qb3 Qe7 Nc3 c6 Bg5 b5 Nxb5 cxb5 Bxb5+ Nbd7 O-O-O Rd8 Rxd7 Rxd7 Rd1 Qe6 Bxd7+ Nxd7 Qb8+ Nxb8 Rd8#",
           [](const GameReview& r) {
        require(r.moves()[0].quality == Quality::Theory && r.moves()[1].quality == Quality::Theory, "théorie");
        require(r.moves()[24].quality == Quality::Brilliant, "13.Txd7 est brillant");
        require(r.moves()[30].quality == Quality::Brilliant, "16.Db8+ est brillant");
        require(r.moves()[31].quality == Quality::Forced, "seul coup légal");
        require(!isError(r.moves()[28].quality), "15.Fxd7+ gagne : ce n'est pas une erreur");
        require(r.side(chess::Color::White).accuracy > r.side(chess::Color::Black).accuracy, "précisions");
    });
    review("e4 e5 Bc4 Nc6 Qh5 Nf6 Qxf7#", [](const GameReview& r) {
        require(r.moves()[5].quality == Quality::Blunder && r.moves()[5].comment.find("mat en 1") != std::string::npos, "gaffe expliquée");
        require(r.moves()[6].comment == "Échec et mat !", "mat");
    });
    // Le mat du sot est répertorié dans les ouvertures, mais 2.g4 reste une gaffe.
    review("f3 e5 g4 Qh4#", [](const GameReview& r) {
        require(r.moves()[2].quality == Quality::Blunder && r.moves()[3].quality == Quality::Best, "mat du sot");
        require(r.side(chess::Color::White).accuracy < 80, "précision du mat du sot");
    });
    review("b3 d5 Bb2 Bg4", [](const GameReview& r) { require(r.moves()[0].quality == Quality::Theory, "1.b3 est de la théorie"); });
    // 3...Dg5 laisse la dame en prise, 4.a3 ne la prend pas.
    review("e4 e5 Nf3 d6 d4 Qg5 a3 a6", [](const GameReview& r) {
        require(r.moves()[5].quality == Quality::Blunder && r.moves()[6].quality == Quality::Miss, "coup manqué");
    });
    require(winChance(0) == 50 && winChance(chess::MateScore - 3) == 100 && scoreText(-chess::MateScore + 4) == "M2", "échelle");
}

void testPremoves() {
    const auto targets = [](const std::string& fen, int square) {
        std::vector<int> result;
        for (const chess::Move& move : chess::premovesFrom(chess::positionFromFen(fen), square)) result.push_back(move.to);
        return result;
    };
    const std::string start = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
    require(targets(start, 12).size() == 4, "pion : un pas, deux pas et deux prises");
    require(targets(start, 0).size() == 14, "tour : les pièces ne bloquent pas un pré-coup");
    require(targets(start, 6).size() == 3, "cavalier");
    require(targets(start, 4).size() == 7, "roi : cinq cases et deux roques");
    require(targets("4k3/8/8/8/8/8/8/4K3 w - - 0 1", 4).size() == 5, "roi sans droit de roque");
    require(targets("4k3/P7/8/8/8/8/8/4K3 w - - 0 1", 48).size() == 8, "promotions");
    require(targets(start, 52).size() == 4, "pion noir");
}

void testLiveReview() {
    OpeningBook book;
    std::string error;
    require(book.load(std::string(SOURCE_DIR) + "/assets/data/openings.tsv", error), error);
    GameRecord record;
    LiveReview live;
    const auto play = [&](const std::string& pgn) {
        for (const chess::Move& move : chess::parsePgn(pgn).moves) record.play(move);
    };
    const auto settle = [&] {
        for (int i = 0; i < 12000; ++i) {
            live.update(record, book, true);
            if (!live.busy()) return;
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        throw std::runtime_error("l'analyse en direct doit finir");
    };
    settle();
    require(live.position(0) != nullptr && live.position(0)->lines.size() == 3, "trois meilleurs coups");
    require(live.move(0) == nullptr, "rien à juger au départ");
    require(!live.threat(0), "aucune menace au départ");
    // 3.Dh5 : la dame et le fou visent f7, les Noirs sont au trait.
    play("e4 e5 Bc4 Nc6 Qh5");
    settle();
    require(live.move(0) != nullptr && live.move(0)->quality == Quality::Theory, "les coups déjà joués sont rattrapés");
    const auto threat = live.threat(5);
    require(threat && threat->move.to == 53 && chess::isMate(threat->score), "menace de mat en f7");
    const auto attacked = attackedPieces(record.last(), chess::Color::White);
    require(std::find(attacked.begin(), attacked.end(), 53) != attacked.end(), "le pion f7 est attaqué");
    record.play(chess::Move{62, 45, chess::PieceType::Empty});  // 3...Cf6
    settle();
    require(live.move(5) != nullptr && live.move(5)->quality == Quality::Blunder, "gaffe signalée en direct");
    // Reprendre le coup efface son jugement, et la suite est rejugée.
    record.undo();
    live.update(record, book, true);
    require(live.move(5) == nullptr && live.move(4) != nullptr, "coup repris");
    record.play(chess::Move{54, 46, chess::PieceType::Empty});  // 3...g6
    settle();
    require(live.move(5) != nullptr && live.move(5)->loss <= 12, "g6 n'est pas une gaffe, jugé : " + std::string(qualityInfo(live.move(5)->quality).name) + " " + std::to_string(live.move(5)->before) + " > " + std::to_string(live.move(5)->after));
    require(live.side(chess::Color::Black).accuracy > 80, "précision en direct");
}

// Chaque exercice doit être jouable, et sa solution bonne d'après Stockfish.
void testCourses() {
    std::set<std::string> keys;
    std::string problems;
    for (const CourseGroup& group : courseGroups()) {
        require(group.courses.size() == static_cast<std::size_t>(CoursesPerGroup), "leçons par thème");
        for (const Course& course : group.courses) {
            require(keys.insert(course.key).second, "clé de leçon en double");
            for (std::size_t i = 0; i < course.steps.size(); ++i) {
                const CourseStep& step = course.steps[i];
                const std::string where = std::string(course.key) + " " + std::to_string(i + 1) + " : ";
                GameRecord record(step.fen == nullptr ? chess::initialPosition() : chess::positionFromFen(step.fen));
                if (chess::isInCheck(passed(record.last()), record.last().sideToMove == chess::Color::White ? chess::Color::Black : chess::Color::White))
                    problems += where + "position impossible\n";
                require((step.solution == nullptr) == (step.success == nullptr), where + "exercice sans conclusion");
                std::istringstream line(step.solution == nullptr ? "" : step.solution);
                for (std::string token; line >> token;) {
                    std::istringstream choices(token);
                    std::optional<chess::Move> first;
                    for (std::string san; std::getline(choices, san, '|');) {
                        const auto move = chess::parseSan(record.last(), san);
                        if (!move || !chess::isLegal(record.last(), *move)) {
                            problems += where + san + " illégal\n";
                            break;
                        }
                        if (san != chess::toSan(record.last(), *move)) problems += where + san + " s'écrit " + chess::toSan(record.last(), *move) + "\n";
                        if (!first) first = move;
                        if (record.size() % 2 == 1) continue;  // réponse de l'adversaire
                        GameRecord after = record;
                        after.play(*move);
                        const int sign = record.last().sideToMove == chess::Color::White ? 1 : -1;
                        // Limité en positions, pas en temps : même résultat sur une machine chargée.
                        const Evaluation best = evaluate(record, record.size(), 150000, 20000, 2, nullptr);
                        const Evaluation now = evaluate(after, after.size(), 150000, 20000, 1, nullptr);
                        const double loss = winChance(sign * best.score) - winChance(sign * now.score);
                        if (loss > 10 && !(best.best && chess::toSan(record.last(), *best.best) == san)) problems += where + san + " perd " + std::to_string(static_cast<int>(loss)) + ", mieux : " + chess::toSan(record.last(), *best.best) + "\n";
                        if (std::getenv("LECONS") != nullptr) {
                            std::cout << where << san << " " << scoreText(sign * now.score) << "  | ";
                            for (const auto& other : best.lines) std::cout << chess::toSan(record.last(), other.move) << " " << scoreText(other.score) << "  ";
                            std::cout << "\n";
                        }
                    }
                    if (!first) break;
                    record.play(*first);
                }
            }
        }
    }
    require(problems.empty(), "leçons\n" + problems);
}

// Joy-Con tenus de côté : même correspondance que SDL et RetroArch sur Switch.
void testJoycon() {
    using namespace joycon;
    require(button(A, Grip::Full) == Action::Confirm && direction(StickLUp, Grip::Full) == Action::Up && direction(Down, Grip::Full) == Action::Down, "manette complète");
    require(button(Down, Grip::Left) == Action::Confirm && button(Left, Grip::Left) == Action::Back && button(Right, Grip::Left) == Action::X && button(Up, Grip::Left) == Action::Y, "boutons du Joy-Con gauche");
    require(button(X, Grip::Right) == Action::Confirm && button(A, Grip::Right) == Action::Back && button(Y, Grip::Right) == Action::X && button(B, Grip::Right) == Action::Y, "boutons du Joy-Con droit");
    require(direction(StickLRight, Grip::Left) == Action::Up && direction(StickLUp, Grip::Left) == Action::Left && direction(StickLDown, Grip::Left) == Action::Right && direction(StickLLeft, Grip::Left) == Action::Down, "stick gauche");
    require(direction(StickRLeft, Grip::Right) == Action::Up && direction(StickRDown, Grip::Right) == Action::Left && direction(StickRUp, Grip::Right) == Action::Right && direction(StickRRight, Grip::Right) == Action::Down, "stick droit");
    require(direction(Down, Grip::Left) == Action::None && button(LeftSL, Grip::Left) == Action::L && button(RightSR, Grip::Right) == Action::R, "gâchettes latérales");
}

void testPractice() {
    using Kind = PracticeGoal::Kind;
    require(parseGoal("mate in 3").kind == Kind::MateIn && parseGoal("mate in 3").moves == 3, "mat en 3");
    require(parseGoal("").kind == Kind::Mate && parseGoal("mate").kind == Kind::Mate, "mat");
    require(parseGoal("-300cp in 2").kind == Kind::Score && parseGoal("-300cp in 2").score == -300 && parseGoal("-300cp in 2").moves == 2, "avantage noir");
    require(parseGoal("promotion with +100cp").kind == Kind::Promotion && parseGoal("promotion with +100cp").score == 100, "promotion");
    require(parseGoal("Draw in 10").kind == Kind::Draw && parseGoal("equalize in 7").kind == Kind::Equal, "nulle et égalité");

    const auto chapters = parseStudy(
        "[Event \"Essai: Un\"]\n[ChapterName \"Un\"]\n[ChapterURL \"https://lichess.org/study/aaaaaaaa/bbbbbbbb\"]\n"
        "[FEN \"6k1/5ppp/8/8/8/8/5PPP/3R2K1 w - - 0 1\"]\n[Termination \"mate in 1\"]\n\n{ [%cal Gd1d8] } *\n\n\n"
        "[Event \"Essai: Texte\"]\n[ChapterName \"Texte\"]\n[FEN \"6k1/5ppp/8/8/8/8/5PPP/3R2K1 w - - 0 1\"]\n[ChapterMode \"gamebook\"]\n\n1. Kf1 *\n\n\n"
        "[Event \"Essai: Deux\"]\n[ChapterName \"Deux\"]\n[ChapterURL \"https://lichess.org/study/aaaaaaaa/cccccccc\"]\n"
        "[FEN \"8/8/8/8/P4k2/8/8/7K b - - 0 1\"]\n[Termination \"draw in 5\"]\n\n *\n");
    require(chapters.size() == 2 && chapters[0].id == "bbbbbbbb" && chapters[1].name == "Deux", "chapitres d'une étude");
    GameRecord mate(chapters[0].start);
    require(judgeGoal(chapters[0].goal, mate, 500) == PracticeResult::Ongoing, "rien n'est joué");
    mate.play(*chess::parseSan(mate.last(), "Rd8#"));
    require(judgeGoal(chapters[0].goal, mate, std::nullopt) == PracticeResult::Success, "mat réussi");
    mate.undo();
    mate.play(*chess::parseSan(mate.last(), "Rd7"));
    require(judgeGoal(chapters[0].goal, mate, 500) == PracticeResult::Failure, "mat manqué");
    require(judgeGoal(parseGoal("+300cp in 1"), mate, std::nullopt) == PracticeResult::Ongoing, "attendre l'évaluation");
    require(judgeGoal(parseGoal("+300cp in 1"), mate, 500) == PracticeResult::Success && judgeGoal(parseGoal("+300cp in 1"), mate, 100) == PracticeResult::Failure, "avantage");
    GameRecord draw(chapters[1].start);
    draw.play(*chess::parseSan(draw.last(), "Kf3"));
    require(judgeGoal(chapters[1].goal, draw, 6000) == PracticeResult::Failure, "nulle échappée");
    draw.undo();
    draw.play(*chess::parseSan(draw.last(), "Ke5"));
    require(judgeGoal(chapters[1].goal, draw, 0) == PracticeResult::Ongoing, "nulle tenue");

    Puzzle puzzle;
    require(parseLichessPuzzle(R"({"puzzle":{"id":"abc12","rating":1500,"solution":["d1d8"],"themes":["mateIn1","backRankMate"],"fen":"6k1/5ppp/8/8/8/8/5PPP/3R2K1 w - - 0 1"}})", puzzle), "problème Lichess");
    require(puzzle.id == "abc12" && puzzle.rating == 1500 && puzzle.hasTheme("mateIn1") && puzzle.moves.size() == 1 && !puzzle.opponentFirst, "champs du problème");
    require(!parseLichessPuzzle("{}", puzzle) && !parseLichessPuzzle(R"({"puzzle":{"id":"x","solution":["a1a9"],"fen":"8/8/8/8/P4k2/8/8/7K b - - 0 1"}})", puzzle), "réponse illisible refusée");
}

void testChessCom() {
    using namespace chesscom;
    Profile profile;
    require(parseProfile(R"({"username":"exemple","url":"https://www.chess.com/member/Exemple","country":"https://api.chess.com/pub/country/FR","followers":3})", profile) &&
            profile.username == "Exemple" && profile.country == "FR", "profil");
    require(!parseProfile("{}", profile) && !parseProfile("<html>", profile), "profil invalide");
    const auto ratings = parseStats(R"({"chess_rapid":{"last":{"rating":1200},"best":{"rating":1300},"record":{"win":2,"loss":1,"draw":0}},"tactics":{"highest":{"rating":1800}}})");
    require(ratings.size() == 2 && ratings[0].best == 1300 && ratings[1].name == "Problèmes", "classements");
    const auto months = parseArchives(R"({"archives":["https://api.chess.com/pub/player/x/games/2026/11","https://api.chess.com/pub/player/x/games/2026/12","https://exemple/games/2026/99"]})");
    require(months.size() == 2 && monthText(months[1]) == "décembre 2026", "archives");
    std::vector<Game> games;
    int skipped = 0;
    require(parseGames(R"({"games":[
        {"rules":"chess960","pgn":"1. e4","white":{"username":"a"},"black":{"username":"b"}},
        {"rules":"chess","pgn":"1. e4 e5","end_time":100,"time_class":"blitz","time_control":"180+2","white":{"username":"Exemple","rating":10,"result":"win"},"black":{"username":"b","rating":20,"result":"resigned"}},
        {"rules":"chess","pgn":"1. d4","end_time":200,"time_class":"daily","time_control":"1/259200","white":{"username":"b","result":"agreed"},"black":{"username":"exemple","result":"agreed"}},
        {"rules":"chess","pgn":"1. c4","white":"https://api.chess.com/pub/player/exemple","black":"https://api.chess.com/pub/player/c"}]})", games, skipped),
            "liste de parties");
    require(games.size() == 3 && skipped == 1 && games[0].endTime == 200, "tri et variantes");
    require(games[1].score("exemple") == 1 && games[1].score("B") == -1 && games[0].score("b") == 0, "résultat");
    require(timeText(games[1]) == "Blitz 3 min + 2" && timeText(games[0]) == "Différé, 3 j/coup", "cadence");
    require(games[2].ongoing && games[2].black == "c", "partie en cours");
    require(!parseGames("{\"games\":3}", games, skipped), "liste invalide");
    Puzzle puzzle;
    require(parsePuzzle(R"({"title":"T","pgn":"[FEN \"8/7R/1pk5/pNp1B2p/P4PP1/4P2P/1P3K2/8 w - - 0 1\"]\r\n\r\n1. e4 c4 2. Rc7#\r\n*"})", puzzle) &&
            puzzle.moves.size() == 3 && !puzzle.opponentFirst, "problème chess.com");
    require(!parsePuzzle(R"({"title":"T","pgn":"1. e4"})", puzzle), "problème sans position");
    require(normalizeUsername(" Ma-Tour_1 ") == "ma-tour_1" && normalizeUsername("a/../b").empty() &&
            normalizeUsername("a?x=1").empty(), "pseudo");
}

void testOnline() {
    const auto json = [](const std::string& text) {
        lichess::JsonValue value;
        std::string error;
        require(lichess::parseJson(text, value, error), error);
        return value;
    };
    OnlineGame game;
    game.side = chess::Color::Black;
    std::string error;
    require(game.sync(json(R"({"initialFen":"startpos","white":{"name":"Alice","rating":1500},"black":{"name":"Moi"},"state":{"moves":"e2e4","wtime":600000,"btime":600000,"status":"started"}})"), true, 1000, error), error);
    require(game.opponent == "Alice" && game.opponentInfo == "1500" && game.record.size() == 1, "partie complète");
    require(game.remaining(chess::Color::Black, 9000) == 600000, "la pendule attend le deuxième coup");
    // Coup local refusé par le serveur.
    game.record.play(*chess::parseUci("e7e5"));
    game.pending = true;
    game.rollback();
    require(game.record.size() == 1 && !game.pending, "retour arrière");
    require(game.sync(json(R"({"moves":"e2e4 e7e5 g1f3","wtime":590000,"btime":580000,"status":"started","wdraw":true})"), false, 2000, error), error);
    require(game.record.size() == 3 && game.opponentOffersDraw, "mise à jour");
    require(game.remaining(chess::Color::Black, 5000) == 577000 && game.remaining(chess::Color::White, 5000) == 590000, "pendules");
    // Reprise de coup : le serveur renvoie une liste plus courte.
    require(game.sync(json(R"({"moves":"e2e4 c7c5","status":"started"})"), false, 0, error) && game.record.sans()[1] == "c5", "reprise de coup");
    require(!game.sync(json(R"({"moves":"e2e4 e7e4","status":"started"})"), false, 0, error), "coup illégal du serveur");
    require(game.sync(json(R"({"moves":"e2e4 e7e5","status":"resign","winner":"black"})"), false, 0, error) && game.finished && game.endMessage() == "Victoire, abandon", "fin");
    require(clockText(3725000) == "1:02:05" && clockText(65000) == "1:05" && clockText(-1).empty(), "texte des pendules");
}

void testClock() {
    using chess::Color;
    GameClock clock(180, 2);
    clock.tick(1000, Color::White, false);
    clock.tick(9000, Color::White, false);
    clock.played(Color::White, true);
    require(clock.on() && clock.remaining(Color::White) == 180000, "la pendule attend le premier coup");
    for (std::uint32_t now = 10000; now <= 13000; now += 500) clock.tick(now, Color::Black, true);
    require(clock.remaining(Color::Black) == 177000 && clock.remaining(Color::White) == 180000, "seul le joueur au trait perd du temps");
    clock.played(Color::Black, false);
    require(clock.remaining(Color::Black) == 179000, "temps ajouté");
    clock.tick(43000, Color::White, true);
    require(clock.remaining(Color::White) == 180000, "un dialogue arrête la pendule");
    clock.tick(43900, Color::White, true);
    clock.undo();
    require(clock.remaining(Color::White) == 180000 && clock.remaining(Color::Black) == 180000, "annuler rend le temps");
    GameClock brief(1, 0);
    brief.tick(0, Color::White, true);
    brief.tick(900, Color::White, true);
    brief.tick(1800, Color::White, true);
    require(brief.remaining(Color::White) == 0 && !GameClock(0, 0).on(), "le temps s'épuise");
}

void testSettings() {
    const auto directory = std::filesystem::temp_directory_path() / "switchess-reglages";
    std::filesystem::remove_all(directory);
    Settings first;
    first.load(directory.string());
    first.theme = "ocean";
    first.puzzleRating = 1432;
    first.markSolved("abc");
    first.board = "bois";
    first.pieces = "neon";
    first.setLevelStars(2, 2);
    first.beatenBots = {"leo", "mina"};
    first.trainSide = 2;
    first.botPace = {Pace::Blitz, 4, 3};
    first.hotseatPace.mode = Pace::Chess960;
    first.trainAids = {false, true, false, true, true};
    require(first.save() && first.save(), "enregistrement");
    Settings second;
    second.load(directory.string());
    require(second.botPace.mode == Pace::Blitz && second.botPace.clock == 4 && second.botPace.blitz == 3 && second.hotseatPace.mode == Pace::Chess960, "cadences relues");
    require(second.trainSide == 2 && second.trainAids == first.trainAids, "aides de l'entraînement");
    require(second.theme == "ocean" && second.puzzleRating == 1432 && second.solvedIds.count("abc") == 1 &&
            second.board == "bois" && second.pieces == "neon" && second.levelStars(2) == 2 && second.levelStars(1) == 0 && second.beatenBots.size() == 2, "relecture");
    std::filesystem::remove_all(directory);
}

}  // namespace

void testLanguages() {
    const std::string assets = std::string(SOURCE_DIR) + "/assets";
    const std::pair<const char*, const char*> codes[] = {{"fr-CA", "fr"}, {"en-US", "en"}, {"en-GB", "en"}, {"es-419", "es"}, {"zh-TW", "zh-Hant"},
        {"zh-CN", "zh-Hans"}, {"pt-BR", "pt-BR"}, {"pt", "pt"}, {"ja", "ja"}, {"sv", "en"}, {"", "en"}};
    for (const auto& [system, expected] : codes) require(std::string(matchLanguage(system).code) == expected, std::string("langue de la console : ") + system);
    setLanguage("ru", assets);
    require(plural(1, "coup", "coups") == "1 ход" && plural(3, "coup", "coups") == "3 хода" && plural(5, "coup", "coups") == "5 ходов" &&
            plural(11, "coup", "coups") == "11 ходов" && plural(21, "coup", "coups") == "21 ход", "pluriels russes");
    require(localSan("Nf3") == "Кf3" && localSan("Ke2") == "Крe2", "pièces russes");
    setLanguage("ja", assets);
    require(plural(4, "partie", "parties") == "4局", "compteur japonais");
    setLanguage("de", assets);
    require(localSan("Nf3") == "Sf3" && localSan("e8=Q") == "e8=D", "pièces allemandes");
    setLanguage("pt-BR", assets);
    require(tr("Réglages") == "Configurações" && tr("Annuler") == "Cancelar", "portugais du Brésil et son repli");
    setLanguage("fr", assets);
}

int main(int argc, char** argv) {
    try {
        setLanguage("fr", std::string(SOURCE_DIR) + "/assets");
        if (argc > 1 && std::string(argv[1]) == "lecons") {  // à part : Stockfish vérifie chaque exercice
            testCourses();
            std::cout << "Leçons vérifiées\n";
            return 0;
        }
        testSan();
        testSavedGames();
        testPgn();
        testRecord();
        testLanguages();
        testOpenings();
        testPuzzles();
        testPath();
        testBot();
        testReview();
        testPremoves();
        testPractice();
        testJoycon();
        testLiveReview();
        testChessCom();
        testOnline();
        testClock();
        testSettings();
        strong::shutdown();
    } catch (const std::exception& error) {
        std::cerr << "ÉCHEC : " << error.what() << '\n';
        return 1;
    }
    std::cout << "Tests du cœur réussis\n";
}
