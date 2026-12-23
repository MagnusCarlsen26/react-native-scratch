#include "sdl_window.h"

#include <SDL3/SDL.h>

SdlWindow::SdlWindow(const char* title, int width, int height) {
    SDL_InitSubSystem(SDL_INIT_VIDEO);
    SDL_CreateWindowAndRenderer(title, width, height,
        SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY, &window, &renderer);
    createTexture();
}

SdlWindow::~SdlWindow() {
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

void SdlWindow::createTexture() {
    SDL_GetWindowSizeInPixels(window, &textureWidth, &textureHeight);
    texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
        SDL_TEXTUREACCESS_STREAMING, textureWidth, textureHeight);
}

void SdlWindow::resize() {
    SDL_DestroyTexture(texture);
    createTexture();
}

void SdlWindow::pixelSize(int& width, int& height) const {
    width = textureWidth;
    height = textureHeight;
}

void SdlWindow::present(const std::uint32_t* pixels) const {
    const int pitch = textureWidth * static_cast<int>(sizeof(std::uint32_t));
    // TODO: This updateTexture will reupload all pixels. There is a way to render only changed pixels.
    SDL_UpdateTexture(texture, nullptr, pixels, pitch);
    SDL_RenderTexture(renderer, texture, nullptr, nullptr);
    SDL_RenderPresent(renderer);
}

SdlWindow::Event SdlWindow::waitEvent() const {
    SDL_Event event;
    while (SDL_WaitEvent(&event)) {
        switch (event.type) {
            case SDL_EVENT_QUIT:
                return Event::Quit;
            case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
                return Event::Resize;
            case SDL_EVENT_WINDOW_EXPOSED:
                return Event::Redraw;
        }
    }
    return Event::Quit;
}
