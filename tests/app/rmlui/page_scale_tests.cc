// SPDX-License-Identifier: GPL-3.0-or-later
#include <page_scale.hh>

#include <wh/sdl/window/window.hh>

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <optional>
#include <tuple>

using wh::rmlui::page_scale;
using wh::sdl::PixelSize;

TEST_CASE("the pages grow with the window, as it holds 1280 by 720 dp", "[ui]") {
    const auto [size, scale] = GENERATE(std::tuple(PixelSize{.width = 1280, .height = 720}, 1.0F),
                                        std::tuple(PixelSize{.width = 1920, .height = 1080}, 1.5F),
                                        std::tuple(PixelSize{.width = 2560, .height = 1440}, 2.0F),
                                        std::tuple(PixelSize{.width = 3840, .height = 2160}, 3.0F));
    CHECK(page_scale(size, std::nullopt) == scale);
}

TEST_CASE("a window wider or taller than 16:9 grows by its shorter side", "[ui]") {
    const auto [size, scale] = GENERATE(std::tuple(PixelSize{.width = 3440, .height = 1440}, 2.0F),
                                        std::tuple(PixelSize{.width = 1600, .height = 1200}, 1.25F),
                                        std::tuple(PixelSize{.width = 3840, .height = 720}, 1.0F),
                                        std::tuple(PixelSize{.width = 1280, .height = 2160}, 1.0F));
    CHECK(page_scale(size, std::nullopt) == scale);
}

TEST_CASE("a window too small to grow shows the pages at 1x", "[ui]") {
    const auto size = GENERATE(PixelSize{.width = 640, .height = 480}, PixelSize{.width = 1279, .height = 1080},
                               PixelSize{.width = 1920, .height = 719}, PixelSize{});
    CHECK(page_scale(size, std::nullopt) == 1.0F);
}

TEST_CASE("a fixed scale holds whatever the window's size, while the window holds 640 by 480 dp of it", "[ui]") {
    const auto [size, fixed] = GENERATE(std::tuple(PixelSize{.width = 640, .height = 480}, 1.0F),
                                        std::tuple(PixelSize{.width = 1280, .height = 720}, 1.5F),
                                        std::tuple(PixelSize{.width = 3840, .height = 2160}, 1.0F),
                                        std::tuple(PixelSize{.width = 3840, .height = 2160}, 3.0F));
    CHECK(page_scale(size, fixed) == fixed);
}

TEST_CASE("a dense display shows the pages at its density, not the grown scale", "[ui]") {
    // A phone's frame at its density: the fit alone would give 1272/720,
    // a wide desktop page in a small window; at the density a dp is a
    // point and the pages' compact sizes apply.
    CHECK(page_scale({.width = 2800, .height = 1272}, std::nullopt, 2.625F) == 2.625F);
    CHECK(page_scale({.width = 2880, .height = 1620}, std::nullopt, 2.75F) == 2.75F);
    // Below the grown scale the density changes nothing.
    CHECK(page_scale({.width = 1920, .height = 1080}, std::nullopt, 1.0F) == 1.5F);
    CHECK(page_scale({.width = 2560, .height = 1440}, std::nullopt, 1.0F) == 2.0F);
    // But never so dense the short side holds under 320 dp: 1620/320.
    CHECK(page_scale({.width = 2880, .height = 1620}, std::nullopt, 6.0F) == 5.0625F);
    // A fixed scale is the player's, density or not.
    CHECK(page_scale({.width = 2800, .height = 1272}, 2.0F, 2.625F) == 2.0F);
}

TEST_CASE("a fixed scale too big for the window is held to 640 by 480 dp, or 1x", "[ui]") {
    // 1280 by 720 holds 640 by 480 dp at 1.5x, 1920 by 1080 at 2.25x.
    CHECK(page_scale({.width = 1280, .height = 720}, 3.0F) == 1.5F);
    CHECK(page_scale({.width = 1920, .height = 1080}, 3.0F) == 2.25F);
    CHECK(page_scale({.width = 3440, .height = 1440}, 3.0F) == 3.0F);
    CHECK(page_scale({.width = 640, .height = 480}, 2.0F) == 1.0F);
    CHECK(page_scale({}, 2.0F) == 1.0F);
}
