#pragma once

#include "Core/Module.h"
#include <memory>
#include <string>
#include <vector>

class GameObject;

class ModuleScene : public Module {
public:
    ModuleScene();
    ~ModuleScene() override;

    bool Init() override;
    UpdateStatus PreUpdate() override;
    UpdateStatus Update() override;
    UpdateStatus PostUpdate() override;
    bool CleanUp() override;

    GameObject* GetRootGameObject() const { return rootGameObject.get(); }
    GameObject* GetSelectedGameObject() const { return selectedGameObject; }
    void SetSelectedGameObject(GameObject* go) { selectedGameObject = go; }

    GameObject* CreateGameObject(const std::string& name = "GameObject", GameObject* parent = nullptr);
    bool DestroyGameObject(GameObject* go);

    // Camera queries
    std::vector<class CameraComponent*> GetAllCameras() const;

    // Queue deferred operations to prevent modifying hierarchy during traversal
    void QueueReparent(GameObject* child, GameObject* newParent);
    void QueueDestroy(GameObject* go);
    void ProcessDeferredActions();

private:
    std::unique_ptr<GameObject> rootGameObject;
    GameObject* selectedGameObject = nullptr;

    struct ReparentRequest {
        GameObject* child = nullptr;
        GameObject* newParent = nullptr;
    };
    std::vector<ReparentRequest> pendingReparents;
    std::vector<GameObject*> pendingDestroys;
    bool isCleanedUp = false;
};
