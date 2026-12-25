// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <wh/sdl/input/events.hh>
#include <wh/sdl/input/gamepads.hh>
#include <wh/ui/input.hh>

#include <bitset>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <vector>

namespace wh::ui {

// SDL's events as the interface's input. The keyboard's keys the pages react
// to are keys, by the key the layout names, so Ctrl+C is where the layout has
// its C; typed text is text, and the mouse is the pointer. The gamepads are
// actions: the d-pad and the left stick past half way are the directions,
// South accepts, East goes back, the shoulders go through the tabs, the
// triggers past half way through a page's sections, and North, West and
// Menu are the page's own extra actions. An action is down while
// any gamepad holds it, and the direction pressed last repeats while it's
// held.
class UIInput {
public:
    // How long a direction is held before it repeats, and then how often, in
    // milliseconds.
    static constexpr std::uint64_t REPEAT_DELAY = 400;
    static constexpr std::uint64_t REPEAT_INTERVAL = 100;
    // How far the stick is pushed before it's a direction: half way, as the
    // game takes it.
    static constexpr std::int16_t STICK_THRESHOLD = 16384;
    // How far a trigger is pulled before it's held: half way too.
    static constexpr std::int16_t TRIGGER_THRESHOLD = 16384;
    // A finger held still this long presses the right button, as a long
    // press does on a phone.
    static constexpr std::uint64_t LONG_PRESS_MS = 450;

    // The interface's events SDL's event is, in order; none for what the
    // pages don't react to.
    [[nodiscard]] static std::vector<Event> apply(const sdl::KeyChanged& changed);
    [[nodiscard]] static std::vector<Event> apply(const sdl::TextTyped& typed);
    [[nodiscard]] static std::vector<Event> apply(const sdl::MouseButtonChanged& changed);
    [[nodiscard]] static std::vector<Event> apply(const sdl::MouseMoved& moved);
    [[nodiscard]] static std::vector<Event> apply(const sdl::MouseWheel& turned);
    [[nodiscard]] static std::vector<Event> apply(const sdl::MouseLeft& left);
    // Fingers: the first is the pointer (its down is the left button, a
    // long press the right), a drag with a menu shown scrolls it, and two
    // spreading or closing are the wheel, as in a match they zoom.
    [[nodiscard]] std::vector<Event> apply(const sdl::FingerDown& down);
    [[nodiscard]] std::vector<Event> apply(const sdl::FingerMoved& moved);
    [[nodiscard]] std::vector<Event> apply(const sdl::FingerUp& up);
    [[nodiscard]] std::vector<Event> apply(const sdl::FingerCanceled& canceled);
    // The long press due at `now`, in milliseconds as sdl::ticks counts
    // them, if one is.
    [[nodiscard]] std::optional<Event> touch_timeout(std::uint64_t now);
    // With a menu shown (`held`) a finger's drag scrolls as well as drags;
    // without one, in a match, it only aims. `density` is the window's
    // pixels a point, for the fingers' distances in points.
    void set_touch(bool held, float density);
    [[nodiscard]] std::vector<Event> apply(const sdl::GamepadButtonChanged& changed);
    [[nodiscard]] std::vector<Event> apply(const sdl::GamepadAxisMoved& moved);
    // A removed gamepad lets go of every action it held.
    [[nodiscard]] std::vector<Event> apply(const sdl::GamepadConnected& connected);

    // The repeat due at `now`, in milliseconds as sdl::ticks counts them, if
    // one is. A direction's repeats start counting at the first call after
    // it's pressed.
    [[nodiscard]] std::optional<ActionChanged> repeat(std::uint64_t now);
    // The direction held stops repeating, until a direction is pressed again.
    void stop_repeat();

private:
    // An action's holders: the button and the stick or trigger of every
    // gamepad.
    static constexpr std::size_t GAMEPADS = sdl::Gamepads::SLOTS;
    static constexpr std::size_t HOLDERS = GAMEPADS * 2;

    std::vector<Event> hold(UIAction action, std::size_t holder, bool down);
    std::vector<Event> stick(std::uint8_t gamepad, UIAction negative, UIAction positive, std::int16_t value);
    std::vector<Event> trigger(std::uint8_t gamepad, UIAction action, std::int16_t value);

    // A finger down, where it went down and when, and whether its long
    // press already pressed the right button.
    struct Finger {
        float x = 0.0F;
        float y = 0.0F;
        float start_x = 0.0F;
        float start_y = 0.0F;
        std::uint64_t down_ms = 0;
        bool long_pressed = false;
    };

    // How far a finger moves before it is a drag, and a wheel notch's drag,
    // in points at the density set.
    [[nodiscard]] float slop() const { return 12.0F * density_; }
    [[nodiscard]] float notch() const { return 48.0F * density_; }

    std::vector<Event> lift_finger(std::int64_t finger_id);

    // The fingers down by their ids, the first to go down driving the
    // pointer and the second pinching with it.
    std::map<std::int64_t, Finger> touches_;
    std::optional<std::int64_t> primary_;
    std::optional<std::int64_t> secondary_;
    float pinch_last_ = 0.0F;
    float pinch_base_ = 0.0F;
    bool pinching_ = false;
    // The drag a menu scrolls by since the last notch, in pixels.
    float drag_wheel_ = 0.0F;
    bool menu_active_ = false;
    float density_ = 1.0F;

    // Each action pressed so far, and what holds it now.
    std::map<UIAction, std::bitset<HOLDERS>> holders_;
    // The direction pressed last, while it's held, and when it repeats next.
    std::optional<UIAction> repeating_;
    std::optional<std::uint64_t> next_repeat_;
};

}  // namespace wh::ui
