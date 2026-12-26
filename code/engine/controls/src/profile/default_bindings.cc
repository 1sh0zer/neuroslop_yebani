// SPDX-License-Identifier: GPL-3.0-or-later
#include <wh/controls/profile/default_bindings.hh>

#include <wh/controls/events/control.hh>
#include <wh/controls/events/gamepad_axis.hh>
#include <wh/controls/events/gamepad_button.hh>
#include <wh/controls/events/mouse_button.hh>
#include <wh/controls/events/touch_button.hh>
#include <wh/controls/profile/wa_bindings.hh>

#include <initializer_list>

namespace wh::controls {

BindingSet default_bindings() {
    BindingSet set = wa_bindings();
    const auto add = [&set](std::initializer_list<Action> actions, std::initializer_list<Control> controls) {
        for (const Action action : actions) {
            for (const Control control : controls) {
                set.add(action, Trigger{.control = control});
            }
        }
    };
    const Control stick_left = Control::axis(GamepadAxis::LEFT_X, false);
    const Control stick_right = Control::axis(GamepadAxis::LEFT_X, true);
    const Control stick_up = Control::axis(GamepadAxis::LEFT_Y, false);
    const Control stick_down = Control::axis(GamepadAxis::LEFT_Y, true);

    add({Action::WALK_LEFT, Action::DIRECTION_LEFT, Action::SHAPE_PREVIOUS}, {GamepadButton::DPAD_LEFT, stick_left});
    add({Action::WALK_RIGHT, Action::DIRECTION_RIGHT, Action::SHAPE_NEXT}, {GamepadButton::DPAD_RIGHT, stick_right});
    add({Action::AIM_UP, Action::AIM_HOLD}, {stick_up});
    add({Action::AIM_DOWN, Action::AIM_HOLD}, {stick_down});
    add({Action::FIRE, Action::SKIP_REPLAY}, {GamepadButton::SOUTH});
    add({Action::JUMP, Action::MENU_BACK}, {GamepadButton::EAST});
    add({Action::BACKFLIP}, {GamepadButton::WEST});
    // The mouse's own buttons, as WA's are, then the gamepad's.
    add({Action::POINTER_PRIMARY}, {MouseButton::LEFT, GamepadButton::RIGHT_SHOULDER});
    add({Action::POINTER_SECONDARY}, {MouseButton::RIGHT, GamepadButton::NORTH});
    add({Action::POINTER_TERTIARY}, {MouseButton::MIDDLE});
    add({Action::NEXT_WORM}, {GamepadButton::LEFT_SHOULDER});
    add({Action::WEAPON_SETTING_NEXT}, {GamepadButton::DPAD_UP});
    add({Action::BOUNCE_TOGGLE}, {GamepadButton::DPAD_DOWN});
    add({Action::LOCK_FACING}, {GamepadButton::LEFT_STICK});
    add({Action::CENTRE_CAMERA}, {GamepadButton::RIGHT_STICK});
    add({Action::INSTANT_REPLAY}, {GamepadButton::BACK});
    add({Action::PAUSE_MENU}, {GamepadButton::START});
    // A front end's own weapon panel: the D-pad and the left stick move its
    // lit cell, SOUTH picks and EAST closes it. The keyboard is WA's there.
    add({Action::PANEL_LEFT}, {GamepadButton::DPAD_LEFT, stick_left});
    add({Action::PANEL_RIGHT}, {GamepadButton::DPAD_RIGHT, stick_right});
    add({Action::PANEL_UP}, {GamepadButton::DPAD_UP, stick_up});
    add({Action::PANEL_DOWN}, {GamepadButton::DPAD_DOWN, stick_down});
    add({Action::PANEL_PICK}, {GamepadButton::SOUTH});
    add({Action::PANEL_CLOSE}, {GamepadButton::EAST});
    // A front end's own view: the triggers zoom, the right stick moves the
    // pointer.
    add({Action::ZOOM_IN}, {Control::axis(GamepadAxis::RIGHT_TRIGGER, true)});
    add({Action::ZOOM_OUT}, {Control::axis(GamepadAxis::LEFT_TRIGGER, true)});
    add({Action::MOVE_VIEW}, {Control::axis(GamepadAxis::RIGHT_X, true)});
    // The touch overlay's buttons, as the gamepad's face buttons are: the
    // cluster by each thumb does what its gamepad twin does, FIRE picks from
    // the front end's panel too, and PANEL opens it like the right button
    // (tap to open, tap again to close). Not PANEL_CLOSE on the same button:
    // the panel would shut the frame it opens on.
    add({Action::FIRE, Action::SKIP_REPLAY, Action::PANEL_PICK}, {TouchButton::FIRE});
    add({Action::JUMP, Action::MENU_BACK}, {TouchButton::JUMP});
    add({Action::BACKFLIP}, {TouchButton::BACKFLIP});
    add({Action::WALK_LEFT, Action::DIRECTION_LEFT, Action::SHAPE_PREVIOUS, Action::PANEL_LEFT},
        {TouchButton::WALK_LEFT});
    add({Action::WALK_RIGHT, Action::DIRECTION_RIGHT, Action::SHAPE_NEXT, Action::PANEL_RIGHT},
        {TouchButton::WALK_RIGHT});
    add({Action::AIM_UP, Action::AIM_HOLD, Action::PANEL_UP}, {TouchButton::AIM_UP});
    add({Action::AIM_DOWN, Action::AIM_HOLD, Action::PANEL_DOWN}, {TouchButton::AIM_DOWN});
    add({Action::NEXT_WORM}, {TouchButton::NEXT_WORM});
    add({Action::POINTER_SECONDARY}, {TouchButton::PANEL});
    add({Action::PAUSE_MENU}, {TouchButton::PAUSE_MENU});
    add({Action::OPEN_CHAT}, {TouchButton::OPEN_CHAT});
    add({Action::WEAPON_SETTING_NEXT}, {TouchButton::SETTING_NEXT});
    add({Action::WEAPON_SETTING_PREVIOUS}, {TouchButton::SETTING_PREVIOUS});
    add({Action::BOUNCE_TOGGLE}, {TouchButton::BOUNCE});
    add({Action::ZOOM_IN}, {TouchButton::ZOOM_IN});
    add({Action::ZOOM_OUT}, {TouchButton::ZOOM_OUT});
    add({Action::CENTRE_CAMERA}, {TouchButton::CENTRE_CAMERA});
    add({Action::INSTANT_REPLAY}, {TouchButton::INSTANT_REPLAY});
    return set;
}

}  // namespace wh::controls
