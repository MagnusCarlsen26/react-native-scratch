#include <cstddef>
#include <cstdint>
#include <vector>

#include "src/libs/renderingEngine/bitmap_font.h"
#include "src/libs/renderingEngine/clip_stack.h"
#include "src/libs/renderingEngine/sdl_window.h"

struct App {
    int width = 0;
    int height = 0;
    std::vector<uint32_t> pixels;
    ClipStack clips;
};

void resizeFramebuffer(App& app, const SdlWindow& window) {
    window.pixelSize(app.width, app.height);
    app.pixels.assign(static_cast<std::size_t>(app.width) * app.height, 0);
    app.clips.reset({0, 0, app.width, app.height});
}

void clear(App& app, uint32_t color) {
    for (uint32_t& p : app.pixels) p = color;
}

void fillRect(App& app, Rect rect, uint32_t color) {
    const Rect visible = app.clips.clip(rect);
    if (visible.width == 0 || visible.height == 0) {
        return;
    }

    for (int py = visible.y; py < visible.y + visible.height; py++) {
        for (int px = visible.x; px < visible.x + visible.width; px++) {
            app.pixels[py * app.width + px] = color;
        }
    }
}

void draw(App& app) {
    clear(app, 0xFFFAFAFA);
    const Rect redRect{50, 50, 200, 150};
    fillRect(app, redRect, 0xFFE57373);

    app.clips.push(redRect);
    fillRect(app, {150, 120, 200, 150}, 0xFF64B5F6);
    app.clips.pop();

    fillRect(app, {app.width - 100, app.height - 100, 300, 300}, 0xFF81C784);

    const auto paintTextPixel = [&](Rect rect) {
        fillRect(app, rect, 0xFF222222);
    };
    bitmap_font::drawText("ABCDEFGHIJKLMNOPQRSTUVWXYZ", 50, 230, 2, paintTextPixel);
    bitmap_font::drawText("0123456789", 50, 260, 3, paintTextPixel);
}

int main() {
    SdlWindow window("rnscratch", 800, 600);
    App app;
    resizeFramebuffer(app, window);

    for (;;) {
        draw(app);
        window.present(app.pixels.data());

        switch (window.waitEvent()) {
            case SdlWindow::Event::Resize:
                window.resize();
                resizeFramebuffer(app, window);
                break;
            case SdlWindow::Event::Redraw:
                break;
            case SdlWindow::Event::Quit:
                return 0;
        }
    }
}
