// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <wh/sdl/window/window.hh>

#include <optional>

namespace wh::rmlui {

// The pixels a dp takes on a frame of `size`. The pages are laid out for
// 1280 by 720 dp, and grow with the window so that it shows them as that
// size would, 2x at 2560 by 1440. On a dense display (a phone, whose
// `density` is past the grown scale) they show at the density instead, so
// a dp is a point there and the pages' compact sizes apply; never so
// dense that the frame's short side holds under 320 dp. A smaller window
// shows them at 1x and scrolls, so their text never shrinks. A `fixed`
// scale is taken instead, density or not, but never so big that the frame
// holds less than 640 by 480 dp, the least the pages fit in; that cap
// never goes below 1x.
[[nodiscard]] float page_scale(const sdl::PixelSize& size, std::optional<float> fixed, float density = 1.0F);

}  // namespace wh::rmlui
