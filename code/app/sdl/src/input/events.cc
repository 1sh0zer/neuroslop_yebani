// SPDX-License-Identifier: GPL-3.0-or-later
#include <wh/sdl/input/events.hh>

#include <input/registered_events.hh>

#include <wh/sdl/input/gamepads.hh>

#include <spdlog/spdlog.h>

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_keycode.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_timer.h>
#include <SDL3/SDL_video.h>

#include <algorithm>
#include <cstdint>
#include <deque>
#include <map>
#include <optional>
#include <utility>

namespace wh::sdl {

namespace {

constexpr float UNSCALED = 1.0F;
// The size a finger's normalized place is taken over when SDL names no
// window for it, as the match's own first size.
constexpr int FALLBACK_WIDTH = 1280;
constexpr int FALLBACK_HEIGHT = 720;

Modifiers modifiers(std::uint32_t held) {
    return {.shift = (held & SDL_KMOD_SHIFT) != 0,
            .ctrl = (held & SDL_KMOD_CTRL) != 0,
            .alt = (held & SDL_KMOD_ALT) != 0,
            .gui = (held & SDL_KMOD_GUI) != 0,
            .caps_lock = (held & SDL_KMOD_CAPS) != 0,
            .num_lock = (held & SDL_KMOD_NUM) != 0,
            .scroll_lock = (held & SDL_KMOD_SCROLL) != 0};
}

KeyChanged key_changed(const SDL_KeyboardEvent& changed) {
    // Android's Back button is the host's way back, as Escape is the
    // keyboard's: the menu goes back by it, and a match pauses by it.
    const SDL_Scancode scancode =
        changed.scancode == SDL_SCANCODE_AC_BACK ? SDL_SCANCODE_ESCAPE : changed.scancode;
    return {.key = scancode,
            .layout_key = changed.key,
            .down = changed.down,
            .repeat = changed.repeat,
            .modifiers = modifiers(changed.mod)};
}

// Pixels per window coordinate; a window SDL doesn't know, as a pushed
// event's may be, is taken as unscaled.
float pixel_density(SDL_WindowID id) {
    SDL_Window* window = SDL_GetWindowFromID(id);
    if (window == nullptr) {
        return UNSCALED;
    }

    const float density = SDL_GetWindowPixelDensity(window);
    return density > 0.0F ? density : UNSCALED;
}

MouseButtonChanged mouse_button_changed(const SDL_MouseButtonEvent& changed) {
    const float density = pixel_density(changed.windowID);
    return MouseButtonChanged{.button = changed.button,
                              .down = changed.down,
                              .x = changed.x * density,
                              .y = changed.y * density,
                              .modifiers = modifiers(SDL_GetModState())};
}

MouseMoved mouse_moved(const SDL_MouseMotionEvent& moved) {
    const float density = pixel_density(moved.windowID);
    return {.x = moved.x * density,
            .y = moved.y * density,
            .dx = moved.xrel,
            .dy = moved.yrel,
            .modifiers = modifiers(SDL_GetModState())};
}

MouseWheel mouse_wheel(const SDL_MouseWheelEvent& turned) {
    return {.x = turned.x,
            .y = turned.y,
            .notches_x = turned.integer_x,
            .notches_y = turned.integer_y,
            .modifiers = modifiers(SDL_GetModState())};
}

// The window's size in pixels, for turning a finger's normalized place into
// the pixels the mouse events carry. A finger whose window SDL doesn't
// name is taken over the game's own window, which there is one of; the
// bare fallback is only for there being no window at all.
std::pair<int, int> window_pixels(SDL_WindowID id) {
    SDL_Window* window = SDL_GetWindowFromID(id);
    if (window == nullptr) {
        int count = 0;
        if (SDL_Window** const windows = SDL_GetWindows(&count); windows != nullptr && count > 0) {
            window = windows[0];
            static const bool warned = [] {
                spdlog::warn("a finger named no window: its place is taken over the first");
                return true;
            }();
            static_cast<void>(warned);
        }
    }

    int width = 0;
    int height = 0;
    if (window != nullptr && SDL_GetWindowSizeInPixels(window, &width, &height) && width > 0 && height > 0) {
        return {width, height};
    }

    return {FALLBACK_WIDTH, FALLBACK_HEIGHT};
}

// Each finger's last normalized place, for the move since it was last
// reported.
std::map<std::int64_t, std::pair<float, float>>& finger_places() {
    static std::map<std::int64_t, std::pair<float, float>> places;
    return places;
}

FingerDown finger_down(const SDL_TouchFingerEvent& down) {
    const auto [width, height] = window_pixels(down.windowID);
    finger_places()[down.fingerID] = {down.x, down.y};
    return {.finger_id = static_cast<std::int64_t>(down.fingerID),
            .x = down.x * static_cast<float>(width),
            .y = down.y * static_cast<float>(height),
            .pressure = down.pressure,
            .time_ms = SDL_GetTicks()};
}

FingerMoved finger_moved(const SDL_TouchFingerEvent& moved) {
    const auto [width, height] = window_pixels(moved.windowID);
    const auto& places = finger_places();
    const auto last = places.find(moved.fingerID);
    const float from_x = last != places.end() ? last->second.first : moved.x - moved.dx;
    const float from_y = last != places.end() ? last->second.second : moved.y - moved.dy;
    finger_places()[moved.fingerID] = {moved.x, moved.y};
    return {.finger_id = static_cast<std::int64_t>(moved.fingerID),
            .x = moved.x * static_cast<float>(width),
            .y = moved.y * static_cast<float>(height),
            .dx = (moved.x - from_x) * static_cast<float>(width),
            .dy = (moved.y - from_y) * static_cast<float>(height),
            .pressure = moved.pressure,
            .time_ms = SDL_GetTicks()};
}

FingerUp finger_up(const SDL_TouchFingerEvent& up) {
    const auto [width, height] = window_pixels(up.windowID);
    finger_places().erase(up.fingerID);
    return {.finger_id = static_cast<std::int64_t>(up.fingerID),
            .x = up.x * static_cast<float>(width),
            .y = up.y * static_cast<float>(height),
            .time_ms = SDL_GetTicks()};
}

FingerCanceled finger_canceled(const SDL_TouchFingerEvent& canceled) {
    const auto [width, height] = window_pixels(canceled.windowID);
    finger_places().erase(canceled.fingerID);
    return {.finger_id = static_cast<std::int64_t>(canceled.fingerID),
            .x = canceled.x * static_cast<float>(width),
            .y = canceled.y * static_cast<float>(height),
            .time_ms = SDL_GetTicks()};
}

// The application's own events, as the watch below collects them: on Android
// and iOS SDL sends them to the watch, not the queue the polls read.
std::deque<Event>& app_events() {
    static std::deque<Event> events;
    return events;
}

bool app_event_watch(void* /*userdata*/, SDL_Event* event) {
    switch (event->type) {
    case SDL_EVENT_WILL_ENTER_BACKGROUND:
        app_events().push_back(AppWillEnterBackground{});
        break;
    case SDL_EVENT_DID_ENTER_BACKGROUND:
        app_events().push_back(AppDidEnterBackground{});
        break;
    case SDL_EVENT_WILL_ENTER_FOREGROUND:
        app_events().push_back(AppWillEnterForeground{});
        break;
    case SDL_EVENT_DID_ENTER_FOREGROUND:
        app_events().push_back(AppDidEnterForeground{});
        break;
    case SDL_EVENT_LOW_MEMORY:
        app_events().push_back(AppLowMemory{});
        break;
    case SDL_EVENT_TERMINATING:
        app_events().push_back(AppTerminating{});
        break;
    default:
        break;
    }

    return true;
}

void ensure_app_watch() {
    static const bool watched = [] {
        SDL_AddEventWatch(app_event_watch, nullptr);
        return true;
    }();
    static_cast<void>(watched);
}

std::optional<Event> take_app_event() {
    ensure_app_watch();
    if (app_events().empty()) {
        return std::nullopt;
    }

    Event happened = app_events().front();
    app_events().pop_front();
    return happened;
}

// The event SDL's event is, for the events every poll knows.
std::optional<Event> event_of(const SDL_Event& event) {
    switch (event.type) {
    case SDL_EVENT_QUIT:
        return Quit{};
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        return WindowCloseRequested{};
    case SDL_EVENT_WINDOW_RESIZED:
        return WindowResized{.width = event.window.data1, .height = event.window.data2};
    case SDL_EVENT_WINDOW_MAXIMIZED:
        return WindowMaximized{};
    case SDL_EVENT_WINDOW_RESTORED:
        return WindowRestored{};
    case SDL_EVENT_WINDOW_ENTER_FULLSCREEN:
        return WindowEnteredFullscreen{};
    case SDL_EVENT_WINDOW_LEAVE_FULLSCREEN:
        return WindowLeftFullscreen{};
    case SDL_EVENT_WINDOW_FOCUS_GAINED:
        return WindowFocusGained{};
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        return WindowFocusLost{};
    case SDL_EVENT_DISPLAY_ADDED:
    case SDL_EVENT_DISPLAY_REMOVED:
    case SDL_EVENT_WINDOW_DISPLAY_CHANGED:
        return ScreensChanged{};
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP:
        return key_changed(event.key);
    case SDL_EVENT_TEXT_INPUT:
        // Copied now: SDL frees the text at the next poll.
        return TextTyped{.text = event.text.text != nullptr ? event.text.text : ""};
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        return mouse_button_changed(event.button);
    case SDL_EVENT_MOUSE_MOTION:
        return mouse_moved(event.motion);
    case SDL_EVENT_MOUSE_WHEEL:
        return mouse_wheel(event.wheel);
    case SDL_EVENT_WINDOW_MOUSE_LEAVE:
        return MouseLeft{};
    case SDL_EVENT_FINGER_DOWN:
        return finger_down(event.tfinger);
    case SDL_EVENT_FINGER_MOTION:
        return finger_moved(event.tfinger);
    case SDL_EVENT_FINGER_UP:
        return finger_up(event.tfinger);
    case SDL_EVENT_FINGER_CANCELED:
        return finger_canceled(event.tfinger);
    default:
        break;
    }

    // The application's events come through the watch (app_events above), so
    // one the queue also holds is not read twice.

    // Registered, so no case of its own.
    const std::uint32_t answered = folder_dialog_answered_type();
    if (answered != 0 && event.type == answered) {
        return FolderDialogAnswered{};
    }

    return std::nullopt;
}

bool from_a_gamepad(const SDL_Event& event) {
    switch (event.type) {
    case SDL_EVENT_GAMEPAD_ADDED:
    case SDL_EVENT_GAMEPAD_REMOVED:
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
    case SDL_EVENT_GAMEPAD_BUTTON_UP:
    case SDL_EVENT_GAMEPAD_AXIS_MOTION:
        return true;
    default:
        return false;
    }
}

}  // namespace

std::uint32_t folder_dialog_answered_type() {
    static const std::uint32_t REGISTERED_TYPE = SDL_RegisterEvents(1);
    return REGISTERED_TYPE;
}

std::optional<Event> poll_event() {
    if (auto happened = take_app_event()) {
        return happened;
    }

    SDL_Event event{};
    while (SDL_PollEvent(&event)) {
        if (auto happened = event_of(event)) {
            return happened;
        }
    }

    return std::nullopt;
}

std::optional<Event> poll_event(Gamepads& gamepads) {
    if (auto happened = take_app_event()) {
        return happened;
    }

    SDL_Event event{};
    while (SDL_PollEvent(&event)) {
        if (auto happened = from_a_gamepad(event) ? gamepads.gamepad_event(event) : event_of(event)) {
            return happened;
        }
    }

    return std::nullopt;
}

// While a gamepad is open, SDL wakes every millisecond of a wait to read it.
std::optional<Event> wait_event(Gamepads& gamepads, std::optional<std::uint64_t> until_ms) {
    // One wait: without a time, until an event; with one, for what's left
    // until it, and past it only what the queue holds. False for no event.
    const auto waited = [until_ms](SDL_Event& event) {
        if (!until_ms) {
            return SDL_WaitEvent(&event);
        }

        const std::uint64_t now = SDL_GetTicks();
        if (now >= *until_ms) {
            return SDL_PollEvent(&event);
        }

        return SDL_WaitEventTimeout(&event,
                                    static_cast<Sint32>(std::min<std::uint64_t>(*until_ms - now, SDL_MAX_SINT32)));
    };

    SDL_SetHint(SDL_HINT_AUTO_UPDATE_JOYSTICKS, "0");
    std::optional<Event> happened = take_app_event();
    SDL_Event event{};
    while (!happened && waited(event)) {
        happened = from_a_gamepad(event) ? gamepads.gamepad_event(event) : event_of(event);
        if (!happened) {
            happened = take_app_event();
        }
    }

    SDL_ResetHint(SDL_HINT_AUTO_UPDATE_JOYSTICKS);
    return happened;
}

}  // namespace wh::sdl
