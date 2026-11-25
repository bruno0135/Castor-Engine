#include "ModuleScene.h"
#include "Scene/GameObject.h"
#include "Scene/CameraComponent.h"
#include "Scene/ComponentMesh.h"
#include "Scene/Octree.h"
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
    octree = std::make_unique<Octree>();
    isCleanedUp = false;
    LOG("ModuleScene initialized successfully with Octree.");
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

    if (octree) {
        octree->Clear();
        octree.reset();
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

    RemoveGameObject(go);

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

// ─── Octree Spatial Acceleration ─────────────────────────────────────────────

void ModuleScene::RebuildOctree() {
    if (!octree) {
        octree = std::make_unique<Octree>();
    }
    std::vector<GameObject*> meshObjects;
    if (rootGameObject) {
        CollectGeometryGameObjects(rootGameObject.get(), meshObjects);
    }
    octree->Build(meshObjects);
    LOG("[Octree] Rebuilt with {} objects across {} nodes (Max depth reached: {})",
        octree->GetObjectCount(), octree->GetNodeCount(), octree->GetMaxDepthReached());
}

void ModuleScene::CollectGeometryGameObjects(GameObject* go, std::vector<GameObject*>& outList) const {
    if (!go) return;

    if (go->GetComponent<ComponentMesh>()) {
        outList.push_back(go);
    }

    for (const auto& child : go->GetChildren()) {
        CollectGeometryGameObjects(child.get(), outList);
    }
}

void ModuleScene::InsertGameObject(GameObject* go) {
    if (!octree || !go) return;

    if (go->GetComponent<ComponentMesh>()) {
        octree->Insert(go);
    }

    for (const auto& child : go->GetChildren()) {
        InsertGameObject(child.get());
    }
}

void ModuleScene::RemoveGameObject(GameObject* go) {
    if (!octree || !go) return;

    octree->Remove(go);

    for (const auto& child : go->GetChildren()) {
        RemoveGameObject(child.get());
    }
}

void ModuleScene::UpdateGameObject(GameObject* go) {
    if (!octree || !go) return;

    if (go->GetComponent<ComponentMesh>()) {
        octree->Update(go);
    }

    for (const auto& child : go->GetChildren()) {
        UpdateGameObject(child.get());
    }
}

GameObject* ModuleScene::CastRay(const Ray& ray, float& outHitDist, bool testTriangles) {
    float closestDist = std::numeric_limits<float>::max();
    GameObject* closestGO = nullptr;

    std::vector<GameObject*> candidates;

    // 1. Spatial acceleration query via Octree
    if (useOctree && octree && !octree->IsEmpty()) {
        octree->QueryRay(ray, candidates);
    }

    // Fallback if octree is disabled, empty, or returns no candidates
    if (candidates.empty() && rootGameObject) {
        CollectGeometryGameObjects(rootGameObject.get(), candidates);
    }

    // 2. Perform intersection testing on candidates: Ray-AABB first, then Ray-Triangle if enabled
    for (GameObject* candidate : candidates) {
        if (!candidate || !candidate->IsActiveInHierarchy()) continue;

        auto* meshComp = candidate->GetComponent<ComponentMesh>();
        if (!meshComp) continue;

        float hitDist = 0.0f;
        if (meshComp->IntersectRay(ray, hitDist, testTriangles)) {
            if (hitDist > 0.0001f && hitDist < closestDist) {
                closestDist = hitDist;
                closestGO = candidate;
            }
        }
    }

    if (closestGO) {
        outHitDist = closestDist;
        return closestGO;
    }

    return nullptr;
}
