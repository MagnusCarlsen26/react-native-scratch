#include "clip_stack.h"

#include <algorithm>

void ClipStack::reset(Rect bounds) {
    clips.assign(1, bounds);
}

void ClipStack::push(Rect rect) {
    clips.push_back(clip(rect));
}

void ClipStack::pop() {
    if (clips.size() > 1) {
        clips.pop_back();
    }
}

Rect ClipStack::clip(Rect rect) const {
    const Rect& active = clips.back();
    const int left = std::max(rect.x, active.x);
    const int top = std::max(rect.y, active.y);
    const int right = std::min(rect.x + rect.width, active.x + active.width);
    const int bottom = std::min(rect.y + rect.height, active.y + active.height);
    return {left, top, std::max(0, right - left), std::max(0, bottom - top)};
}
