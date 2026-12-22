#include "app.hpp"
#include "screens.hpp"
#include "strong_engine.hpp"
#include "widgets.hpp"

#include <algorithm>
#include <cmath>
#include <climits>

#ifdef CHESS_NX_SWITCH
#include <switch.h>
#endif

bool App::initialize(const AppPaths& paths, bool hidden, bool network, std::string& error) {
    settings.load(paths.data);
    saved.load(paths.data);
    history.load(paths.data);
    revisions.load(paths.data);
    assets_ = paths.assets;
    if (!gfx.initialize(paths.assets, hidden, error)) return false;
    applyLanguage();
    applyTheme();
    reader_.initialize();
    std::string warning;
    if (!openings.load(paths.assets + "/data/openings.tsv", warning)) toast(warning);
    if (!puzzles.load(paths.assets + "/data/puzzles.txt", warning)) toast(warning);
    skins = std::make_unique<TexturePackManager>(paths.skins, paths.data + "/skin_actif.bin");
    std::string skinError, skinWarning;
    if (!skins->initialize(skinError, skinWarning)) toast(skinError);
    else if (!skinWarning.empty()) toast(skinWarning);
    if (!audio.initialize(paths.assets, warning)) toast("Son indisponible");
    audio.setEnabled(settings.sounds);
    applySkin();
    lichess = std::make_unique<lichess::LichessClient>(paths.data + "/lichess_token.txt");
    if (network) {
        if (!http.initialize() || !lichess->initialize(warning)) toast("Réseau indisponible");
    }
    updater.initialize(paths.program, network);
    screens_.push_back(makeHomeScreen());
    transitionAt_ = SDL_GetTicks();
    return true;
}

void App::shutdown() {
    screens_.clear();
    dialog_.reset();
    http.shutdown();
    updater.shutdown();
    if (lichess) lichess->shutdown();
    strong::shutdown();
    audio.shutdown();
    reader_.shutdown();
    gfx.shutdown();
}

void App::applyLanguage() {
    setLanguage(settings.language, assets_);
    gfx.languageChanged();
}

void App::applyTheme() {
    for (const Theme& theme : themes()) {
        if (settings.theme == theme.key) gfx.setTheme(theme);
    }
}

void App::applySkin() {
    std::string error, warning;
    const BoardStyle* board = &boardStyles().front();
    for (const BoardStyle& style : boardStyles()) if (settings.board == style.key) board = &style;
    std::string pieces = pieceSets().front().key;
    for (const PieceSet& set : pieceSets()) if (settings.pieces == set.key) pieces = set.key;
    if (!gfx.applySkin(*skins, *board, pieces, error)) toast(error);
    if (audio.available()) audio.applyTexturePack(*skins, warning, error);
    if (!warning.empty()) toast(warning);
}

void App::run() {
    while (running_) {
        const Uint32 start = SDL_GetTicks();
        if (!frame(reader_.poll())) break;
        const Uint32 elapsed = SDL_GetTicks() - start;
        if (elapsed < 8) SDL_Delay(8 - elapsed);
    }
}

bool App::frame(const Input& raw) {
    now_ = SDL_GetTicks();
    if (raw.quit) running_ = false;
    http.update();
    updater.update();
    if (lichess) {
        lichess->update();
        online.process(*this);
    }
    if (dialog_) {
        updateDialog(raw);
    } else if (Screen* screen = top()) {
        Input input = raw;
        if (input.tapped) {
            const int id = hit(input.x, input.y);
            if (id != INT_MIN && id < 0) {
                input.action = static_cast<Action>(-id);
                input.player = 0;
                input.tapped = false;
            }
        }
        screen->update(*this, input);
    }
    applyPending();
    if (reader_.paired() && std::none_of(screens_.begin(), screens_.end(), [](const auto& screen) { return screen->twoPads(); })) reader_.unpair();
    if (screens_.empty()) running_ = false;
    if (!running_) return false;

    gfx.begin();
    zones_.clear();
    top()->draw(*this);
    if (dialog_) {
        zones_.clear();
        drawDialog();
    }
    if (static_cast<Sint32>(toastUntil_ - now_) > 0) {
        const float left = (toastUntil_ - now_) / 250.0F;
        const Uint8 alpha = static_cast<Uint8>(255 * std::min(1.0F, left));
        const int width = std::min(1100, gfx.textWidth(toast_, 20) + 56);
        const SDL_Rect box{(ScreenWidth - width) / 2, 24, width, 50};
        gfx.round(box, 25, withAlpha(theme().accent, alpha));
        gfx.text(toast_, ScreenWidth / 2, box.y + 13, 20, withAlpha(theme().onAccent, alpha),
                 Align::Center, false, width - 40);
    }
    const Uint32 age = now_ - transitionAt_;
    if (age < 180) {
        gfx.fill({0, 0, ScreenWidth, ScreenHeight},
                 withAlpha(theme().bottom, static_cast<Uint8>(255 - age * 255 / 180)));
    }
    gfx.present();
    return true;
}

