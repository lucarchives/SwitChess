#include "widgets.hpp"

#include <algorithm>
#include <climits>
#include <cmath>

int Focus::update(App& app, const Input& input) {
    if (input.direction()) id = app.navigate(id, input.action);
    if (input.pressed || input.tapped) {
        const int touched = app.hit(input.x, input.y);
        if (touched >= 0) {
            id = touched;
            if (input.tapped) return id;
        }
    }
    return input.action == Action::Confirm ? id : -1;
}

SDL_Rect ScrollList::item(int index) const {
    return {view.x, view.y + index * itemHeight - static_cast<int>(offset), view.w, itemHeight - 8};
}

bool ScrollList::visible(int index) const {
    const SDL_Rect rect = item(index);
    return rect.y + rect.h > view.y && rect.y < view.y + view.h;
}

void ScrollList::ensureVisible(int count) {
    const float top = static_cast<float>(focus * itemHeight);
    offset = std::min(offset, top);
    offset = std::max(offset, top + itemHeight - 8 - view.h);
    offset = std::clamp(offset, 0.0F, std::max(0.0F, static_cast<float>(count * itemHeight - 8 - view.h)));
}

int ScrollList::update(App&, const Input& input, int count, bool keys) {
    if (count == 0) return -1;
    focus = std::clamp(focus, 0, count - 1);
    const SDL_Point point{input.x, input.y};
    const bool inside = SDL_PointInRect(&point, &view);
    if (keys && (input.action == Action::Up || input.action == Action::Down)) {
        focus = std::clamp(focus + (input.action == Action::Up ? -1 : 1), 0, count - 1);
        ensureVisible(count);
    }
    if (inside && (input.dragY != 0 || input.wheel != 0)) {
        offset -= input.dragY + input.wheel * itemHeight;
        offset = std::clamp(offset, 0.0F,
                            std::max(0.0F, static_cast<float>(count * itemHeight - 8 - view.h)));
    }
    if (inside && input.tapped) {
        const int index = (input.y - view.y + static_cast<int>(offset)) / itemHeight;
        if (index >= 0 && index < count) {
            focus = index;
            return index;
        }
    }
    return keys && input.action == Action::Confirm ? focus : -1;
}

void ScrollList::drawBar(App& app, int count) const {
    const int total = count * itemHeight - 8;
    if (total <= view.h) return;
    const int height = std::max(30, view.h * view.h / total);
    const int y = view.y + static_cast<int>((view.h - height) * offset / (total - view.h));
    app.gfx.round({view.x + view.w + 8, y, 5, height}, 2, withAlpha(app.theme().muted, 150));
}

std::optional<std::size_t> MoveList::update(App&, const Input& input, const GameRecord& record) {
    const SDL_Point point{input.x, input.y};
    if (!SDL_PointInRect(&point, &view)) return std::nullopt;
    offset = std::max(0.0F, offset - input.dragY - input.wheel * 34);
    if (!input.tapped) return std::nullopt;
    const int first = record.at(0).sideToMove == chess::Color::Black ? 1 : 0;
    const int row = (input.y - view.y - 10 + static_cast<int>(offset)) / 34;
    const int column = input.x < view.x + 66 + (view.w - 76) / 2 ? 0 : 1;
    const int ply = row * 2 + column - first + 1;
    if (row < 0 || ply < 1 || ply > static_cast<int>(record.size())) return std::nullopt;
    return static_cast<std::size_t>(ply);
}

void MoveList::draw(App& app, const GameRecord& record) {
    const Theme& t = app.theme();
    app.gfx.round(view, 16, t.card);
    const int first = record.at(0).sideToMove == chess::Color::Black ? 1 : 0;
    const int rows = (static_cast<int>(record.size()) + first + 1) / 2;
    const float limit = std::max(0.0F, static_cast<float>(rows * 34 + 20 - view.h));
    if (record.view() != lastView) {
        lastView = record.view();
        const int row = (static_cast<int>(std::max<std::size_t>(1, lastView)) - 1 + first) / 2;
        offset = std::min(offset, static_cast<float>(row * 34));
        offset = std::max(offset, static_cast<float>(row * 34 + 54 - view.h));
    }
    offset = std::clamp(offset, 0.0F, limit);
    if (record.size() == 0) {
        app.gfx.text("Les coups s'afficheront ici", view.x + view.w / 2, view.y + view.h / 2 - 12,
                     19, t.muted, Align::Center);
        return;
    }
    const SDL_Rect inner{view.x, view.y + 6, view.w, view.h - 12};
    app.gfx.clip(&inner);
    const int half = (view.w - 76) / 2;
    for (int row = 0; row < rows; ++row) {
        const int y = view.y + 10 + row * 34 - static_cast<int>(offset);
        if (y < view.y - 34 || y > view.y + view.h) continue;
        app.gfx.text(std::to_string(record.at(0).fullmoveNumber + row) + ".", view.x + 52, y + 5,
                     18, t.muted, Align::Right);
        for (int column = 0; column < 2; ++column) {
            const int ply = row * 2 + column - first + 1;
            const SDL_Rect cell{view.x + 64 + column * half, y, half - 6, 32};
            if (ply < 1) {
                app.gfx.text("...", cell.x + 12, y + 4, 19, t.muted);
                continue;
            }
            if (ply > static_cast<int>(record.size())) continue;
            const bool current = ply == static_cast<int>(record.view());
            if (current) app.gfx.round(cell, 8, t.accent);
            const char* mark = badge ? badge(static_cast<std::size_t>(ply - 1)) : nullptr;
            if (mark != nullptr) app.gfx.image(std::string("badges/") + mark, {cell.x + 8, y + 4, 24, 24});
            app.gfx.text(app.san(record.sans()[ply - 1]), cell.x + (mark != nullptr ? 40 : 12), y + 4, 19,
                         current ? t.onAccent : t.text, Align::Left, current);
        }
    }
    app.gfx.clip(nullptr);
}

