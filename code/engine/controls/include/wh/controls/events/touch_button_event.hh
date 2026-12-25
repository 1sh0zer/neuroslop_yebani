// SPDX-License-Identifier: GPL-3.0-or-later
// A touch overlay button went down or up, held by its finger.
#pragma once

#include <wh/controls/events/touch_button.hh>

namespace wh::controls {

struct TouchButtonEvent {
    TouchButton button = TouchButton::FIRE;
    bool down = false;

    friend bool operator==(const TouchButtonEvent&, const TouchButtonEvent&) = default;
};

}  // namespace wh::controls
