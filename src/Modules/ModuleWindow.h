#pragma once

#include "Core/Module.h"

struct SDL_Window;

class ModuleWindow : public Module {
public:
    ModuleWindow();
    ~ModuleWindow() override;

    bool Init() override;
    bool CleanUp() override;

    SDL_Window* GetWindow() const { return window; }
    int GetWidth() const { return width; }
    int GetHeight() const { return height; }
    void OnResize(int w, int h) { width = w; height = h; }

    void SetTitle(const char* title);

private:
    SDL_Window* window = nullptr;
    int width = 1280;
    int height = 720;
};
