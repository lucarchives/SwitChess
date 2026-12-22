<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="logo/switchess-fond-sombre.png">
    <img src="logo/switchess-fond-clair.png" alt="SwitChess" width="420">
  </picture>
</p>

<p align="center">
  A complete chess app for Nintendo Switch homebrew.<br>
  <b>English</b> · <a href="README.fr.md">Français</a> · <a href="README.es.md">Español</a> · <a href="README.ru.md">Русский</a>
</p>

![Home screen, bots and a game](apercu/01-accueil.png)

SwitChess lets you play, train and review your games on a homebrew-enabled Switch. Bots, lessons,
puzzles and full game reviews work offline; Chess.com and Lichess features need Wi-Fi.

> [!NOTE]
> The build and its tests run on a computer; feedback from real consoles is welcome. The screenshots
> below show the French interface.

## Features

### Play

- **18 bots** from 250 to 3000 Elo, each with a character, an opening repertoire and a playing
  style. The three Masters play with Stockfish 11.
- **16 famous players**, from Morphy to Carlsen: bots that imitate their openings and playing style, at 1200, 1600,
  2000 or 2600 Elo.
- **Two players on one console**, by touch or with **one Joy-Con each**. The board can stay fixed or
  turn towards the player to move.
- **A clock for each player**: 3, 5, 10, 20 or 30 minutes, or no limit, against bots and with two
  players.
- **Blitz**: 3 or 5 minutes each, with or without extra seconds per move. Bots manage their own time.
- **Chess960**: a random starting position for every game, with full castling rules.
- **Online on Lichess**: rapid, classical, correspondence and challenges.
- **Resume later**: leave a game and pick it up where you stopped, even after closing the app. One game is
  kept per mode: bot, two players and training.
- **Resign** with −, after a confirmation, and still get the full review.
- **Take back a move** with X against bots, in training and with two players.
- **Random** colour or random bot, drawn again for each rematch.

![Playing against famous players](apercu/14-grands-joueurs.png)
![Two-player games](apercu/11-a-deux.png)
![Game type, blitz and Chess960](apercu/13-modes.png)

### Train

- **Live training** as White, Black or both: every move is judged as you play, with legal moves,
  threats, best moves and premoves. Each aid can be switched off during the game.
- **24 interactive lessons**: basics, tactics, checkmates, strategy, endgames and method.
- **36 opening lessons**, 18 per colour, that explain every move, the opening of 16 famous players, and an explorer with 3,865 variations.
- **Opening review**: a lesson played from memory comes back after 1, 3, 7, 16 then 35 days.
- **16 famous games with comments**, to watch or to guess move by move.
- **Against the clock**: as many puzzles as you can in 3 or 5 minutes, or in survival mode, with three mistakes at most.
- **Puzzles**: 100 levels of increasing difficulty and 4,676 offline positions.
- **Lichess and Chess.com online**: daily puzzles, unlimited Lichess puzzles by theme, and
  273 Lichess practice exercises to solve against Stockfish.

![Live training](apercu/02-entrainement.png)
![Lessons](apercu/03-lecons.png)
![Lichess exercises and puzzles](apercu/04-lichess.png)
![Puzzle path](apercu/06-problemes.png)
![Opening lessons](apercu/07-ouvertures.png)
![Famous games and puzzles against the clock](apercu/16-celebres.png)

### Review

- **Full game review** on the console: brilliant moves, great moves, mistakes, missed chances and
  blunders, accuracy for each player and phase, evaluation graph and best move.
- **My mistakes**: the blunders, mistakes and missed chances of your games become puzzles, which come back a few days later
  until you have understood them.
- **My games**: the last 1,000 finished games, with their review and PGN export to `switch/SwitChess/pgn`.
- **My profile**: estimated Elo, wins, draws and losses, accuracy over time, best openings and results against each bot.
- **Chess.com profiles**: ratings and monthly game archives, with a review of any game.

![Game review](apercu/05-bilan.png)
![Profile, games and mistakes](apercu/15-profil.png)
![Chess.com and online games](apercu/08-en-ligne.png)

### In your language

