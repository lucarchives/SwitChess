#pragma once

#include "input.hpp"

#include <cstdint>

// Boutons d'une manette Switch, y compris un Joy-Con seul tenu de côté : son stick et ses boutons
// sont alors tournés d'un quart de tour. Les boutons gardent le rôle de leur place : droite = A,
// bas = B, haut = X, gauche = Y. Séparé de libnx pour être testé sur ordinateur.
namespace joycon {

enum class Grip { Full, Left, Right };

constexpr std::uint64_t bit(int index) { return std::uint64_t{1} << index; }
constexpr std::uint64_t A = bit(0), B = bit(1), X = bit(2), Y = bit(3), L = bit(6), R = bit(7), ZL = bit(8), ZR = bit(9),
                        Plus = bit(10), Minus = bit(11), Left = bit(12), Up = bit(13), Right = bit(14), Down = bit(15),
                        StickLLeft = bit(16), StickLUp = bit(17), StickLRight = bit(18), StickLDown = bit(19),
                        StickRLeft = bit(20), StickRUp = bit(21), StickRRight = bit(22), StickRDown = bit(23),
                        LeftSL = bit(24), LeftSR = bit(25), RightSL = bit(26), RightSR = bit(27);

struct Key {
    std::uint64_t mask;
    Action action;
};

template <std::size_t N>
constexpr Action first(const Key (&keys)[N], std::uint64_t buttons) {
    for (const Key& key : keys) if (buttons & key.mask) return key.action;
    return Action::None;
}

constexpr Action button(std::uint64_t down, Grip grip) {
    constexpr Key full[] = {{A, Action::Confirm}, {B, Action::Back}, {X, Action::X}, {Y, Action::Y}, {L, Action::L}, {R, Action::R},
                            {ZL, Action::ZL}, {ZR, Action::ZR}, {Plus, Action::Plus}, {Minus, Action::Minus}};
    constexpr Key left[] = {{Down, Action::Confirm}, {Left, Action::Back}, {Right, Action::X}, {Up, Action::Y},
                            {LeftSL, Action::L}, {LeftSR, Action::R}, {Minus, Action::Plus}};
    constexpr Key right[] = {{X, Action::Confirm}, {A, Action::Back}, {Y, Action::X}, {B, Action::Y},
                             {RightSL, Action::L}, {RightSR, Action::R}, {Plus, Action::Plus}};
    return grip == Grip::Left ? first(left, down) : grip == Grip::Right ? first(right, down) : first(full, down);
}

constexpr Action direction(std::uint64_t held, Grip grip) {
    constexpr Key full[] = {{Up | StickLUp | StickRUp, Action::Up}, {Down | StickLDown | StickRDown, Action::Down},
                            {Left | StickLLeft | StickRLeft, Action::Left}, {Right | StickLRight | StickRRight, Action::Right}};
    constexpr Key left[] = {{StickLRight, Action::Up}, {StickLLeft, Action::Down}, {StickLUp, Action::Left}, {StickLDown, Action::Right}};
    constexpr Key right[] = {{StickRLeft, Action::Up}, {StickRRight, Action::Down}, {StickRDown, Action::Left}, {StickRUp, Action::Right}};
    return grip == Grip::Left ? first(left, held) : grip == Grip::Right ? first(right, held) : first(full, held);
}

}  // namespace joycon