void card(App& app, const SDL_Rect& rect, bool focused, int radius) {
    const Theme& t = app.theme();
    if (!focused) {
        // Liseré à peine plus clair que la carte : détache les éléments du fond.
        app.gfx.ring(rect, radius, 1, mix(t.card, t.muted, 0.22F), t.card);
        return;
    }
    app.trackFocus(rect);
    const int grow = static_cast<int>(std::lround(3 * app.focusGrow));
    const SDL_Rect outer{rect.x - grow, rect.y - grow, rect.w + 2 * grow, rect.h + 2 * grow};
    app.gfx.shadow(outer);
    app.gfx.ring(outer, radius + grow, 3, t.accent, t.raised);
}

void fittedName(App& app, const std::string& name, int x, int y, int size, int width) {
    int fitted = size;
    while (fitted > 15 && app.gfx.textWidth(name, fitted, true) > width) --fitted;
    app.gfx.text(name, x, y + (size - fitted) * 6 / 10, fitted, app.theme().text, Align::Left, true);
}

void header(App& app, const std::string& title, const std::string& subtitle) {
    const Theme& t = app.theme();
    app.gfx.round({40, 34, 6, 44}, 3, t.accent);
    const int width = app.gfx.text(title, 62, 31, 38, t.text, Align::Left, true);
    app.gfx.text(subtitle, 62 + width + 20, 47, 21, t.muted, Align::Left, false, 1180 - width);
}

void sideButton(App& app, const SDL_Rect& rect, int side, bool on, bool focused) {
    static const char* names[3] = {"Blancs", "Noirs", "Hasard"};
    static const char* icons[3] = {"blancs", "noirs", "hasard"};
    const Theme& t = app.theme();
    app.gfx.round(rect, 14, on ? t.accent : t.raised);
    if (focused) card(app, rect, true, 14);
    // L'icône et le mot restent centrés ensemble ; le mot le plus long fixe la taille des trois.
    const int icon = 32, gap = 7;
    int size = 19;
    for (const char* name : names) {
        while (size > 12 && icon + gap + app.gfx.textWidth(name, size, true) > rect.w - 14) --size;
    }
    const int x = rect.x + (rect.w - icon - gap - app.gfx.textWidth(names[side], size, true)) / 2;
    app.gfx.image(std::string("entrainement/") + icons[side] + "-petit", {x, rect.y + (rect.h - icon) / 2, icon, icon});
    app.gfx.text(names[side], x + icon + gap, rect.y + rect.h / 2 - size * 5 / 8, size, focused ? (on ? t.accent : t.text) : on ? t.onAccent : t.text, Align::Left, true);
}

void sideIcon(App& app, chess::Color color, const SDL_Rect& rect) {
    app.gfx.image(std::string("entrainement/") + (color == chess::Color::White ? "blancs" : "noirs") + (rect.w < 50 ? "-petit" : ""), rect);
}

void button(App& app, const SDL_Rect& rect, const std::string& label, bool focused, bool primary) {
    const Theme& t = app.theme();
    if (primary) {
        if (focused) card(app, rect, true, 14);
        app.gfx.round(focused ? SDL_Rect{rect.x + 3, rect.y + 3, rect.w - 6, rect.h - 6} : rect,
                      focused ? 11 : 14, focused ? t.accent : withAlpha(t.accent, 200));
    } else {
        card(app, rect, focused, 14);
    }
    app.gfx.text(label, rect.x + rect.w / 2, rect.y + rect.h / 2 - 13, 21,
                 primary ? t.onAccent : t.text, Align::Center, true, rect.w - 20);
}

