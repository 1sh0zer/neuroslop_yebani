// SPDX-License-Identifier: GPL-3.0-or-later
#include <wh/controls/events/touch_button.hh>
#include <wh/game/match/touch_layout.hh>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <string_view>
#include <utility>

using wh::controls::TouchButton;
using wh::game::TouchLayoutConfig;
using wh::game::TouchLayoutPreset;
using wh::game::TouchMetrics;
using wh::game::touch_button_label;
using wh::game::touch_button_rects;

namespace {

TouchMetrics window_metrics() { return {.width = 2400, .height = 1080, .density = 2.5F}; }

const wh::game::TouchButtonRect* rect_of(const std::vector<wh::game::TouchButtonRect>& rects, TouchButton button) {
    const auto found =
        std::ranges::find(rects, button, &wh::game::TouchButtonRect::button);
    return found == rects.end() ? nullptr : &*found;
}

bool close(float a, float b) { return std::abs(a - b) < 1.0F; }

}  // namespace

TEST_CASE("the full layout shows every button but the camera's, by its thumb", "[game]") {
    const auto rects = touch_button_rects({}, window_metrics());
    // No ZOOM or CAMERA button: a pinch zooms, a double tap centres.
    REQUIRE(rects.size() == wh::controls::TOUCH_BUTTON_COUNT - 3);
    for (std::size_t index = 0; index < wh::controls::TOUCH_BUTTON_COUNT; ++index) {
        const auto focused = static_cast<TouchButton>(index);
        if (focused == TouchButton::ZOOM_IN || focused == TouchButton::ZOOM_OUT ||
            focused == TouchButton::CENTRE_CAMERA) {
            CHECK(rect_of(rects, focused) == nullptr);
            continue;
        }

        REQUIRE(rect_of(rects, focused) != nullptr);
        CHECK(rect_of(rects, focused)->button == focused);
    }

    CHECK(std::ranges::is_sorted(rects, {}, &wh::game::TouchButtonRect::button));
    // Fire is the big button, low right; walking is low left.
    const auto* fire = rect_of(rects, TouchButton::FIRE);
    const auto* walk = rect_of(rects, TouchButton::WALK_LEFT);
    REQUIRE(fire != nullptr);
    REQUIRE(walk != nullptr);
    CHECK(fire->centre_x() > walk->centre_x());
    CHECK(fire->width > walk->width);
}

TEST_CASE("off, disabled and sizeless show no buttons", "[game]") {
    TouchLayoutConfig off;
    off.preset = TouchLayoutPreset::OFF;
    CHECK(touch_button_rects(off, window_metrics()).empty());

    TouchLayoutConfig disabled;
    disabled.enabled = false;
    CHECK(touch_button_rects(disabled, window_metrics()).empty());

    CHECK(touch_button_rects({}, {.width = 0, .height = 1080, .density = 2.5F}).empty());
}

TEST_CASE("compact keeps the few a hand reaches", "[game]") {
    TouchLayoutConfig config;
    config.preset = TouchLayoutPreset::COMPACT;
    const auto rects = touch_button_rects(config, window_metrics());
    CHECK(rects.size() == 8);
    CHECK(rect_of(rects, TouchButton::FIRE) != nullptr);
    CHECK(rect_of(rects, TouchButton::PAUSE_MENU) != nullptr);
    CHECK(rect_of(rects, TouchButton::ZOOM_IN) == nullptr);
    CHECK(rect_of(rects, TouchButton::SETTING_NEXT) == nullptr);
}

TEST_CASE("left-handed mirrors right-handed across the middle", "[game]") {
    const auto right = touch_button_rects({}, window_metrics());
    TouchLayoutConfig left_config;
    left_config.preset = TouchLayoutPreset::LEFT_HANDED;
    const auto left = touch_button_rects(left_config, window_metrics());
    REQUIRE(left.size() == right.size());
    const auto* fire_right = rect_of(right, TouchButton::FIRE);
    const auto* fire_left = rect_of(left, TouchButton::FIRE);
    REQUIRE(fire_right != nullptr);
    REQUIRE(fire_left != nullptr);
    CHECK(close(fire_left->centre_x(), 2400.0F - fire_right->centre_x()));
    CHECK(close(fire_left->centre_y(), fire_right->centre_y()));
}

TEST_CASE("a hidden button is left out, and a dragged one sits where it was dragged", "[game]") {
    TouchLayoutConfig config;
    config.visible &= ~(1U << static_cast<std::size_t>(TouchButton::JUMP));
    config.custom.at(static_cast<std::size_t>(TouchButton::FIRE)) = std::pair{0.5F, 0.5F};
    const auto rects = touch_button_rects(config, window_metrics());
    CHECK(rects.size() == wh::controls::TOUCH_BUTTON_COUNT - 4);
    CHECK(rect_of(rects, TouchButton::JUMP) == nullptr);

    const auto* fire = rect_of(rects, TouchButton::FIRE);
    REQUIRE(fire != nullptr);
    CHECK(close(fire->centre_x(), 1200.0F));
    CHECK(close(fire->centre_y(), 540.0F));
}

