#include <cstddef>
#include <cstdint>
#include <thread>
#include <vector>

#include "src/libs/jsRuntime/js_runtime.h"
#include "src/libs/renderingEngine/bitmap_font.h"
#include "src/libs/renderingEngine/clip_stack.h"
#include "src/libs/renderingEngine/sdl_window.h"
#include "src/libs/viewToolkit/view.h"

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

void draw(App& app, const View& rootView) {
    clear(app, 0xFFFAFAFA);

    rootView.draw(app.clips, [&](Rect rect, std::uint32_t color) {
        fillRect(app, rect, color);
    });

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

    const View rootView{
        .frame = {50, 50, 200, 150},
        .backgroundColor = 0xFFE57373,
        .children = {
            {.frame = {100, 70, 200, 150}, .backgroundColor = 0xFF64B5F6, .children = {}},
        },
    };

    std::jthread jsThread([] {
        JsRuntime runtime;
        runtime.evaluate("6 * 7");
    });

    for (;;) {
        draw(app, rootView);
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
