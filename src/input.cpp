#include "input.hpp"

#include "joycon.hpp"

#include <SDL.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>

#ifdef CHESS_NX_SWITCH
#include <switch.h>
#endif

namespace {

constexpr int TapSlop = 14;

#ifdef CHESS_NX_SWITCH
// Lecture directe par libnx : A est toujours A, sans table de correspondance SDL.
static_assert(joycon::A == HidNpadButton_A && joycon::Y == HidNpadButton_Y && joycon::L == HidNpadButton_L && joycon::ZR == HidNpadButton_ZR &&
              joycon::Plus == HidNpadButton_Plus && joycon::Minus == HidNpadButton_Minus && joycon::Left == HidNpadButton_Left &&
              joycon::Up == HidNpadButton_Up && joycon::Down == HidNpadButton_Down && joycon::StickLLeft == HidNpadButton_StickLLeft &&
              joycon::StickLUp == HidNpadButton_StickLUp && joycon::StickLDown == HidNpadButton_StickLDown &&
              joycon::StickRLeft == HidNpadButton_StickRLeft && joycon::StickRUp == HidNpadButton_StickRUp && joycon::StickRDown == HidNpadButton_StickRDown &&
              joycon::LeftSL == HidNpadButton_LeftSL && joycon::RightSR == HidNpadButton_RightSR);
PadState pads[2];

joycon::Grip gripOf(const PadState& pad) {
    const u32 style = padGetStyleSet(&pad);
    if (style & HidNpadStyleTag_NpadJoyLeft) return joycon::Grip::Left;
    if (style & HidNpadStyleTag_NpadJoyRight) return joycon::Grip::Right;
    return joycon::Grip::Full;
}
#else
Action keyAction(SDL_Keycode key) {
    switch (key) {
        case SDLK_RETURN: case SDLK_KP_ENTER: case SDLK_SPACE: return Action::Confirm;
        case SDLK_ESCAPE: case SDLK_BACKSPACE: return Action::Back;
        case SDLK_UP: return Action::Up;
        case SDLK_DOWN: return Action::Down;
        case SDLK_LEFT: return Action::Left;
        case SDLK_RIGHT: return Action::Right;
        case SDLK_x: return Action::X;
        case SDLK_y: return Action::Y;
        case SDLK_l: case SDLK_PAGEUP: return Action::L;
        case SDLK_r: case SDLK_PAGEDOWN: return Action::R;
        case SDLK_HOME: return Action::ZL;
        case SDLK_END: return Action::ZR;
        case SDLK_p: return Action::Plus;
        case SDLK_TAB: return Action::Minus;
        default: return Action::None;
    }
}

Action controllerAction(int button) {
    switch (button) {
        case SDL_CONTROLLER_BUTTON_A: return Action::Confirm;
        case SDL_CONTROLLER_BUTTON_B: return Action::Back;
        case SDL_CONTROLLER_BUTTON_X: return Action::X;
        case SDL_CONTROLLER_BUTTON_Y: return Action::Y;
        case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return Action::L;
        case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return Action::R;
        case SDL_CONTROLLER_BUTTON_START: return Action::Plus;
        case SDL_CONTROLLER_BUTTON_BACK: return Action::Minus;
        default: return Action::None;
    }
}
#endif

}  // namespace

void InputReader::initialize() {
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, "0");
#ifdef CHESS_NX_SWITCH
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    padInitializeDefault(&pads[0]);
#else
    SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER);
#endif
    SDL_StopTextInput();
}

#ifdef CHESS_NX_SWITCH
bool InputReader::ready() const {
    return paired_ && padIsConnected(&pads[0]) && !padIsHandheld(&pads[0]) && padIsConnected(&pads[1]);
}

bool InputReader::waitPads(unsigned milliseconds) {
    const Uint32 end = SDL_GetTicks() + milliseconds;
    do {
        padUpdate(&pads[0]);
        padUpdate(&pads[1]);
        if (ready()) return true;
        SDL_Delay(16);
    } while (static_cast<Sint32>(end - SDL_GetTicks()) > 0);
    return false;
}