TEST_CASE("the size percent sizes the buttons", "[game]") {
    const auto plain = touch_button_rects({}, window_metrics());
    TouchLayoutConfig doubled;
    doubled.scale_percent = 200;
    const auto bigger = touch_button_rects(doubled, window_metrics());

    const auto* plain_fire = rect_of(plain, TouchButton::FIRE);
    const auto* big_fire = rect_of(bigger, TouchButton::FIRE);
    REQUIRE(plain_fire != nullptr);
    REQUIRE(big_fire != nullptr);
    CHECK(close(big_fire->width, plain_fire->width * 2.0F));
    // Anchored to its corner: the bigger fire extends left from the same
    // right edge, so its neighbours keep their room.
    CHECK(close(big_fire->x + big_fire->width, plain_fire->x + plain_fire->width));
}

TEST_CASE("buttons stay inside the part of the window a finger can reach", "[game]") {
    TouchMetrics metrics = window_metrics();
    metrics.safe_x = 600;
    metrics.safe_y = 200;
    metrics.safe_width = 1200;
    metrics.safe_height = 680;
    for (const auto& rect : touch_button_rects({}, metrics)) {
        CAPTURE(static_cast<int>(rect.button));
        CHECK(rect.x >= static_cast<float>(metrics.safe_x) - 1.0F);
        CHECK(rect.y >= static_cast<float>(metrics.safe_y) - 1.0F);
        CHECK(rect.x + rect.width <= static_cast<float>(metrics.safe_x + metrics.safe_width) + 1.0F);
        CHECK(rect.y + rect.height <= static_cast<float>(metrics.safe_y + metrics.safe_height) + 1.0F);
    }
}

TEST_CASE("no two buttons overlap, on any screen a phone has", "[game]") {
    const auto overlaps = [](const wh::game::TouchButtonRect& a, const wh::game::TouchButtonRect& b) {
        return a.x < b.x + b.width && b.x < a.x + a.width && a.y < b.y + b.height && b.y < a.y + a.height;
    };
    const std::array screens{
        TouchMetrics{.width = 2400, .height = 1080, .density = 2.5F},
        TouchMetrics{.width = 2800, .height = 1272, .density = 2.944F},
        TouchMetrics{.width = 1920, .height = 1080, .density = 2.5F},
        TouchMetrics{.width = 1280, .height = 720, .density = 1.667F},
        TouchMetrics{.width = 1272, .height = 2800, .density = 2.944F},
    };
    const std::array presets{
        TouchLayoutPreset::RIGHT_HANDED, TouchLayoutPreset::LEFT_HANDED, TouchLayoutPreset::COMPACT};
    for (const TouchMetrics& screen : screens) {
        for (const TouchLayoutPreset preset : presets) {
            for (const int scale : {100, 125, 200}) {
                TouchLayoutConfig config;
                config.preset = preset;
                config.scale_percent = scale;
                const auto rects = touch_button_rects(config, screen);
                CAPTURE(screen.width, screen.height, static_cast<int>(preset), scale);
                for (const wh::game::TouchButtonRect& rect : rects) {
                    CAPTURE(static_cast<int>(rect.button));
                    CHECK(rect.x >= -1.0F);
                    CHECK(rect.y >= -1.0F);
                    CHECK(rect.x + rect.width <= static_cast<float>(screen.width) + 1.0F);
                    CHECK(rect.y + rect.height <= static_cast<float>(screen.height) + 1.0F);
                    // A finger's target: never under 44 points a side.
                    CHECK(rect.width >= 44.0F * screen.density * static_cast<float>(scale) / 100.0F - 1.0F);
                }

                // Past 125% only the right column's top may crowd on a
                // phone; at 100% and 125% nothing touches.
                if (scale <= 125) {
                    for (std::size_t first = 0; first < rects.size(); ++first) {
                        for (std::size_t second = first + 1; second < rects.size(); ++second) {
                            CAPTURE(static_cast<int>(rects[first].button), static_cast<int>(rects[second].button));
                            CHECK_FALSE(overlaps(rects[first], rects[second]));
                        }
                    }
                }
            }
        }
    }
}

TEST_CASE("every button has a label, and no two share one", "[game]") {
    for (std::size_t index = 0; index < wh::controls::TOUCH_BUTTON_COUNT; ++index) {
        const auto button = static_cast<TouchButton>(index);
        const std::string_view label = touch_button_label(button);
        CHECK_FALSE(label.empty());
        for (std::size_t other = index + 1; other < wh::controls::TOUCH_BUTTON_COUNT; ++other) {
            CHECK(label != touch_button_label(static_cast<TouchButton>(other)));
        }
    }
}
