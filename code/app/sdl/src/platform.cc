// SPDX-License-Identifier: GPL-3.0-or-later
#include <wh/sdl/platform.hh>

#include <SDL3/SDL_platform.h>
#include <SDL3/SDL_touch.h>

#include <string_view>

namespace wh::sdl {

bool is_android() {
#ifdef __ANDROID__
    return true;
#else
    const char* platform = SDL_GetPlatform();
    return platform != nullptr && platform == std::string_view("Android");
#endif
}

bool has_touch_screen() {
    int count = 0;
    SDL_TouchID* devices = SDL_GetTouchDevices(&count);
    if (devices == nullptr) {
        return false;
    }

    SDL_free(devices);
    return count > 0;
}

}  // namespace wh::sdl
