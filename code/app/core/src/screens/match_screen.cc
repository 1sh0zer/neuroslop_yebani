// SPDX-License-Identifier: GPL-3.0-or-later
#include <screens/match_screen.hh>

#include <screens/match_zoom.hh>
#include <screens/screen_request.hh>
#include <screens/wheel_notches.hh>
#include <screens/world_picture.hh>

#include <wh/controls/actions/action.hh>
#include <wh/controls/actions/binding_set.hh>
#include <wh/controls/actions/trigger.hh>
#include <wh/controls/devices/devices.hh>
#include <wh/controls/devices/stick_pointer.hh>
#include <wh/controls/events/control.hh>
#include <wh/controls/events/pointer_motion.hh>
#include <wh/controls/profile/default_bindings.hh>
#include <wh/game/match/match.hh>
#include <wh/game/match/match_look.hh>
#include <wh/game/world/draw_backend.hh>
#include <wh/game/world/picture_sizes.hh>
#include <wh/gpu/zoom_canvas.hh>
#include <wh/renderer/gpu/layers.hh>
#include <wh/renderer/raster/indexed_surface.hh>
#include <wh/rmlui/ui.hh>
#include <wh/sdl/gpu/frame.hh>
#include <wh/sdl/gpu/gpu.hh>
#include <wh/sdl/window/window.hh>
#include <wh/ui/input.hh>

#include <spdlog/spdlog.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace wh::app {

namespace {

constexpr std::int64_t US_A_MS = 1000;

// The zoom's ways, each by the action that holds it.
struct ZoomAction {
    controls::Action action;
    MatchZoom::Way way;
};

constexpr std::array ZOOM_ACTIONS{ZoomAction{.action = controls::Action::ZOOM_IN, .way = MatchZoom::Way::CLOSER},
                                  ZoomAction{.action = controls::Action::ZOOM_OUT, .way = MatchZoom::Way::FARTHER}};

// The HUD picture's size for a screen of `screen` at the display's density
// `scale`: the screen in points. WA's HUD is drawn there at its own pixels
// and spread over the screen as the picture shows, so on a dense display
// (a phone) it is as large as the pages, not shrunk to absolute pixels on
// a window-sized picture; at 1x it is the screen, as it was. One thing is
// drawn at its own pixels whatever the picture's size: the weapon panel,
// 480 rows of it, centred with 24 of its raise above and below, so the
// picture is never shorter than the panel it must hold (on a phone that
// leaves the HUD smaller than the points would, and the panel fits).
constexpr float PANEL_ROWS = 480.0F;
constexpr float PANEL_RAISE = 24.0F;

sdl::PixelSize hud_size(const sdl::PixelSize& screen, float scale) {
    float density = scale > 0.0F ? scale : 1.0F;
    if (screen.height > 0) {
        density = std::min(density, static_cast<float>(screen.height) / (PANEL_ROWS + 2.0F * PANEL_RAISE));
    }

    const auto logical = [density](std::int32_t pixels) {
        return std::max(std::int32_t{1}, static_cast<std::int32_t>(std::lround(static_cast<float>(pixels) / density)));
    };
    return {.width = logical(screen.width), .height = logical(screen.height)};
}

}  // namespace

MatchScreen::MatchScreen(game::Match&& match, WorldPicture&& picture, WorldPicture&& hud,
                         std::optional<gpu::ZoomCanvas>&& canvas,
                         std::optional<renderer::gpu::DropShadow> shadow,
                         std::optional<renderer::gpu::Lighting> lighting,
                         std::optional<renderer::gpu::Particles> particles, std::optional<renderer::gpu::Bloom> bloom,
                         const sdl::PixelSize& screen, float hud_scale)
    : match_(std::move(match))
    , picture_(std::move(picture))
    , hud_(std::move(hud))
    , canvas_(std::move(canvas))
    , shadow_(shadow)
    , lighting_(lighting)
    , particles_(particles)
    , bloom_(bloom)
    , screen_(screen)
    , hud_scale_(hud_scale > 0.0F ? hud_scale : 1.0F)
    , sizes_{.world = {.width = screen.width, .height = screen.height}, .hud = std::nullopt} {
    set_bindings(controls::default_bindings());
}

