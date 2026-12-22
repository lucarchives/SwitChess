<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="logo/switchess-fond-sombre.png">
    <img src="logo/switchess-fond-clair.png" alt="SwitChess" width="420">
  </picture>
</p>

<p align="center">
  Una aplicación de ajedrez completa para Nintendo Switch, en formato homebrew.<br>
  <a href="README.md">English</a> · <a href="README.fr.md">Français</a> · <b>Español</b> · <a href="README.ru.md">Русский</a>
</p>

![Pantalla de inicio, bots y una partida](apercu/01-accueil.png)

SwitChess permite jugar, entrenar y analizar tus partidas en una Switch capaz de ejecutar homebrew. Los bots,
las lecciones, los problemas y el análisis completo funcionan sin conexión; Chess.com y Lichess necesitan Wi-Fi.

> [!NOTE]
> La compilación y las pruebas se hacen en un ordenador; se agradecen comentarios desde consolas reales. Las
> capturas de esta página muestran la interfaz en francés.

## Funciones

### Jugar

- **18 bots** de 250 a 3000 Elo, cada uno con su personaje, su repertorio de aperturas y su estilo de juego.
  Los tres Maestros juegan con Stockfish 11.
- **16 grandes jugadores**, de Morphy a Carlsen: bots que imitan sus aperturas y su estilo de juego, con 1200, 1600,
  2000 o 2600 Elo.
- **Dos jugadores en la misma consola**, con la pantalla táctil o con **un Joy-Con cada uno**. El tablero queda
  fijo o gira hacia quien mueve.
- **Un reloj para cada jugador**: 3, 5, 10, 20 o 30 minutos, o sin límite, contra los bots y entre dos.
- **Blitz**: 3 o 5 minutos cada uno, con o sin segundos añadidos por jugada. Los bots gestionan su propio tiempo.
- **Chess960**: una posición inicial al azar en cada partida, con todas las reglas del enroque.
- **En línea en Lichess**: rápidas, clásicas, por correspondencia y desafíos.
- **Reanudar más tarde**: sal de una partida y retómala en la misma jugada, incluso tras cerrar la
  aplicación. Se guarda una partida por modo: bot, dos jugadores y entrenamiento.
- **Abandonar** con −, tras confirmarlo, sin perder el análisis completo.
- **Deshacer una jugada** con X contra un bot, en el entrenamiento y entre dos.
- **Al azar**: color o bot por sorteo, que se repite en cada revancha.

![Jugar contra los grandes jugadores](apercu/14-grands-joueurs.png)
![Partida entre dos](apercu/11-a-deux.png)
![Tipo de partida, blitz y Chess960](apercu/13-modes.png)

### Entrenar

- **Entrenamiento en directo** con blancas, negras o ambas: cada jugada se valora al momento, con las jugadas
  posibles, las amenazas, las mejores jugadas y las jugadas anticipadas. Cada ayuda se puede desactivar durante la partida.
- **24 lecciones interactivas**: bases, táctica, mates, estrategia, finales y método.
- **36 lecciones de aperturas**, 18 por color, que explican cada jugada, la apertura de 16 grandes jugadores y un explorador con 3865 variantes.
- **Repaso de aperturas**: una lección jugada de memoria vuelve tras 1, 3, 7, 16 y 35 días.
- **16 partidas célebres comentadas**, para ver o adivinar jugada a jugada.
- **Contrarreloj**: todos los problemas que puedas en 3 o 5 minutos, o en supervivencia, con tres errores como máximo.
- **Problemas**: 100 niveles de dificultad creciente y 4676 posiciones sin conexión.
- **Lichess y Chess.com en línea**: problemas del día, problemas de Lichess sin límite y por tema, y 273
  ejercicios de Lichess para resolver contra Stockfish.

![Entrenamiento en directo](apercu/02-entrainement.png)
![Lecciones](apercu/03-lecons.png)
![Ejercicios y problemas de Lichess](apercu/04-lichess.png)
![Recorrido de problemas](apercu/06-problemes.png)
![Lecciones de aperturas](apercu/07-ouvertures.png)
![Partidas célebres y contrarreloj](apercu/16-celebres.png)

### Analizar

- **Análisis completo** calculado en la consola: jugadas brillantes, muy buenas jugadas, errores, ocasiones
  perdidas y errores graves, precisión por jugador y por fase, gráfica de evaluación y mejor jugada.
- **Mis errores**: los errores graves, errores y ocasiones perdidas de tus partidas se convierten en problemas, que vuelven
  unos días después hasta que los comprendas.
- **Mis partidas**: las últimas 1000 partidas terminadas, con su análisis y exportación PGN a `switch/SwitChess/pgn`.
- **Mi perfil**: Elo estimado, victorias, tablas y derrotas, precisión a lo largo del tiempo, mejores aperturas y resultados
  contra cada bot.
- **Perfiles de Chess.com**: puntuaciones y partidas de cada mes, con el análisis de la que elijas.

![Análisis de una partida](apercu/05-bilan.png)
![Perfil, partidas y errores](apercu/15-profil.png)
![Chess.com y partidas en línea](apercu/08-en-ligne.png)

### En tu idioma

