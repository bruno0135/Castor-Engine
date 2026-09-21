#include "Core/Application.h"
#include <iostream>

int main(int argc, char* argv[]) {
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
