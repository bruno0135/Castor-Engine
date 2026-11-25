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

    SDL_WindowFlags flags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_FULLSCREEN;
    window = SDL_CreateWindow(title.c_str(), width, height, flags);

    if (!window) {
        LOG("Window could not be created! SDL_Error: {}", SDL_GetError());
        return false;
    }

    SDL_SetWindowFullscreen(window, true);
    SDL_GetWindowSize(window, &width, &height);
    LOG("Window created successfully in Fullscreen ({}x{})", width, height);
    return true;
}

const char* ModuleWindow::GetTitle() const {
    if (window) {
        return SDL_GetWindowTitle(window);
    }
    return title.c_str();
}

void ModuleWindow::SetTitle(const char* newTitle) {
    if (newTitle) {
        title = newTitle;
        if (window) {
            SDL_SetWindowTitle(window, newTitle);
        }
    }
}

bool ModuleWindow::IsFullscreen() const {
    if (window) {
        return (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN) != 0;
    }
    return false;
}

void ModuleWindow::SetFullscreen(bool fullscreen) {
    if (window) {
        SDL_SetWindowFullscreen(window, fullscreen);
    }
}

bool ModuleWindow::IsBorderless() const {
    if (window) {
        return (SDL_GetWindowFlags(window) & SDL_WINDOW_BORDERLESS) != 0;
    }
    return false;
}

void ModuleWindow::SetBorderless(bool borderless) {
    if (window) {
        SDL_SetWindowBordered(window, !borderless);
    }
}

bool ModuleWindow::IsResizable() const {
    if (window) {
        return (SDL_GetWindowFlags(window) & SDL_WINDOW_RESIZABLE) != 0;
    }
    return true;
}

void ModuleWindow::SetResizable(bool resizable) {
    if (window) {
        SDL_SetWindowResizable(window, resizable);
    }
}

void ModuleWindow::SetSize(int w, int h) {
    if (window && w > 0 && h > 0) {
        width = w;
        height = h;
        SDL_SetWindowSize(window, w, h);
    }
}

float ModuleWindow::GetOpacity() const {
    if (window) {
        return SDL_GetWindowOpacity(window);
    }
    return 1.0f;
}

void ModuleWindow::SetOpacity(float opacity) {
    if (window) {
        SDL_SetWindowOpacity(window, opacity);
    }
}

bool ModuleWindow::CleanUp() {
    if (isCleanedUp) return true;
    isCleanedUp = true;

    if (window) {
        LOG("Destroying SDL Window");
        SDL_DestroyWindow(window);
        window = nullptr;
    }
    SDL_Quit();
    return true;
}
