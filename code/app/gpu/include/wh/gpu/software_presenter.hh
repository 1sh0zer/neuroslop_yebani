// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <wh/renderer/palette/palette.hh>
#include <wh/renderer/raster/indexed_surface.hh>
#include <wh/sdl/window/window.hh>

#include <SDL3/SDL_render.h>
#include <SDL3/SDL_video.h>

#include <cstdint>
#include <expected>
#include <memory>
#include <optional>
#include <string>

namespace wh::gpu {

// A software frame's pixels: RGBA8888 rows `stride` bytes apart.
struct SoftwareCanvas {
    std::uint8_t* pixels = nullptr;
    std::int32_t width = 0;
    std::int32_t height = 0;
    std::int32_t stride = 0;
};

// `source` through `palette` over `place` of `canvas`, nearest, as the GPU
// presenter shows it: each canvas pixel in the place takes the palette
// colour of the source index under it. With `clear`, pixels of that index
// keep what the canvas holds, as under a sprite's index 0. A place outside
// the canvas is clipped to it; a place without pixels draws nothing.
std::expected<void, std::string> blit_indexed(SoftwareCanvas canvas, const renderer::IndexedSurface& source,
                                              const renderer::Palette& palette, const renderer::ClipRect& place,
                                              std::optional<std::uint8_t> clear = std::nullopt);

// `rect` of `canvas`, clipped to it, in one colour.
void fill_canvas(SoftwareCanvas canvas, const renderer::ClipRect& rect, const assets::Rgb& colour);

// The software frame's presenter, for a run with no GPU device: worlds are
// blitted into a streaming texture the software SDL_Renderer shows over the
// window, then the interface draws over it. No Vulkan is asked for, and no
// effect is done: the picture is shown through the palette, as the CPU
// backend's frames always are.
class SoftwarePresenter {
public:
    struct DestroyRenderer {
        void operator()(SDL_Renderer* renderer) const { SDL_DestroyRenderer(renderer); }
    };

    struct DestroyTexture {
        void operator()(SDL_Texture* texture) const { SDL_DestroyTexture(texture); }
    };

    using Renderer = std::unique_ptr<SDL_Renderer, DestroyRenderer>;
    using Texture = std::unique_ptr<SDL_Texture, DestroyTexture>;

    // The software rendering driver on `window`, presenting with vsync
    // where `vsync` asks it to wait, pacing the caller as the swapchain's
    // frames do.
    [[nodiscard]] static std::expected<SoftwarePresenter, std::string> create(const sdl::Window& window, bool vsync);

    SoftwarePresenter(SoftwarePresenter&&) noexcept = default;
    SoftwarePresenter& operator=(SoftwarePresenter&&) = delete;
    SoftwarePresenter(const SoftwarePresenter&) = delete;
    SoftwarePresenter& operator=(const SoftwarePresenter&) = delete;

    // The canvas at `size` (its texture made again at a new size), locked
    // for this frame's blits and cleared to `clear`, as the GPU path's
    // clear pass leaves the screen. The worlds blit into it through
    // software_blit until show_canvas.
    [[nodiscard]] std::expected<SoftwareCanvas, std::string> lock(const sdl::PixelSize& size,
                                                                  const assets::Rgb& clear);

    // The locked canvas unlocked and put on the renderer, under whatever
    // draws over it next (the interface).
    void show_canvas();

    // The frame shown. Waits for vsync when made with it.
    [[nodiscard]] std::expected<void, std::string> present();

    [[nodiscard]] SDL_Renderer* renderer() const { return renderer_.get(); }
    // The canvas locked now: the worlds blit into it through software_blit.
    [[nodiscard]] SoftwareCanvas locked_canvas() const { return locked_; }
    // What a software CommandBuffer carries for this presenter.
    [[nodiscard]] void* target() { return this; }

private:
    SoftwarePresenter(Renderer renderer, Texture texture) : renderer_(std::move(renderer)), texture_(std::move(texture)) {}

    Renderer renderer_;
    Texture texture_;
    SoftwareCanvas locked_{};
    // The last lock's clear, for clearing the output under the canvas.
    assets::Rgb clear_{};
    std::int32_t texture_width_ = 0;
    std::int32_t texture_height_ = 0;
};

// What a software WorldPicture draws with: the blit into the presenter's
// locked canvas, `target` being SoftwarePresenter* as a software
// CommandBuffer carries it.
[[nodiscard]] std::expected<void, std::string> software_blit(void* target, const renderer::IndexedSurface& source,
                                                             const renderer::Palette& palette,
                                                             const renderer::ClipRect& place,
                                                             std::optional<std::uint8_t> clear);

}  // namespace wh::gpu