std::expected<MatchScreen, std::string> MatchScreen::create(game::Match&& match, const sdl::GpuDevice& device,
                                                            SDL_GPUTextureFormat format, const sdl::PixelSize& size,
                                                            const game::MatchLook& look, float hud_scale) {
    // A match set to a backend before its screen gets a picture for it.
    auto picture = WorldPicture::create(device, format, size, match.backend());
    if (!picture) {
        return std::unexpected(std::move(picture.error()));
    }

    auto hud = WorldPicture::create(device, format, hud_size(size, hud_scale), match.backend(),
                                    game::PictureSizes::HUD_CLEAR);
    if (!hud) {
        return std::unexpected(std::move(hud.error()));
    }

    // No device, in software rendering: there is no canvas to copy the
    // screen with, so a zoomed match is drawn stretched over the screen
    // instead (draw_zoomed), without the canvas's smoothing.
    std::optional<gpu::ZoomCanvas> canvas;
    if (device.get()) {
        auto made = gpu::ZoomCanvas::create(device, format);
        if (!made) {
            return std::unexpected(std::move(made.error()));
        }

        canvas = std::move(*made);
    }

    if (auto shown = match.show(size.width, size.height, look); !shown) {
        return std::unexpected(std::move(shown.error()));
    }

    spdlog::info("match: drop shadow {}", look.drop_shadow ? "on" : "off");
    spdlog::info("match: lighting {}", look.lighting ? "on" : "off");
    spdlog::info("match: particles {}", look.particles ? "on" : "off");
    spdlog::info("match: bloom {}", look.bloom ? "on" : "off");
    const auto shadow = look.drop_shadow ? std::optional(renderer::gpu::DropShadow{}) : std::nullopt;
    const auto lighting = look.lighting ? std::optional(renderer::gpu::Lighting{}) : std::nullopt;
    const auto particles = look.particles ? std::optional(renderer::gpu::Particles{}) : std::nullopt;
    const auto bloom = look.bloom ? std::optional(renderer::gpu::Bloom{}) : std::nullopt;
    return MatchScreen(std::move(match), std::move(*picture), std::move(*hud), std::move(canvas), shadow, lighting,
                       particles, bloom, size, hud_scale);
}

void MatchScreen::advance(std::uint64_t now_ms, controls::Devices& devices) {
    zoom_.advance(now_ms);
    match_.advance(now_ms, devices);
}

void MatchScreen::set_bindings(const controls::BindingSet& bindings) {
    for (std::size_t way = 0; way < ZOOM_ACTIONS.size(); ++way) {
        zoom_controls_.at(way).clear();
        for (const controls::Trigger& trigger : bindings.triggers(ZOOM_ACTIONS.at(way).action)) {
            zoom_controls_.at(way).push_back(trigger.control);
        }
    }

    std::optional<controls::StickPointerOptions> stick;
    for (const controls::Trigger& trigger : bindings.triggers(controls::Action::MOVE_VIEW)) {
        stick = stick ? stick : controls::stick_of(trigger.control);
    }

    // The same stick keeps the part of a pixel it hasn't moved yet.
    if (!stick) {
        stick_.reset();
    } else if (!stick_ || stick_->options() != *stick) {
        stick_.emplace(*stick);
    }
}

void MatchScreen::hold_zoom(const controls::Devices& devices) {
    for (std::size_t way = 0; way < ZOOM_ACTIONS.size(); ++way) {
        const bool held = std::ranges::any_of(zoom_controls_.at(way),
                                              [&devices](controls::Control control) { return devices.down(control); });
        if (std::exchange(zoom_held_.at(way), held) == held || !zooms()) {
            continue;
        }

        if (held && !std::exchange(zoomed_by_controls_, true)) {
            spdlog::debug("the match zooms by a control held");
        }

        zoom_.hold(ZOOM_ACTIONS.at(way).way, held);
    }
}

void MatchScreen::scroll(controls::Devices& devices, std::uint64_t now_ms) {
    const std::uint64_t passed_ms = scrolled_ms_ && now_ms > *scrolled_ms_ ? now_ms - *scrolled_ms_ : 0;
    scrolled_ms_ = now_ms;
    // A stall scrolls as far as the stick's longest frame.
    const std::int64_t passed_us =
        std::min(static_cast<std::int64_t>(passed_ms) * US_A_MS, controls::StickPointer::LONGEST_FRAME_US);
    // The stick's pixels are the screen's, each of the match's several of
    // them when zoomed in: the time is cut to as many times less.
    const auto stick_us = static_cast<std::int64_t>(static_cast<double>(passed_us) / zoom_.scale());
    // In a match this machine plays the stick is WA's pointer, which moves
    // the camera, the cursor and over the weapon panel as the mouse does.
    if (!stick_) {
        return;
    }

    if (match_.live()) {
        static_cast<void>(stick_->advance(devices, stick_us));
        return;
    }

    const controls::PointerMotion moved = stick_->motion(devices, stick_us);
    if (moved == controls::PointerMotion{}) {
        return;
    }

    if (!std::exchange(scrolled_, true)) {
        spdlog::debug("the match's view scrolls by a gamepad's stick");
    }

    match_.pan_camera(moved.dx, moved.dy);
}

bool MatchScreen::set_backend(const sdl::GpuDevice& device, game::DrawBackend backend) {
    // The match switches once both its pictures take the backend's frames,
    // which they do together or not at all.
    if (!WorldPicture::use_all(device, backend, {&picture_, &hud_}, "the match")) {
        return false;
    }

    match_.set_backend(backend);
    if (!zooms()) {
        zoom_ = {};
    }

    return true;
}

// Both backends zoom: the GPU through its canvas, the CPU by drawing its
// smaller picture stretched over the screen.
bool MatchScreen::zooms() const { return true; }