namespace {

const char* glyphOf(Action action) {
    switch (action) {
        case Action::Confirm: return "A";
        case Action::Back: return "B";
        case Action::X: return "X";
        case Action::Y: return "Y";
        case Action::L: return "L";
        case Action::R: return "R";
        case Action::ZL: return "ZL";
        case Action::ZR: return "ZR";
        case Action::Plus: return "+";
        case Action::Minus: return "-";
        default: return "?";
    }
}

int hintWidth(App& app, const Hint& hint, int size) {
    const int text = hint.second.empty() ? 0 : app.gfx.textWidth(hint.second, size) + 10;
    return 42 + text;
}

void drawHint(App& app, const Hint& hint, int x, int y, int size) {
    const Theme& t = app.theme();
    const SDL_Rect rect{x, y, hintWidth(app, hint, size), 34};
    app.gfx.round(rect, 17, t.card);
    app.gfx.circle(x + 17, y + 17, 13, t.raised);
    const std::string glyph = glyphOf(hint.first);
    app.gfx.text(glyph, x + 17, y + (glyph.size() > 1 ? 9 : 7), glyph.size() > 1 ? 13 : 16,
                 t.accent, Align::Center, true);
    app.gfx.text(hint.second, x + 36, y + 6 + (17 - size) * 6 / 10, size, t.text);
    // Zone élargie : plus facile à toucher sur l'écran de la console.
    app.actionZone({rect.x - 3, rect.y - 4, rect.w + 6, rect.h + 8}, hint.first);
}

// Place les rappels ligne par ligne ; renvoie le nombre de lignes.
int place(App& app, const SDL_Rect& area, const std::vector<Hint>& items, int size, bool draw) {
    int x = area.x, row = 0;
    for (const Hint& hint : items) {
        const int width = hintWidth(app, hint, size);
        if (x + width > area.x + area.w && x > area.x) {
            x = area.x;
            ++row;
        }
        if (draw) drawHint(app, hint, x, area.y + row * 42, size);
        x += width + 8;
    }
    return row + 1;
}

}  // namespace

// Les langues bavardes prennent des lettres plus petites plutôt qu'une ligne de trop.
void hints(App& app, const SDL_Rect& area, const std::vector<Hint>& items) {
    int size = 17;
    while (size > 12 && place(app, area, items, size, false) > 2) --size;
    place(app, area, items, size, true);
}

void footer(App& app, const std::vector<Hint>& items) {
    const auto total = [&](int size) {
        int width = -10;
        for (const Hint& hint : items) width += hintWidth(app, hint, size) + 10;
        return width;
    };
    int size = 17;
    while (size > 12 && total(size) > ScreenWidth - 80) --size;
    int x = ScreenWidth - 40 - total(size);
    for (const Hint& hint : items) {
        drawHint(app, hint, x, 670, size);
        x += hintWidth(app, hint, size) + 10;
    }
}

void playerCard(App& app, const SDL_Rect& rect, const PlayerInfo& player,
                const chess::Position& position) {
    const Theme& t = app.theme();
    app.gfx.round(rect, 16, player.active ? t.raised : t.card);
    if (player.active) app.gfx.round({rect.x, rect.y + 16, 5, rect.h - 32}, 2, t.accent);
    if (player.bot.empty()) {
        sideIcon(app, player.color, {rect.x + 16, rect.y + rect.h / 2 - 28, 56, 56});
    } else {
        app.gfx.portrait(player.bot, {rect.x + 16, rect.y + rect.h / 2 - 28, 56, 56}, 16);
    }
    int right = rect.x + rect.w - 18;
    if (!player.clock.empty()) {
        right -= app.gfx.text(player.clock, right, rect.y + rect.h / 2 - 18, 30,
                              player.hurry ? inkOf(t, Danger) : player.active ? t.accent : t.muted, Align::Right, true) + 16;
    }

    // Pièces capturées et avance matérielle.
    static const int initial[7] = {0, 8, 2, 2, 2, 1, 1};
    static const int value[7] = {0, 1, 3, 3, 5, 9, 0};
    int count[2][7]{};
    int balance = 0;
    for (const chess::Piece& piece : position.squares) {
        const int type = static_cast<int>(piece.type);
        ++count[static_cast<int>(piece.color)][type];
        balance += piece.color == player.color ? value[type] : -value[type];
    }
    bool second = !player.detail.empty() || balance > 0;
    const int foe = player.color == chess::Color::White ? 1 : 0;
    for (int type = 1; type <= 5; ++type) second = second || count[foe][type] < initial[type];
    app.gfx.text(player.name, rect.x + 84, rect.y + (second ? 11 : 24), 22, t.text, Align::Left, true,
                 right - rect.x - 84);
    int x = rect.x + 84;
    if (!player.detail.empty()) {
        x += app.gfx.text(player.detail, x, rect.y + 41, 17, t.muted, Align::Left, false,
                          right - x) + 12;
    }
    const chess::Color enemy = player.color == chess::Color::White ? chess::Color::Black : chess::Color::White;
    for (int type = 5; type >= 1; --type) {
        const int missing = initial[type] - count[static_cast<int>(enemy)][type];
        for (int i = 0; i < missing && x < right - 60; ++i) {
            app.gfx.piece({static_cast<chess::PieceType>(type), enemy}, {x, rect.y + 40, 24, 24});
            x += type == 1 ? 11 : 15;
        }
        if (missing > 0) x += 7;
    }
    if (balance > 0 && x < right - 30) {
        app.gfx.text("+" + std::to_string(balance), x + 6, rect.y + 41, 17, t.accent, Align::Left, true);
    }
}

