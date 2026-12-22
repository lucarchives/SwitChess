"""Sélectionne un échantillon équilibré de la base de problèmes Lichess (CC0).

usage: select_puzzles.py lichess_db_puzzle.csv assets/data/puzzles.txt
Sortie : id|fen|coups uci|classement|thèmes
"""
import collections, csv, sys

THEMES = ["mateIn1", "mateIn2", "mateIn3", "fork", "pin", "skewer",
          "discoveredAttack", "sacrifice", "deflection", "hangingPiece",
          "backRankMate", "promotion", "pawnEndgame", "rookEndgame", "endgame"]
PER_CELL = 40
count = collections.Counter()
picked = []
with open(sys.argv[1], newline="", encoding="utf-8", errors="replace") as f:
    for row in csv.DictReader(f):
        try:
            rating, rd = int(row["Rating"]), int(row["RatingDeviation"])
            pop, plays = int(row["Popularity"]), int(row["NbPlays"])
            tags = set(row["Themes"].split())
        except (TypeError, ValueError, AttributeError):
            continue  # dernière ligne tronquée
        if pop < 90 or plays < 1000 or rd > 85 or not 400 <= rating < 2800:
            continue
        moves = row["Moves"].split()
        if len(moves) % 2 or len(moves) > 12:
            continue
        band = rating // 200
        mine = [t for t in THEMES if t in tags]
        if not any(count[t, band] < PER_CELL for t in mine):
            continue
        for t in mine:
            count[t, band] += 1
        picked.append((rating, "|".join([row["PuzzleId"], row["FEN"],
                                         row["Moves"], str(rating), " ".join(mine)])))
picked.sort()
with open(sys.argv[2], "w", encoding="utf-8") as f:
    f.write("\n".join(line for _, line in picked) + "\n")
print(len(picked), "problèmes")
