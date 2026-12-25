// SPDX-License-Identifier: GPL-3.0-or-later
// One physical control a binding can name: a key, a mouse button, a game
// controller's button, one direction of a controller's axis, or a touch
// overlay button. Controllers are merged: a gamepad control is down while
// it is down on any gamepad.
#pragma once

#include <wh/controls/events/gamepad_axis.hh>
#include <wh/controls/events/gamepad_button.hh>
#include <wh/controls/events/key.hh>
#include <wh/controls/events/mouse_button.hh>
#include <wh/controls/events/touch_button.hh>

#include <cstddef>
#include <cstdint>
#include <utility>

namespace wh::controls {

enum class ControlKind : std::uint8_t {
    KEY,
    MOUSE_BUTTON,
    GAMEPAD_BUTTON,
    GAMEPAD_AXIS_NEGATIVE,  // a stick left or up
    GAMEPAD_AXIS_POSITIVE,  // a stick right or down, a trigger pulled
    TOUCH_BUTTON,
};

class Control {
public:
    constexpr Control() = default;

    // A key, a button: each is a control wherever one is asked for.
    // NOLINTNEXTLINE(misc-explicit-constructor): the conversion is the point, as a key is a control
    constexpr Control(Key key) : code_(std::to_underlying(key)) {}

    // NOLINTNEXTLINE(misc-explicit-constructor): the conversion is the point, as a button is a control
    constexpr Control(MouseButton button) : kind_(ControlKind::MOUSE_BUTTON), code_(std::to_underlying(button)) {}

    // NOLINTNEXTLINE(misc-explicit-constructor): the conversion is the point, as a button is a control
    constexpr Control(GamepadButton button) : kind_(ControlKind::GAMEPAD_BUTTON), code_(std::to_underlying(button)) {}

    // NOLINTNEXTLINE(misc-explicit-constructor): the conversion is the point, as a button is a control
    constexpr Control(TouchButton button) : kind_(ControlKind::TOUCH_BUTTON), code_(std::to_underlying(button)) {}

    [[nodiscard]] static constexpr Control axis(GamepadAxis axis, bool positive) {
        Control control;
        control.kind_ = positive ? ControlKind::GAMEPAD_AXIS_POSITIVE : ControlKind::GAMEPAD_AXIS_NEGATIVE;
        control.code_ = std::to_underlying(axis);
        return control;
    }

    [[nodiscard]] constexpr ControlKind kind() const { return kind_; }

    [[nodiscard]] constexpr std::uint8_t code() const { return code_; }

    [[nodiscard]] constexpr Key key() const { return static_cast<Key>(code_); }

    [[nodiscard]] constexpr bool is_key() const { return kind_ == ControlKind::KEY; }

    // The touch overlay button, for the controls that name one.
    [[nodiscard]] constexpr TouchButton touch_button() const { return static_cast<TouchButton>(code_); }

    [[nodiscard]] constexpr bool is_touch_button() const { return kind_ == ControlKind::TOUCH_BUTTON; }

    // A dense number for tables: the keys, then the mouse, the gamepad's buttons
    // and its axes' two directions, then the touch overlay buttons.
    [[nodiscard]] constexpr std::size_t index() const {
        switch (kind_) {
        case ControlKind::KEY:
            return code_;
        case ControlKind::MOUSE_BUTTON:
            return KEY_COUNT + code_;
        case ControlKind::GAMEPAD_BUTTON:
            return KEY_COUNT + MOUSE_BUTTON_COUNT + code_;
        case ControlKind::GAMEPAD_AXIS_NEGATIVE:
            return KEY_COUNT + MOUSE_BUTTON_COUNT + GAMEPAD_BUTTON_COUNT + code_;
        case ControlKind::GAMEPAD_AXIS_POSITIVE:
            return KEY_COUNT + MOUSE_BUTTON_COUNT + GAMEPAD_BUTTON_COUNT + GAMEPAD_AXIS_COUNT + code_;
        default:  // TOUCH_BUTTON
            return KEY_COUNT + MOUSE_BUTTON_COUNT + GAMEPAD_BUTTON_COUNT + 2 * GAMEPAD_AXIS_COUNT + code_;
        }
    }

    friend constexpr bool operator==(const Control&, const Control&) = default;

private:
    ControlKind kind_ = ControlKind::KEY;
    std::uint8_t code_ = 0;
};

inline constexpr std::size_t CONTROL_COUNT =
    KEY_COUNT + MOUSE_BUTTON_COUNT + GAMEPAD_BUTTON_COUNT + 2 * GAMEPAD_AXIS_COUNT + TOUCH_BUTTON_COUNT;

}  // namespace wh::controls
