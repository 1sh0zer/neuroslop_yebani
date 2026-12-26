// SPDX-License-Identifier: GPL-3.0-or-later
// The software presenter's blit: an indexed picture through the palette over
// a place of the canvas, nearest, with a clear index keeping what is under
// it — the GPU presenter's showing, on plain bytes.
#include <wh/gpu/software_presenter.hh>
#include <wh/renderer/raster/indexed_surface.hh>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <vector>

namespace {

using wh::renderer::IndexedSurface;

[[nodiscard]] wh::renderer::Palette palette() {
    wh::renderer::Palette colours{};
    for (int index = 0; index < 256; ++index) {
        colours[static_cast<std::size_t>(index)] = {.red = static_cast<std::uint8_t>(index),
                                                    .green = static_cast<std::uint8_t>(255 - index),
                                                    .blue = static_cast<std::uint8_t>(index * 2)};
    }

    return colours;
}

// The palette colour of `index` as RGBA8888 bytes: the format packs by
// value (red high, alpha low), so the bytes are endian-dependent.
[[nodiscard]] std::array<std::uint8_t, 4> colour(int index) {
    const std::uint32_t pixel = (static_cast<std::uint32_t>(index) << 24) |
                                (static_cast<std::uint32_t>(255 - index) << 16) |
                                (static_cast<std::uint32_t>(index * 2) << 8) | 0xFFU;
    std::array<std::uint8_t, 4> bytes{};
    std::memcpy(bytes.data(), &pixel, sizeof(pixel));
    return bytes;
}

struct Canvas {
    std::vector<std::uint8_t> bytes;
    wh::gpu::SoftwareCanvas view{};
};

[[nodiscard]] Canvas make_canvas(std::int32_t width, std::int32_t height, std::int32_t padding = 0,
                                 std::uint8_t fill = 0) {
    Canvas canvas;
    canvas.bytes.assign(static_cast<std::size_t>(width * 4 + padding) * static_cast<std::size_t>(height), fill);
    canvas.view = {.pixels = canvas.bytes.data(), .width = width, .height = height, .stride = width * 4 + padding};
    return canvas;
}

[[nodiscard]] std::array<std::uint8_t, 4> pixel(const Canvas& canvas, std::int32_t x, std::int32_t y) {
    const std::uint8_t* at =
        canvas.bytes.data() + static_cast<std::size_t>(y) * static_cast<std::size_t>(canvas.view.stride) +
        static_cast<std::size_t>(x) * 4;
    return {at[0], at[1], at[2], at[3]};
}

void put(IndexedSurface& surface, std::int32_t x, std::int32_t y, std::uint8_t index) {
    surface.bytes()[static_cast<std::size_t>(y) * static_cast<std::size_t>(surface.stride()) +
                    static_cast<std::size_t>(x)] = index;
}

}  // namespace

TEST_CASE("software blit shows the picture through the palette, pixel for pixel", "[software-presenter]") {
    IndexedSurface source{4, 2};
    put(source, 0, 0, 0);
    put(source, 1, 0, 1);
    put(source, 2, 0, 2);
    put(source, 3, 0, 3);
    put(source, 0, 1, 3);
    put(source, 1, 1, 2);
    put(source, 2, 1, 1);
    put(source, 3, 1, 0);

    auto canvas = make_canvas(4, 2);
    const wh::renderer::ClipRect place{.left = 0, .top = 0, .right = 4, .bottom = 2};
    REQUIRE(wh::gpu::blit_indexed(canvas.view, source, palette(), place).has_value());

    CHECK(pixel(canvas, 0, 0) == colour(0));
    CHECK(pixel(canvas, 1, 0) == colour(1));
    CHECK(pixel(canvas, 2, 0) == colour(2));
    CHECK(pixel(canvas, 3, 0) == colour(3));
    CHECK(pixel(canvas, 0, 1) == colour(3));
    CHECK(pixel(canvas, 3, 1) == colour(0));
}

TEST_CASE("software blit scales nearest over a larger place", "[software-presenter]") {
    IndexedSurface source{2, 2};
    put(source, 0, 0, 10);
    put(source, 1, 0, 20);
    put(source, 0, 1, 30);
    put(source, 1, 1, 40);

    auto canvas = make_canvas(4, 4);
    const wh::renderer::ClipRect place{.left = 0, .top = 0, .right = 4, .bottom = 4};
    REQUIRE(wh::gpu::blit_indexed(canvas.view, source, palette(), place).has_value());

    CHECK(pixel(canvas, 0, 0) == colour(10));
    CHECK(pixel(canvas, 1, 0) == colour(10));
    CHECK(pixel(canvas, 2, 0) == colour(20));
    CHECK(pixel(canvas, 3, 1) == colour(20));
    CHECK(pixel(canvas, 0, 2) == colour(30));
    CHECK(pixel(canvas, 3, 3) == colour(40));
}

