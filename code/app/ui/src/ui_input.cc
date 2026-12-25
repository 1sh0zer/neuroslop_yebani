// SPDX-License-Identifier: GPL-3.0-or-later
#include <wh/ui/ui_input.hh>

#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_keycode.h>
#include <SDL3/SDL_mouse.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <ranges>
#include <utility>

namespace wh::ui {

namespace {

Modifiers modifiers(const sdl::Modifiers& held) { return {.shift = held.shift, .ctrl = held.ctrl, .alt = held.alt}; }

// Without Num Lock, the keypad's keys are the ones printed under its digits.
std::optional<Key> keypad_key(SDL_Keycode keycode) {
    switch (keycode) {
    case SDLK_KP_8:
        return Key::UP;
    case SDLK_KP_2:
        return Key::DOWN;
    case SDLK_KP_4:
        return Key::LEFT;
    case SDLK_KP_6:
        return Key::RIGHT;
    case SDLK_KP_7:
        return Key::HOME;
    case SDLK_KP_1:
        return Key::END;
    case SDLK_KP_9:
        return Key::PAGE_UP;
    case SDLK_KP_3:
        return Key::PAGE_DOWN;
    case SDLK_KP_PERIOD:
        return Key::DELETE;
    default:
        return std::nullopt;
    }
}

std::optional<Key> key_of(const sdl::KeyChanged& changed) {
    switch (changed.layout_key) {
    case SDLK_UP:
        return Key::UP;
    case SDLK_DOWN:
        return Key::DOWN;
    case SDLK_LEFT:
        return Key::LEFT;
    case SDLK_RIGHT:
        return Key::RIGHT;
    case SDLK_HOME:
        return Key::HOME;
    case SDLK_END:
        return Key::END;
    case SDLK_PAGEUP:
        return Key::PAGE_UP;
    case SDLK_PAGEDOWN:
        return Key::PAGE_DOWN;
    case SDLK_RETURN:
    case SDLK_KP_ENTER:
        return Key::RETURN;
    case SDLK_TAB:
        return Key::TAB;
    case SDLK_SPACE:
        return Key::SPACE;
    case SDLK_BACKSPACE:
        return Key::BACKSPACE;
    case SDLK_DELETE:
        return Key::DELETE;
    case SDLK_ESCAPE:
        return Key::ESCAPE;
    case SDLK_A:
        return Key::A;
    case SDLK_C:
        return Key::C;
    case SDLK_V:
        return Key::V;
    case SDLK_X:
        return Key::X;
    case SDLK_Q:
        return Key::Q;
    case SDLK_E:
        return Key::E;
    case SDLK_F5:
        return Key::F5;
    case SDLK_F6:
        return Key::F6;
    case SDLK_F7:
        return Key::F7;
    default:
        break;
    }

    if (changed.modifiers.num_lock) {
        return std::nullopt;
    }

    return keypad_key(changed.layout_key);
}

std::optional<PointerButton> pointer_button(std::uint8_t button) {
    switch (button) {
    case SDL_BUTTON_LEFT:
        return PointerButton::LEFT;
    case SDL_BUTTON_RIGHT:
        return PointerButton::RIGHT;
    case SDL_BUTTON_MIDDLE:
        return PointerButton::MIDDLE;
    case SDL_BUTTON_X1:
        return PointerButton::BACK;
    case SDL_BUTTON_X2:
        return PointerButton::FORWARD;
    default:
        return std::nullopt;
    }
}

std::optional<UIAction> action_of(SDL_GamepadButton button) {
    switch (button) {
    case SDL_GAMEPAD_BUTTON_DPAD_UP:
        return UIAction::UP;
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN:
        return UIAction::DOWN;
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT:
        return UIAction::LEFT;
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:
        return UIAction::RIGHT;
    case SDL_GAMEPAD_BUTTON_SOUTH:
        return UIAction::ACCEPT;
    case SDL_GAMEPAD_BUTTON_EAST:
        return UIAction::BACK;
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER:
        return UIAction::PREVIOUS_TAB;
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER:
        return UIAction::NEXT_TAB;
    case SDL_GAMEPAD_BUTTON_NORTH:
        return UIAction::EXTRA;
    case SDL_GAMEPAD_BUTTON_WEST:
        return UIAction::ALTERNATE;
    case SDL_GAMEPAD_BUTTON_START:
        return UIAction::MENU;
    default:
        return std::nullopt;
    }
}

// Only a direction repeats. Every action is named, so one added to UIAction
// says here whether it repeats.
bool direction(UIAction action) {
    switch (action) {
    case UIAction::UP:
    case UIAction::DOWN:
    case UIAction::LEFT:
    case UIAction::RIGHT:
        return true;
    case UIAction::ACCEPT:
    case UIAction::BACK:
    case UIAction::PREVIOUS_TAB:
    case UIAction::NEXT_TAB:
    case UIAction::PREVIOUS_SECTION:
    case UIAction::NEXT_SECTION:
    case UIAction::EXTRA:
    case UIAction::ALTERNATE:
    case UIAction::MENU:
    case UIAction::PREVIOUS_VALUE:
    case UIAction::NEXT_VALUE:
        return false;
    }

    return false;
}

void append(std::vector<Event>& to, const std::vector<Event>& events) {
    std::ranges::copy(events, std::back_inserter(to));
}

}  // namespace

std::vector<Event> UIInput::apply(const sdl::KeyChanged& changed) {
    const auto key = key_of(changed);
    if (!key) {
        return {};
    }

    return {KeyChanged{
        .key = *key, .down = changed.down, .repeat = changed.repeat, .modifiers = modifiers(changed.modifiers)}};
}

std::vector<Event> UIInput::apply(const sdl::TextTyped& typed) { return {TextTyped{.text = typed.text}}; }

std::vector<Event> UIInput::apply(const sdl::MouseButtonChanged& changed) {
    const auto button = pointer_button(changed.button);
    if (!button) {
        return {};
    }

    return {PointerButtonChanged{.button = *button,
                                 .down = changed.down,
                                 .x = changed.x,
                                 .y = changed.y,
                                 .modifiers = modifiers(changed.modifiers)}};
}

std::vector<Event> UIInput::apply(const sdl::MouseMoved& moved) {
    return {PointerMoved{.x = moved.x, .y = moved.y, .modifiers = modifiers(moved.modifiers)}};
}

std::vector<Event> UIInput::apply(const sdl::MouseWheel& turned) {
    return {PointerWheel{.x = turned.x, .y = turned.y, .modifiers = modifiers(turned.modifiers)}};
}

std::vector<Event> UIInput::apply(const sdl::MouseLeft& /*left*/) { return {PointerLeft{}}; }

namespace {

float distance(float x1, float y1, float x2, float y2) { return std::hypot(x2 - x1, y2 - y1); }

}  // namespace

std::vector<Event> UIInput::apply(const sdl::FingerDown& down) {
    // Where no menu is up the match's touch overlay owns the fingers, and
    // the pointer hears nothing of them.
    if (!menu_active_) {
        return {};
    }

    touches_[down.finger_id] = {.x = down.x, .y = down.y, .start_x = down.x, .start_y = down.y, .down_ms = down.time_ms};
    if (!primary_) {
        primary_ = down.finger_id;
        return {PointerMoved{.x = down.x, .y = down.y},
                PointerButtonChanged{.button = PointerButton::LEFT, .down = true, .x = down.x, .y = down.y}};
    }

    if (!secondary_ && primary_ && *primary_ != down.finger_id) {
        secondary_ = down.finger_id;
        const Finger& first = touches_.at(*primary_);
        pinch_last_ = distance(first.x, first.y, down.x, down.y);
        pinch_base_ = pinch_last_;
        pinching_ = false;
    }

    return {};
}

std::vector<Event> UIInput::apply(const sdl::FingerMoved& moved) {
    if (!menu_active_) {
        return {};
    }

    const auto found = touches_.find(moved.finger_id);
    if (found == touches_.end()) {
        return {};
    }

    found->second.x = moved.x;
    found->second.y = moved.y;

    // Two fingers: spreading and closing is the wheel, and neither finger
    // drags the pointer while it lasts.
    if (secondary_ && primary_ && touches_.contains(*primary_) && touches_.contains(*secondary_) &&
        (moved.finger_id == *primary_ || moved.finger_id == *secondary_)) {
        const Finger& first = touches_.at(*primary_);
        const Finger& second = touches_.at(*secondary_);
        const float now = distance(first.x, first.y, second.x, second.y);
        const float delta = now - pinch_last_;
        pinch_last_ = now;
        // Until the fingers have plainly spread or closed, the second may
        // only be resting or tapping: the first still aims, unsaid.
        if (!pinching_) {
            if (std::abs(now - pinch_base_) <= slop()) {
                return {PointerMoved{.x = first.x, .y = first.y}};
            }

            pinching_ = true;
        }
        // Away from the user is spread fingers, as the wheel turns away.
        return {PointerWheel{.y = delta / notch()}};
    }

    if (!primary_ || moved.finger_id != *primary_) {
        return {};
    }

    std::vector<Event> events{PointerMoved{.x = moved.x, .y = moved.y}};
    // In a menu a drag scrolls the page under the finger as it drags what
    // is there; in a match it aims and must not zoom.
    if (menu_active_) {
        drag_wheel_ += moved.dy;
        if (std::abs(drag_wheel_) >= slop()) {
            events.push_back(PointerWheel{.y = -drag_wheel_ / notch()});
            drag_wheel_ = 0.0F;
        }
    }

    return events;
}

std::vector<Event> UIInput::apply(const sdl::FingerUp& up) { return lift_finger(up.finger_id); }

std::vector<Event> UIInput::apply(const sdl::FingerCanceled& canceled) { return lift_finger(canceled.finger_id); }

std::vector<Event> UIInput::lift_finger(std::int64_t finger_id) {
    if (!menu_active_) {
        return {};
    }

    const auto found = touches_.find(finger_id);
    if (found == touches_.end()) {
        return {};
    }

    const Finger lifted = found->second;
    touches_.erase(found);
    if (secondary_ && *secondary_ == finger_id) {
        secondary_.reset();
        pinching_ = false;
    }

    if (!primary_ || *primary_ != finger_id) {
        return {};
    }

    primary_.reset();
    drag_wheel_ = 0.0F;
    std::vector<Event> events;
    if (lifted.long_pressed) {
        events.push_back(PointerButtonChanged{
            .button = PointerButton::RIGHT, .down = false, .x = lifted.x, .y = lifted.y});
    }

    events.push_back(
        PointerButtonChanged{.button = PointerButton::LEFT, .down = false, .x = lifted.x, .y = lifted.y});
    // The finger still down is the pointer now, without a press of its own:
    // where it is, no button.
    if (!touches_.empty()) {
        primary_ = touches_.begin()->first;
        if (secondary_ && *secondary_ == *primary_) {
            secondary_.reset();
        }

        const Finger& next = touches_.begin()->second;
        events.push_back(PointerMoved{.x = next.x, .y = next.y});
    }

    return events;
}

std::optional<Event> UIInput::touch_timeout(std::uint64_t now) {
    if (!menu_active_ || !primary_) {
        return std::nullopt;
    }

    Finger& finger = touches_.at(*primary_);
    if (finger.long_pressed || now < finger.down_ms + LONG_PRESS_MS ||
        distance(finger.x, finger.y, finger.start_x, finger.start_y) >= slop()) {
        return std::nullopt;
    }

    finger.long_pressed = true;
    return PointerButtonChanged{.button = PointerButton::RIGHT, .down = true, .x = finger.x, .y = finger.y};
}

void UIInput::set_touch(bool held, float density) {
    menu_active_ = held;
    if (!held) {
        // A menu closing under a resting finger leaves the match's overlay
        // with it: forget the pointer's fingers, so no release is owed.
        touches_.clear();
        primary_.reset();
        secondary_.reset();
        pinching_ = false;
        drag_wheel_ = 0.0F;
    }
    if (density > 0.0F) {
        density_ = density;
    }
}

std::vector<Event> UIInput::apply(const sdl::GamepadButtonChanged& changed) {
    const auto action = action_of(changed.button);
    if (!action || changed.gamepad >= GAMEPADS) {
        return {};
    }

    return hold(*action, changed.gamepad, changed.down);
}

std::vector<Event> UIInput::apply(const sdl::GamepadAxisMoved& moved) {
    if (moved.gamepad >= GAMEPADS) {
        return {};
    }

    switch (moved.axis) {
    case SDL_GAMEPAD_AXIS_LEFTX:
        return stick(moved.gamepad, UIAction::LEFT, UIAction::RIGHT, moved.value);
    case SDL_GAMEPAD_AXIS_LEFTY:
        return stick(moved.gamepad, UIAction::UP, UIAction::DOWN, moved.value);
    case SDL_GAMEPAD_AXIS_RIGHTX:
        return stick(moved.gamepad, UIAction::PREVIOUS_VALUE, UIAction::NEXT_VALUE, moved.value);
    case SDL_GAMEPAD_AXIS_LEFT_TRIGGER:
        return trigger(moved.gamepad, UIAction::PREVIOUS_SECTION, moved.value);
    case SDL_GAMEPAD_AXIS_RIGHT_TRIGGER:
        return trigger(moved.gamepad, UIAction::NEXT_SECTION, moved.value);
    default:
        return {};
    }
}

std::vector<Event> UIInput::apply(const sdl::GamepadConnected& connected) {
    if (connected.connected || connected.gamepad >= GAMEPADS) {
        return {};
    }

    std::vector<Event> events;
    for (const UIAction action : holders_ | std::views::keys) {
        append(events, hold(action, connected.gamepad, false));
        append(events, hold(action, GAMEPADS + connected.gamepad, false));
    }

    return events;
}

std::optional<ActionChanged> UIInput::repeat(std::uint64_t now) {
    if (!repeating_) {
        return std::nullopt;
    }

    if (!next_repeat_) {
        next_repeat_ = now + REPEAT_DELAY;
        return std::nullopt;
    }

    if (now < *next_repeat_) {
        return std::nullopt;
    }

    // One at a time, so a slow frame doesn't skip over buttons.
    next_repeat_ = now + REPEAT_INTERVAL;
    return ActionChanged{.action = *repeating_, .down = true};
}

void UIInput::stop_repeat() {
    repeating_.reset();
    next_repeat_.reset();
}

std::vector<Event> UIInput::hold(UIAction action, std::size_t holder, bool down) {
    std::bitset<HOLDERS>& holders = holders_[action];
    const bool was_down = holders.any();
    holders.set(holder, down);
    const bool is_down = holders.any();
    if (was_down == is_down) {
        return {};
    }

    if (is_down) {
        if (direction(action)) {
            repeating_ = action;
            next_repeat_.reset();
        }

        return {ActionChanged{.action = action, .down = true}};
    }

    if (repeating_ == action) {
        stop_repeat();
    }

    return {ActionChanged{.action = action, .down = false}};
}

std::vector<Event> UIInput::stick(std::uint8_t gamepad, UIAction negative, UIAction positive, std::int16_t value) {
    const std::size_t holder = GAMEPADS + gamepad;
    const std::array<std::pair<UIAction, bool>, 2> wanted{
        {{negative, value <= -STICK_THRESHOLD}, {positive, value >= STICK_THRESHOLD}}};
    // Let go first, so a stick swung across goes up on one side before down
    // on the other.
    std::vector<Event> events;
    for (const auto& [action, down] : wanted) {
        if (!down) {
            append(events, hold(action, holder, false));
        }
    }

    for (const auto& [action, down] : wanted) {
        if (down) {
            append(events, hold(action, holder, true));
        }
    }

    return events;
}

std::vector<Event> UIInput::trigger(std::uint8_t gamepad, UIAction action, std::int16_t value) {
    return hold(action, GAMEPADS + gamepad, value >= TRIGGER_THRESHOLD);
}

}  // namespace wh::ui
