// SPDX-License-Identifier: GPL-3.0-or-later
#include <wh/gpu/software_presenter.hh>

#include <wh/sdl/messages.hh>

#include <SDL3/SDL_pixels.h>
#include <SDL3/SDL_render.h>

#include <spdlog/spdlog.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <utility>

namespace wh::gpu {

namespace {

using Rgba = std::array<std::uint8_t, 4>;

[[nodiscard]] Rgba rgba_of(const assets::Rgb& colour) {
    return {colour.red, colour.green, colour.blue, std::uint8_t{255}};
}

}  // namespace

std::expected<void, std::string> blit_indexed(SoftwareCanvas canvas, const renderer::IndexedSurface& source,
                                              const renderer::Palette& palette, const renderer::ClipRect& place,
                                              std::optional<std::uint8_t> clear) {
    const std::int32_t place_width = place.right - place.left;
    const std::int32_t place_height = place.bottom - place.top;
    if (canvas.pixels == nullptr || canvas.width <= 0 || canvas.height <= 0 || place_width <= 0 ||
        place_height <= 0 || source.width() <= 0 || source.height() <= 0) {
        return {};
    }

    std::array<Rgba, 256> colours{};
    for (std::size_t index = 0; index < colours.size(); ++index) {
        colours[index] = rgba_of(palette[index]);
    }

    const renderer::ClipRect on{.left = std::max(place.left, std::int32_t{0}),
                                .top = std::max(place.top, std::int32_t{0}),
                                .right = std::min(place.right, canvas.width),
                                .bottom = std::min(place.bottom, canvas.height)};
    const std::span<const std::uint8_t> pixels = source.pixels();
    const std::int32_t stride = source.stride();

    for (std::int32_t y = on.top; y < on.bottom; ++y) {
        const auto source_y = static_cast<std::size_t>(
            (static_cast<std::int64_t>(y - place.top) * source.height()) / place_height);
        const std::uint8_t* source_row = pixels.data() + source_y * static_cast<std::size_t>(stride);
        std::uint8_t* canvas_row = canvas.pixels + static_cast<std::size_t>(y) * static_cast<std::size_t>(canvas.stride);

        for (std::int32_t x = on.left; x < on.right; ++x) {
            const auto source_x = static_cast<std::size_t>(
                (static_cast<std::int64_t>(x - place.left) * source.width()) / place_width);
            const std::uint8_t index = source_row[source_x];
            if (clear && index == *clear) {
                continue;
            }

            std::memcpy(canvas_row + static_cast<std::size_t>(x) * Rgba{}.size(), colours[index].data(), Rgba{}.size());
        }
    }

    return {};
}

void fill_canvas(SoftwareCanvas canvas, const renderer::ClipRect& rect, const assets::Rgb& colour) {
    if (canvas.pixels == nullptr || canvas.width <= 0 || canvas.height <= 0) {
        return;
    }

    const renderer::ClipRect on{.left = std::max(rect.left, std::int32_t{0}),
                                .top = std::max(rect.top, std::int32_t{0}),
                                .right = std::min(rect.right, canvas.width),
                                .bottom = std::min(rect.bottom, canvas.height)};
    const Rgba rgba = rgba_of(colour);

    for (std::int32_t y = on.top; y < on.bottom; ++y) {
        std::uint8_t* row = canvas.pixels + static_cast<std::size_t>(y) * static_cast<std::size_t>(canvas.stride);
        for (std::int32_t x = on.left; x < on.right; ++x) {
            std::memcpy(row + static_cast<std::size_t>(x) * rgba.size(), rgba.data(), rgba.size());
        }
    }
}

std::expected<SoftwarePresenter, std::string> SoftwarePresenter::create(const sdl::Window& window, bool vsync) {
    const SDL_PropertiesID properties = SDL_CreateProperties();
    if (properties == 0) {
        return std::unexpected(sdl::last_error());
    }

    SDL_SetPointerProperty(properties, SDL_PROP_RENDERER_CREATE_WINDOW_POINTER, window.get());
    SDL_SetStringProperty(properties, SDL_PROP_RENDERER_CREATE_NAME_STRING, "software");
    SDL_SetNumberProperty(properties, SDL_PROP_RENDERER_CREATE_PRESENT_VSYNC_NUMBER, vsync ? 1 : 0);

    Renderer renderer(SDL_CreateRendererWithProperties(properties));
    SDL_DestroyProperties(properties);
    if (!renderer) {
        return std::unexpected(sdl::last_error());
    }

    return SoftwarePresenter(std::move(renderer), Texture(nullptr));
}

std::expected<SoftwareCanvas, std::string> SoftwarePresenter::lock(const sdl::PixelSize& size,
                                                                  const assets::Rgb& clear) {
    if (locked_.pixels != nullptr) {
        return locked_;
    }

    if (size.width <= 0 || size.height <= 0) {
        return std::unexpected("a software canvas of no size");
    }

    if (texture_ == nullptr || size.width != texture_width_ || size.height != texture_height_) {
        texture_.reset(SDL_CreateTexture(renderer_.get(), SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_STREAMING,
                                          size.width, size.height));
        if (!texture_) {
            return std::unexpected(sdl::last_error());
        }

        SDL_SetTextureScaleMode(texture_.get(), SDL_SCALEMODE_NEAREST);
        texture_width_ = size.width;
        texture_height_ = size.height;
    }

    void* pixels = nullptr;
    int pitch = 0;
    if (!SDL_LockTexture(texture_.get(), nullptr, &pixels, &pitch)) {
        return std::unexpected(sdl::last_error());
    }

    locked_ = {.pixels = static_cast<std::uint8_t*>(pixels),
               .width = size.width,
               .height = size.height,
               .stride = pitch};
    fill_canvas(locked_, {.left = 0, .top = 0, .right = size.width, .bottom = size.height}, clear);
    return locked_;
}

void SoftwarePresenter::show_canvas() {
    if (locked_.pixels == nullptr) {
        return;
    }

    SDL_UnlockTexture(texture_.get());
    locked_.pixels = nullptr;

    if (!SDL_RenderTexture(renderer_.get(), texture_.get(), nullptr, nullptr)) {
        spdlog::warn("the software canvas isn't shown: {}", sdl::last_error());
    }
}

std::expected<void, std::string> SoftwarePresenter::present() {
    if (!SDL_RenderPresent(renderer_.get())) {
        return std::unexpected(sdl::last_error());
    }

    return {};
}

std::expected<void, std::string> software_blit(void* target, const renderer::IndexedSurface& source,
                                               const renderer::Palette& palette, const renderer::ClipRect& place,
                                               std::optional<std::uint8_t> clear) {
    const auto* presenter = static_cast<const SoftwarePresenter*>(target);
    if (presenter == nullptr) {
        return std::unexpected("a software picture drawn with no canvas");
    }

    return blit_indexed(presenter->locked_canvas(), source, palette, place, clear);
}

}  // namespace wh::gpu
