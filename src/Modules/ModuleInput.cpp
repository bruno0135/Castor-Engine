#include "ModuleInput.h"
#include "Core/Application.h"
#include "ModuleWindow.h"
#include "ModuleModelLoader.h"
#include "ModuleRender.h"
#include "Modules/ModuleResources.h"
#include "Renderer/TextureLoader.h"
#include "Scene/GameObject.h"
#include "Scene/ComponentTexture.h"
#include <SDL3/SDL.h>
#include <imgui_impl_sdl3.h>
#include <filesystem>
#include <algorithm>
#include <functional>

ModuleInput::ModuleInput() = default;

ModuleInput::~ModuleInput() = default;

bool ModuleInput::Init() {
    LOG("Initializing Input System (SDL3)");
    return true;
}

UpdateStatus ModuleInput::PreUpdate() {
    mouseDelta = {0.0f, 0.0f};
    mouseWheel = 0.0f;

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

        case SDL_EVENT_DROP_FILE: {
            if (event.drop.data) {
                std::string filePath = event.drop.data;
                LOG("[Drag & Drop] File dropped on window: '{}'", filePath);

                std::filesystem::path p(filePath);
                std::string ext = p.extension().string();
                std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);

                if (ext == ".cmodel" || ext == ".cmesh" || ext == ".fbx" || ext == ".obj" || ext == ".dae" || ext == ".blend" || ext == ".3ds" || ext == ".ply" || ext == ".stl" || ext == ".gltf" || ext == ".glb") {
                    LOG("[Drag & Drop] Detected 3D model file ('{}'). Importing via Assimp...", ext);
                    if (App->modelLoader) {
                        App->modelLoader->LoadModel(filePath);
                    }
                } else if (ext == ".ctex" || ext == ".png" || ext == ".dds" || ext == ".jpg" || ext == ".jpeg" || ext == ".tga" || ext == ".bmp") {
                    LOG("[Drag & Drop] Detected texture file: '{}'", filePath);
                    std::shared_ptr<Castor::ResourceTexture> resTex = (App && App->resources)
                        ? App->resources->GetOrLoadTexture(filePath)
                        : nullptr;
                    auto tex = resTex ? resTex->GetTexture() : TextureLoader::LoadTexture(filePath);
                    if (tex) {
                        GameObject* target = App ? App->GetSelectedGameObject() : nullptr;
                        if (target) {
                            // Assign texture directly to selected GameObject's ComponentTexture
                            auto* compTex = target->GetComponent<ComponentTexture>();
                            if (!compTex) {
                                compTex = target->AddComponent<ComponentTexture>();
                            }
                            if (resTex) {
                                compTex->SetResource(resTex);
                            } else {
                                compTex->SetTexture(tex);
                                compTex->SetPath(filePath);
                            }
                            compTex->useCheckerboard = false;

                            // Also assign to any child GameObjects in hierarchy
                            std::function<void(GameObject*)> applyRecursive = [&](GameObject* go) {
                                for (const auto& ch : go->GetChildren()) {
                                    if (auto* ct = ch->GetComponent<ComponentTexture>()) {
                                        if (resTex) {
                                            ct->SetResource(resTex);
                                        } else {
                                            ct->SetTexture(tex);
                                            ct->SetPath(filePath);
                                        }
                                        ct->useCheckerboard = false;
                                    }
                                    applyRecursive(ch.get());
                                }
                            };
                            applyRecursive(target);
                            LOG("[Drag & Drop] Applied texture '{}' to selected GameObject '{}'!", p.filename().string(), target->GetName());
                        } else {
                            LOG("[Drag & Drop] No GameObject selected. Set active fallback texture to '{}'", p.filename().string());
                        }

                        if (App && App->render) {
                            App->render->activeTexture = tex;
                            App->render->textureMode = ModuleRender::TextureMode::DiffuseTexture;
                            App->render->textureEnabled = true;
                        }
                    }
                } else {
                    LOG("[Drag & Drop Warning] Unsupported file type: '{}'", ext);
                }
            }
            break;
        }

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
