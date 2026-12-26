// SPDX-License-Identifier: GPL-3.0-or-later
#include <wh/controls/events/touch_button.hh>
#include <wh/game/match/touch_input.hh>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>

using wh::controls::TouchButton;
using wh::controls::TouchButtonEvent;
using wh::game::TouchButtonRect;
using wh::game::TouchFrame;
using wh::game::TouchInput;
using wh::sdl::Event;
using wh::sdl::FingerCanceled;
using wh::sdl::FingerDown;
using wh::sdl::FingerMoved;
using wh::sdl::FingerUp;

namespace {

TouchInput input_with_buttons() {
    TouchInput input;
    input.set_layout(
        {TouchButtonRect{.button = TouchButton::FIRE, .x = 900, .y = 600, .width = 100, .height = 100},
         TouchButtonRect{.button = TouchButton::JUMP, .x = 700, .y = 600, .width = 80, .height = 80},
         TouchButtonRect{.button = TouchButton::AIM_UP, .x = 100, .y = 600, .width = 80, .height = 80}},
        1.0F);
    return input;
}

std::optional<TouchFrame> down(TouchInput& input, std::int64_t finger, float x, float y, std::uint64_t time_ms) {
    const Event event{FingerDown{.finger_id = finger, .x = x, .y = y, .time_ms = time_ms}};
    return input.apply(&event, time_ms);
}

std::optional<TouchFrame> moved(TouchInput& input, std::int64_t finger, float x, float y, std::uint64_t time_ms) {
    const Event event{FingerMoved{.finger_id = finger, .x = x, .y = y, .time_ms = time_ms}};
    return input.apply(&event, time_ms);
}

std::optional<TouchFrame> up(TouchInput& input, std::int64_t finger, float x, float y, std::uint64_t time_ms) {
    const Event event{FingerUp{.finger_id = finger, .x = x, .y = y, .time_ms = time_ms}};
    return input.apply(&event, time_ms);
}

bool has(const std::optional<TouchFrame>& frame, TouchButton button, bool pressed) {
    return frame && std::ranges::any_of(frame->buttons, [button, pressed](const TouchButtonEvent& event) {
               return event.button == button && event.down == pressed;
           });
}

bool close(float a, float b) { return std::abs(a - b) < 0.01F; }

}  // namespace

TEST_CASE("a finger on a button presses it, and lifting lets it go wherever it lifts", "[game]") {
    TouchInput input = input_with_buttons();
    const auto pressed = down(input, 1, 950, 650, 0);
    REQUIRE(pressed.has_value());
    CHECK(has(pressed, TouchButton::FIRE, true));
    CHECK(input.button_held(TouchButton::FIRE));

    const auto lifted = up(input, 1, 100, 100, 50);
    CHECK(has(lifted, TouchButton::FIRE, false));
    CHECK_FALSE(input.button_held(TouchButton::FIRE));
}

TEST_CASE("a finger sliding between buttons lets one go and presses the other", "[game]") {
    TouchInput input = input_with_buttons();
    down(input, 1, 950, 650, 0);
    const auto slid = moved(input, 1, 740, 640, 50);
    CHECK(has(slid, TouchButton::FIRE, false));
    CHECK(has(slid, TouchButton::JUMP, true));

    const auto off = moved(input, 1, 100, 100, 80);
    CHECK(has(off, TouchButton::JUMP, false));

    const auto back = moved(input, 1, 950, 650, 120);
    CHECK(has(back, TouchButton::FIRE, true));
    CHECK(has(up(input, 1, 950, 650, 150), TouchButton::FIRE, false));
}

TEST_CASE("a tap on empty ground does nothing, however long the press", "[game]") {
    TouchInput input = input_with_buttons();
    down(input, 1, 100, 100, 0);
    const auto tapped = up(input, 1, 100, 100, 100);
    CHECK_FALSE(has(tapped, TouchButton::FIRE, true));
    CHECK_FALSE(input.button_held(TouchButton::FIRE));

    down(input, 1, 100, 100, 1000);
    const auto held = up(input, 1, 100, 100, 3000);
    CHECK_FALSE(has(held, TouchButton::FIRE, true));
    CHECK_FALSE(input.button_held(TouchButton::FIRE));
}

