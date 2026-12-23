#pragma once

#include <cstdint>

struct SDL_Window;
struct SDL_Renderer;
struct SDL_Texture;

class SdlWindow {
public:
    enum class Event { Redraw, Resize, Quit };

    SdlWindow(const char* title, int width, int height);
    ~SdlWindow();

    SdlWindow(const SdlWindow&) = delete;
    SdlWindow& operator=(const SdlWindow&) = delete;

    void resize();
    void pixelSize(int& width, int& height) const;
    void present(const std::uint32_t* pixels) const;
    Event waitEvent() const;

private:
    void createTexture();

    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    SDL_Texture* texture = nullptr;
    int textureWidth = 0;
    int textureHeight = 0;
};
