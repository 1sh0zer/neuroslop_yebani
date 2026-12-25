// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace wh::sdl {

// The app runs as an Android app: its window is the phone's screen, with no
// window decorations, no saved place or size, and fingers for a pointer.
[[nodiscard]] bool is_android();
// A touch screen is there to touch: the touch overlay shows in a match, and
// the mouse is not held for it.
[[nodiscard]] bool has_touch_screen();

}  // namespace wh::sdl
