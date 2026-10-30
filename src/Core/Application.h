#pragma once

#include <vector>
#include "Globals.h"

class Module;
class ModuleWindow;
class ModuleInput;
class ModuleCamera;
class ModuleRender;
class ModuleEditor;
class ModuleModelLoader;

class Application {
public:
    Application();
    ~Application();

    bool Init();
    UpdateStatus Update();
    bool CleanUp();

public:
    ModuleWindow* window = nullptr;
    ModuleInput* input = nullptr;
    ModuleCamera* camera = nullptr;
    ModuleRender* render = nullptr;
    ModuleEditor* editor = nullptr;
    ModuleModelLoader* modelLoader = nullptr;

private:
    std::vector<Module*> modules;
};

extern Application* App;