TEST_CASE("software blit at another place leaves the rest of the canvas", "[software-presenter]") {
    IndexedSurface source{2, 1};
    put(source, 0, 0, 7);
    put(source, 1, 0, 8);

    auto canvas = make_canvas(6, 4, 0, 0xEE);
    const wh::renderer::ClipRect place{.left = 2, .top = 1, .right = 4, .bottom = 2};
    REQUIRE(wh::gpu::blit_indexed(canvas.view, source, palette(), place).has_value());

    CHECK(pixel(canvas, 2, 1) == colour(7));
    CHECK(pixel(canvas, 3, 1) == colour(8));
    CHECK(pixel(canvas, 1, 1) == std::array<std::uint8_t, 4>{0xEE, 0xEE, 0xEE, 0xEE});
    CHECK(pixel(canvas, 2, 0) == std::array<std::uint8_t, 4>{0xEE, 0xEE, 0xEE, 0xEE});
    CHECK(pixel(canvas, 2, 2) == std::array<std::uint8_t, 4>{0xEE, 0xEE, 0xEE, 0xEE});
}

TEST_CASE("software blit clipped at the canvas takes the part under it", "[software-presenter]") {
    IndexedSurface source{2, 1};
    put(source, 0, 0, 10);
    put(source, 1, 0, 20);

    auto canvas = make_canvas(3, 1);
    // The place hangs half off the left edge: the canvas pixel at 0 is over
    // the source's second pixel.
    const wh::renderer::ClipRect place{.left = -1, .top = 0, .right = 1, .bottom = 1};
    REQUIRE(wh::gpu::blit_indexed(canvas.view, source, palette(), place).has_value());

    CHECK(pixel(canvas, 0, 0) == colour(20));
    CHECK(pixel(canvas, 1, 0) == std::array<std::uint8_t, 4>{0, 0, 0, 0});
}

TEST_CASE("software blit with a clear index keeps what is under it", "[software-presenter]") {
    IndexedSurface source{3, 1};
    put(source, 0, 0, 0);
    put(source, 1, 0, 5);
    put(source, 2, 0, 0);

    auto canvas = make_canvas(3, 1, 0, 0xAB);
    const wh::renderer::ClipRect place{.left = 0, .top = 0, .right = 3, .bottom = 1};
    REQUIRE(wh::gpu::blit_indexed(canvas.view, source, palette(), place, std::uint8_t{0}).has_value());

    CHECK(pixel(canvas, 0, 0) == std::array<std::uint8_t, 4>{0xAB, 0xAB, 0xAB, 0xAB});
    CHECK(pixel(canvas, 1, 0) == colour(5));
    CHECK(pixel(canvas, 2, 0) == std::array<std::uint8_t, 4>{0xAB, 0xAB, 0xAB, 0xAB});
}

TEST_CASE("software blit into a place without pixels draws nothing", "[software-presenter]") {
    IndexedSurface source{2, 2};
    auto canvas = make_canvas(2, 2, 0, 0xEE);
    const wh::renderer::ClipRect place{.left = 1, .top = 1, .right = 1, .bottom = 2};
    REQUIRE(wh::gpu::blit_indexed(canvas.view, source, palette(), place).has_value());
    CHECK(pixel(canvas, 1, 1) == std::array<std::uint8_t, 4>{0xEE, 0xEE, 0xEE, 0xEE});
}

TEST_CASE("software blit respects the canvas stride", "[software-presenter]") {
    IndexedSurface source{2, 2};
    put(source, 0, 0, 1);
    put(source, 1, 0, 2);
    put(source, 0, 1, 3);
    put(source, 1, 1, 4);

    auto canvas = make_canvas(2, 2, 8, 0xEE);
    const wh::renderer::ClipRect place{.left = 0, .top = 0, .right = 2, .bottom = 2};
    REQUIRE(wh::gpu::blit_indexed(canvas.view, source, palette(), place).has_value());

    CHECK(pixel(canvas, 0, 0) == colour(1));
    CHECK(pixel(canvas, 1, 1) == colour(4));
    // The padding at each row's end is untouched.
    CHECK(canvas.bytes[8] == 0xEE);
    CHECK(canvas.bytes[static_cast<std::size_t>(canvas.view.stride) + 8] == 0xEE);
}

TEST_CASE("software fill clips to the canvas", "[software-presenter]") {
    auto canvas = make_canvas(3, 3);
    const wh::renderer::ClipRect rect{.left = -2, .top = 1, .right = 2, .bottom = 9};
    wh::gpu::fill_canvas(canvas.view, rect, {.red = 9, .green = 8, .blue = 7});

    const std::array<std::uint8_t, 4> filled{9, 8, 7, 255};
    CHECK(pixel(canvas, 0, 1) == filled);
    CHECK(pixel(canvas, 1, 2) == filled);
    CHECK(pixel(canvas, 2, 1) == std::array<std::uint8_t, 4>{0, 0, 0, 0});
    CHECK(pixel(canvas, 0, 0) == std::array<std::uint8_t, 4>{0, 0, 0, 0});
}
