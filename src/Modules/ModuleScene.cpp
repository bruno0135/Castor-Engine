#include "ModuleScene.h"
#include "Scene/GameObject.h"
#include "Scene/CameraComponent.h"
#include "Core/Globals.h"
#include <functional>

ModuleScene::ModuleScene() = default;

ModuleScene::~ModuleScene() {
    CleanUp();
}

bool ModuleScene::Init() {
    LOG("Initializing ModuleScene...");
    rootGameObject = std::make_unique<GameObject>("Scene");
    rootGameObject->Init();
    selectedGameObject = nullptr;
    isCleanedUp = false;
    LOG("ModuleScene initialized successfully.");
    return true;
}

UpdateStatus ModuleScene::PreUpdate() {
    ProcessDeferredActions();
    return UPDATE_CONTINUE;
}

UpdateStatus ModuleScene::Update() {
    if (rootGameObject) {
        rootGameObject->Update();
    }
    return UPDATE_CONTINUE;
}

UpdateStatus ModuleScene::PostUpdate() {
    ProcessDeferredActions();
    return UPDATE_CONTINUE;
}

bool ModuleScene::CleanUp() {
    if (isCleanedUp) return true;
    isCleanedUp = true;

    LOG("Shutting down ModuleScene...");
    selectedGameObject = nullptr;
    pendingReparents.clear();
    pendingDestroys.clear();

    if (rootGameObject) {
        rootGameObject->CleanUp();
        rootGameObject.reset();
    }
    return true;
}

GameObject* ModuleScene::CreateGameObject(const std::string& name, GameObject* parent) {
    GameObject* targetParent = parent ? parent : rootGameObject.get();
    if (!targetParent) return nullptr;
    return targetParent->CreateChild(name);
}

bool ModuleScene::DestroyGameObject(GameObject* go) {
    if (!go || go == rootGameObject.get()) return false;

    if (selectedGameObject == go) {
        selectedGameObject = nullptr;
    }

    if (go->GetParent()) {
        return go->GetParent()->DeleteChild(go);
    }
    return false;
}

void ModuleScene::QueueReparent(GameObject* child, GameObject* newParent) {
    if (!child || child == rootGameObject.get()) return;
    pendingReparents.push_back({ child, newParent });
}

void ModuleScene::QueueDestroy(GameObject* go) {
    if (!go || go == rootGameObject.get()) return;
    pendingDestroys.push_back(go);
}

void ModuleScene::ProcessDeferredActions() {
    // 1. Process pending reparent operations
    for (const auto& req : pendingReparents) {
        if (req.child) {
            req.child->SetParent(req.newParent);
        }
    }
    pendingReparents.clear();

    // 2. Process pending destroy operations
    for (GameObject* go : pendingDestroys) {
        DestroyGameObject(go);
    }
    pendingDestroys.clear();
}

std::vector<CameraComponent*> ModuleScene::GetAllCameras() const {
    std::vector<CameraComponent*> cameras;
    std::function<void(GameObject*)> collectCameras = [&](GameObject* go) {
        if (!go) return;
        if (auto* cam = go->GetComponent<CameraComponent>()) {
            cameras.push_back(cam);
        }
        for (const auto& child : go->GetChildren()) {
            collectCameras(child.get());
        }
    };
    if (rootGameObject) {
        collectCameras(rootGameObject.get());
    }
    return cameras;
}
