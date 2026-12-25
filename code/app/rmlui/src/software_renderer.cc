// SPDX-License-Identifier: GPL-3.0-or-later
#include <software_renderer.hh>

#include <renderer.hh>

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace wh::rmlui {

namespace {

constexpr std::size_t RGBA = 4;

}  // namespace

SoftwareRenderer::SoftwareRenderer(SDL_Renderer* renderer) : RenderInterface_SDL(renderer) {}

Rml::TextureHandle SoftwareRenderer::LoadTexture(Rml::Vector2i& texture_dimensions, const Rml::String& source) {
    if (!source.starts_with(PICTURE_SOURCE)) {
        return RenderInterface_SDL::LoadTexture(texture_dimensions, source);
    }

    // A texture even for a picture not set yet: RmlUi never loads a source
    // again once it failed.
    const auto found = pictures_.find(std::string_view(source).substr(PICTURE_SOURCE.size()));
    if (found == pictures_.end()) {
        texture_dimensions = {1, 1};
        const std::vector<Rml::byte> clear(RGBA);
        return GenerateTexture(clear, texture_dimensions);
    }

    texture_dimensions = {found->second.width, found->second.height};
    return GenerateTexture(premultiplied(found->second.rgba), texture_dimensions);
}

void SoftwareRenderer::set_picture(std::string_view name, Picture&& picture) {
    pictures_.insert_or_assign(std::string(name), std::move(picture));
}

}  // namespace wh::rmlui