std::expected<void, std::string> MatchScreen::draw(const sdl::GpuDevice& device, const sdl::CommandBuffer& commands,
                                                   const sdl::SwapchainTexture& screen) {
    if (screen.texture == nullptr) {
        return {};
    }

    screen_ = {.width = static_cast<std::int32_t>(screen.width), .height = static_cast<std::int32_t>(screen.height)};
    const gpu::ZoomView view = gpu::zoom_view(screen_, zoom_.scale());
    picture_.resize(device, view.picture, "the match");
    // The HUD is drawn on a picture of its own over the world's, at the
    // screen's points, and spread over the screen as it shows: it keeps
    // its size as the world zooms beneath it, and on a dense display it
    // is as large there as the pages are.
    const bool zoomed = zoom_.zoomed();
    hud_.resize(device, hud_size(screen_, hud_scale_), "the match's HUD");
    if (!zoomed && canvas_) {
        canvas_->release();
    }

    if (const game::PictureSizes sizes = pictures(); sizes != sizes_) {
        match_.resize(sizes);
        sizes_ = sizes;
    }

    const renderer::ClipRect all{.left = 0, .top = 0, .right = screen_.width, .bottom = screen_.height};
    const game::MatchFrame frame = match_.frame();
    auto drawn = zoomed ? draw_zoomed(commands, screen, view, frame)
                        : picture_.draw(commands, screen, all, frame.drawn, frame.palette,
                                        {.layers = frame.layers,
                                         .shadow = shadow_,
                                         .lighting = lighting_,
                                         .particles = particles_,
                                         .bloom = bloom_,
                                         .inputs = &frame.effects});
    if (drawn && frame.hud) {
        drawn = hud_.draw(commands, screen, all, *frame.hud, frame.palette);
    }

    if (!drawn) {
        // A picture may hold no texture now, so the next frame sends each again.
        match_.forget();
    }

    return drawn;
}

std::expected<void, std::string> MatchScreen::draw_zoomed(const sdl::CommandBuffer& commands,
                                                          const sdl::SwapchainTexture& screen,
                                                          const gpu::ZoomView& view, const game::MatchFrame& frame) {
    const WorldEffects effects{.layers = frame.layers,
                               .shadow = shadow_,
                               .lighting = lighting_,
                               .particles = particles_,
                               .bloom = bloom_,
                               .inputs = &frame.effects};
    // A picture that stayed at another size is spread over the same part
    // of the canvas.
    const renderer::ClipRect placed{
        .left = 0, .top = 0, .right = view.picture.width * view.times, .bottom = view.picture.height * view.times};
    // The canvas is the GPU's alone: in software rendering (or a canvas
    // that failed) the smaller picture is spread over the screen as it is.
    std::optional<sdl::SwapchainTexture> canvas;
    if (canvas_ && !commands.is_software()) {
        if (auto made = canvas_->canvas(commands.get(), gpu::zoom_canvas_size(screen_, MatchZoom::MOST_SCALE)); made) {
            canvas = *made;
        } else if (!std::exchange(canvas_refused_, true)) {
            spdlog::warn("the match is shown zoomed without its smoothing: {}", made.error());
        }
    }

    if (!canvas) {
        const renderer::ClipRect all{.left = 0, .top = 0, .right = screen_.width, .bottom = screen_.height};
        return picture_.draw(commands, screen, all, frame.drawn, frame.palette, effects);
    }

    if (auto drawn = picture_.draw(commands, *canvas, placed, frame.drawn, frame.palette, effects); !drawn) {
        return drawn;
    }

    if (canvas_) {
        canvas_->show(commands.get(), screen, view.crop);
    }
    return {};
}

game::PictureSizes MatchScreen::pictures() const {
    game::PictureSizes sizes{.world = {.width = picture_.width(), .height = picture_.height()}, .hud = std::nullopt};
    sizes.hud = {.width = hud_.width(), .height = hud_.height()};
    return sizes;
}

bool MatchScreen::apply_input(const ui::Event& event, rmlui::UI& /*ui*/) {
    if (const auto* key = std::get_if<ui::KeyChanged>(&event)) {
        // In a match this machine plays Escape is the game's pause menu, where
        // the player put it.
        if (key->key != ui::Key::ESCAPE || match_.live()) {
            return false;
        }

        // A repeat is of a press made before the match was shown.
        left_ = left_ || (key->down && !key->repeat);
        return true;
    }

    // In a match this machine plays the gamepad's B is the game's jump.
    if (const auto* changed = std::get_if<ui::ActionChanged>(&event);
        changed != nullptr && changed->action == ui::UIAction::BACK && !match_.live()) {
        left_ = left_ || changed->down;
        return true;
    }

    if (const auto* turned = std::get_if<ui::PointerWheel>(&event)) {
        if (zooms()) {
            zoom_.step(wheel_.turn(turned->y));
        }

        return true;
    }

    return false;
}

bool MatchScreen::left() const {
    const std::optional<game::MatchEnd> end = match_.end();
    return left_ || (end && (match_.live() || *end != game::MatchEnd::UNPORTED_STEP));
}

ScreenRequest MatchScreen::apply_action(std::string_view /*action*/, rmlui::UI& /*ui*/) { return ScreenRequest::NONE; }

}  // namespace wh::app
