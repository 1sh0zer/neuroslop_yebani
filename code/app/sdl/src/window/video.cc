// SPDX-License-Identifier: GPL-3.0-or-later
#include <wh/sdl/window/video.hh>

#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_version.h>
#include <SDL3/SDL_video.h>

#include <format>

namespace wh::sdl {

Video::Video() : held_(false) {
    // Fingers are read as fingers: emulated mouse events would double every
    // tap and can never hold two at once, which aiming while firing needs.
    // The back button is the game's Escape on Android, not the system's way
    // out past a match's last save.
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, "0");
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
    SDL_SetHint(SDL_HINT_ANDROID_LOW_LATENCY_AUDIO, "1");
    // A phone's tilt is not a gamepad's stick.
    SDL_SetHint("SDL_ACCELEROMETER_AS_JOYSTICK", "0");
    held_ = SDL_InitSubSystem(SDL_INIT_VIDEO);
}

Video::~Video() {
    if (held_) {
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
    }
}

std::string version() {
    const int number = SDL_GetVersion();
    return std::format("{}.{}.{}", SDL_VERSIONNUM_MAJOR(number), SDL_VERSIONNUM_MINOR(number),
                       SDL_VERSIONNUM_MICRO(number));
}

std::string video_driver() {
    const char* driver = SDL_GetCurrentVideoDriver();
    return driver == nullptr ? std::string() : std::string(driver);
}

}  // namespace wh::sdl
