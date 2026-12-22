cmake_minimum_required(VERSION 3.13)
project(SwitChess VERSION 2.4.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

find_package(PkgConfig REQUIRED)
pkg_check_modules(DEPS REQUIRED IMPORTED_TARGET sdl2 SDL2_image SDL2_ttf libcurl zlib)
find_package(Threads)

add_library(switchess-core STATIC
    src/ai.cpp src/app.cpp src/audio.cpp src/board_view.cpp src/bots.cpp src/chess.cpp src/chesscom.cpp
    src/gfx.cpp src/http_client.cpp src/input.cpp src/json.cpp src/lang.cpp src/lichess_client.cpp
    src/notation.cpp src/online.cpp src/lessons.cpp src/puzzle_path.cpp src/screen_pace.cpp src/screen_path.cpp src/openings.cpp src/puzzles.cpp src/review.cpp src/live_review.cpp src/screen_game.cpp
    src/screen_review.cpp src/screen_training.cpp src/courses.cpp src/screens_courses.cpp src/practice.cpp src/screens_practice.cpp src/strong_engine.cpp
    src/screens_chesscom.cpp src/screens_exercise.cpp src/screens_lichess.cpp src/screens_menu.cpp
    src/screens_openings.cpp src/history.cpp src/revisions.cpp src/famous_games.cpp src/screen_profile.cpp src/screens_history.cpp src/screen_rush.cpp src/screens_famous.cpp src/saved_game.cpp src/settings.cpp src/texture_packs.cpp src/updater.cpp src/screen_update.cpp src/widgets.cpp)

# Stockfish 11 (GPLv3), écrit pour C++11.
file(GLOB STOCKFISH third_party/stockfish/*.cpp third_party/stockfish/syzygy/*.cpp)
add_library(stockfish STATIC ${STOCKFISH} src/threads.cpp)  # Stockfish choisit aussi ses cœurs
set_target_properties(stockfish PROPERTIES CXX_STANDARD 11)
set_source_files_properties(src/threads.cpp PROPERTIES COMPILE_OPTIONS -std=gnu++17)
target_compile_options(stockfish PRIVATE -O3)
target_compile_definitions(stockfish PUBLIC NDEBUG IS_64BIT USE_POPCNT)
if(CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64" AND NOT CMAKE_SYSTEM_NAME STREQUAL "NintendoSwitch")
    target_compile_options(stockfish PUBLIC -mpopcnt -msse4.2)
endif()
target_link_libraries(switchess-core PUBLIC stockfish)

target_include_directories(switchess-core PUBLIC src)
target_compile_definitions(switchess-core PRIVATE SWITCHESS_VERSION="${PROJECT_VERSION}")
target_compile_options(switchess-core PRIVATE -Wall -Wextra -Wno-missing-field-initializers)

if(CMAKE_SYSTEM_NAME STREQUAL "NintendoSwitch")
    target_compile_definitions(stockfish PUBLIC CHESS_NX_SWITCH=1)
    # Bibliothèques statiques : il faut aussi leurs propres dépendances.
    target_include_directories(switchess-core PUBLIC ${DEPS_STATIC_INCLUDE_DIRS})
    target_link_directories(switchess-core PUBLIC ${DEPS_STATIC_LIBRARY_DIRS})
    target_link_libraries(switchess-core PUBLIC ${DEPS_STATIC_LIBRARIES} nx)
else()
    target_link_libraries(switchess-core PUBLIC PkgConfig::DEPS Threads::Threads)
endif()

add_executable(switchess src/main.cpp)
target_link_libraries(switchess PRIVATE switchess-core)

if(CMAKE_SYSTEM_NAME STREQUAL "NintendoSwitch")
    find_program(NACPTOOL nacptool HINTS "$ENV{DEVKITPRO}/tools/bin" REQUIRED)
    find_program(ELF2NRO elf2nro HINTS "$ENV{DEVKITPRO}/tools/bin" REQUIRED)
    file(GLOB_RECURSE ASSETS CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/assets/*")
    set(ROMFS "${CMAKE_BINARY_DIR}/romfs")
    add_custom_command(OUTPUT switchess.nro
        COMMAND ${CMAKE_COMMAND} -E remove_directory "${ROMFS}"
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_SOURCE_DIR}/assets" "${ROMFS}/assets"
        COMMAND "${NACPTOOL}" --create "SwitChess" "lucarchives" "${PROJECT_VERSION}" switchess.nacp
        COMMAND "${ELF2NRO}" "$<TARGET_FILE:switchess>" switchess.nro
                --nacp=switchess.nacp "--icon=${CMAKE_SOURCE_DIR}/assets/icon.jpg" "--romfsdir=${ROMFS}"
        DEPENDS switchess ${ASSETS} VERBATIM)
    add_custom_target(nro ALL DEPENDS switchess.nro)
else()
    file(CREATE_LINK "${CMAKE_SOURCE_DIR}/assets" "${CMAKE_BINARY_DIR}/assets" SYMBOLIC)
    enable_testing()
    foreach(NAME chess_tests core_tests lichess_tests app_tests lichess_token_tests)
        add_executable(${NAME} tests/${NAME}.cpp)
        target_link_libraries(${NAME} PRIVATE switchess-core)
        target_compile_definitions(${NAME} PRIVATE SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    endforeach()
    add_executable(bot_match tools/bot_match.cpp)
    target_link_libraries(bot_match PRIVATE switchess-core)
    add_test(NAME regles COMMAND chess_tests)
    add_test(NAME donnees-et-notation COMMAND core_tests)
    add_test(NAME lecons COMMAND core_tests lecons)
    add_test(NAME lichess COMMAND lichess_tests)
    foreach(PART langues themes jeu entrainement bots bilan etude lecons progres divers)
        add_test(NAME application-${PART} COMMAND app_tests "${CMAKE_BINARY_DIR}/captures" ${PART})
        set_tests_properties(application-${PART} PROPERTIES
                             ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")
    endforeach()
    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_Interpreter_FOUND)
        add_test(NAME lichess-jeton COMMAND "${Python3_EXECUTABLE}"
                 "${CMAKE_SOURCE_DIR}/tests/lichess_token_harness.py" "$<TARGET_FILE:lichess_token_tests>")
    endif()
endif()
