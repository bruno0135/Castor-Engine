#include "Core/Application.h"
#include <SDL3/SDL.h>
#include <filesystem>
#include <iostream>

int main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    // Las rutas del motor (Assets/, Library/) son relativas al directorio de trabajo.
    // Si el .exe se lanza desde otra carpeta (acceso directo, doble clic en la release...),
    // se usa la carpeta del ejecutable, que es donde se empaqueta Assets/.
    std::error_code ec;
    if (!std::filesystem::exists("Assets", ec)) {
        if (const char* basePath = SDL_GetBasePath()) {
            std::filesystem::current_path(basePath, ec);
        }
    }

    Application app;
    if (!app.Init()) {
        std::cerr << "Application failed to initialize!\n";
        return -1;
    }

    UpdateStatus status = UPDATE_CONTINUE;
    while (status == UPDATE_CONTINUE) {
        status = app.Update();
    }

    if (!app.CleanUp()) {
        std::cerr << "Application cleanup failed!\n";
        return -1;
    }
    return 0;
}
