// SPDX-License-Identifier: GPL-3.0-or-later
// One button of a touch screen's overlay: a named place on the glass the
// front end draws while a match plays, held by a finger. The buttons are the
// game's actions by their touch names (Touch.Fire in a bindings file), as
// the gamepad's buttons are SOUTH and the D-pad's.
#pragma once

#include <cstddef>
#include <cstdint>

namespace wh::controls {

enum class TouchButton : std::uint8_t {
    FIRE,
    JUMP,
    BACKFLIP,
    WALK_LEFT,
    WALK_RIGHT,
    AIM_UP,
    AIM_DOWN,
    NEXT_WORM,
    PANEL,
    PAUSE_MENU,
    OPEN_CHAT,
    SETTING_NEXT,
    SETTING_PREVIOUS,
    BOUNCE,
    ZOOM_IN,
    ZOOM_OUT,
    CENTRE_CAMERA,
    INSTANT_REPLAY,
};

inline constexpr std::size_t TOUCH_BUTTON_COUNT = 18;

}  // namespace wh::controls
