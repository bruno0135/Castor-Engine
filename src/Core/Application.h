#pragma once

#include <vector>
#include <memory>
#include "Globals.h"

class Module;
class ModuleWindow;
class ModuleInput;
class ModuleCamera;
class ModuleRender;
class ModuleEditor;
class ModuleModelLoader;
class GameObject;

class Application {
public:
    Application();
    ~Application();

    bool Init();
    UpdateStatus Update();
    bool CleanUp();

    // Scene & Hierarchy management
    GameObject* GetRootGameObject() const { return rootGameObject.get(); }
    GameObject* GetSelectedGameObject() const { return selectedGameObject; }
    void SetSelectedGameObject(GameObject* go) { selectedGameObject = go; }

public:
    ModuleWindow* window = nullptr;
    ModuleInput* input = nullptr;
    ModuleCamera* camera = nullptr;
    ModuleRender* render = nullptr;
    ModuleEditor* editor = nullptr;
    ModuleModelLoader* modelLoader = nullptr;

private:
    std::vector<Module*> modules;
    std::unique_ptr<GameObject> rootGameObject;
    GameObject* selectedGameObject = nullptr;
    bool isCleanedUp = false;
};

extern Application* App;
