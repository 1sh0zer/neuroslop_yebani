// SPDX-License-Identifier: GPL-3.0-or-later
#include <wh/game/match/touch_input.hh>

#include <cmath>
#include <utility>

namespace wh::game {

namespace {

float distance(float x1, float y1, float x2, float y2) {
    return std::hypot(x2 - x1, y2 - y1);
}

}  // namespace

std::optional<TouchFrame> TouchInput::apply(const sdl::Event* event, std::uint64_t now_ms) {
    if (event == nullptr) {
        return std::nullopt;
    }

    TouchFrame frame;
    if (const auto* down = std::get_if<sdl::FingerDown>(event)) {
        finger_down(*down, frame);
    } else if (const auto* moved = std::get_if<sdl::FingerMoved>(event)) {
        finger_moved(*moved, frame);
    } else if (const auto* up = std::get_if<sdl::FingerUp>(event)) {
        finger_up(up->finger_id, up->x, up->y, now_ms, frame);
    } else if (const auto* canceled = std::get_if<sdl::FingerCanceled>(event)) {
        finger_up(canceled->finger_id, canceled->x, canceled->y, now_ms, frame);
    } else {
        return std::nullopt;
    }

    return frame;
}

std::vector<controls::TouchButtonEvent> TouchInput::reset() {
    std::vector<controls::TouchButtonEvent> releases;
    for (std::size_t index = 0; index < controls::TOUCH_BUTTON_COUNT; ++index) {
        if (held_count_.at(index) > 0) {
            releases.push_back({.button = static_cast<controls::TouchButton>(index), .down = false});
            held_count_.at(index) = 0;
        }
    }

    presses_.clear();
    drag_.reset();
    pair_.reset();
    has_last_tap_ = false;
    return releases;
}

std::optional<controls::TouchButton> TouchInput::button_at(float x, float y) const {
    std::optional<controls::TouchButton> found;
    float smallest = 0.0F;
    for (const TouchButtonRect& rect : rects_) {
        if (!rect.contains(x, y)) {
            continue;
        }

        const float area = rect.width * rect.height;
        if (!found || area < smallest) {
            found = rect.button;
            smallest = area;
        }
    }

    return found;
}

std::vector<TouchInput::Pressed>::iterator TouchInput::press_of(std::int64_t finger) {
    for (auto pressed = presses_.begin(); pressed != presses_.end(); ++pressed) {
        if (pressed->finger == finger) {
            return pressed;
        }
    }

    return presses_.end();
}

bool TouchInput::aiming() const {
    return held_count_.at(static_cast<std::size_t>(controls::TouchButton::AIM_UP)) > 0 ||
           held_count_.at(static_cast<std::size_t>(controls::TouchButton::AIM_DOWN)) > 0;
}

void TouchInput::press_button(TouchFrame& frame, controls::TouchButton button) {
    int& held = held_count_.at(static_cast<std::size_t>(button));
    if (held == 0) {
        frame.buttons.push_back({.button = button, .down = true});
    }
    ++held;
}

void TouchInput::release_button(TouchFrame& frame, controls::TouchButton button) {
    int& held = held_count_.at(static_cast<std::size_t>(button));
    if (held <= 0) {
        return;
    }

    if (--held == 0) {
        frame.buttons.push_back({.button = button, .down = false});
    }
}

void TouchInput::pulse_button(TouchFrame& frame, controls::TouchButton button) {
    press_button(frame, button);
    release_button(frame, button);
}

void TouchInput::finger_down(const sdl::FingerDown& down, TouchFrame& frame) {
    if (pair_ || (drag_ && drag_->finger == down.finger_id) || press_of(down.finger_id) != presses_.end()) {
        return;
    }

    const auto button = button_at(down.x, down.y);
    if (drag_) {
        if (button) {
            presses_.push_back({.finger = down.finger_id, .button = *button});
            press_button(frame, *button);
        } else {
            start_pair(*drag_, down);
        }
        return;
    }

    if (button) {
        presses_.push_back({.finger = down.finger_id, .button = *button});
        press_button(frame, *button);
        return;
    }

    start_drag(down.finger_id, down.x, down.y, down.time_ms, false);
}

void TouchInput::finger_moved(const sdl::FingerMoved& moved, TouchFrame& frame) {
    if (pair_ && (pair_->first_id == moved.finger_id || pair_->second_id == moved.finger_id)) {
        Pair& pair = *pair_;
        const float centre_before_x = (pair.first_x + pair.second_x) / 2.0F;
        const float centre_before_y = (pair.first_y + pair.second_y) / 2.0F;
        if (pair.first_id == moved.finger_id) {
            pair.first_x = moved.x;
            pair.first_y = moved.y;
        } else {
            pair.second_x = moved.x;
            pair.second_y = moved.y;
        }

        const float now = distance(pair.first_x, pair.first_y, pair.second_x, pair.second_y);
        if (!pair.pinching && std::abs(now - pair.base) > pinch_slop()) {
            pair.pinching = true;
        }

        // The zoom follows the spread's movement, not where the fingers
        // rest: parting past the last reckoning zooms in, closing back
        // zooms out, and a spread let rest zooms no more (the front end
        // lets the held zoom go by pinch_idle). While the spread moves
        // the pair's centre moves with it, but that is the pinch's doing,
        // not a drag: the camera stays where it is.
        bool zooming = false;
        if (pair.pinching && now - pair.last_spread > spread_step()) {
            frame.zoom_held = controls::TouchButton::ZOOM_IN;
            zooming = true;
        } else if (pair.pinching && pair.last_spread - now > spread_step()) {
            frame.zoom_held = controls::TouchButton::ZOOM_OUT;
            zooming = true;
        }

        if (std::abs(now - pair.last_spread) > spread_step()) {
            pair.last_spread = now;
            if (zooming) {
                pair.last_zoom_ms = moved.time_ms;
            }
        }

        if (!zooming) {
            // The pair's centre moving drags the camera, as one finger
            // does, where the spread itself is resting.
            const float centre_x = (pair.first_x + pair.second_x) / 2.0F;
            const float centre_y = (pair.first_y + pair.second_y) / 2.0F;
            frame.motion_x += (centre_x - centre_before_x) * sensitivity_;
            frame.motion_y += (centre_y - centre_before_y) * sensitivity_;
            const float start_x = (pair.first_down_x + pair.second_down_x) / 2.0F;
            const float start_y = (pair.first_down_y + pair.second_down_y) / 2.0F;
            if (!aiming() && distance(centre_x, centre_y, start_x, start_y) > slop()) {
                frame.pan = true;
            }
        }
        return;
    }

    if (drag_ && drag_->finger == moved.finger_id) {
        frame.motion_x += (moved.x - drag_->last_x) * sensitivity_;
        frame.motion_y += (moved.y - drag_->last_y) * sensitivity_;
        if (distance(moved.x, moved.y, drag_->down_x, drag_->down_y) > slop()) {
            drag_->moved = true;
        }
        // A drag moves the camera, as a mouse drag with its button down
        // does, once it is plainly a drag and not a press; an AIM button
        // held by another finger turns it to aiming instead.
        frame.pan = drag_->moved && !aiming();
        drag_->last_x = moved.x;
        drag_->last_y = moved.y;
        return;
    }

    if (auto pressed = press_of(moved.finger_id); pressed != presses_.end()) {
        const auto button = button_at(moved.x, moved.y);
        if (button != pressed->button) {
            if (pressed->button) {
                release_button(frame, *pressed->button);
            }
            pressed->button = button;
            if (button) {
                press_button(frame, *button);
            }
        }
    }
    // Fingers this input never took do nothing.
}

void TouchInput::finger_up(std::int64_t finger, float /*x*/, float /*y*/, std::uint64_t now_ms, TouchFrame& frame) {
    if (auto pressed = press_of(finger); pressed != presses_.end()) {
        if (pressed->button) {
            release_button(frame, *pressed->button);
        }
        presses_.erase(pressed);
        return;
    }

    if (pair_ && (pair_->first_id == finger || pair_->second_id == finger)) {
        end_pair(finger, now_ms, frame);
        return;
    }

    if (drag_ && drag_->finger == finger) {
        const Drag drag = *drag_;
        drag_.reset();
        drag_lifted(drag, now_ms, frame);
    }
}

void TouchInput::start_drag(std::int64_t finger, float x, float y, std::uint64_t now_ms, bool no_tap) {
    drag_ = Drag{
        .finger = finger, .last_x = x, .last_y = y, .down_x = x, .down_y = y, .down_ms = now_ms, .no_tap = no_tap};
}

void TouchInput::start_pair(const Drag& drag, const sdl::FingerDown& down) {
    const float base = distance(drag.last_x, drag.last_y, down.x, down.y);
    pair_ = Pair{
        .first_id = drag.finger,
        .second_id = down.finger_id,
        .first_x = drag.last_x,
        .first_y = drag.last_y,
        .second_x = down.x,
        .second_y = down.y,
        .first_down_x = drag.down_x,
        .first_down_y = drag.down_y,
        .second_down_x = down.x,
        .second_down_y = down.y,
        .base = base,
        .second_down_ms = down.time_ms,
        .last_spread = base,
    };
    drag_.reset();
}

bool TouchInput::pinch_idle(std::uint64_t now_ms) const {
    return !pair_ || pair_->last_zoom_ms == 0 || now_ms >= pair_->last_zoom_ms + PINCH_REST_MS;
}

void TouchInput::end_pair(std::int64_t lifted, std::uint64_t now_ms, TouchFrame& frame) {
    const Pair pair = *pair_;
    pair_.reset();

    const bool first_lifted = pair.first_id == lifted;
    const std::int64_t remaining_id = first_lifted ? pair.second_id : pair.first_id;
    const float remaining_x = first_lifted ? pair.second_x : pair.first_x;
    const float remaining_y = first_lifted ? pair.second_y : pair.first_y;
    const float remaining_down_x = first_lifted ? pair.second_down_x : pair.first_down_x;
    const float remaining_down_y = first_lifted ? pair.second_down_y : pair.first_down_y;

    const bool tapped = !pair.pinching && now_ms >= pair.second_down_ms &&
                        now_ms - pair.second_down_ms <= TAP_MS &&
                        distance(pair.first_x, pair.first_y, pair.first_down_x, pair.first_down_y) < slop() &&
                        distance(pair.second_x, pair.second_y, pair.second_down_x, pair.second_down_y) < slop();
    if (tapped) {
        pulse_button(frame, controls::TouchButton::CENTRE_CAMERA);
        start_drag(remaining_id, remaining_x, remaining_y, now_ms, true);
        return;
    }

    start_drag(remaining_id, remaining_x, remaining_y, now_ms, false);
    if (pair.pinching || distance(remaining_x, remaining_y, remaining_down_x, remaining_down_y) > slop()) {
        drag_->moved = true;
    }
}

void TouchInput::drag_lifted(const Drag& drag, std::uint64_t now_ms, TouchFrame& frame) {
    if (drag.no_tap || drag.moved || now_ms < drag.down_ms || now_ms - drag.down_ms > TAP_MS) {
        return;
    }

    if (has_last_tap_ && now_ms >= last_tap_ms_ && now_ms - last_tap_ms_ <= DOUBLE_TAP_MS &&
        distance(drag.down_x, drag.down_y, last_tap_x_, last_tap_y_) < 2.0F * slop()) {
        pulse_button(frame, controls::TouchButton::CENTRE_CAMERA);
        has_last_tap_ = false;
        return;
    }

    // A tap on empty ground is remembered only so a second one beside it
    // can centre the camera. It never fires: the shot is the FIRE button's
    // alone, so aiming touches cannot loose it by accident.
    has_last_tap_ = true;
    last_tap_ms_ = now_ms;
    last_tap_x_ = drag.down_x;
    last_tap_y_ = drag.down_y;
}

}  // namespace wh::game
