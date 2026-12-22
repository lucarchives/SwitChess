// Leçons : règles, tactique, mats, stratégie, finales et méthode.
// Les exercices sont contrôlés par Stockfish dans tests/core_tests.cpp.
#include "courses.hpp"

const std::vector<CourseGroup>& courseGroups() {
    static const std::vector<CourseGroup> groups = {
        {"Les bases", {
            {"valeur", "La valeur des pièces", "Facile", "Savoir ce que l'on gagne et ce que l'on perd", {
                {"Chaque pièce a une valeur : pion 1, cavalier 3, fou 3, tour 5, dame 9. Le roi n'a pas de prix : le perdre, c'est perdre la partie."},
                {"Votre cavalier attaque deux choses à la fois. Prenez celle qui vaut le plus.",
                 "6k1/8/2r3p1/4N3/8/8/5PPP/6K1 w - - 0 1", "Nxc6", "Une tour vaut 5, un pion 1 : le choix est vite fait.", "", "c6 g6"},
                {"Une pièce protégée peut coûter cher. Ici le pion d5 est défendu par le pion e6. Trouvez plutôt la pièce que personne ne défend.",
                 "6k1/5ppp/4p3/3p4/n7/8/5PPP/3Q2K1 w - - 0 1", "Qxa4", "Prendre en d5 aurait donné une dame pour un pion. Le cavalier, lui, était gratuit.", "e6d5", "d5"},
                {"Avant chaque prise, comptez : qu'est-ce que je prends, qu'est-ce qu'on me reprend ? Donner un cavalier (3) pour une tour (5) est une bonne affaire : on dit qu'on gagne la qualité.",
                 "3r2k1/5ppp/8/8/8/8/5PPP/3R2K1 w - - 0 1", nullptr, nullptr, "d1d8", "d8"},
            }},
            {"mat-pat", "Échec, mat et pat", "Facile", "Gagner, et ne pas laisser filer la victoire", {
                {"Un roi attaqué est en échec. Il y a trois réponses : fuir, bloquer, ou prendre la pièce qui attaque. Ici la tour e8 donne échec : le fou peut bloquer en e3.",
                 "4r1k1/5ppp/8/8/8/8/3B1PPP/4K3 w - - 0 1", nullptr, nullptr, "d2e3", "e1 e8"},
                {"Le cavalier donne échec. On ne peut jamais bloquer un cavalier, mais on peut le prendre.",
                 "4k3/8/8/8/8/5n2/6P1/4K3 w - - 0 1", "gxf3", "Prendre la pièce qui donne échec est souvent la meilleure réponse.", "", "f3"},
                {"Si aucune des trois réponses n'est possible, c'est échec et mat. Trouvez le mat en un coup.",
                 "6k1/5ppp/8/8/8/8/5PPP/3R2K1 w - - 0 1", "Rd8#", "Le roi est enfermé par ses propres pions : mat !"},
                {"Attention au pat : les Noirs sont au trait, ne sont pas en échec et n'ont aucun coup. La partie est nulle, malgré la dame d'avance !",
                 "7k/5Q2/6K1/8/8/8/8/8 b - - 0 1", nullptr, nullptr, "", "g8 g7 h7"},
                {"À vous : matez en un coup, sans faire pat.",
                 "7k/8/6K1/8/8/8/5Q2/8 w - - 0 1", "Qf8#", "Quand le roi adverse n'a presque plus de cases, donnez échec ou laissez-lui un coup."},
            }},
            {"speciaux", "Les coups spéciaux", "Facile", "Roque, prise en passant et promotion", {
                {"Le roque met le roi à l'abri et sort la tour, en un seul coup. Le roi avance de deux cases vers la tour. Roquez du petit côté.",
                 "r1bqk2r/pppp1ppp/2n2n2/2b1p3/2B1P3/2N2N2/PPPP1PPP/R1BQK2R w KQkq - 0 5", "O-O",
                 "Impossible si le roi ou la tour a déjà bougé, si le roi est en échec, ou s'il traverse une case attaquée."},
                {"Le pion noir vient d'avancer de deux cases, de d7 à d5, juste à côté du vôtre. Vous pouvez le prendre comme s'il n'avait avancé que d'une case.",
                 "6k1/6pp/8/3pP3/8/4K3/5PPP/8 w - d6 0 1", "exd6", "C'est la prise en passant. Elle n'est permise qu'au coup qui suit.", "", "d5 d6"},
                {"Un pion qui atteint la dernière rangée se transforme. Presque toujours, on choisit la dame.",
                 "8/P5k1/8/8/8/8/5PPP/6K1 w - - 0 1", "a8=Q", "On peut très bien avoir deux dames."},
                {"Presque toujours... Ici, une autre pièce gagne la dame noire. Laquelle ?",
                 "8/2q1P1k1/8/8/8/8/5PPP/6K1 w - - 0 1", "e8=N+", "Le nouveau cavalier donne échec au roi et attaque la dame en même temps."},
            }},
            {"debuter", "Bien débuter une partie", "Facile", "Les trois buts de l'ouverture", {
                {"Premier but : le centre. Depuis e4, d4, e5 et d5, les pièces contrôlent tout l'échiquier. Avancez le pion du roi de deux cases.",
                 nullptr, "e4", "Le pion prend le centre et ouvre le chemin au fou et à la dame.", "", "d4 e4 d5 e5"},
                {"Deuxième but : sortir les pièces. Développez un cavalier en attaquant le pion e5.",
                 "rnbqkbnr/pppp1ppp/8/4p3/4P3/8/PPPP1PPP/RNBQKBNR w KQkq - 0 2", "Nf3", "Un coup qui développe et menace en même temps : l'idéal.", "", "e5"},
                {"Continuez : placez le fou sur la diagonale qui vise f7, le point faible des Noirs.",
                 "r1bqkbnr/pppp1ppp/2n5/4p3/4P3/5N2/PPPP1PPP/RNBQKB1R w KQkq - 2 3", "Bc4", "Seul le roi noir défend f7.", "", "f7"},
                {"Troisième but : mettre le roi à l'abri en roquant tôt. Et trois pièges à éviter : jouer deux fois la même pièce sans raison, sortir la dame trop tôt, avancer trop de pions.",
                 "r1bqk2r/pppp1ppp/2n2n2/2b1p3/2B1P3/2N2N2/PPPP1PPP/R1BQ1RK1 b kq - 1 5", nullptr, nullptr, "", "g1 f1"},
            }},
        }},
        {"Tactique", {
            {"fourchette", "La fourchette", "Facile", "Une pièce, deux cibles", {
                {"Une fourchette attaque deux cibles à la fois : l'adversaire ne peut en sauver qu'une. Le cavalier en est le spécialiste. Trouvez l'échec qui attaque aussi la tour.",
                 "r3k3/8/8/3N4/8/8/5PPP/6K1 w - - 0 1", "Nc7+ Kd7 Nxa8", "Le roi doit bouger, et la tour tombe.", "", "e8 a8"},
                {"Même un pion peut le faire ! Attaquez les deux cavaliers en un coup.",
                 "6k1/5ppp/8/2n1n3/8/8/3P1PPP/6K1 w - - 0 1", "d4", "Un pion qui gagne une pièce : la fourchette la plus rentable.", "", "c5 e5"},
                {"La dame attaque dans toutes les directions. Cherchez les pièces sans défense, puis la case qui les vise toutes les deux.",
                 "r5k1/5ppp/8/8/7b/7P/4QPP1/6K1 w - - 0 1", "Qe4 Rd8 Qxh4", "Les pièces non défendues sont les cibles des fourchettes. Comptez-les à chaque coup.", "", "a8 h4"},
            }},
            {"clouage", "Le clouage", "Facile", "Immobiliser une pièce", {
                {"Le cavalier c6 est cloué : s'il bougeait, son roi serait en échec. Il ne défend donc plus vraiment, et ne peut pas s'enfuir.",
                 "r1bqk1nr/ppp2ppp/2np4/1B2p3/4P3/5N2/PPPP1PPP/RNBQK2R w KQkq - 0 4", nullptr, nullptr, "b5e8", "c6"},
                {"Clouez la dame sur son roi. Votre fou sera protégé.",
                 "4k3/8/2q5/8/P7/8/4BPPP/6K1 w - - 0 1", "Bb5 Qxb5 axb5", "La dame ne peut pas quitter la diagonale : elle est perdue.", "", "c6 e8"},
                {"Une pièce clouée ne peut pas fuir : attaquez-la une deuxième fois, de préférence avec un pion.",
                 "r3k3/pp3ppp/2n5/1B6/3P4/8/PP3PPP/6K1 w - - 0 1", "d5", "Clouer, puis attaquer la pièce clouée : la méthode à retenir.", "b5e8", "c6"},
            }},
            {"enfilade", "L'enfilade", "Moyen", "Le clouage à l'envers", {
                {"Dans une enfilade, la pièce la plus précieuse est devant. Elle doit bouger, et celle de derrière tombe. Donnez échec avec la tour.",
                 "8/8/8/q3k3/8/6P1/5PK1/7R w - - 0 1", "Rh5+ Kd4 Rxa5", "Roi et dame sur la même rangée : pensez à l'enfilade.", "", "e5 a5"},
                {"Même idée en diagonale. Le roi et la tour sont alignés.",
                 "r7/8/8/3k4/8/8/4BPK1/8 w - - 0 1", "Bf3+ Kd4 Bxa8", "Regardez toujours les pièces alignées : rangées, colonnes et diagonales.", "", "d5 a8"},
            }},
            {"decouverte", "L'attaque à la découverte", "Moyen", "Deux menaces en un seul coup", {
                {"Le cavalier cache la tour e1. S'il part, elle donne échec ! Il peut donc aller où il veut : choisissez la case qui attaque la dame.",
                 "4k3/q7/8/4N3/8/8/5PPP/4R1K1 w - - 0 1", "Nc6+ Kf8 Nxa7", "Le roi doit répondre à l'échec : la dame est perdue.", "e1e8", "a7"},
                {"Encore plus fort : l'échec double, donné par deux pièces à la fois. Seul le roi peut répondre. Commencez par sacrifier la dame !",
                 "rnb1kb1r/pp3ppp/2p5/4q3/4n3/3Q4/PPPB1PPP/2KR1BNR w kq - 0 9", "Qd8+ Kxd8 Bg5+ Kc7 Bd8#",
                 "Une victoire célèbre de Réti contre Tartakover, à Vienne en 1910."},
            }},
        }},
        {"Les mats", {
            {"couloir", "Le mat du couloir", "Facile", "Le roi prisonnier de ses pions", {
                {"Un roi derrière ses trois pions n'a pas de sortie vers le haut. Une tour ou une dame sur la dernière rangée suffit. Ici, la tour a8 défend : forcez le passage.",
                 "r5k1/5ppp/8/8/8/8/4QPPP/4R1K1 w - - 0 1", "Qe8+ Rxe8 Rxe8#", "La dame dévie la tour, et la dernière rangée s'ouvre.", "", "f7 g7 h7"},
                {"À votre tour d'être prudent : la tour noire menace d'arriver en d1. Donnez de l'air à votre roi en avançant le pion h d'une case.",
                 "3r2k1/5ppp/8/8/8/8/Q4PPP/6K1 w - - 0 1", "h3", "Le roi a maintenant une case de fuite en h2. Ce petit coup évite bien des défaites.", "d8d1", "h2"},
            }},
            {"etouffe", "Le mat à l'étouffée", "Moyen", "Le cavalier contre un roi bloqué", {
                {"Le roi noir est entouré de ses propres pièces. Seul un cavalier peut l'atteindre. Obligez la tour à lui prendre sa dernière case.",
                 "r6k/6pp/7N/8/2Q5/8/5PPP/6K1 w - - 0 1", "Qg8+ Rxg8 Nf7#", "La dame est protégée par le cavalier : le roi ne peut pas la prendre.", "", "g8 g7 h7"},
                {"La manœuvre complète, à connaître par cœur : échec, échec double, sacrifice, mat.",
                 "r6k/6pp/8/6N1/2Q5/8/5PPP/6K1 w - - 0 1", "Nf7+ Kg8 Nh6+ Kh8 Qg8+ Rxg8 Nf7#", "On l'appelle aussi le mat de Philidor."},
            }},
            {"escalier", "Les deux tours", "Facile", "Le mat de l'escalier", {
                {"Deux tours matent sans l'aide du roi : l'une barre une rangée, l'autre donne échec sur la suivante, comme on monte un escalier. Faites monter la tour a.",
                 "8/8/4k3/7R/R7/8/8/6K1 w - - 0 1", "Ra6+ Ke7 Rh7+ Ke8 Ra8#", "Si le roi s'approche d'une tour, éloignez-la de l'autre côté sur la même rangée.", "", "a5 b5 c5 d5 e5 f5 g5"},
                {"Terminez : la tour h7 tient déjà la septième rangée.",
                 "4k3/7R/8/8/8/8/8/R5K1 w - - 0 1", "Ra8#", "Mat ! Cette technique marche aussi avec une dame et une tour."},
            }},
            {"dame-roi", "Dame et roi contre roi", "Moyen", "Le mat à savoir faire les yeux fermés", {
                {"Placez la dame à un saut de cavalier du roi adverse : elle réduit sa cage sans jamais donner échec. Puis suivez-le quand il recule.",
                 "8/8/8/4k3/8/3Q4/8/K7 b - - 0 1", nullptr, nullptr, "", "e5"},
                {"Une fois le roi au bord, approchez votre propre roi. Quand ils sont face à face, la dame mate. À vous.",
                 "3k4/8/3K4/8/8/8/8/7Q w - - 0 1", "Qh8#", "Votre roi garde les trois cases de la fuite."},
                {"Dans le coin, le pat guette : la dame en c7 ferait partie nulle. Trouvez le vrai mat.",
                 "k7/8/1K6/8/8/8/8/2Q5 w - - 0 1", "Qc8#", "Avant de jouer, vérifiez toujours : si je ne donne pas échec, a-t-il encore un coup ?", "", "c7"},
            }},
        }},
        {"Stratégie", {
            {"colonnes", "Les colonnes ouvertes", "Moyen", "Donner des routes à vos tours", {
                {"Une colonne sans pion est ouverte : c'est la route des tours. Occupez la colonne d avec la tour f.",
                 "r4rk1/pp3ppp/8/8/8/8/PP3PPP/R4RK1 w - - 0 1", "Rfd1", "Le premier arrivé la contrôle. Ensuite, on peut y doubler les tours.", "", "d1 d2 d3 d4 d5 d6 d7 d8"},
                {"Le but de la colonne ouverte : entrer dans le camp adverse. Installez la tour sur la septième rangée.",
                 "6k1/pp3pp1/7p/8/8/8/PP3PPP/3R2K1 w - - 0 1", "Rd7", "En septième, la tour attaque les pions restés sur leur case et enferme le roi.", "", "a7 b7 f7 g7"},
            }},
            {"avant-poste", "Les avant-postes", "Moyen", "Une case à soi chez l'adversaire", {
                {"Un avant-poste est une case qu'aucun pion adverse ne peut plus attaquer, et qu'un de vos pions soutient. En d5, il n'y a plus de pion noir en c ou en e pour chasser votre pièce.",
                 "r1bq1rk1/pp3ppp/2np4/4p3/4P3/2N5/PPP2PPP/R2QRBK1 w - - 0 1", nullptr, nullptr, "e4d5", "d5"},
                {"Installez-y votre cavalier.",
                 "r1bq1rk1/pp3ppp/2np4/4p3/4P3/2N5/PPP2PPP/R2QRBK1 w - - 0 1", "Nd5", "Un cavalier au centre, soutenu et impossible à chasser, gêne l'adversaire pendant toute la partie.", "", "d5"},
            }},
            {"pions", "La structure de pions", "Difficile", "Les pions ne reculent jamais", {
                {"Le pion d4 est isolé : aucun pion voisin ne peut le défendre. Les pions g2 et g3 sont doublés : ils se gênent. Ce sont des cibles durables.",
                 "4k3/pp3ppp/4p3/8/3P4/6P1/PP3PP1/4K3 w - - 0 1", nullptr, nullptr, "", "d4 g2 g3"},
                {"Le pion d5 est passé : plus aucun pion adverse ne peut l'arrêter. Un pion passé doit avancer, soutenu par ses pièces.",
                 "4k3/pp3ppp/8/3P4/8/8/PP3PPP/4K3 w - - 0 1", nullptr, nullptr, "d5d8", "d5"},
                {"Trois pions contre trois, et pourtant les Blancs gagnent en créant un pion passé. Sacrifiez d'abord celui du milieu !",
                 "7k/ppp5/8/PPP5/8/8/8/7K w - - 0 1", "b6 axb6 c6 bxc6 a6", "Deux pions donnés, un pion passé que personne ne rattrape : c'est la percée.", "", "a8 b8 c8"},
            }},
            {"fous", "Bon et mauvais fou", "Moyen", "Des pions qui aident ou qui gênent", {
                {"Le fou noir et ses pions sont tous sur des cases claires : il est enfermé, c'est un mauvais fou. Vos pions sont sur des cases foncées : votre fou circule librement.",
                 "4k3/1p3p2/p1b1p1p1/3pP2p/3P3P/3B2P1/PP3P2/4K3 w - - 0 1", nullptr, nullptr, "", "c6 b7 d5 e6 f7"},
                {"La règle : placez vos pions sur la couleur opposée à celle de votre fou. Soutenez e5 en avançant le pion f sur une case foncée.",
                 "4k3/1p3p2/p1b1p1p1/3pP2p/3P3P/3B2P1/PP3P2/4K3 w - - 0 1", "f4", "Le fou d3 garde toutes ses diagonales, et la chaîne de pions tient bon."},
            }},
        }},
        {"Finales", {
            {"carre", "La règle du carré", "Facile", "Le roi rattrape-t-il le pion ?", {
                {"Tracez un carré du pion jusqu'à la dernière rangée. Si le roi adverse peut y entrer à son tour, il rattrape le pion. Ici c'est à vous : courez !",
                 "8/8/8/8/P4k2/8/8/7K w - - 0 1", "a5", "Le carré rétrécit à chaque pas du pion : le roi arrive trop tard.", "", "a4 e4 a8 e8"},
                {"Même position, mais ce sont les Noirs qui jouent. Entrez dans le carré avec le roi.",
                 "8/8/8/8/P4k2/8/8/7K b - - 0 1", "Ke5|Ke4", "Un seul coup change tout : le pion sera pris.", "", "a4 e4 a8 e8"},
            }},
            {"opposition", "L'opposition", "Moyen", "Le duel des rois", {
                {"Deux rois face à face, séparés d'une case : celui qui doit jouer est obligé de céder le passage. L'autre a l'opposition. Ici, faites perdre un temps aux Noirs avec le pion.",
                 "8/8/4k3/8/4K3/8/4P3/8 w - - 0 1", "e3", "C'est maintenant aux Noirs de céder. Votre roi passera devant le pion et le mènera à dame.", "", "e4 e6"},
                {"En défense, l'opposition sauve la partie. Les Noirs jouent : une seule case fait nulle.",
                 "4k3/8/8/4K3/4P3/8/8/8 b - - 0 1", "Ke7", "Face à face, avec les Blancs au trait : ils ne peuvent plus progresser.", "", "e5"},
            }},
            {"lucena", "La position de Lucena", "Difficile", "Gagner la finale de tours", {
                {"Votre pion est à une case de la promotion, mais votre roi lui barre la route, et dès qu'il sort la tour noire donne des échecs. La solution s'appelle construire un pont.",
                 "1K6/1P2k3/8/8/8/8/r7/3R4 w - - 0 1", nullptr, nullptr, "", "b8 b7"},
                {"Montez d'abord la tour sur la quatrième rangée. Puis sortez le roi et avancez-le jusqu'à ce que la tour puisse bloquer les échecs.",
                 "1K6/1P2k3/8/8/8/8/r7/3R4 w - - 0 1", "Rd4 Ra1 Kc7 Rc1+ Kb6 Rb1+ Kc6 Rc1+ Kb5 Rb1+ Rb4", "Le pont est construit : plus d'échecs, et le pion devient dame.", "", "d4"},
            }},
            {"philidor", "La défense de Philidor", "Difficile", "Annuler avec une tour et un pion de moins", {
                {"Vous avez les Noirs et un pion de moins. Placez la tour sur votre troisième rangée, la sixième : le roi blanc ne peut plus avancer. Si le pion avance, filez tout en bas pour donner des échecs par derrière.",
                 "4k3/R7/8/3KP3/8/8/8/1r6 b - - 0 1", "Rb6 e6 Rb1", "Le pion en e6 n'abrite plus son roi : les échecs ne s'arrêtent pas, la partie est nulle.", "", "a6 b6 c6 d6 e6 f6 g6 h6"},
            }},
        }},
        {"Méthode", {
            {"menaces", "Que veut l'adversaire ?", "Facile", "La question à se poser à chaque coup", {
                {"Avant de jouer votre idée, regardez la sienne. La dame et le fou visent f7 : les Blancs menacent mat ! Vous avez les Noirs, parez la menace.",
                 "r1bqkbnr/pppp1ppp/2n5/4p2Q/2B1P3/8/PPPP1PPP/RNB1K1NR b KQkq - 3 3", "Qe7|g6", "Le mat est paré. Attention : sortir le cavalier en f6 attaquait la dame, mais laissait le mat.", "h5f7 c4f7", "f7"},
                {"La dame recule en f3 et menace encore f7 ! Parez en développant une pièce.",
                 "r1bqkbnr/pppp1p1p/2n3p1/4p3/2B1P3/5Q2/PPPP1PPP/RNB1K1NR b KQkq - 1 4", "Nf6", "Menace parée, pièce sortie. La dame blanche s'est montrée trop tôt.", "f3f7 c4f7", "f7"},
            }},
            {"candidats", "Échecs, prises, menaces", "Moyen", "Trouver les coups forts à tous les coups", {
                {"À chaque coup, passez en revue dans cet ordre : les échecs, les prises, puis les menaces. Commencez par les échecs.",
                 "r4rk1/ppp2ppp/8/7Q/8/3B4/PPP2PPP/6K1 w - - 0 1", "Qxh7#", "Un seul échec était bon, et c'était mat : il suffisait de regarder.", "", "h7"},
                {"Cette fois le cavalier f6 garde h7, et il attaque votre dame. Pas d'échec utile : examinez les prises.",
                 "r4rk1/ppp2ppp/5n2/6BQ/8/3B4/PPP2PPP/6K1 w - - 0 1", "Bxf6 gxf6 Qxh7#", "Éliminer le défenseur : quand une pièce garde tout, c'est elle qu'il faut prendre.", "f6h7", "f6 h7"},
            }},
            {"attaque", "Attaquer le roi", "Difficile", "Le sacrifice du cadeau grec", {
                {"Une attaque réussit quand vous avez plus de pièces près du roi que l'adversaire de défenseurs. Ici, le fou d3, le cavalier f3 et la dame visent le roque, et aucun cavalier noir ne garde h7.",
                 "rnbq1rk1/pppn1ppp/4p3/3pP3/1b1P4/2NB1N2/PPP2PPP/R1BQK2R w KQ - 0 7", nullptr, nullptr, "d3h7 f3g5 d1h5", "h7"},
                {"Lancez l'attaque : le fou ouvre le roque, le cavalier arrive avec échec, puis la dame.",
                 "rnbq1rk1/pppn1ppp/4p3/3pP3/1b1P4/2NB1N2/PPP2PPP/R1BQK2R w KQ - 0 7", "Bxh7+ Kxh7 Ng5+ Kg8 Qh5", "Le mat en h7 menace, et le roi noir est presque seul. Vérifiez toujours la suite avant de sacrifier !", "", "h7"},
            }},
            {"echanges", "Savoir échanger", "Moyen", "Quand simplifier la partie", {
                {"Vous avez un cavalier d'avance. Moins il reste de pièces, plus cet avantage compte. Proposez l'échange des dames, et acceptez-le.",
                 "3q1rk1/5ppp/8/8/8/2N5/3Q1PPP/5RK1 w - - 0 1", "Qxd8", "Avec du matériel d'avance, échangez les pièces mais gardez les pions : il en faudra un pour faire une dame.", "", "d8"},
                {"Et à l'inverse : quand vous êtes en retard, évitez l'échange des pièces et échangez les pions. Sans pions, un fou ou un cavalier seul ne peut pas mater : c'est nulle.",
                 "4k3/8/8/8/8/8/8/4KB2 w - - 0 1", nullptr, nullptr, "", "f1"},
            }},
        }},
    };
    return groups;
}
