<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="logo/switchess-fond-sombre.png">
    <img src="logo/switchess-fond-clair.png" alt="SwitChess" width="420">
  </picture>
</p>

<p align="center">
  Une application d'échecs complète pour Nintendo Switch, en homebrew.<br>
  <a href="README.md">English</a> · <b>Français</b> · <a href="README.es.md">Español</a> · <a href="README.ru.md">Русский</a>
</p>

![Accueil, bots et partie](apercu/01-accueil.png)

SwitChess permet de jouer, de s'entraîner et de revoir ses parties sur une Switch qui lance des
homebrews. Les bots, les leçons, les problèmes et le bilan complet marchent hors ligne ; Chess.com et
Lichess demandent le Wi-Fi.

> [!NOTE]
> La compilation et les tests se font sur ordinateur ; vos retours sur de vraies consoles sont les
> bienvenus.

## Fonctions

### Jouer

- **18 bots** de 250 à 3000 Elo, chacun avec son personnage, son répertoire d'ouvertures et son style
  de jeu. Les trois Maîtres jouent avec Stockfish 11.
- **16 grands joueurs**, de Morphy à Carlsen : des bots qui imitent leurs ouvertures et leur style de jeu, à 1200,
  1600, 2000 ou 2600 Elo.
- **À deux sur la même console**, au tactile ou avec **un Joy-Con chacun**. Le plateau reste fixe ou se
  tourne vers le joueur au trait.
- **Une pendule par joueur** : 3, 5, 10, 20 ou 30 minutes, ou sans limite, contre les bots et à deux.
- **Blitz** : 3 ou 5 minutes chacun, avec ou sans secondes ajoutées à chaque coup. Les bots gèrent leur
  propre temps.
- **Chess960** : une position de départ tirée au sort à chaque partie, avec toutes les règles du roque.
- **En ligne sur Lichess** : rapide, classique, correspondance et défis.
- **Reprendre plus tard** : quittez une partie et retrouvez-la au même coup, même après avoir fermé
  l'application. Une partie est gardée par mode : bot, à deux et entraînement.
- **Abandonner** avec −, après confirmation, sans perdre le bilan complet.
- **Annuler un coup** avec X contre un bot, à l'entraînement et à deux.
- **Hasard** : couleur ou bot tirés au sort, à nouveau à chaque revanche.

![Jouer contre les grands joueurs](apercu/14-grands-joueurs.png)
![Partie à deux](apercu/11-a-deux.png)
![Type de partie, blitz et Chess960](apercu/13-modes.png)

### S'entraîner

- **Entraînement en direct** avec les Blancs, les Noirs ou les deux : chaque coup est jugé dès qu'il est
  joué, avec les coups possibles, les menaces, les meilleurs coups et les pré-coups. Chaque aide se coupe
  pendant la partie.
- **24 leçons interactives** : bases, tactique, mats, stratégie, finales et méthode.
- **36 leçons d'ouverture**, 18 par couleur, où chaque coup est expliqué, l'ouverture de 16 grands joueurs et un explorateur de 3 865 variantes.
- **Révision des ouvertures** : une leçon jouée de mémoire revient après 1, 3, 7, 16 puis 35 jours.
- **16 parties célèbres commentées**, à regarder ou à deviner coup par coup.
- **Contre la montre** : le plus de problèmes possible en 3 ou 5 minutes, ou en survie, avec trois erreurs au maximum.
- **Problèmes** : 100 niveaux de plus en plus difficiles et 4 676 positions hors ligne.
- **Lichess et Chess.com en ligne** : problèmes du jour, problèmes Lichess sans limite et par thème, et
  273 exercices de Lichess à résoudre contre Stockfish.

