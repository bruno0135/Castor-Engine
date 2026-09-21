#include "ModuleWindow.h"
#include <SDL3/SDL.h>

ModuleWindow::ModuleWindow() = default;

ModuleWindow::~ModuleWindow() {
    CleanUp();
}

bool ModuleWindow::Init() {
    LOG("Initializing SDL3 and creating Window...");

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        LOG("SDL Video could not initialize! SDL_Error: {}", SDL_GetError());
        return false;
    }

    SDL_WindowFlags flags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE;
    window = SDL_CreateWindow("Castor Engine - OpenGL 4.6 (SDL3)", width, height, flags);

    if (!window) {
        LOG("Window could not be created! SDL_Error: {}", SDL_GetError());
        return false;
    }

    SDL_GetWindowSize(window, &width, &height);
    LOG("Window created successfully ({}x{})", width, height);
    return true;
}

void ModuleWindow::SetTitle(const char* title) {
    if (window) {
        SDL_SetWindowTitle(window, title);
    }
}

bool ModuleWindow::CleanUp() {
    if (window) {
        LOG("Destroying SDL Window");
        SDL_DestroyWindow(window);
        window = nullptr;
    }
    SDL_Quit();
    return true;
}
