#include "Application.h"
#include "Scene/GameObject.h"
#include "Modules/ModuleWindow.h"
#include "Modules/ModuleInput.h"
#include "Modules/ModuleCamera.h"
#include "Modules/ModuleRender.h"
#include "Modules/ModuleEditor.h"
#include "Modules/ModuleModelLoader.h"

Application* App = nullptr;

Application::Application() {
    App = this;

    window = new ModuleWindow();
    render = new ModuleRender();
    input  = new ModuleInput();
    camera = new ModuleCamera();
    editor = new ModuleEditor();
    modelLoader = new ModuleModelLoader();

    // Module execution order:
    // window -> input -> camera -> editor (resizes FBO) -> modelLoader -> render (draws scene into FBO)
    modules.push_back(window);
    modules.push_back(input);
    modules.push_back(camera);
    modules.push_back(editor);
    modules.push_back(modelLoader);
    modules.push_back(render);
}

Application::~Application() {
    CleanUp();

    for (auto it = modules.rbegin(); it != modules.rend(); ++it) {
        delete *it;
    }
    modules.clear();
    window = nullptr;
    render = nullptr;
    input = nullptr;
    camera = nullptr;
    editor = nullptr;
    modelLoader = nullptr;
    App = nullptr;
}

bool Application::Init() {
    LOG("Initializing Castor Engine...");

    // Create scene root GameObject
    rootGameObject = std::make_unique<GameObject>("Scene");
    rootGameObject->Init();

    // Init order: window and render first (OpenGL context), then modelLoader (Assimp & DevIL), input, camera, editor
    // This is different from the update order because editor->Init() needs the GL context from render
    Module* initOrder[] = { window, render, modelLoader, input, camera, editor };
    for (Module* mod : initOrder) {
        if (!mod->Init()) {
            LOG("Module initialization failed!");
            return false;
        }
    }

    LOG("Castor Engine initialized successfully.");
    return true;
}

UpdateStatus Application::Update() {
    UpdateStatus status = UPDATE_CONTINUE;

    // 1. PreUpdate
    for (Module* mod : modules) {
        status = mod->PreUpdate();
        if (status != UPDATE_CONTINUE) {
            return status;
        }
    }

    // 2. Scene Graph Update
    if (rootGameObject) {
        rootGameObject->Update();
    }

    // 3. Module Update
    for (Module* mod : modules) {
        status = mod->Update();
        if (status != UPDATE_CONTINUE) {
            return status;
        }
    }

    // 4. PostUpdate
    for (Module* mod : modules) {
        status = mod->PostUpdate();
        if (status != UPDATE_CONTINUE) {
            return status;
        }
    }

    return status;
}

bool Application::CleanUp() {
    if (isCleanedUp) return true;
    isCleanedUp = true;

    LOG("Shutting down Castor Engine...");
    bool ret = true;

    selectedGameObject = nullptr;

    // Shutdown in reverse dependency order:
    // 1. Editor (ImGui backends must shut down while OpenGL context and window are alive)
    if (editor) {
        if (!editor->CleanUp()) ret = false;
    }

    // 2. Camera & Input
    if (camera) {
        if (!camera->CleanUp()) ret = false;
    }
    if (input) {
        if (!input->CleanUp()) ret = false;
    }

    // 3. Scene Graph GameObjects (buffers, textures, shaders released while OpenGL context is alive)
    if (rootGameObject) {
        rootGameObject->CleanUp();
        rootGameObject.reset();
    }

    // 4. ModelLoader (releases cached models & textures while OpenGL context is alive)
    if (modelLoader) {
        if (!modelLoader->CleanUp()) ret = false;
    }

    // 5. Render (deletes shaders, FBOs, and destroys OpenGL context)
    if (render) {
        if (!render->CleanUp()) ret = false;
    }

    // 6. Window (destroys SDL window and quits SDL)
    if (window) {
        if (!window->CleanUp()) ret = false;
    }

    LOG("Castor Engine shut down cleanly.");
    return ret;
}
