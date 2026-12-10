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
class ModuleScene;
class ModuleResources;
class GameObject;

class Application {
public:
    Application();
    ~Application();

    bool Init();
    UpdateStatus Update();
    bool CleanUp();

    // Scene & Hierarchy management (delegated to ModuleScene)
    GameObject* GetRootGameObject() const;
    GameObject* GetSelectedGameObject() const;
    void SetSelectedGameObject(GameObject* go);

public:
    ModuleWindow* window = nullptr;
    ModuleInput* input = nullptr;
    ModuleCamera* camera = nullptr;
    ModuleRender* render = nullptr;
    ModuleEditor* editor = nullptr;
    ModuleModelLoader* modelLoader = nullptr;
    ModuleScene* scene = nullptr;
    ModuleResources* resources = nullptr;

private:
    std::vector<Module*> modules;
    bool isCleanedUp = false;
};

extern Application* App;
