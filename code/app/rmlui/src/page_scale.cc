// SPDX-License-Identifier: GPL-3.0-or-later
#include <page_scale.hh>

#include <algorithm>

namespace wh::rmlui {

namespace {

constexpr float PAGE_WIDTH = 1280.0F;
constexpr float PAGE_HEIGHT = 720.0F;
constexpr float LEAST_PAGE_WIDTH = 640.0F;
constexpr float LEAST_PAGE_HEIGHT = 480.0F;
constexpr float ONE_PIXEL_A_DP = 1.0F;

// How many times the frame holds `width` by `height`, by the side that runs
// out first, so a wide or tall window still holds the whole of it.
float fits(const sdl::PixelSize& size, float width, float height) {
    return std::min(static_cast<float>(size.width) / width, static_cast<float>(size.height) / height);
}

}  // namespace

float page_scale(const sdl::PixelSize& size, std::optional<float> fixed) {
    if (fixed) {
        return std::min(*fixed, std::max(fits(size, LEAST_PAGE_WIDTH, LEAST_PAGE_HEIGHT), ONE_PIXEL_A_DP));
    }

    // The display's density plays no part: the pages were laid out for a
    // 1280 by 720 frame and simply grow with the window, on a phone as on
    // a desktop. (The density still sizes the match's HUD picture and the
    // touch buttons, which are not the pages.)
    return std::max(fits(size, PAGE_WIDTH, PAGE_HEIGHT), ONE_PIXEL_A_DP);
}

}  // namespace wh::rmlui
