#pragma once

#include <vector>

struct Rect {
    int x;
    int y;
    int width;
    int height;
};

class ClipStack {
public:
    void reset(Rect bounds);
    void push(Rect rect);
    void pop();
    Rect clip(Rect rect) const;

private:
    std::vector<Rect> clips{{0, 0, 0, 0}};
};
