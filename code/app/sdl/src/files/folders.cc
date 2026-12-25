// SPDX-License-Identifier: GPL-3.0-or-later
#include <wh/sdl/files/folders.hh>

#include <wh/sdl/messages.hh>
#include <wh/utils/utf8.hh>

#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_time.h>

#ifdef __ANDROID__
#include <SDL3/SDL_system.h>
#endif


#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace wh::sdl {

namespace {

// A FILETIME's high half sits above its low 32 bits.
constexpr std::uint32_t LOW_HALF_BITS = 32;

struct FreeSdlString {
    void operator()(char* text) const { SDL_free(text); }
};

std::filesystem::path folder_path(std::string_view text) {
    // SDL's path is UTF-8; as char8_t it keeps letters the local code page lacks.
    std::u8string units(text.size(), u8'\0');
    std::ranges::transform(text, units.begin(), [](char letter) { return static_cast<char8_t>(letter); });

    // SDL ends the path with a separator.
    return std::filesystem::path(units).parent_path();
}

}  // namespace

std::expected<std::filesystem::path, std::string> user_folder(const char* organisation, const char* name) {
#ifdef __ANDROID__
    const char* path = SDL_GetAndroidExternalStoragePath();
    if (path == nullptr) {
        return std::unexpected(last_error());
    }
    // SDL_GetAndroidExternalStoragePath возвращает путь БЕЗ слеша на конце,
    // поэтому folder_path() здесь вызывать не нужно (иначе обрежет /files)
    std::u8string units(std::string_view(path).size(), u8'\0');
    std::ranges::transform(std::string_view(path), units.begin(), [](char c) { return static_cast<char8_t>(c); });
    return std::filesystem::path(units);
#else
    const std::unique_ptr<char, FreeSdlString> path(SDL_GetPrefPath(organisation, name));
    if (!path) {
        return std::unexpected(last_error());
    }

    return folder_path(path.get());
#endif
}


std::expected<std::filesystem::path, std::string> base_folder() {
    const char* path = SDL_GetBasePath();
    if (path == nullptr) {
        return std::unexpected(last_error());
    }

    return folder_path(path);
}

std::expected<std::filesystem::path, std::string> asset_folder() {
#ifdef __ANDROID__
    // SDL reads the APK's assets by name, so the root is the empty path.
    return std::filesystem::path();
#else
    return base_folder();
#endif
}

std::expected<std::filesystem::path, std::string> home_folder() {
    const char* path = SDL_GetUserFolder(SDL_FOLDER_HOME);
    if (path == nullptr) {
        return std::unexpected(last_error());
    }

    return folder_path(path);
}

std::optional<std::uint64_t> file_write_time(const std::filesystem::path& path) {
    const std::string name = utils::utf8_text(path);
    SDL_PathInfo info{};
    if (!SDL_GetPathInfo(name.c_str(), &info) || info.type != SDL_PATHTYPE_FILE) {
        return std::nullopt;
    }

    Uint32 low = 0;
    Uint32 high = 0;
    SDL_TimeToWindows(info.modify_time, &low, &high);
    return (std::uint64_t{high} << LOW_HALF_BITS) | low;
}

}  // namespace wh::sdl