bool InputReader::pair() {
    paired_ = true;
    padConfigureInput(2, HidNpadStyleSet_NpadStandard);
    hidSetNpadJoyHoldType(HidNpadJoyHoldType_Horizontal);
    padInitializeDefault(&pads[0]);
    padInitialize(&pads[1], HidNpadIdType_No2);
    if (!waitPads(300)) {
        // Une paire de Joy-Con compte pour une manette : la séparer.
        hidSetNpadJoyAssignmentModeSingleByDefault(HidNpadIdType_No1);
        if (!waitPads(800)) {
            HidLaControllerSupportArg request;
            hidLaCreateControllerSupportArg(&request);
            request.hdr.player_count_min = request.hdr.player_count_max = 2;
            HidLaControllerSupportResultInfo result{};
            hidLaShowControllerSupport(&result, &request);
            waitPads(800);
        }
    }
    presses_.clear();
    if (!ready()) unpair();
    return paired_;
}

void InputReader::unpair() {
    if (!paired_) return;
    paired_ = false;
    presses_.clear();
    // Rendre à la console sa paire de Joy-Con habituelle.
    hidSetNpadJoyHoldType(HidNpadJoyHoldType_Vertical);
    hidSetNpadJoyAssignmentModeDual(HidNpadIdType_No1);
    hidSetNpadJoyAssignmentModeDual(HidNpadIdType_No2);
    hidMergeSingleJoyAsDualJoy(HidNpadIdType_No1, HidNpadIdType_No2);
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    padInitializeDefault(&pads[0]);
}
#else
bool InputReader::ready() const { return paired_; }
bool InputReader::waitPads(unsigned) { return true; }
bool InputReader::pair() { return paired_ = true; }
void InputReader::unpair() { paired_ = false; }
#endif

void InputReader::shutdown() {
    unpair();
#ifndef CHESS_NX_SWITCH
    if (controller_ != nullptr) SDL_GameControllerClose(static_cast<SDL_GameController*>(controller_));
    controller_ = nullptr;
#endif
}

Action InputReader::repeat(int pad, Action held) {
    const Uint32 now = SDL_GetTicks();
    if (held != heldAction_[pad]) {
        heldAction_[pad] = held;
        nextRepeat_[pad] = now + 330;
        return held;
    }
    if (held == Action::None || static_cast<Sint32>(now - nextRepeat_[pad]) < 0) return Action::None;
    nextRepeat_[pad] = now + 85;
    return held;
}

Input InputReader::poll() {
    Input input;
    const int previousY = y_;
    bool justPressed = false;
    const auto press = [&](int x, int y) {
        x_ = startX_ = x;
        y_ = startY_ = y;
        held_ = true;
        moved_ = false;
        touching_ = true;
        justPressed = input.pressed = true;
    };
    const auto move = [&](int x, int y) {
        x_ = x;
        y_ = y;
        if (std::abs(x - startX_) > TapSlop || std::abs(y - startY_) > TapSlop) moved_ = true;
    };
    const auto release = [&] {
        if (!held_) return;
        held_ = false;
        input.released = true;
        input.tapped = !moved_;
    };
    [[maybe_unused]] const auto act = [&](Action action) {
        if (input.action == Action::None) input.action = action;
    };

    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        switch (event.type) {
            case SDL_QUIT: input.quit = true; break;
            case SDL_FINGERDOWN:
                if (!held_) press(static_cast<int>(event.tfinger.x * 1280),
                                  static_cast<int>(event.tfinger.y * 720));
                break;
            case SDL_FINGERMOTION:
                if (held_) move(static_cast<int>(event.tfinger.x * 1280),
                                static_cast<int>(event.tfinger.y * 720));
                break;
            case SDL_FINGERUP: release(); break;
#ifndef CHESS_NX_SWITCH
            case SDL_MOUSEBUTTONDOWN:
                if (event.button.button == SDL_BUTTON_LEFT) press(event.button.x, event.button.y);
                else if (event.button.button == SDL_BUTTON_RIGHT) act(Action::Back);
                break;
            case SDL_MOUSEMOTION:
                if (held_) move(event.motion.x, event.motion.y);
                break;
            case SDL_MOUSEBUTTONUP:
                if (event.button.button == SDL_BUTTON_LEFT) release();
                break;
            case SDL_MOUSEWHEEL: input.wheel += event.wheel.y; break;
            case SDL_KEYDOWN: {
                const SDL_Keycode key = event.key.keysym.sym;
                if (!typing_) {
                    const Action action = keyAction(key);
                    if (!event.key.repeat || (action >= Action::Up && action <= Action::Right)) act(action);
                } else if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
                    act(Action::Confirm);
                } else if (key == SDLK_ESCAPE) {
                    act(Action::Back);
                } else if (key == SDLK_BACKSPACE && !text_.empty()) {
                    while (text_.size() > 1 && (static_cast<unsigned char>(text_.back()) & 0xC0) == 0x80) {
                        text_.pop_back();
                    }
                    text_.pop_back();
                } else if (key == SDLK_v && (event.key.keysym.mod & (KMOD_CTRL | KMOD_GUI)) != 0) {
                    if (char* clipboard = SDL_GetClipboardText()) {
                        for (const char* c = clipboard; *c != 0 && text_.size() < maxBytes_; ++c) {
                            if (static_cast<unsigned char>(*c) >= 32) text_ += *c;
                        }
                        SDL_free(clipboard);
                    }
                }
                break;
            }
            case SDL_TEXTINPUT:
                if (typing_ && text_.size() + std::strlen(event.text.text) <= maxBytes_) {
                    text_ += event.text.text;
                }
                break;
            case SDL_CONTROLLERDEVICEADDED:
                if (controller_ == nullptr) controller_ = SDL_GameControllerOpen(event.cdevice.which);
                break;
            case SDL_CONTROLLERBUTTONDOWN: act(controllerAction(event.cbutton.button)); break;
#endif
            default: break;
        }
    }

