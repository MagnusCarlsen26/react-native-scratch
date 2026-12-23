#pragma once

#include <cstdint>
#include <vector>

#include "../renderingEngine/clip_stack.h"

struct View {
    Rect frame;
    std::uint32_t backgroundColor;
    std::vector<View> children;

    template <typename PaintRect>
    void draw(ClipStack& clips, const PaintRect& paintRect, int parentX = 0, int parentY = 0) const {
        const Rect bounds{parentX + frame.x, parentY + frame.y, frame.width, frame.height};
        paintRect(bounds, backgroundColor);

        clips.push(bounds);
        for (const View& child : children) {
            child.draw(clips, paintRect, bounds.x, bounds.y);
        }
        clips.pop();
    }
};