void App::push(std::unique_ptr<Screen> screen) {
    auto shared = std::make_shared<std::unique_ptr<Screen>>(std::move(screen));
    pending_.push_back([this, shared] { screens_.push_back(std::move(*shared)); });
}

void App::pop() {
    pending_.push_back([this] {
        if (!screens_.empty()) screens_.pop_back();
        if (Screen* screen = top()) screen->resumed(*this);
    });
}

void App::replace(std::unique_ptr<Screen> screen) {
    auto shared = std::make_shared<std::unique_ptr<Screen>>(std::move(screen));
    pending_.push_back([this, shared] {
        if (!screens_.empty()) screens_.pop_back();
        screens_.push_back(std::move(*shared));
    });
}

void App::applyPending() {
    if (pending_.empty()) return;
    std::vector<std::function<void()>> operations;
    operations.swap(pending_);
    for (const auto& operation : operations) operation();
    zones_.clear();
    transitionAt_ = now_;
    // Un message de l'écran précédent ne doit pas masquer le nouveau.
    if (toastAt_ < now_) toastUntil_ = now_;
}

int App::hit(int x, int y) const {
    const SDL_Point point{x, y};
    for (auto zone = zones_.rbegin(); zone != zones_.rend(); ++zone) {
        if (SDL_PointInRect(&point, &zone->rect)) return zone->id;
    }
    return INT_MIN;
}

int App::navigate(int focus, Action direction) const {
    const Zone* from = nullptr;
    for (const Zone& zone : zones_) {
        if (zone.id == focus) from = &zone;
    }
    if (from == nullptr) {
        for (const Zone& zone : zones_) {
            if (zone.id >= 0) return zone.id;
        }
        return focus;
    }
    const bool horizontal = direction == Action::Left || direction == Action::Right;
    const int sign = direction == Action::Left || direction == Action::Up ? -1 : 1;
    int best = focus;
    long bestCost = LONG_MAX;
    for (const Zone& zone : zones_) {
        if (zone.id < 0 || zone.id == focus) continue;
        const SDL_Rect& a = from->rect;
        const SDL_Rect& b = zone.rect;
        const int forward = sign * (horizontal ? (b.x + b.w / 2) - (a.x + a.w / 2)
                                               : (b.y + b.h / 2) - (a.y + a.h / 2));
        // Écart entre les bords sur l'axe perpendiculaire : 0 si les cartes se font face.
        const int gap = horizontal
            ? std::max({b.y - (a.y + a.h), a.y - (b.y + b.h), 0})
            : std::max({b.x - (a.x + a.w), a.x - (b.x + b.w), 0});
        const int offset = std::abs(horizontal ? (b.y + b.h / 2) - (a.y + a.h / 2)
                                               : (b.x + b.w / 2) - (a.x + a.w / 2));
        if (forward <= 4) continue;
        if (horizontal && gap > 0) continue;
        const long cost = forward * 4L + gap * 12L + offset;
        if (cost < bestCost) {
            bestCost = cost;
            best = zone.id;
        }
    }
    return best;
}

void App::trackFocus(const SDL_Rect& rect) {
    if (!SDL_RectEquals(&rect, &focusRect_)) {
        focusRect_ = rect;
        focusAt_ = now_;
    }
    const float t = std::min(1.0F, (now_ - focusAt_) / 130.0F);
    focusGrow = 1.0F - (1.0F - t) * (1.0F - t);
}

void App::toast(const std::string& message) {
    toast_ = message;
    toastAt_ = SDL_GetTicks();
    toastUntil_ = toastAt_ + 3200;
}

void App::ask(const std::string& title, const std::string& message,
              std::vector<std::string> options, Choice choice, bool danger) {
    dialog_ = std::make_unique<Dialog>();
    dialog_->title = title;
    dialog_->message = message;
    dialog_->options = std::move(options);
    dialog_->choice = std::move(choice);
    dialog_->danger = danger;
    zones_.clear();
}

