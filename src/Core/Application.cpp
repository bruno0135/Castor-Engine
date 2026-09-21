#include "Application.h"
#include "Modules/ModuleWindow.h"
#include "Modules/ModuleInput.h"
#include "Modules/ModuleCamera.h"
#include "Modules/ModuleRender.h"
#include "Modules/ModuleEditor.h"

Application* App = nullptr;

Application::Application() {
    App = this;

    window = new ModuleWindow();
    render = new ModuleRender();
    input  = new ModuleInput();
    camera = new ModuleCamera();
    editor = new ModuleEditor();

    // Module execution order
    modules.push_back(window);
    modules.push_back(render);
    modules.push_back(input);
    modules.push_back(camera);
    modules.push_back(editor);
}

Application::~Application() {
    for (auto it = modules.rbegin(); it != modules.rend(); ++it) {
        delete *it;
    }
    modules.clear();
    App = nullptr;
}

bool Application::Init() {
    LOG("Initializing Castor Engine...");

    for (Module* mod : modules) {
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

    // 2. Update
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
    LOG("Shutting down Castor Engine...");
    bool ret = true;

    // CleanUp in reverse order of initialization
    for (auto it = modules.rbegin(); it != modules.rend(); ++it) {
        if (!(*it)->CleanUp()) {
            ret = false;
        }
    }

    LOG("Castor Engine shut down cleanly.");
    return ret;
}
