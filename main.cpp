#include<iostream>
#include <SDL3/SDL.h>
#include <cstdint>
#include <vector>
#include <algorithm>

struct App {
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    SDL_Texture* texture = nullptr;
    int width = 0;
    int height = 0;
    std::vector<uint32_t> pixels;
};

void resize(App& app) {
    SDL_GetWindowSizeInPixels(app.window, &app.width, &app.height);
    app.pixels.assign(app.width * app.height, 0);
    if (app.texture) SDL_DestroyTexture(app.texture);
    app.texture = SDL_CreateTexture(app.renderer, SDL_PIXELFORMAT_ARGB8888,
        SDL_TEXTUREACCESS_STREAMING, app.width, app.height);
}


void clear(App& app, uint32_t color) {
    for (uint32_t& p : app.pixels) p = color;
}

void fillRect(App& app, int x, int y, int w, int h, uint32_t color) {
    // Calc rect boundaries
    int x0 = std::max(x, 0);
    int y0 = std::max(y, 0);
    int x1 = std::min(x + w, app.width);
    int y1 = std::min(y + h, app.height);

    // Color the pixels to draw the rect
    for (int py = y0; py < y1; py++) {
        for (int px = x0; px < x1; px++) {
            app.pixels[py * app.width + px] = color;
        }
    }
}

void draw(App& app) {
    clear(app, 0xFFFAFAFA);
    fillRect(app, 50, 50, 200, 150, 0xFFE57373);
    fillRect(app, 150, 120, 200, 150, 0xFF64B5F6);
    fillRect(app, app.width - 100, app.height - 100, 300, 300, 0xFF81C784);

    SDL_UpdateTexture(app.texture, nullptr, app.pixels.data(), app.width * sizeof(uint32_t));
    SDL_RenderTexture(app.renderer, app.texture, nullptr, nullptr);
    SDL_RenderPresent(app.renderer);
}


int main(){


    App app;
    app.window = SDL_CreateWindow(
        "rnscratch",
        800, 600,
        SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY
    );
    app.renderer = SDL_CreateRenderer(app.window, nullptr);

    resize(app);
    draw(app);

    // Event loop
    bool running = true;
    SDL_Event event;
    while (running && SDL_WaitEvent(&event)){
        switch (event.type) {
            case SDL_EVENT_QUIT:
                running = false;
                break;
            case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
                resize(app);
                draw(app);
                break;
            case SDL_EVENT_WINDOW_EXPOSED:
                draw(app);
                break;
            default:
                break;
        }
    }

    // Cleanup
    SDL_DestroyTexture(app.texture);
    SDL_DestroyRenderer(app.renderer);
    SDL_DestroyWindow(app.window);
    SDL_Quit();

    return 0;
}