![Entraînement en direct](apercu/02-entrainement.png)
![Leçons](apercu/03-lecons.png)
![Exercices et problèmes de Lichess](apercu/04-lichess.png)
![Parcours de problèmes](apercu/06-problemes.png)
![Leçons d'ouverture](apercu/07-ouvertures.png)
![Parties célèbres et contre-la-montre](apercu/16-celebres.png)

### Revoir

- **Bilan complet** calculé sur la console : coups brillants, très bons coups, erreurs, coups manqués et
  gaffes, précision par joueur et par phase, courbe d'évaluation et meilleur coup.
- **Mes erreurs** : les gaffes, erreurs et coups manqués de vos parties deviennent des problèmes, qui reviennent quelques
  jours plus tard jusqu'à être compris.
- **Mes parties** : les 1 000 dernières parties finies, avec leur bilan et l'export PGN dans `switch/SwitChess/pgn`.
- **Mon profil** : Elo estimé, victoires, nulles et défaites, précision au fil des parties, meilleures ouvertures et résultats
  contre chaque bot.
- **Profils Chess.com** : classements et parties de chaque mois, avec le bilan de la partie de votre choix.

![Bilan de partie](apercu/05-bilan.png)
![Profil, parties et erreurs](apercu/15-profil.png)
![Chess.com et parties en ligne](apercu/08-en-ligne.png)

### Dans votre langue

Toute l'application, leçons et bots compris, existe en **13 langues** : français, anglais, allemand,
espagnol, italien, portugais, portugais du Brésil, néerlandais, russe, japonais, coréen, chinois simplifié
et chinois traditionnel. Elle suit la langue de la console, et vous pouvez en choisir une autre dans
**Réglages > Langue**. Les coups s'écrivent avec les lettres de votre langue ou en notation internationale.

![Accueil en plusieurs langues](apercu/12-langues.png)

### Personnaliser

9 thèmes, dont Clair et OLED, 12 plateaux et 10 jeux de pièces, plus les skins Chess NX de la carte SD
(`switch/ChessSkins`).

![Thèmes clair et OLED](apercu/09-themes.png)
![Thèmes, plateaux et pièces](apercu/10-apparence.png)

## Installation

Il faut une Switch qui lance déjà des homebrews.

1. Récupérez `SwitChess-2.4.0.zip` dans la [dernière Release](https://github.com/lucarchives/SwitChess/releases/latest), ou [compilez-le](#compilation).
2. Extrayez-le à la racine de la carte SD. L'application va dans `switch/switchess.nro`.
3. Ouvrez **SwitChess** depuis le Homebrew Menu.

**Mises à jour :** à partir de la 2.4.0, ouvrez Réglages → Mise à jour. L'application cherche une nouvelle Release ici,
la télécharge et l'installe à sa fermeture. Réglages, parties et progression sont conservés.

![Mise à jour depuis les réglages](apercu/17-mise-a-jour.png)

Les réglages et la progression sont enregistrés dans `switch/SwitChess/`.

## Commandes

L'écran tactile marche partout : touchez ou faites glisser les pièces, et touchez les rappels de boutons.

| Action | Manette | Joy-Con tenu de côté |
| --- | --- | --- |
| Déplacer le curseur | Croix ou stick | Stick |
| Valider | A | Bouton de droite |
| Retour, annuler | B | Bouton du bas |
| Reprendre un coup, indice ou bilan | X | Bouton du haut |
| Retourner le plateau, voir la solution | Y | Bouton de gauche |
| Coup précédent / suivant | L / R | SL / SR |
| Premier / dernier coup | ZL / ZR | |
| Quitter la partie | + | + ou − |
| Abandonner (à l'entraînement : aides) | − | Dans le menu Quitter |

Pour jouer à deux, ouvrez **À deux** et choisissez :

- **Tactile** : l'écran est partagé. Une seule manette peut aussi servir aux deux joueurs.
- **2 Joy-Con** : détachez les Joy-Con et prenez-en un chacun. Seul le joueur au trait déplace les pièces.
  Deux manettes complètes conviennent aussi, et le tactile reste actif. Si une manette se déconnecte, la
  partie continue au tactile.

## Comptes en ligne

- **Chess.com** est en lecture seule : son
  [API publique](https://support.chess.com/en/articles/9650547-what-is-the-pubapi-and-how-do-i-use-it) ne
  laisse aucune autre application jouer des coups. SwitChess demande seulement le pseudo, jamais le mot de
  passe.
- **Lichess** : les parties passent par la Board API officielle et un jeton personnel avec la permission
  `board:play`. Ce jeton est enregistré en clair sur la carte SD : déconnectez-vous avant de la prêter.
- Les problèmes et exercices de Lichess ne demandent pas de compte.

## Compilation

Seul Docker est nécessaire.

```sh
./build.sh
```

Le script compile l'application, lance les tests et produit `dist/switchess.nro` ainsi que le paquet pour
la carte SD, `dist/SwitChess-2.4.0.zip`.

| Dossier | Contenu |
| --- | --- |
| `src/` | Code de l'application (C++17, SDL2) |
| `assets/` | Polices, images, sons, traductions, problèmes et ouvertures |
| `tests/` | Tests des règles, des données, des leçons et de l'interface |
| `tools/` | Scripts qui génèrent les dessins, les sons et les données |
| `third_party/` | Stockfish 11 |
| `logo/`, `apercu/` | Logo et captures d'écran |

Les Elo des bots sont indicatifs : ils ont été réglés par des matchs entre bots et contre un Stockfish bridé.

## Traductions

Le français est la langue de départ ; les autres traductions ont été écrites avec l'aide d'une IA, et les
corrections de personnes dont c'est la langue sont les bienvenues. Chaque langue tient dans un fichier,
`assets/lang/<code>.tsv` : la phrase française, une tabulation, puis sa traduction.
`python3 tools/textes.py verifie` signale ce qui manque.

## Crédits et licence

Créé par **lucarchives**, à partir de [Chess NX v2](https://github.com/DanyBOMB/Chess-NX) de DanyBOMB (MIT).
SwitChess utilise aussi [Stockfish](https://github.com/official-stockfish/Stockfish), les problèmes et
ouvertures de [Lichess](https://database.lichess.org/), les pièces de Green Chess et les polices Outfit et
Barlow. Voir [THIRD_PARTY_NOTICES](THIRD_PARTY_NOTICES).

SwitChess est un logiciel libre sous [GPLv3](COPYING). Si vous partagez le `.nro`, partagez aussi son code
source.

Projet non officiel, sans lien avec Nintendo, Chess.com ou Lichess.
