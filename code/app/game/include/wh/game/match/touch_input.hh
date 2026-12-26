// SPDX-License-Identifier: GPL-3.0-or-later
// What a match does with a finger while the touch overlay is up: fingers
// land on the buttons (held while held, let go on lifting), or drag
// anywhere else to move the camera (the drag's motion with `pan` set, as
// a mouse drag with its primary button down), pinch to zoom, and tap
// twice on empty ground to centre the camera. Holding an AIM button with
// another finger turns the drag to aiming instead (its motion alone). A
// tap on empty ground does nothing else: the shot is the FIRE button's
// alone, held and let go like a mouse button's, so an aiming touch never
// fires by accident. This sees what the interface did not take, so a
// finger cannot both press a menu and play.
#pragma once

#include <wh/controls/events/touch_button.hh>
#include <wh/controls/events/touch_button_event.hh>
#include <wh/game/match/touch_layout.hh>
#include <wh/sdl/input/events.hh>

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

namespace wh::game {

// A finger frame's business: buttons to press or release (in order), the
// pointer's motion to add (a drag's, scaled by the sensitivity), whether
// that motion drags the camera rather than aims, and the zoom button the
// pinch holds down this frame (ZOOM_IN spreading, ZOOM_OUT closing,
// neither where no pinch is parting: held, not pulsed, since a press and
// release inside one frame is read by no step).
struct TouchFrame {
    std::vector<controls::TouchButtonEvent> buttons;
    float motion_x = 0.0F;
    float motion_y = 0.0F;
    bool pan = false;
    std::optional<controls::TouchButton> zoom_held;
};

// Reads finger events against the layout and yields what the match does
// with them. Knows nothing of the match's own timing beyond the times it
// is given, so it can be driven by tests.
class TouchInput {
public:
    TouchInput() = default;

    // Takes one frame's worth of events, or nullptr where the frame has no
    // finger event. A release is reported even where the finger lifted off
    // the button it pressed, so nothing stays held down.
    [[nodiscard]] std::optional<TouchFrame> apply(const sdl::Event* event, std::uint64_t now_ms);

    // The frame's button areas, as the front end would draw them; this is
    // where TouchInput looks for a finger. `density` is how many window
    // pixels a point takes, for the distances below.
    void set_layout(const std::vector<TouchButtonRect>& rects, float density) {
        rects_ = rects;
        density_ = density > 0.0F ? density : 1.0F;
    }

    // How far a drag's motion goes, as a multiple of the pointer's.
    void set_aim_sensitivity(float sensitivity) { sensitivity_ = sensitivity > 0.0F ? sensitivity : 1.0F; }

    // Lets go of everything a finger holds, for when the match ends or the
    // screen changes: the releases to send, and a clean slate after.
    [[nodiscard]] std::vector<controls::TouchButtonEvent> reset();

    [[nodiscard]] bool in_drag() const { return drag_.has_value(); }
    [[nodiscard]] bool button_held(controls::TouchButton button) const {
        return held_count_.at(static_cast<std::size_t>(button)) > 0;
    }

private:
    // A finger on a button, and the button it holds (none where it slid
    // off, until it slides back on).
    struct Pressed {
        std::int64_t finger = 0;
        std::optional<controls::TouchButton> button;
    };

    // A finger dragging on empty ground: where it went down, where it is,
    // and whether it has moved past a tap's slop. `no_tap` is set where the
    // finger was the second of a 2-finger tap, so letting it go does not
    // count as a tap either.
    struct Drag {
        std::int64_t finger = 0;
        float last_x = 0.0F;
        float last_y = 0.0F;
        float down_x = 0.0F;
        float down_y = 0.0F;
        std::uint64_t down_ms = 0;
        bool moved = false;
        bool no_tap = false;
    };

    // Two fingers down together: where each is and went down, how far apart
    // they started, and whether the pinch has taken hold.
    struct Pair {
        std::int64_t first_id = 0;
        std::int64_t second_id = 0;
        float first_x = 0.0F;
        float first_y = 0.0F;
        float second_x = 0.0F;
        float second_y = 0.0F;
        float first_down_x = 0.0F;
        float first_down_y = 0.0F;
        float second_down_x = 0.0F;
        float second_down_y = 0.0F;
        float base = 0.0F;
        std::uint64_t second_down_ms = 0;
        bool pinching = false;
    };

    // A tap must be let go within this to count as one (for the double tap
    // below); a press kept down longer is nothing but a held aim.
    static constexpr std::uint64_t TAP_MS = 300;
    // A second tap within this of a first, near its place, centres the
    // camera.
    static constexpr std::uint64_t DOUBLE_TAP_MS = 450;
    // How far a finger may wander in points and still count as a press.
    static constexpr float PRESS_SLOP_POINTS = 16.0F;
    // How far the pinch must part from where it started, in points, before
    // it zooms rather than taps.
    static constexpr float PINCH_SLOP_POINTS = 12.0F;

    [[nodiscard]] float slop() const { return PRESS_SLOP_POINTS * density_; }
    [[nodiscard]] float pinch_slop() const { return PINCH_SLOP_POINTS * density_; }
    [[nodiscard]] std::optional<controls::TouchButton> button_at(float x, float y) const;
    [[nodiscard]] std::vector<Pressed>::iterator press_of(std::int64_t finger);
    // Whether an AIM button is held by some finger: a drag then aims,
    // where otherwise it pans the camera.
    [[nodiscard]] bool aiming() const;
    void press_button(TouchFrame& frame, controls::TouchButton button);
    void release_button(TouchFrame& frame, controls::TouchButton button);
    void pulse_button(TouchFrame& frame, controls::TouchButton button);
    void finger_down(const sdl::FingerDown& down, TouchFrame& frame);
    void finger_moved(const sdl::FingerMoved& moved, TouchFrame& frame);
    void finger_up(std::int64_t finger, float x, float y, std::uint64_t now_ms, TouchFrame& frame);
    void start_drag(std::int64_t finger, float x, float y, std::uint64_t now_ms, bool no_tap);
    void start_pair(const Drag& drag, const sdl::FingerDown& down);
    void end_pair(std::int64_t lifted, std::uint64_t now_ms, TouchFrame& frame);
    void drag_lifted(const Drag& drag, std::uint64_t now_ms, TouchFrame& frame);

    std::vector<TouchButtonRect> rects_;
    float density_ = 1.0F;
    float sensitivity_ = 1.0F;
    std::vector<Pressed> presses_;
    std::optional<Drag> drag_;
    std::optional<Pair> pair_;
    std::array<int, controls::TOUCH_BUTTON_COUNT> held_count_{};
    std::uint64_t last_tap_ms_ = 0;
    float last_tap_x_ = 0.0F;
    float last_tap_y_ = 0.0F;
    bool has_last_tap_ = false;
};

}  // namespace wh::game
