#include "ModuleInput.h"
#include "Core/Application.h"
#include "ModuleWindow.h"
#include "ModuleEditor.h"
#include "Modules/ModuleResources.h"
#include "Resources/AssetMeta.h"
#include "Scene/SceneSerializer.h"
#include <SDL3/SDL.h>
#include <imgui_impl_sdl3.h>
#include <filesystem>
#include <algorithm>
#include <format>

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
            ProcessDroppedFiles();
            break;

        default:
            break;
        }
    }

    if (!dropSessionActive && !pendingDroppedFiles.empty()) {
        ProcessDroppedFiles();
    }

    return UPDATE_CONTINUE;
}

void ModuleInput::ProcessDroppedFiles() {
    if (pendingDroppedFiles.empty()) return;

    std::vector<std::string> files = std::move(pendingDroppedFiles);
    pendingDroppedFiles.clear();

    std::string assetsRoot = (App && App->resources) ? App->resources->GetAssetsDirectory() : "Assets";
    std::string targetDir = (App && App->editor && !App->editor->GetCurrentAssetsDir().empty())
        ? App->editor->GetCurrentAssetsDir()
        : assetsRoot;

    std::error_code ec;
    std::filesystem::create_directories(targetDir, ec);

    auto toLower = [](std::string s) {
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return s;
    };

    auto isSupportedExt = [&](const std::string& ext) -> int {
        // Priority: 1 = texture (compile first), 2 = mesh, 3 = model, 4 = scene, 0 = unsupported
        if (ext == ".ctex" || ext == ".png" || ext == ".dds" || ext == ".jpg" || ext == ".jpeg" || ext == ".tga" || ext == ".bmp") {
            return 1;
        }
        if (ext == ".cmesh") {
            return 2;
        }
        if (ext == ".cmodel" || ext == ".fbx" || ext == ".obj" || ext == ".dae" || ext == ".blend" || ext == ".3ds" || ext == ".ply" || ext == ".stl" || ext == ".gltf" || ext == ".glb") {
            return 3;
        }
        if (ext == SceneSerializer::SCENE_EXTENSION) {
            return 4;
        }
        return 0;
    };

    // Expand directories if any directory was dropped
    struct PendingAsset {
        std::filesystem::path srcPath;
        int priority = 0;
    };
    std::vector<PendingAsset> toImport;

    for (const auto& rawPath : files) {
        std::filesystem::path p(rawPath);
        if (!std::filesystem::exists(p, ec)) continue;

        if (std::filesystem::is_directory(p, ec)) {
            for (auto it = std::filesystem::recursive_directory_iterator(p, ec);
                 !ec && it != std::filesystem::recursive_directory_iterator(); it.increment(ec)) {
                if (!it->is_regular_file(ec)) continue;
                std::string ext = toLower(it->path().extension().string());
                int prio = isSupportedExt(ext);
                if (prio > 0) {
                    toImport.push_back({ it->path(), prio });
                }
            }
        } else if (std::filesystem::is_regular_file(p, ec)) {
            std::string ext = toLower(p.extension().string());
            int prio = isSupportedExt(ext);
            if (prio > 0) {
                toImport.push_back({ p, prio });
            } else {
                LOG("[Drag & Drop Warning] Unsupported file type for Assets import: '{}'", ext);
            }
        }
    }

    if (toImport.empty()) return;

    // Import textures before models so ModelImporter can resolve matching diffuse textures
    std::stable_sort(toImport.begin(), toImport.end(), [](const PendingAsset& a, const PendingAsset& b) {
        return a.priority < b.priority;
    });

    std::filesystem::path canonAssetsRoot = std::filesystem::weakly_canonical(assetsRoot, ec);
    std::string canonAssetsStr = toLower(canonAssetsRoot.generic_string());
    if (!canonAssetsStr.empty() && canonAssetsStr.back() != '/') {
        canonAssetsStr.push_back('/');
    }

    std::string lastImportedPath;
    for (const auto& item : toImport) {
        std::filesystem::path src = item.srcPath;
        std::filesystem::path canonSrc = std::filesystem::weakly_canonical(src, ec);
        std::string canonSrcStr = toLower(canonSrc.generic_string());

        bool alreadyInAssets = !canonAssetsStr.empty() &&
            (canonSrcStr.rfind(canonAssetsStr, 0) == 0);

        std::filesystem::path dest = src;
        if (!alreadyInAssets) {
            std::filesystem::path destDirPath(targetDir);
            std::string stem = src.stem().string();
            std::string ext = src.extension().string();
            dest = destDirPath / src.filename();

            int counter = 1;
            while (std::filesystem::exists(dest, ec)) {
                dest = destDirPath / std::format("{}_{}{}", stem, counter++, ext);
            }

            if (!std::filesystem::copy_file(src, dest, std::filesystem::copy_options::none, ec) || ec) {
                LOG("[Drag & Drop Error] Failed copying '{}' to '{}': {}",
                    src.string(), dest.string(), ec.message());
                continue;
            }
        }

        std::string destGeneric = dest.lexically_normal().generic_string();
        if (item.priority != 4 && App && App->resources) {
            App->resources->ImportAsset(destGeneric, false);
        }
        lastImportedPath = destGeneric;
        LOG("[Assets] Imported '{}' into '{}' (not loaded into scene; drag from Assets to instantiate)",
            src.filename().string(), destGeneric);
    }

    if (!lastImportedPath.empty() && App && App->editor) {
        App->editor->SelectAssetInBrowser(lastImportedPath, true);
    }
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
