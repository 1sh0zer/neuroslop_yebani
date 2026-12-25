// SPDX-License-Identifier: GPL-3.0-or-later
#include <wh/game/match/touch_layout.hh>

#include <algorithm>
#include <array>
#include <utility>

namespace wh::game {

namespace {

using controls::TouchButton;

// A button's size in points and its centre as a fraction of the window in
// the right-handed preset; the left-handed mirrors the fraction across the
// middle, and compact keeps the marked few at these places or its own.
struct Placed {
    TouchButton button;
    float centre_x = 0.0F;
    float centre_y = 0.0F;
    float side = 56.0F;
};

constexpr std::array FULL_PLACED{
    Placed{TouchButton::FIRE, 0.905F, 0.78F, 80.0F},
    Placed{TouchButton::JUMP, 0.815F, 0.895F, 64.0F},
    Placed{TouchButton::BACKFLIP, 0.815F, 0.675F, 56.0F},
    Placed{TouchButton::WALK_LEFT, 0.075F, 0.845F, 64.0F},
    Placed{TouchButton::WALK_RIGHT, 0.165F, 0.845F, 64.0F},
    Placed{TouchButton::AIM_UP, 0.06F, 0.655F, 56.0F},
    Placed{TouchButton::AIM_DOWN, 0.18F, 0.655F, 56.0F},
    Placed{TouchButton::NEXT_WORM, 0.705F, 0.80F, 56.0F},
    Placed{TouchButton::PANEL, 0.945F, 0.545F, 64.0F},
    Placed{TouchButton::PAUSE_MENU, 0.955F, 0.10F, 48.0F},
    Placed{TouchButton::OPEN_CHAT, 0.615F, 0.235F, 52.0F},
    Placed{TouchButton::SETTING_NEXT, 0.775F, 0.50F, 52.0F},
    Placed{TouchButton::SETTING_PREVIOUS, 0.695F, 0.50F, 52.0F},
    Placed{TouchButton::BOUNCE, 0.835F, 0.235F, 52.0F},
    Placed{TouchButton::ZOOM_IN, 0.945F, 0.235F, 52.0F},
    Placed{TouchButton::ZOOM_OUT, 0.835F, 0.36F, 52.0F},
    Placed{TouchButton::CENTRE_CAMERA, 0.945F, 0.36F, 52.0F},
    Placed{TouchButton::INSTANT_REPLAY, 0.715F, 0.36F, 52.0F},
};

constexpr std::array COMPACT_PLACED{
    Placed{TouchButton::FIRE, 0.92F, 0.82F, 84.0F},
    Placed{TouchButton::JUMP, 0.825F, 0.91F, 64.0F},
    Placed{TouchButton::PANEL, 0.95F, 0.60F, 60.0F},
    Placed{TouchButton::PAUSE_MENU, 0.955F, 0.10F, 48.0F},
    Placed{TouchButton::WALK_LEFT, 0.07F, 0.855F, 64.0F},
    Placed{TouchButton::WALK_RIGHT, 0.16F, 0.855F, 64.0F},
    Placed{TouchButton::AIM_UP, 0.06F, 0.68F, 52.0F},
    Placed{TouchButton::AIM_DOWN, 0.17F, 0.68F, 52.0F},
};

constexpr float MARGIN_POINTS = 4.0F;

bool shown(const TouchLayoutConfig& config, TouchButton button) {
    return (config.visible & (1U << std::to_underlying(button))) != 0;
}

}  // namespace

std::vector<TouchButtonRect> touch_button_rects(const TouchLayoutConfig& config, const TouchMetrics& metrics) {
    std::vector<TouchButtonRect> rects;
    if (!config.enabled || config.preset == TouchLayoutPreset::OFF || metrics.width <= 0 || metrics.height <= 0) {
        return rects;
    }

    const float density = metrics.density > 0.0F ? metrics.density : 1.0F;
    const float scale = static_cast<float>(std::clamp(config.scale_percent, 50, 200)) / 100.0F;
    const float margin = MARGIN_POINTS * density;

    // The reachable part of the window, or the window where none is set.
    const float safe_x = metrics.safe_width > 0 ? static_cast<float>(metrics.safe_x) : 0.0F;
    const float safe_y = metrics.safe_height > 0 ? static_cast<float>(metrics.safe_y) : 0.0F;
    const float safe_w = metrics.safe_width > 0 ? static_cast<float>(metrics.safe_width) : static_cast<float>(metrics.width);
    const float safe_h =
        metrics.safe_height > 0 ? static_cast<float>(metrics.safe_height) : static_cast<float>(metrics.height);

    const auto place = [&](const Placed& placed) {
        if (!shown(config, placed.button)) {
            return;
        }

        const float side = placed.side * density * scale;
        float centre_x = placed.centre_x * static_cast<float>(metrics.width);
        float centre_y = placed.centre_y * static_cast<float>(metrics.height);
        if (const auto& custom = config.custom.at(std::to_underlying(placed.button))) {
            centre_x = custom->first * static_cast<float>(metrics.width);
            centre_y = custom->second * static_cast<float>(metrics.height);
        } else if (config.preset == TouchLayoutPreset::LEFT_HANDED) {
            centre_x = static_cast<float>(metrics.width) - centre_x;
        }

        const float half = side / 2.0F;
        centre_x = std::clamp(centre_x, safe_x + margin + half, safe_x + safe_w - margin - half);
        centre_y = std::clamp(centre_y, safe_y + margin + half, safe_y + safe_h - margin - half);
        rects.push_back({.button = placed.button, .x = centre_x - half, .y = centre_y - half, .width = side, .height = side});
    };

    const auto place_all = [&](const auto& placed) {
        for (const Placed& one : placed) {
            place(one);
        }
    };

    if (config.preset == TouchLayoutPreset::COMPACT) {
        place_all(COMPACT_PLACED);
    } else {
        place_all(FULL_PLACED);
    }

    std::ranges::sort(rects, {}, &TouchButtonRect::button);
    return rects;
}

const char* touch_button_label(controls::TouchButton button) {
    switch (button) {
    case TouchButton::FIRE:
        return "FIRE";
    case TouchButton::JUMP:
        return "JUMP";
    case TouchButton::BACKFLIP:
        return "BFLIP";
    case TouchButton::WALK_LEFT:
        return "LEFT";
    case TouchButton::WALK_RIGHT:
        return "RIGHT";
    case TouchButton::AIM_UP:
        return "UP";
    case TouchButton::AIM_DOWN:
        return "DOWN";
    case TouchButton::NEXT_WORM:
        return "WORM";
    case TouchButton::PANEL:
        return "PANEL";
    case TouchButton::PAUSE_MENU:
        return "MENU";
    case TouchButton::OPEN_CHAT:
        return "CHAT";
    case TouchButton::SETTING_NEXT:
        return "FUSE+";
    case TouchButton::SETTING_PREVIOUS:
        return "FUSE-";
    case TouchButton::BOUNCE:
        return "BNC";
    case TouchButton::ZOOM_IN:
        return "ZOOM+";
    case TouchButton::ZOOM_OUT:
        return "ZOOM-";
    case TouchButton::CENTRE_CAMERA:
        return "CAM";
    case TouchButton::INSTANT_REPLAY:
        return "REPLAY";
    }

    return "";
}

}  // namespace wh::game