void evalBar(App& app, double& shown, double target, bool flipped) {
    shown += (target - shown) * 0.18;
    const SDL_Rect bar{8, 32, 16, 656};
    const int white = static_cast<int>(bar.h * shown / 100);
    app.gfx.fill(bar, {46, 48, 52, 255});
    app.gfx.fill(flipped ? SDL_Rect{bar.x, bar.y, bar.w, white} : SDL_Rect{bar.x, bar.y + bar.h - white, bar.w, white}, {240, 241, 242, 255});
    app.gfx.fill({bar.x, bar.y + bar.h / 2, bar.w, 2}, app.theme().accent);
}

void scoreTag(App& app, const SDL_Rect& rect, const std::string& score, bool whiteBetter) {
    constexpr SDL_Color light{244, 245, 246, 255}, dark{26, 28, 32, 255};
    app.gfx.round(rect, 10, whiteBetter ? light : dark);
    app.gfx.text(score, rect.x + rect.w / 2, rect.y + rect.h / 2 - 12, 20, whiteBetter ? dark : light, Align::Center, true);
}

void speech(App& app, const SDL_Rect& rect, const std::string& text) {
    const Theme& t = app.theme();
    app.gfx.round(rect, 16, t.raised);
    // Pointe vers le portrait, au-dessus.
    for (int i = 0; i < 10; ++i) app.gfx.fill({rect.x + 44 - i, rect.y - 10 + i, 1 + 2 * i, 1}, t.raised);
    app.gfx.text(text, rect.x + 20, rect.y + rect.h / 2 - 12, 19, t.text, Align::Left, false, rect.w - 40);
}

const Opening* openingOf(const App& app, const GameRecord& record) {
    if (record.keyAt(0) != chess::positionKey(chess::initialPosition())) return nullptr;
    for (std::size_t ply = std::min<std::size_t>(record.view(), 40); ply > 0; --ply) {
        if (const Opening* opening = app.openings.find(record.at(ply))) return opening;
    }
    return nullptr;
}

std::string openingLabel(const App& app, const GameRecord& record) {
    const Opening* opening = openingOf(app, record);
    return opening == nullptr ? std::string{} : opening->eco + "  " + openingName(opening->name);
}

std::string endText(const chess::GameStatus& status) {
    switch (status.reason) {
        case chess::EndReason::Checkmate:
            return status.result == chess::Result::WhiteWins
                ? "Échec et mat, les Blancs gagnent" : "Échec et mat, les Noirs gagnent";
        case chess::EndReason::Stalemate: return "Pat, partie nulle";
        case chess::EndReason::Material: return "Nulle, matériel insuffisant";
        case chess::EndReason::FiftyMoves: return "Nulle, règle des 50 coups";
        case chess::EndReason::Repetition: return "Nulle, triple répétition";
        case chess::EndReason::Time:
            if (status.result == chess::Result::Draw) return "Nulle au temps, matériel insuffisant";
            return status.result == chess::Result::WhiteWins
                ? "Temps écoulé, les Blancs gagnent" : "Temps écoulé, les Noirs gagnent";
        case chess::EndReason::Resignation:
            return status.result == chess::Result::WhiteWins
                ? "Abandon, les Blancs gagnent" : "Abandon, les Noirs gagnent";
        case chess::EndReason::None: break;
    }
    return {};
}

bool browse(GameRecord& record, Action action) {
    switch (action) {
        case Action::L: record.previous(); return true;
        case Action::R: record.next(); return true;
        case Action::ZL: record.goTo(0); return true;
        case Action::ZR: record.goTo(record.size()); return true;
        default: return false;
    }
}

std::string levelText(int rating) {
    if (rating < 800) return "Débutant";
    if (rating < 1200) return "Amateur";
    if (rating < 1600) return "Joueur de club";
    if (rating < 2000) return "Confirmé";
    if (rating < 2400) return "Expert";
    return "Maître";
}