The whole app, lessons and bots included, is available in **13 languages**: English, French, German,
Spanish, Italian, Portuguese, Brazilian Portuguese, Dutch, Russian, Japanese, Korean, and Simplified and
Traditional Chinese. It follows the console language, and you can pick another one in
**Settings > Language**. Moves can use local piece letters or international notation.

![Home screen in several languages](apercu/12-langues.png)

### Make it yours

9 themes, including Light and OLED black, 12 boards and 10 piece sets, plus Chess NX skins from the
SD card (`switch/ChessSkins`).

![Light and OLED themes](apercu/09-themes.png)
![Themes, boards and pieces](apercu/10-apparence.png)

## Install

You need a Switch that can already run homebrew.

1. Get `SwitChess-2.4.0.zip` from the [latest release](https://github.com/lucarchives/SwitChess/releases/latest), or [build it](#build).
2. Extract it to the root of the SD card. The app goes to `switch/switchess.nro`.
3. Open **SwitChess** from the Homebrew Menu.

**Updates:** from 2.4.0 on, open Settings → Update. The app looks for a new release here, downloads it and
installs it when it closes. Settings, games and progress are kept.

![Updating from the settings](apercu/17-mise-a-jour.png)

Settings and progress are stored in `switch/SwitChess/`.

## Controls

The touchscreen works everywhere: tap or drag pieces, and tap the button hints.

| Action | Controller | Joy-Con held sideways |
| --- | --- | --- |
| Move the cursor | D-pad or stick | Stick |
| Confirm | A | Right button |
| Back, cancel | B | Bottom button |
| Take back, hint or review | X | Top button |
| Flip the board, show the solution | Y | Left button |
| Previous / next move | L / R | SL / SR |
| First / last move | ZL / ZR | |
| Quit the game | + | + or − |
| Resign (training: aids) | − | In the Quit menu |

For two players, open **Two players** and choose:

- **Touch**: share the touchscreen. A single controller can also be shared.
- **2 Joy-Con**: detach the Joy-Con and take one each. Only the player to move controls the pieces.
  Two full controllers also work, and touch stays active. If a controller disconnects, you can keep
  playing by touch.

## Online accounts

- **Chess.com** is read-only: its
  [public API](https://support.chess.com/en/articles/9650547-what-is-the-pubapi-and-how-do-i-use-it)
  does not let other apps play moves. SwitChess only asks for a username, never a password.
- **Lichess** games use the official Board API and a personal token with the `board:play` permission.
  The token is stored unencrypted on the SD card, so sign out before lending it.
- Lichess puzzles and exercises need no account.

## Build

Docker is the only requirement.

```sh
./build.sh
```

The script compiles the app, runs the tests and writes `dist/switchess.nro` and the SD card package
`dist/SwitChess-2.4.0.zip`.

| Folder | Contents |
| --- | --- |
| `src/` | Application code (C++17, SDL2) |
| `assets/` | Fonts, images, sounds, translations, puzzles and openings |
| `tests/` | Rules, data, lesson and interface tests |
| `tools/` | Scripts that generate art, sounds and data |
| `third_party/` | Stockfish 11 |
| `logo/`, `apercu/` | Logo and screenshots |

Bot ratings are estimates, tuned with games between bots and against a limited Stockfish.

## Translations

French is the source language; the other translations were written with the help of AI, so corrections
from native speakers are welcome. Each language is one file, `assets/lang/<code>.tsv`, with the French
phrase, a tab, then its translation. `python3 tools/textes.py verifie` reports anything missing.

## Credits and license

Made by **lucarchives**, based on [Chess NX v2](https://github.com/DanyBOMB/Chess-NX) by DanyBOMB
(MIT). It also uses [Stockfish](https://github.com/official-stockfish/Stockfish),
[Lichess](https://database.lichess.org/) puzzles and openings, Green Chess pieces, and the Outfit and
Barlow fonts. See [THIRD_PARTY_NOTICES](THIRD_PARTY_NOTICES).

SwitChess is free software under the [GPLv3](COPYING). If you share the `.nro`, also share its source
code.

This unofficial project is not affiliated with Nintendo, Chess.com or Lichess.
