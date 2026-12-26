// SPDX-License-Identifier: GPL-3.0-or-later
#include <wh/game/match/touch_layout.hh>

#include <algorithm>
#include <utility>

namespace wh::game {

namespace {

using controls::TouchButton;

// A button's side in points, at 100% of the size percent: compact's few
// are bigger for being fewer.
float side_points(TouchButton button, bool compact) {
    switch (button) {
    case TouchButton::FIRE:
        return compact ? 76.0F : 72.0F;
    case TouchButton::JUMP:
        return compact ? 64.0F : 62.0F;
    case TouchButton::BACKFLIP:
        return 62.0F;
    case TouchButton::WALK_LEFT:
    case TouchButton::WALK_RIGHT:
        return compact ? 64.0F : 62.0F;
    case TouchButton::AIM_UP:
    case TouchButton::AIM_DOWN:
        return compact ? 52.0F : 62.0F;
    case TouchButton::NEXT_WORM:
        return 56.0F;
    case TouchButton::PANEL:
        return compact ? 60.0F : 56.0F;
    case TouchButton::PAUSE_MENU:
        return compact ? 52.0F : 48.0F;
    case TouchButton::OPEN_CHAT:
    case TouchButton::ZOOM_IN:
    case TouchButton::ZOOM_OUT:
    case TouchButton::CENTRE_CAMERA:
    case TouchButton::INSTANT_REPLAY:
        return 48.0F;
    case TouchButton::SETTING_NEXT:
    case TouchButton::SETTING_PREVIOUS:
    case TouchButton::BOUNCE:
        return 56.0F;
    }

    return 56.0F;
}

// The clusters' room: from the safe area's edge, and between neighbours.
// In points, so the gaps hold at any density; neighbours never overlap,
// whatever the window's shape or the buttons' scale.
constexpr float EDGE_POINTS = 12.0F;
constexpr float GAP_POINTS = 16.0F;
// The least room a button keeps to the safe area, where it was dragged or
// the window is too small for its cluster.
constexpr float MARGIN_POINTS = 4.0F;

bool shown(const TouchLayoutConfig& config, TouchButton button) {
    return (config.visible & (1U << std::to_underlying(button))) != 0;
}

// A centre held between lo and hi, or at their middle where the window
// holds less than the button.
float held_inside(float centre, float lo, float hi) {
    return lo > hi ? (lo + hi) / 2.0F : std::clamp(centre, lo, hi);
}

}  // namespace

std::vector<TouchButtonRect> touch_button_rects(const TouchLayoutConfig& config, const TouchMetrics& metrics) {
    std::vector<TouchButtonRect> rects;
    if (!config.enabled || config.preset == TouchLayoutPreset::OFF || metrics.width <= 0 || metrics.height <= 0) {
        return rects;
    }

    const float density = metrics.density > 0.0F ? metrics.density : 1.0F;
    const float scale = static_cast<float>(std::clamp(config.scale_percent, 50, 200)) / 100.0F;
    const float edge = EDGE_POINTS * density;
    const float gap = GAP_POINTS * density;
    const float margin = MARGIN_POINTS * density;
    const bool compact = config.preset == TouchLayoutPreset::COMPACT;
    const auto side_of = [&](TouchButton button) { return side_points(button, compact) * density * scale; };

    // The reachable part of the window, or the window where none is set.
    const float safe_x = metrics.safe_width > 0 ? static_cast<float>(metrics.safe_x) : 0.0F;
    const float safe_y = metrics.safe_height > 0 ? static_cast<float>(metrics.safe_y) : 0.0F;
    const float safe_w = metrics.safe_width > 0 ? static_cast<float>(metrics.safe_width) : static_cast<float>(metrics.width);
    const float safe_h =
        metrics.safe_height > 0 ? static_cast<float>(metrics.safe_height) : static_cast<float>(metrics.height);
    const float left = safe_x;
    const float right = safe_x + safe_w;
    const float top = safe_y;
    const float bottom = safe_y + safe_h;

    // One button at its centre: where it was dragged where it has a custom
    // place, mirrored for the left-handed thumb, then held inside the safe
    // area.
    const auto place = [&](TouchButton button, float centre_x, float centre_y) {
        if (!shown(config, button)) {
            return;
        }

        const float side = side_of(button);
        if (const auto& custom = config.custom.at(std::to_underlying(button))) {
            centre_x = custom->first * static_cast<float>(metrics.width);
            centre_y = custom->second * static_cast<float>(metrics.height);
        } else if (config.preset == TouchLayoutPreset::LEFT_HANDED) {
            centre_x = safe_x + safe_w - (centre_x - safe_x);
        }

        const float half = side / 2.0F;
        centre_x = held_inside(centre_x, safe_x + margin + half, safe_x + safe_w - margin - half);
        centre_y = held_inside(centre_y, safe_y + margin + half, safe_y + safe_h - margin - half);
        rects.push_back({.button = button, .x = centre_x - half, .y = centre_y - half, .width = side, .height = side});
    };

    if (compact) {
        // The menu at the top left, walking along the bottom left with the
        // aim above it, and fire big at the bottom right with the jump
        // beside it and the panel above.
        const float pause = side_of(TouchButton::PAUSE_MENU);
        place(TouchButton::PAUSE_MENU, left + edge + pause / 2.0F, top + edge + pause / 2.0F);

        const float walk = side_of(TouchButton::WALK_LEFT);
        const float aim = side_of(TouchButton::AIM_UP);
        const float walk_cx = left + edge + walk / 2.0F;
        const float walk_right_cx = walk_cx + walk + gap;
        const float walk_cy = bottom - edge - walk / 2.0F;
        const float aim_cy = walk_cy - walk / 2.0F - gap - aim / 2.0F;
        place(TouchButton::WALK_LEFT, walk_cx, walk_cy);
        place(TouchButton::WALK_RIGHT, walk_right_cx, walk_cy);
        place(TouchButton::AIM_UP, walk_cx, aim_cy);
        place(TouchButton::AIM_DOWN, walk_right_cx, aim_cy);

        const float fire = side_of(TouchButton::FIRE);
        const float fire_cy = walk_cy + walk / 2.0F - fire / 2.0F;
        place(TouchButton::FIRE, right - edge - fire / 2.0F, fire_cy);
        const float jump = side_of(TouchButton::JUMP);
        const float panel = side_of(TouchButton::PANEL);
        const float second_right = right - edge - fire - gap;
        place(TouchButton::JUMP, second_right - jump / 2.0F, bottom - edge - jump / 2.0F);
        place(TouchButton::PANEL, right - edge - panel / 2.0F, fire_cy - fire / 2.0F - gap - panel / 2.0F);
    } else {
        // Everything, by its thumb. Along the top: the menu, the camera
        // and the chat at the left, the zoom pair about the middle with
        // the replay beside them. Along the bottom left: walking, with
        // the aim above and below it. Along the bottom right, three
        // columns: fire big in the corner one, its bottom with the walking
        // row's, the fuse setting and the bounce above it; the jump, the
        // flip and the other fuse in the next; the panel and the next
        // worm in the third, row for row with the walking and the fuses.
        const float bar = side_of(TouchButton::PAUSE_MENU);
        const float bar_cy = top + edge + bar / 2.0F;
        const float menu_cx = left + edge + bar / 2.0F;
        const float camera_cx = menu_cx + bar + gap;
        const float chat_cx = camera_cx + bar + gap;
        place(TouchButton::PAUSE_MENU, menu_cx, bar_cy);
        place(TouchButton::CENTRE_CAMERA, camera_cx, bar_cy);
        place(TouchButton::OPEN_CHAT, chat_cx, bar_cy);

        // On a narrow window the zoom pair steps right, past the chat,
        // rather than over it.
        float zoom_out_cx = (left + right) / 2.0F - bar / 2.0F - gap / 2.0F;
        if (zoom_out_cx - bar / 2.0F < chat_cx + bar / 2.0F + gap) {
            zoom_out_cx = chat_cx + bar / 2.0F + gap + bar / 2.0F;
        }
        const float zoom_in_cx = zoom_out_cx + bar + gap;
        place(TouchButton::ZOOM_OUT, zoom_out_cx, bar_cy);
        place(TouchButton::ZOOM_IN, zoom_in_cx, bar_cy);
        // On a narrow window the replay drops to a second row rather than
        // over the zoom-in button beside it.
        const float replay_cx = zoom_in_cx + bar + gap;
        const float replay_cy = replay_cx + bar / 2.0F > right - margin ? bar_cy + bar + gap : bar_cy;
        place(TouchButton::INSTANT_REPLAY, replay_cx, replay_cy);

        const float walk = side_of(TouchButton::WALK_LEFT);
        const float aim = side_of(TouchButton::AIM_UP);
        const float down_cy = bottom - edge - aim / 2.0F;
        const float walk_cy = down_cy - aim / 2.0F - gap - walk / 2.0F;
        const float up_cy = walk_cy - walk / 2.0F - gap - aim / 2.0F;
        const float walk_left_cx = left + edge + walk / 2.0F;
        const float walk_right_cx = walk_left_cx + walk + gap;
        const float aim_cx = walk_left_cx + walk / 2.0F + gap / 2.0F;
        place(TouchButton::WALK_LEFT, walk_left_cx, walk_cy);
        place(TouchButton::WALK_RIGHT, walk_right_cx, walk_cy);
        place(TouchButton::AIM_UP, aim_cx, up_cy);
        place(TouchButton::AIM_DOWN, aim_cx, down_cy);

        const float fire = side_of(TouchButton::FIRE);
        const float flip = side_of(TouchButton::BACKFLIP);
        const float fuse = side_of(TouchButton::SETTING_NEXT);
        const float worm = side_of(TouchButton::NEXT_WORM);
        const float panel = side_of(TouchButton::PANEL);
        const float bounce = side_of(TouchButton::BOUNCE);
        const float jump = side_of(TouchButton::JUMP);
        const float fire_cy = walk_cy + walk / 2.0F - fire / 2.0F;
        const float fuse_cy = fire_cy - fire / 2.0F - gap - fuse / 2.0F;
        const float first_right = right - edge;
        const float second_right = first_right - fire - gap;
        const float third_right = second_right - std::max(jump, flip) - gap;
        place(TouchButton::FIRE, first_right - fire / 2.0F, fire_cy);
        place(TouchButton::SETTING_NEXT, first_right - fuse / 2.0F, fuse_cy);
        place(TouchButton::BOUNCE, first_right - bounce / 2.0F, fuse_cy - fuse / 2.0F - gap - bounce / 2.0F);
        place(TouchButton::JUMP, second_right - jump / 2.0F, bottom - edge - jump / 2.0F);
        place(TouchButton::BACKFLIP, second_right - flip / 2.0F, walk_cy);
        place(TouchButton::SETTING_PREVIOUS, second_right - fuse / 2.0F, fuse_cy);
        if (third_right - std::max(panel, worm) > walk_right_cx + walk / 2.0F + gap) {
            place(TouchButton::PANEL, third_right - panel / 2.0F, walk_cy);
            place(TouchButton::NEXT_WORM, third_right - worm / 2.0F, fuse_cy);
        } else {
            // A narrow window (a portrait phone): the panel and the next
            // worm stack in the second column, above its fuse, rather
            // than over the walking thumb.
            const float panel_cy = fuse_cy - fuse / 2.0F - gap - panel / 2.0F;
            place(TouchButton::PANEL, second_right - panel / 2.0F, panel_cy);
            place(TouchButton::NEXT_WORM, second_right - worm / 2.0F, panel_cy - panel / 2.0F - gap - worm / 2.0F);
        }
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
