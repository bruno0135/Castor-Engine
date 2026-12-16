#include "ModuleScene.h"
#include "Scene/GameObject.h"
#include "Scene/CameraComponent.h"
#include "Scene/ComponentMesh.h"
#include "Scene/Octree.h"
#include "Renderer/DebugDraw.h"
#include "Scene/SceneSerializer.h"
#include "Core/Application.h"
#include "Core/Globals.h"
#include "Modules/ModuleModelLoader.h"
#include "Modules/ModuleRender.h"
#include "Modules/ModuleResources.h"
#include "Resources/AssetMeta.h"
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <functional>

namespace {
    // true si node es ancestor o cuelga de el
    bool IsSameOrDescendant(const GameObject* node, const GameObject* ancestor) {
        for (; node != nullptr; node = node->GetParent()) {
            if (node == ancestor) return true;
        }
        return false;
    }
}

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

    LoadStartupScene();
    return true;
}

UpdateStatus ModuleScene::PreUpdate() {
    if (pendingNewScene) {
        pendingNewScene = false;
        ClearScene();
    }
    if (!pendingLoadScenePath.empty()) {
        const std::string path = std::move(pendingLoadScenePath);
        pendingLoadScenePath.clear();
        LoadScene(path);
    }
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

    // La seleccion y el ultimo raycast pueden apuntar a un hijo del objeto borrado
    if (IsSameOrDescendant(selectedGameObject, go)) {
        selectedGameObject = nullptr;
    }
    if (IsSameOrDescendant(lastHitGO, go)) {
        lastHitGO = nullptr;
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
    // Quitar duplicados e hijos de otro objeto en cola para no borrar memoria ya liberada
    std::vector<GameObject*> toDestroy;
    for (GameObject* go : pendingDestroys) {
        bool covered = false;
        for (GameObject* other : pendingDestroys) {
            if (other != go && IsSameOrDescendant(go, other)) covered = true;
        }
        for (GameObject* added : toDestroy) {
            if (added == go) covered = true;
        }
        if (!covered) toDestroy.push_back(go);
    }
    for (GameObject* go : toDestroy) {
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
    bool octreeQueried = false;

    // 1. Spatial acceleration query via Octree
    if (useOctree && octree && !octree->IsEmpty() && octree->GetObjectCount() > 0) {
        octree->QueryRay(ray, candidates);
        octreeQueried = true;
    }

    // Fallback if octree is disabled, uninitialized, or contains no objects
    if (!octreeQueried && rootGameObject) {
        CollectGeometryGameObjects(rootGameObject.get(), candidates);
    }

    // 2. Collect and sort candidates by AABB intersection distance (tNear) for early pruning
    struct CandidateHit {
        GameObject* go = nullptr;
        float aabbNear = 0.0f;
    };
    std::vector<CandidateHit> sortedCandidates;
    sortedCandidates.reserve(candidates.size());

    for (GameObject* candidate : candidates) {
        if (!candidate || !candidate->IsActiveInHierarchy()) continue;
        float tNear = 0.0f, tFar = 0.0f;
        if (candidate->GetGlobalAABB().Intersects(ray, tNear, tFar)) {
            sortedCandidates.push_back({ candidate, tNear });
        }
    }

    std::sort(sortedCandidates.begin(), sortedCandidates.end(), [](const CandidateHit& a, const CandidateHit& b) {
        return a.aabbNear < b.aabbNear;
    });

    // 3. Perform intersection testing: Ray-AABB first, then Ray-Triangle if enabled
    for (const auto& item : sortedCandidates) {
        // Early pruning: if this candidate's bounding box is farther than the closest confirmed hit,
        // no triangle inside this candidate can possibly be closer. Prune!
        if (item.aabbNear >= closestDist) {
            break;
        }

        auto* meshComp = item.go->GetComponent<ComponentMesh>();
        if (!meshComp) continue;

        float hitDist = 0.0f;
        if (meshComp->IntersectRay(ray, hitDist, testTriangles)) {
            if (hitDist >= 0.0f && hitDist < closestDist) {
                closestDist = hitDist;
                closestGO = item.go;
            }
        }
    }

    // 4. Update debug ray state
    lastRay = ray;
    hasLastRay = true;
    lastHitGO = closestGO;

    if (closestGO) {
        outHitDist = closestDist;
        lastHitDist = closestDist;
        lastHitPoint = ray.GetPoint(closestDist);
        DebugDraw::RecordRaycast(ray.origin, ray.direction, closestDist, true, closestGO->GetName());
        return closestGO;
    } else {
        lastHitDist = -1.0f;
        lastHitPoint = glm::vec3(0.0f);
        DebugDraw::RecordRaycast(ray.origin, ray.direction, DebugDraw::defaultRayLength, false, "");
    }

    return nullptr;
}

void ModuleScene::DrawDebugRay(const glm::mat4& view, const glm::mat4& projection) const {
    if (!hasLastRay) return;

    bool hasHit = (lastHitDist > 0.0f);
    float drawLength = hasHit ? (lastHitDist + 0.1f) : DebugDraw::defaultRayLength;
    glm::vec3 rayEnd = lastRay.origin + lastRay.direction * drawLength;
    glm::vec4 color = hasHit ? DebugDraw::rayHitColor : DebugDraw::rayMissColor;

    // Draw the 3D ray segment
    AABB::DrawLine(lastRay.origin, rayEnd, view, projection, color);

    // If an object was hit, render a marker at the exact impact point
    if (hasHit && DebugDraw::showHitPointMarker) {
        float mSize = DebugDraw::hitMarkerSize * 0.5f;
        AABB hitMarker(lastHitPoint - glm::vec3(mSize), lastHitPoint + glm::vec3(mSize));
        hitMarker.Draw(view, projection, glm::vec4(1.0f, 0.9f, 0.15f, 1.0f));
    }
}

// -------------------------------------------------------------------------
// Scene serialization
// -------------------------------------------------------------------------
namespace {
    std::string ToLower(std::string s) {
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return s;
    }

    // Busca en /Assets un modelo cuyo nombre (sin extension) sea modelName
    std::string FindModelAsset(const std::string& assetsDir, const std::string& modelName) {
        std::error_code ec;
        if (!std::filesystem::exists(assetsDir, ec)) return {};

        const std::string wanted = ToLower(modelName);
        for (auto it = std::filesystem::recursive_directory_iterator(assetsDir, ec);
             !ec && it != std::filesystem::recursive_directory_iterator(); it.increment(ec)) {
            if (!it->is_regular_file(ec)) continue;
            const std::filesystem::path& p = it->path();
            if (ToLower(p.stem().string()) != wanted) continue;
            if (Castor::AssetMetaSerializer::DetectAssetType(p.string()) == Castor::ResourceType::Model) {
                return p.generic_string();
            }
        }
        return {};
    }
}

std::string ModuleScene::MakeScenePath(const std::string& sceneName) {
    std::filesystem::path p(sceneName);
    if (!p.has_parent_path()) {
        p = std::filesystem::path(SCENES_DIRECTORY) / p;
    }
    if (p.extension() != SceneSerializer::SCENE_EXTENSION) {
        p += SceneSerializer::SCENE_EXTENSION;
    }
    return p.generic_string();
}

std::vector<std::string> ModuleScene::ListSceneFiles() {
    std::vector<std::string> files;
    std::error_code ec;
    if (!std::filesystem::exists(SCENES_DIRECTORY, ec)) return files;

    for (const auto& entry : std::filesystem::directory_iterator(SCENES_DIRECTORY, ec)) {
        if (entry.is_regular_file(ec) && entry.path().extension() == SceneSerializer::SCENE_EXTENSION) {
            files.push_back(entry.path().generic_string());
        }
    }
    std::sort(files.begin(), files.end());
    return files;
}

void ModuleScene::ResetSceneReferences() {
    // Todo puntero a GameObjects de la escena actual deja de ser valido
    selectedGameObject = nullptr;
    lastHitGO = nullptr;
    hasLastRay = false;
    pendingReparents.clear();
    pendingDestroys.clear();

    if (App && App->render) {
        App->render->SetUseEditorCamera();
    }
    if (App && App->modelLoader) {
        App->modelLoader->ForgetSceneObjects();
    }
    if (octree) {
        octree->Clear();
    }
}

void ModuleScene::ClearScene() {
    if (!rootGameObject) return;

    ResetSceneReferences();
    while (rootGameObject->GetChildCount() > 0) {
        rootGameObject->DeleteChild(rootGameObject->GetChild(rootGameObject->GetChildCount() - 1));
    }
    currentScenePath.clear();
    RebuildOctree();
    LOG("[Scene] Scene cleared.");
}

bool ModuleScene::SaveScene(const std::string& filePath) {
    if (!rootGameObject) return false;

    std::string path = filePath.empty() ? currentScenePath : filePath;
    if (path.empty()) {
        path = MakeScenePath("Untitled");
    } else if (std::filesystem::path(path).extension() != SceneSerializer::SCENE_EXTENSION) {
        path += SceneSerializer::SCENE_EXTENSION;
    }

    if (!SceneSerializer::SaveToFile(rootGameObject.get(), path)) {
        LOG("[Scene] Error: could not save scene to '{}'", path);
        return false;
    }
    currentScenePath = path;
    return true;
}

bool ModuleScene::LoadScene(const std::string& filePath) {
    if (!rootGameObject) return false;

    std::error_code ec;
    if (!std::filesystem::exists(filePath, ec)) {
        LOG("[Scene] Error: scene file '{}' does not exist", filePath);
        return false;
    }

    ResetSceneReferences();
    const bool ok = SceneSerializer::LoadFromFile(rootGameObject.get(), filePath);
    RebuildOctree();

    if (ok) {
        currentScenePath = filePath;
        LOG("[Scene] Loaded scene '{}' ({} root children)", filePath, rootGameObject->GetChildCount());
    }
    return ok;
}

void ModuleScene::RequestLoadScene(const std::string& filePath) {
    pendingLoadScenePath = filePath;
}

void ModuleScene::LoadStartupScene() {
    const std::string scenePath = MakeScenePath(STARTUP_SCENE_NAME);

    // 1. Escena ya guardada
    std::error_code ec;
    if (std::filesystem::exists(scenePath, ec)) {
        LOG("[Scene] Auto-loading startup scene '{}'", scenePath);
        if (LoadScene(scenePath)) return;
    }

    // 2. Primera ejecucion: importar el modelo StreetEnvironment y guardar su escena
    std::string assetsDir = "Assets";
    if (App && App->resources) {
        assetsDir = App->resources->GetAssetsDirectory();
    }
    const std::string modelPath = FindModelAsset(assetsDir, STARTUP_SCENE_NAME);
    if (!modelPath.empty() && App && App->modelLoader) {
        LOG("[Scene] Startup scene not found, importing '{}'", modelPath);
        if (App->modelLoader->LoadModel(modelPath)) {
            RebuildOctree();
            SaveScene(scenePath);
            return;
        }
    }

    // 3. Sin StreetEnvironment: comportamiento anterior (BakerHouse)
    LOG("[Scene] Warning: '{}' not found in '{}'. Loading default model instead.", STARTUP_SCENE_NAME, assetsDir);
    const std::string fallbackModel = "Assets/BakerHouse.fbx";
    if (std::filesystem::exists(fallbackModel, ec) && App && App->modelLoader) {
        App->modelLoader->LoadModel(fallbackModel);
        RebuildOctree();
    }
}
