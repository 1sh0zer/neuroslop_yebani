// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <string>
#include <vector>

namespace wh::sdl {

// The bytes of `file`. On Android this reads from the APK's assets when the
// path is relative.
[[nodiscard]] std::expected<std::vector<std::uint8_t>, std::string> read_file(const std::filesystem::path& file);

}  // namespace wh::sdl
