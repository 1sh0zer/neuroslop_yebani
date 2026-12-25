// SPDX-License-Identifier: GPL-3.0-or-later
// Where a match's touch overlay buttons lie: rectangles in the window's
// pixels, from the player's layout preset, button size and the places a
// button was dragged to. The buttons are drawn by the front end from these
// rectangles and hit-tested against them, so what shows is what a finger
// presses.
#pragma once

#include <wh/controls/events/touch_button.hh>

#include <array>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace wh::game {

// The thumb clusters' handedness, and how much of the set shows: right- and
// left-handed put every button by its thumb, compact keeps the few a hand
// in a moving match reaches, off shows none.
enum class TouchLayoutPreset : std::uint8_t {
    RIGHT_HANDED,
    LEFT_HANDED,
    COMPACT,
    OFF,
};

// How the overlay is set: its preset, the buttons' size and the aim's
// sensitivity as percents of the defaults, which buttons show (a bit per
// controls::TouchButton), and where each button was dragged to, as a
// fraction of the window's width and height (none where the preset puts it).
struct TouchLayoutConfig {
    bool enabled = true;
    TouchLayoutPreset preset = TouchLayoutPreset::RIGHT_HANDED;
    int scale_percent = 100;
    int sensitivity_percent = 100;
    std::uint32_t visible = 0x3FFFFU;
    std::array<std::optional<std::pair<float, float>>, controls::TOUCH_BUTTON_COUNT> custom{};

    friend bool operator==(const TouchLayoutConfig&, const TouchLayoutConfig&) = default;
};

// The window a layout is laid out over: its size in pixels, its pixels a
// point, and the part of it a finger can reach (the whole window where the
// safe area is empty), in pixels.
struct TouchMetrics {
    int width = 0;
    int height = 0;
    float density = 1.0F;
    int safe_x = 0;
    int safe_y = 0;
    int safe_width = 0;
    int safe_height = 0;

    friend bool operator==(const TouchMetrics&, const TouchMetrics&) = default;
};

// One button's rectangle in the window's pixels.
struct TouchButtonRect {
    controls::TouchButton button = controls::TouchButton::FIRE;
    float x = 0.0F;
    float y = 0.0F;
    float width = 0.0F;
    float height = 0.0F;

    [[nodiscard]] float centre_x() const { return x + width / 2.0F; }
    [[nodiscard]] float centre_y() const { return y + height / 2.0F; }

    [[nodiscard]] bool contains(float px, float py) const {
        return px >= x && px < x + width && py >= y && py < y + height;
    }

    friend bool operator==(const TouchButtonRect&, const TouchButtonRect&) = default;
};

// The buttons `config` shows over a window of `metrics`, in TouchButton
// order; none when the overlay is off or the window has no size yet.
[[nodiscard]] std::vector<TouchButtonRect> touch_button_rects(const TouchLayoutConfig& config,
                                                              const TouchMetrics& metrics);

// What a button says on the glass: short, in capitals as the steppers do.
[[nodiscard]] const char* touch_button_label(controls::TouchButton button);

}  // namespace wh::game