void App::askText(const std::string& title, const std::string& guide, const std::string& initial,
                  std::size_t maxBytes, bool secret, TextResult result) {
#ifdef CHESS_NX_SWITCH
    SwkbdConfig keyboard{};
    if (R_FAILED(swkbdCreate(&keyboard, 0))) {
        toast("Clavier indisponible");
        return;
    }
    if (secret) swkbdConfigMakePresetPassword(&keyboard);
    else swkbdConfigMakePresetDefault(&keyboard);
    swkbdConfigSetHeaderText(&keyboard, tr(title).c_str());
    swkbdConfigSetGuideText(&keyboard, tr(guide).c_str());
    if (!initial.empty()) swkbdConfigSetInitialText(&keyboard, initial.c_str());
    swkbdConfigSetStringLenMax(&keyboard, static_cast<u32>(maxBytes));
    std::vector<char> buffer(maxBytes * 4 + 1, '\0');
    const Result status = swkbdShow(&keyboard, buffer.data(), buffer.size());
    swkbdClose(&keyboard);
    if (R_SUCCEEDED(status) && buffer[0] != '\0') result(buffer.data());
    std::fill(buffer.begin(), buffer.end(), '\0');
#else
    dialog_ = std::make_unique<Dialog>();
    dialog_->title = title;
    dialog_->message = guide;
    dialog_->options = {"Annuler", "Valider"};
    dialog_->focus = 1;
    dialog_->text = true;
    dialog_->secret = secret;
    dialog_->result = std::move(result);
    reader_.beginText(initial, maxBytes);
    zones_.clear();
#endif
}

void App::updateDialog(const Input& input) {
    int chosen = -1;
    bool close = false;
    const int count = static_cast<int>(dialog_->options.size());
    if (input.pressed) {
        const int id = hit(input.x, input.y);
        if (id >= 0 && id < count) dialog_->focus = id;
    }
    if (input.tapped) {
        const int id = hit(input.x, input.y);
        if (id >= 0 && id < count) chosen = id;
        else if (id == INT_MIN) close = !dialog_->text;
    } else if (input.action == Action::Back) {
        close = true;
    } else if (input.action == Action::Confirm) {
        chosen = dialog_->focus;
    } else if (input.action == Action::Left || input.action == Action::Up) {
        dialog_->focus = (dialog_->focus + count - 1) % count;
    } else if (input.action == Action::Right || input.action == Action::Down) {
        dialog_->focus = (dialog_->focus + 1) % count;
    }
    if (chosen < 0 && !close) return;
    // Le retour peut ouvrir un autre dialogue : on libère celui-ci d'abord.
    const std::unique_ptr<Dialog> dialog = std::move(dialog_);
    zones_.clear();
    if (dialog->text) {
        std::string value = reader_.typed();
        reader_.endText();
        if (chosen == 1 && !value.empty()) dialog->result(value);
        std::fill(value.begin(), value.end(), '\0');
    } else if (chosen >= 0 && dialog->choice) {
        dialog->choice(chosen);
    }
}

void App::drawDialog() {
    const Theme& t = theme();
    gfx.fill({0, 0, ScreenWidth, ScreenHeight}, {0, 0, 0, 150});
    const int count = static_cast<int>(dialog_->options.size());
    const bool stacked = count > 2;
    const int height = 170 + (dialog_->text ? 70 : 0) + (stacked ? (count - 1) * 64 : 0) +
                       gfx.paragraphHeight(dialog_->message, 556, 20);
    const SDL_Rect box{(ScreenWidth - 620) / 2, (ScreenHeight - height) / 2, 620, height};
    gfx.shadow(box);
    gfx.round(box, 22, t.card);
    zone(box, 9999);  // un appui dans la boîte ne la ferme pas
    gfx.text(dialog_->title, box.x + 32, box.y + 26, 28, t.text, Align::Left, true, 556);
    int y = box.y + 70;
    y += gfx.paragraph(dialog_->message, box.x + 32, y, 556, 20, t.muted);
    if (dialog_->text) {
        const SDL_Rect field{box.x + 32, y + 12, 556, 52};
        gfx.ring(field, 12, 2, t.accent, t.raised);
        std::string value = reader_.typed();
        if (dialog_->secret) value = std::string(std::min<std::size_t>(value.size(), 40), '*');
        if (now_ / 500 % 2 == 0) value += "|";
        gfx.text(value, field.x + 16, field.y + 13, 22, t.text, Align::Left, false, 524);
    }
    for (int i = 0; i < count; ++i) {
        const int width = stacked ? 556 : (556 - 16 * (count - 1)) / count;
        const SDL_Rect button = stacked
            ? SDL_Rect{box.x + 32, box.y + box.h - 28 - (count - i) * 64 + 8, width, 56}
            : SDL_Rect{box.x + 32 + i * (width + 16), box.y + box.h - 84, width, 56};
        const bool focused = i == dialog_->focus;
        const SDL_Color fill = !focused ? t.raised : dialog_->danger && i == count - 1 ? Danger : t.accent;
        const SDL_Color ink = !focused ? t.text
            : dialog_->danger && i == count - 1 ? SDL_Color{255, 255, 255, 255} : t.onAccent;
        gfx.round(button, 14, fill);
        gfx.text(dialog_->options[i], button.x + button.w / 2, button.y + 15, 21, ink,
                 Align::Center, true, button.w - 24);
        zone(button, i);
    }
}
