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
    window = SDL_CreateWindow(title.c_str(), width, height, flags);

    if (!window) {
        LOG("Window could not be created! SDL_Error: {}", SDL_GetError());
        return false;
    }

    SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
    SDL_GetWindowSize(window, &width, &height);
    currentMode = WindowMode::Windowed;
    LOG("Window created successfully in Windowed mode ({}x{})", width, height);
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

WindowMode ModuleWindow::GetWindowMode() const {
    if (!window) return currentMode;
    SDL_WindowFlags flags = SDL_GetWindowFlags(window);
    if ((flags & SDL_WINDOW_FULLSCREEN) != 0) {
        return (currentMode == WindowMode::Fullscreen) ? WindowMode::Fullscreen : WindowMode::WindowedFullscreen;
    }
    if ((flags & SDL_WINDOW_BORDERLESS) != 0) {
        return WindowMode::WindowedFullscreen;
    }
    return WindowMode::Windowed;
}

void ModuleWindow::SetWindowMode(WindowMode mode) {
    if (!window) return;
    currentMode = mode;

    switch (mode) {
    case WindowMode::Windowed:
        SDL_SetWindowFullscreen(window, false);
        SDL_SetWindowBordered(window, true);
        if (width < 640 || height < 480) { width = 1600; height = 900; }
        SDL_SetWindowSize(window, width, height);
        SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
        LOG("[Window] Switched to Windowed mode ({}x{})", width, height);
        break;

    case WindowMode::WindowedFullscreen:
        // SDL3: passing nullptr as fullscreen mode engages Borderless Desktop Fullscreen
        SDL_SetWindowFullscreenMode(window, nullptr);
        SDL_SetWindowFullscreen(window, true);
        LOG("[Window] Switched to Windowed Fullscreen (Borderless Desktop)");
        break;

    case WindowMode::Fullscreen:
        SDL_SetWindowFullscreen(window, true);
        LOG("[Window] Switched to Exclusive Fullscreen mode");
        break;
    }
}

void ModuleWindow::ToggleFullscreen() {
    if (GetWindowMode() == WindowMode::Windowed) {
        SetWindowMode(WindowMode::WindowedFullscreen);
    } else {
        SetWindowMode(WindowMode::Windowed);
    }
}

bool ModuleWindow::IsFullscreen() const {
    if (window) {
        return (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN) != 0;
    }
    return false;
}

void ModuleWindow::SetFullscreen(bool fullscreen) {
    SetWindowMode(fullscreen ? WindowMode::WindowedFullscreen : WindowMode::Windowed);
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