TEST_CASE("a second tap soon after the first centres the camera instead of firing", "[game]") {
    TouchInput input = input_with_buttons();
    down(input, 1, 100, 100, 0);
    up(input, 1, 100, 100, 100);

    down(input, 1, 100, 100, 220);
    const auto second = up(input, 1, 100, 100, 300);
    CHECK(has(second, TouchButton::CENTRE_CAMERA, true));
    CHECK(has(second, TouchButton::CENTRE_CAMERA, false));
    CHECK_FALSE(has(second, TouchButton::FIRE, true));
}

TEST_CASE("a drag pans the camera by its motion, and letting go does not fire", "[game]") {
    TouchInput input = input_with_buttons();
    down(input, 1, 100, 100, 0);
    const auto dragged = moved(input, 1, 180, 140, 50);
    REQUIRE(dragged.has_value());
    CHECK(close(dragged->motion_x, 80.0F));
    CHECK(close(dragged->motion_y, 40.0F));
    CHECK(dragged->pan);

    const auto lifted = up(input, 1, 180, 140, 100);
    CHECK_FALSE(has(lifted, TouchButton::FIRE, true));
    REQUIRE(lifted.has_value());
    CHECK_FALSE(lifted->pan);
}

TEST_CASE("a drag while an AIM button is held aims instead of panning", "[game]") {
    TouchInput input = input_with_buttons();
    down(input, 2, 140, 640, 0);
    REQUIRE(input.button_held(TouchButton::AIM_UP));

    down(input, 1, 300, 300, 10);
    const auto dragged = moved(input, 1, 380, 340, 50);
    REQUIRE(dragged.has_value());
    CHECK(close(dragged->motion_x, 80.0F));
    CHECK(close(dragged->motion_y, 40.0F));
    CHECK_FALSE(dragged->pan);

    up(input, 2, 140, 640, 80);
    const auto after = moved(input, 1, 460, 380, 100);
    REQUIRE(after.has_value());
    CHECK(after->pan);
}

TEST_CASE("dragging two fingers together pans by their centre's motion", "[game]") {
    TouchInput input = input_with_buttons();
    down(input, 1, 200, 300, 0);
    down(input, 2, 300, 300, 10);
    // Both fingers travel together, a little at a time as fingers do: the
    // spread between them rests, so the pair drags, as one finger does.
    std::optional<TouchFrame> dragged;
    for (std::int64_t round = 1; round <= 4; ++round) {
        moved(input, 1, 200.0F + 10.0F * static_cast<float>(round), 300.0F + 5.0F * static_cast<float>(round),
              static_cast<std::uint64_t>(round * 10));
        dragged = moved(input, 2, 300.0F + 10.0F * static_cast<float>(round),
                        300.0F + 5.0F * static_cast<float>(round), static_cast<std::uint64_t>(round * 10 + 5));
    }

    REQUIRE(dragged.has_value());
    CHECK_FALSE(dragged->zoom_held.has_value());
    CHECK(close(dragged->motion_x, 5.0F));
    CHECK(close(dragged->motion_y, 2.5F));
    CHECK(dragged->pan);
}

TEST_CASE("a pinch zooms without moving the camera", "[game]") {
    TouchInput input = input_with_buttons();
    down(input, 1, 200, 300, 0);
    down(input, 2, 300, 300, 10);
    // Off-centre and diagonal, as a real pinch is: the centre travels, but
    // only because the fingers part.
    const auto pinched = moved(input, 2, 420, 360, 20);
    REQUIRE(pinched.has_value());
    CHECK(pinched->zoom_held == std::optional<TouchButton>{TouchButton::ZOOM_IN});
    CHECK(close(pinched->motion_x, 0.0F));
    CHECK(close(pinched->motion_y, 0.0F));
    CHECK_FALSE(pinched->pan);
}