#ifdef CHESS_NX_SWITCH
    for (int i = 0; i < (paired_ ? 2 : 1); ++i) padUpdate(&pads[i]);
    const bool both = ready();  // sinon la manette restante sert aux deux joueurs
    for (int i = 0; i < (paired_ ? 2 : 1); ++i) {
        const joycon::Grip grip = paired_ ? gripOf(pads[i]) : joycon::Grip::Full;
        const Action pressed = joycon::button(padGetButtonsDown(&pads[i]), grip);
        const Action moved = repeat(i, joycon::direction(padGetButtons(&pads[i]), grip));
        const Action action = pressed != Action::None ? pressed : moved;
        if (action != Action::None && presses_.size() < 4) presses_.push_back({action, both ? i + 1 : 0});
    }
    if (input.action == Action::None && !presses_.empty()) {
        input.action = presses_.front().action;
        input.player = presses_.front().player;
        presses_.pop_front();
    }
#else
    Action held = Action::None;
    if (auto* controller = static_cast<SDL_GameController*>(controller_)) {
        const auto button = [&](SDL_GameControllerButton b) {
            return SDL_GameControllerGetButton(controller, b) != 0;
        };
        const int x = SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_LEFTX);
        const int y = SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_LEFTY);
        if (y < -16000 || button(SDL_CONTROLLER_BUTTON_DPAD_UP)) held = Action::Up;
        else if (y > 16000 || button(SDL_CONTROLLER_BUTTON_DPAD_DOWN)) held = Action::Down;
        else if (x < -16000 || button(SDL_CONTROLLER_BUTTON_DPAD_LEFT)) held = Action::Left;
        else if (x > 16000 || button(SDL_CONTROLLER_BUTTON_DPAD_RIGHT)) held = Action::Right;
    }
    act(repeat(0, held));
#endif
    if (input.action != Action::None) touching_ = false;

    input.held = held_;
    input.touching = touching_;
    input.x = x_;
    input.y = y_;
    input.dragY = held_ && moved_ && !justPressed ? y_ - previousY : 0;
    return input;
}

void InputReader::beginText(const std::string& initial, std::size_t maxBytes) {
    text_ = initial;
    maxBytes_ = maxBytes;
    typing_ = true;
    SDL_StartTextInput();
}

void InputReader::endText() {
    std::fill(text_.begin(), text_.end(), '\0');
    text_.clear();
    typing_ = false;
    SDL_StopTextInput();
}