Toda la aplicación, incluidas las lecciones y los bots, está disponible en **13 idiomas**: español, inglés,
francés, alemán, italiano, portugués, portugués de Brasil, neerlandés, ruso, japonés, coreano, chino
simplificado y chino tradicional. Sigue el idioma de la consola, y puedes elegir otro en **Ajustes > Idioma**.
Las jugadas se escriben con las letras de tu idioma o en notación internacional.

![Pantalla de inicio en varios idiomas](apercu/12-langues.png)

### Personalizar

9 temas, entre ellos Claro y OLED, 12 tableros y 10 juegos de piezas, además de las skins de Chess NX de la
tarjeta SD (`switch/ChessSkins`).

![Temas claro y OLED](apercu/09-themes.png)
![Temas, tableros y piezas](apercu/10-apparence.png)

## Instalación

Hace falta una Switch que ya ejecute homebrew.

1. Descarga `SwitChess-2.4.0.zip` desde la [última versión publicada](https://github.com/lucarchives/SwitChess/releases/latest), o [compílalo](#compilación).
2. Extráelo en la raíz de la tarjeta SD. La aplicación queda en `switch/switchess.nro`.
3. Abre **SwitChess** desde el Homebrew Menu.

**Actualizaciones:** desde la 2.4.0, abre Ajustes → Actualización. La aplicación busca aquí una versión nueva,
la descarga y la instala al cerrarse. Los ajustes, las partidas y el progreso se conservan.

![Actualización desde los ajustes](apercu/17-mise-a-jour.png)

Los ajustes y el progreso se guardan en `switch/SwitChess/`.

## Controles

La pantalla táctil funciona en todas partes: toca o arrastra las piezas, y toca las indicaciones de los botones.

| Acción | Mando | Joy-Con de lado |
| --- | --- | --- |
| Mover el cursor | Cruceta o palanca | Palanca |
| Confirmar | A | Botón derecho |
| Volver, cancelar | B | Botón inferior |
| Deshacer, pista o análisis | X | Botón superior |
| Girar el tablero, ver la solución | Y | Botón izquierdo |
| Jugada anterior / siguiente | L / R | SL / SR |
| Primera / última jugada | ZL / ZR | |
| Salir de la partida | + | + o − |
| Abandonar (entrenamiento: ayudas) | − | En el menú Salir |

Para jugar entre dos, abre **Dos jugadores** y elige:

- **Táctil**: se comparte la pantalla. También se puede compartir un solo mando.
- **2 Joy-Con**: separa los Joy-Con y toma uno cada uno. Solo mueve las piezas quien tiene el turno. También
  sirven dos mandos completos, y la pantalla táctil sigue activa. Si un mando se desconecta, la partida continúa
  con la pantalla táctil.

## Cuentas en línea

- **Chess.com** es de solo lectura: su
  [API pública](https://support.chess.com/en/articles/9650547-what-is-the-pubapi-and-how-do-i-use-it) no permite
  que otras aplicaciones hagan jugadas. SwitChess solo pide el nombre de usuario, nunca la contraseña.
- **Lichess**: las partidas usan la Board API oficial y un token personal con el permiso `board:play`. El token se
  guarda sin cifrar en la tarjeta SD: cierra la sesión antes de prestarla.
- Los problemas y ejercicios de Lichess no necesitan cuenta.

## Compilación

Solo hace falta Docker.

```sh
./build.sh
```

El script compila la aplicación, ejecuta las pruebas y crea `dist/switchess.nro` y el paquete para la tarjeta SD,
`dist/SwitChess-2.4.0.zip`.

| Carpeta | Contenido |
| --- | --- |
| `src/` | Código de la aplicación (C++17, SDL2) |
| `assets/` | Fuentes, imágenes, sonidos, traducciones, problemas y aperturas |
| `tests/` | Pruebas de reglas, datos, lecciones e interfaz |
| `tools/` | Scripts que generan los dibujos, los sonidos y los datos |
| `third_party/` | Stockfish 11 |
| `logo/`, `apercu/` | Logotipo y capturas |

El Elo de los bots es orientativo: se ajustó con partidas entre bots y contra un Stockfish limitado.

## Traducciones

El francés es el idioma de partida; las demás traducciones se escribieron con ayuda de una IA, y se agradecen las
correcciones de hablantes nativos. Cada idioma es un archivo, `assets/lang/<código>.tsv`: la frase francesa, una
tabulación y su traducción. `python3 tools/textes.py verifie` indica lo que falta.

## Créditos y licencia

Creado por **lucarchives**, a partir de [Chess NX v2](https://github.com/DanyBOMB/Chess-NX) de DanyBOMB (MIT).
También utiliza [Stockfish](https://github.com/official-stockfish/Stockfish), los problemas y aperturas de
[Lichess](https://database.lichess.org/), las piezas de Green Chess y las fuentes Outfit y Barlow. Consulta
[THIRD_PARTY_NOTICES](THIRD_PARTY_NOTICES).

SwitChess es software libre bajo la [GPLv3](COPYING). Si compartes el `.nro`, comparte también su código fuente.

Proyecto no oficial, sin relación con Nintendo, Chess.com ni Lichess.
