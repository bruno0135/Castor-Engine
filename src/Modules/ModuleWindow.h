#pragma once

#include "Core/Module.h"
#include <string>

struct SDL_Window;

enum class WindowMode {
    Windowed = 0,          // Ventana estándar con bordes y barra de título (con cruz de cerrar)
    WindowedFullscreen,    // Ventana a pantalla completa sin bordes (Borderless Desktop Fullscreen)
    Fullscreen             // Pantalla completa exclusiva
};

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

    const char* GetTitle() const;
    void SetTitle(const char* title);

    WindowMode GetWindowMode() const;
    void SetWindowMode(WindowMode mode);
    void ToggleFullscreen();

    bool IsFullscreen() const;
    void SetFullscreen(bool fullscreen);

    bool IsBorderless() const;
    void SetBorderless(bool borderless);

    bool IsResizable() const;
    void SetResizable(bool resizable);

    void SetSize(int w, int h);

    float GetOpacity() const;
    void SetOpacity(float opacity);

private:
    SDL_Window* window = nullptr;
    int width = 1600;
    int height = 900;
    std::string title = "Castor Engine - OpenGL 4.6 (SDL3)";
    WindowMode currentMode = WindowMode::Windowed;
    bool isCleanedUp = false;
};
