// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <wh/rmlui/picture.hh>

#include <RmlUi/Core/Types.h>
#ifndef RMLUI_SDL_VERSION_MAJOR
#define RMLUI_SDL_VERSION_MAJOR 3
#endif
#include <RmlUi_Renderer_SDL.h>

#include <SDL3/SDL_render.h>

#include <map>
#include <string>
#include <string_view>

namespace wh::rmlui {

// RmlUi's SDL renderer over a software SDL_Renderer, which also takes the
// pictures the app makes, as wh::rmlui::Renderer does for the GPU one: an
// image whose source is PICTURE_SOURCE and a name draws the picture set by
// that name, and one never set draws a clear pixel.
class SoftwareRenderer final : public RenderInterface_SDL {
public:
    explicit SoftwareRenderer(SDL_Renderer* renderer);

    // Upstream's BeginFrame clears the output to black, which here would
    // take the worlds already drawn under the pages with it: the same
    // setup without the clear. (Hides the base's, which is not virtual;
    // the interface is only ever begun as a SoftwareRenderer.)
    void BeginFrame();

    Rml::TextureHandle LoadTexture(Rml::Vector2i& texture_dimensions, const Rml::String& source) override;

    // The picture by `name` from the next time its texture loads; its bytes
    // are width * height * 4.
    void set_picture(std::string_view name, Picture&& picture);

private:
    SDL_Renderer* renderer_ = nullptr;
    std::map<std::string, Picture, std::less<>> pictures_;
};

}  // namespace wh::rmlui
