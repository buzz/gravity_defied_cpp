#pragma once

#include <stdexcept>

#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <SDL2/SDL_ttf.h>

/**
 * RAII wrapper for SDL_Window.
 * Automatically destroys the window on destruction.
 * Non-copyable, movable.
 */
class SDLWindow {
private:
    SDL_Window* window = nullptr;

public:
    SDLWindow() = default;

    SDLWindow(const char* title, int x, int y, int w, int h, Uint32 flags)
        : window(SDL_CreateWindow(title, x, y, w, h, flags))
    {
        if (!window) {
            throw std::runtime_error(SDL_GetError());
        }
    }

    ~SDLWindow()
    {
        if (window) {
            SDL_DestroyWindow(window);
        }
    }

    // Non-copyable
    SDLWindow(const SDLWindow&) = delete;
    SDLWindow& operator=(const SDLWindow&) = delete;

    // Movable
    SDLWindow(SDLWindow&& other) noexcept
        : window(other.window)
    {
        other.window = nullptr;
    }

    SDLWindow& operator=(SDLWindow&& other) noexcept
    {
        if (this != &other) {
            if (window) {
                SDL_DestroyWindow(window);
            }
            window = other.window;
            other.window = nullptr;
        }
        return *this;
    }

    SDL_Window* get() const { return window; }
    explicit operator bool() const { return window != nullptr; }
};

/**
 * RAII wrapper for SDL_Renderer.
 * Automatically destroys the renderer on destruction.
 * Non-copyable, movable.
 */
class SDLRenderer {
private:
    SDL_Renderer* renderer = nullptr;

public:
    SDLRenderer() = default;

    SDLRenderer(SDL_Window* window, int index, Uint32 flags)
        : renderer(SDL_CreateRenderer(window, index, flags))
    {
        if (!renderer) {
            throw std::runtime_error(SDL_GetError());
        }
    }

    ~SDLRenderer()
    {
        if (renderer) {
            SDL_DestroyRenderer(renderer);
        }
    }

    // Non-copyable
    SDLRenderer(const SDLRenderer&) = delete;
    SDLRenderer& operator=(const SDLRenderer&) = delete;

    // Movable
    SDLRenderer(SDLRenderer&& other) noexcept
        : renderer(other.renderer)
    {
        other.renderer = nullptr;
    }

    SDLRenderer& operator=(SDLRenderer&& other) noexcept
    {
        if (this != &other) {
            if (renderer) {
                SDL_DestroyRenderer(renderer);
            }
            renderer = other.renderer;
            other.renderer = nullptr;
        }
        return *this;
    }

    SDL_Renderer* get() const { return renderer; }
    explicit operator bool() const { return renderer != nullptr; }
};