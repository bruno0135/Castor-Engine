#include "Application.h"
#include "Scene/GameObject.h"
#include "Modules/ModuleWindow.h"
#include "Modules/ModuleInput.h"
#include "Modules/ModuleCamera.h"
#include "Modules/ModuleRender.h"
#include "Modules/ModuleEditor.h"
#include "Modules/ModuleModelLoader.h"
#include "Modules/ModuleScene.h"
#include "Modules/ModuleResources.h"

Application* App = nullptr;

Application::Application() {
    App = this;

    window = new ModuleWindow();
    render = new ModuleRender();
    input  = new ModuleInput();
    camera = new ModuleCamera();
    scene  = new ModuleScene();
    editor = new ModuleEditor();
    resources = new ModuleResources();
    modelLoader = new ModuleModelLoader();

    // Module execution order:
    // window -> input -> camera -> scene -> editor (resizes FBO) -> modelLoader -> render (draws scene into FBO)
    modules.push_back(window);
    modules.push_back(input);
    modules.push_back(camera);
    modules.push_back(scene);
    modules.push_back(editor);
    modules.push_back(resources);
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
    scene = nullptr;
    editor = nullptr;
    modelLoader = nullptr;
    resources = nullptr;
    App = nullptr;
}

bool Application::Init() {
    LOG("Initializing Castor Engine...");

    // Init order: window and render first (OpenGL context), then modelLoader, input, camera, scene, editor
    Module* initOrder[] = { window, render, resources, modelLoader, input, camera, scene, editor };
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

    // 2. Module Update (includes scene graph update via ModuleScene)
    for (Module* mod : modules) {
        status = mod->Update();
        if (status != UPDATE_CONTINUE) {
            return status;
        }
    }

    // 3. PostUpdate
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

    // Shutdown in reverse dependency order:
    // 1. Editor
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

    // 3. Scene Graph GameObjects
    if (scene) {
        if (!scene->CleanUp()) ret = false;
    }

    // 4. ModelLoader & Resource Manager (after scene GameObjects released references, before GL context teardown)
    if (modelLoader) {
        if (!modelLoader->CleanUp()) ret = false;
    }
    if (resources) {
        if (!resources->CleanUp()) ret = false;
    }

    // 5. Render
    if (render) {
        if (!render->CleanUp()) ret = false;
    }

    // 6. Window
    if (window) {
        if (!window->CleanUp()) ret = false;
    }

    LOG("Castor Engine shut down cleanly.");
    return ret;
}

GameObject* Application::GetRootGameObject() const {
    return scene ? scene->GetRootGameObject() : nullptr;
}

GameObject* Application::GetSelectedGameObject() const {
    return scene ? scene->GetSelectedGameObject() : nullptr;
}

void Application::SetSelectedGameObject(GameObject* go) {
    if (scene) {
        scene->SetSelectedGameObject(go);
    }
}
