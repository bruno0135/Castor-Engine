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
    droppedFiles.clear();

    int numKeys = 0;
    const bool* keys = SDL_GetKeyboardState(&numKeys);
    if (keys && numKeys > 0) {
        if (prevKeyboardState.size() != static_cast<size_t>(numKeys)) {
            prevKeyboardState.assign(numKeys, false);
            currentKeyboardState.assign(numKeys, false);
        } else {
            prevKeyboardState = currentKeyboardState;
        }
        for (int i = 0; i < numKeys; ++i) {
            currentKeyboardState[i] = keys[i];
        }
    }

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

        case SDL_EVENT_DROP_BEGIN:
            dropSessionActive = true;
            pendingDroppedFiles.clear();
            break;

        case SDL_EVENT_DROP_FILE: {
            if (event.drop.data) {
                pendingDroppedFiles.emplace_back(event.drop.data);
            }
            break;
        }

        case SDL_EVENT_DROP_COMPLETE:
            dropSessionActive = false;
            break;

        default:
            break;
        }
    }

    // Al terminar el arrastre, los archivos quedan disponibles durante este frame
    // (el editor decide que hacer con ellos: importarlos a Assets, aplicarlos...)
    if (!dropSessionActive && !pendingDroppedFiles.empty()) {
        droppedFiles = std::move(pendingDroppedFiles);
        pendingDroppedFiles.clear();
    }

    return UPDATE_CONTINUE;
}


bool ModuleInput::IsKeyDown(int scancode) const {
    const bool* state = SDL_GetKeyboardState(nullptr);
    return state && state[scancode];
}

bool ModuleInput::IsKeyPressed(int scancode) const {
    if (scancode >= 0 && scancode < static_cast<int>(currentKeyboardState.size())) {
        return currentKeyboardState[scancode] && !prevKeyboardState[scancode];
    }
    return false;
}

bool ModuleInput::IsMouseButtonDown(int button) const {
    float x, y;
    SDL_MouseButtonFlags flags = SDL_GetMouseState(&x, &y);
    return (flags & SDL_BUTTON_MASK(button)) != 0;
}

bool ModuleInput::CleanUp() {
    return true;
}
