#include "ModuleInput.h"
#include "Core/Application.h"
#include "ModuleWindow.h"
#include <SDL3/SDL.h>
#include <imgui_impl_sdl3.h>

ModuleInput::ModuleInput() = default;

ModuleInput::~ModuleInput() = default;

bool ModuleInput::Init() {
    LOG("Initializing Input System (SDL3)");
    return true;
}

UpdateStatus ModuleInput::PreUpdate() {
    mouseDelta = {0.0f, 0.0f};
    mouseWheel = 0.0f;

    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        ImGui_ImplSDL3_ProcessEvent(&event);

        switch (event.type) {
        case SDL_EVENT_QUIT:
            LOG("Quit event received");
            return UPDATE_STOP;

        case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
        case SDL_EVENT_WINDOW_RESIZED:
            if (App->window) {
                App->window->OnResize(event.window.data1, event.window.data2);
            }
            break;

        case SDL_EVENT_MOUSE_MOTION:
            mousePos = {event.motion.x, event.motion.y};
            mouseDelta = {event.motion.xrel, event.motion.yrel};
            break;

        case SDL_EVENT_MOUSE_WHEEL:
            mouseWheel = event.wheel.y;
            break;

        case SDL_EVENT_KEY_DOWN:
            if (event.key.scancode == SDL_SCANCODE_ESCAPE) {
                // Keep running or exit if needed
            }
            break;

        default:
            break;
        }
    }

    return UPDATE_CONTINUE;
}

bool ModuleInput::IsKeyDown(int scancode) const {
    const bool* state = SDL_GetKeyboardState(nullptr);
    return state && state[scancode];
}

bool ModuleInput::IsMouseButtonDown(int button) const {
    float x, y;
    SDL_MouseButtonFlags flags = SDL_GetMouseState(&x, &y);
    return (flags & SDL_BUTTON_MASK(button)) != 0;
}

bool ModuleInput::CleanUp() {
    return true;
}
