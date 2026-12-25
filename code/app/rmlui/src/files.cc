// SPDX-License-Identifier: GPL-3.0-or-later
#include <files.hh>

#include <SDL3/SDL_iostream.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
// NOLINTNEXTLINE(portability-restrict-system-includes): RmlUi seeks by C's SEEK_CUR and SEEK_END
#include <cstdio>
#include <string>

namespace wh::rmlui {

namespace {

std::string utf8_path(const Rml::String& path) {
    // RmlUi paths are UTF-8. Normalise separators for SDL and Android assets.
    std::string out = path;
    std::ranges::replace(out, '\\', '/');
    return out;
}

SDL_IOWhence seek_from(int origin) {
    switch (origin) {
    case SEEK_CUR:
        return SDL_IO_SEEK_CUR;
    case SEEK_END:
        return SDL_IO_SEEK_END;
    default:
        return SDL_IO_SEEK_SET;
    }
}

}  // namespace

Rml::FileHandle Files::Open(const Rml::String& path) {
    SDL_IOStream* stream = SDL_IOFromFile(utf8_path(path).c_str(), "rb");
    if (stream == nullptr) {
        return 0;
    }

    const Rml::FileHandle file = next_++;
    open_.emplace(file, stream);
    return file;
}

void Files::Close(Rml::FileHandle file) {
    const auto it = open_.find(file);
    if (it == open_.end()) {
        return;
    }
    SDL_CloseIO(it->second);
    open_.erase(it);
}

std::size_t Files::Read(void* buffer, std::size_t size, Rml::FileHandle file) {
    const auto it = open_.find(file);
    if (it == open_.end()) {
        return 0;
    }
    return SDL_ReadIO(it->second, buffer, size);
}

bool Files::Seek(Rml::FileHandle file, long offset, int origin) {
    const auto it = open_.find(file);
    if (it == open_.end()) {
        return false;
    }
    return SDL_SeekIO(it->second, static_cast<Sint64>(offset), seek_from(origin)) >= 0;
}

std::size_t Files::Tell(Rml::FileHandle file) {
    const auto it = open_.find(file);
    if (it == open_.end()) {
        return 0;
    }
    const Sint64 at = SDL_TellIO(it->second);
    return at < 0 ? 0 : static_cast<std::size_t>(at);
}

}  // namespace wh::rmlui
