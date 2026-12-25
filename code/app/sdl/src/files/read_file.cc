// SPDX-License-Identifier: GPL-3.0-or-later
#include <wh/sdl/files/read_file.hh>

#include <wh/sdl/messages.hh>
#include <wh/utils/utf8.hh>

#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_stdinc.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace wh::sdl {

namespace {

struct FreeSdl {
    void operator()(void* data) const { SDL_free(data); }
};

}  // namespace

std::expected<std::vector<std::uint8_t>, std::string> read_file(const std::filesystem::path& file) {
    const std::string name = utils::utf8_text(file);
    std::size_t size = 0;
    std::unique_ptr<void, FreeSdl> data(SDL_LoadFile(name.c_str(), &size));
    if (!data) {
        return std::unexpected(last_error());
    }

    const auto* bytes = static_cast<const std::uint8_t*>(data.get());
    return std::vector<std::uint8_t>(bytes, bytes + size);
}

}  // namespace wh::sdl