TEST_CASE("the sensitivity scales a drag", "[game]") {
    TouchInput input = input_with_buttons();
    input.set_aim_sensitivity(2.0F);
    down(input, 1, 100, 100, 0);
    const auto aimed = moved(input, 1, 110, 100, 50);
    REQUIRE(aimed.has_value());
    CHECK(close(aimed->motion_x, 20.0F));
}

TEST_CASE("a press that moved and stopped still does not fire", "[game]") {
    TouchInput input = input_with_buttons();
    down(input, 1, 100, 100, 0);
    moved(input, 1, 300, 100, 100);
    const auto lifted = up(input, 1, 300, 100, 1000);
    CHECK_FALSE(has(lifted, TouchButton::FIRE, true));
    CHECK_FALSE(input.button_held(TouchButton::FIRE));
}

TEST_CASE("spreading two fingers holds zoom in, closing them back holds zoom out", "[game]") {
    TouchInput input = input_with_buttons();
    down(input, 1, 200, 300, 0);
    down(input, 2, 300, 300, 10);
    const auto parted = moved(input, 2, 400, 300, 20);
    REQUIRE(parted.has_value());
    CHECK(parted->zoom_held == std::optional<TouchButton>{TouchButton::ZOOM_IN});

    const auto spread = moved(input, 2, 500, 300, 30);
    REQUIRE(spread.has_value());
    CHECK(spread->zoom_held == std::optional<TouchButton>{TouchButton::ZOOM_IN});
    CHECK_FALSE(has(spread, TouchButton::FIRE, true));
    CHECK_FALSE(input.pinch_idle(100));
    CHECK(input.pinch_idle(181));

    // Drawing the fingers back in, even while still far parted, zooms out:
    // the zoom follows their movement, not where they rest.
    const auto closing = moved(input, 2, 450, 300, 40);
    REQUIRE(closing.has_value());
    CHECK(closing->zoom_held == std::optional<TouchButton>{TouchButton::ZOOM_OUT});

    const auto closed = moved(input, 2, 250, 300, 50);
    REQUIRE(closed.has_value());
    CHECK(closed->zoom_held == std::optional<TouchButton>{TouchButton::ZOOM_OUT});

    const auto lifted = up(input, 2, 250, 300, 50);
    REQUIRE(lifted.has_value());
    CHECK_FALSE(lifted->zoom_held.has_value());
}

TEST_CASE("a two-finger tap centres the camera, and neither finger fires after it", "[game]") {
    TouchInput input = input_with_buttons();
    down(input, 1, 200, 300, 0);
    down(input, 2, 300, 300, 50);

    const auto lifted = up(input, 2, 300, 300, 150);
    CHECK(has(lifted, TouchButton::CENTRE_CAMERA, true));
    CHECK(has(lifted, TouchButton::CENTRE_CAMERA, false));

    const auto last = up(input, 1, 200, 300, 200);
    CHECK_FALSE(has(last, TouchButton::FIRE, true));
}

TEST_CASE("reset lets go of everything a finger holds", "[game]") {
    TouchInput input = input_with_buttons();
    down(input, 1, 950, 650, 0);
    down(input, 2, 740, 640, 10);
    const auto releases = input.reset();
    CHECK(releases.size() == 2);
    CHECK_FALSE(input.button_held(TouchButton::FIRE));
    CHECK_FALSE(input.button_held(TouchButton::JUMP));
}

TEST_CASE("a cancelled finger lifts what it held, as a lifted one does", "[game]") {
    TouchInput input = input_with_buttons();
    down(input, 1, 950, 650, 0);
    const Event event{FingerCanceled{.finger_id = 1, .x = 950, .y = 650, .time_ms = 50}};
    const auto frame = input.apply(&event, 50);
    CHECK(has(frame, TouchButton::FIRE, false));
}
