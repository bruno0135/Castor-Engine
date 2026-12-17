#include "ModuleScene.h"
#include "Scene/GameObject.h"
#include "Scene/CameraComponent.h"
#include "Scene/ComponentMesh.h"
#include "Scene/Octree.h"
#include "Renderer/DebugDraw.h"
#include "Scene/SceneSerializer.h"
#include "Core/Application.h"
#include "Core/Globals.h"
#include "Modules/ModuleCamera.h"
#include "Modules/ModuleModelLoader.h"
#include "Modules/ModuleRender.h"
#include "Modules/ModuleResources.h"
#include "Resources/AssetMeta.h"
#include <algorithm>
#include <cctype>
#include <chrono>
#include <fstream>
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
    UpdateRealDeltaTime();

    if (pendingNewScene) {
        pendingNewScene = false;
        DiscardPlayMode();
        ClearScene();
    }
    if (!pendingLoadScenePath.empty()) {
        const std::string path = std::move(pendingLoadScenePath);
        pendingLoadScenePath.clear();
        DiscardPlayMode();
        LoadScene(path);
    }
    ProcessDeferredActions();
    ProcessPlayRequest();
    return UPDATE_CONTINUE;
}

UpdateStatus ModuleScene::Update() {
    // Update() se ejecuta siempre (mantenimiento del editor: frustums, caches...).
    // La logica de juego (GameUpdate) y el reloj de juego solo avanzan en Play,
    // o un unico frame si se pidio Step estando en pausa.
    bool tick = false;
    if (playState == PlayState::Playing) {
        tick = true;
        gameDeltaTime = realDeltaTime * timeScale;
    } else if (playState == PlayState::Paused && stepRequested) {
        tick = true;
        stepRequested = false;
        gameDeltaTime = STEP_DELTA_TIME * timeScale;
    } else {
        gameDeltaTime = 0.0f;
    }

    if (tick) {
        gameTime += gameDeltaTime;
        ++gameFrameCount;
    }

    if (rootGameObject) {
        rootGameObject->Update();
        if (tick) {
            rootGameObject->GameUpdate(gameDeltaTime);
        }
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

void ModuleScene::QueueRemoveComponent(Component* component) {
    // El Transform es obligatorio: todo GameObject tiene uno
    if (!component || component->GetType() == ComponentType::Transform) return;
    if (std::find(pendingComponentRemovals.begin(), pendingComponentRemovals.end(), component) == pendingComponentRemovals.end()) {
        pendingComponentRemovals.push_back(component);
    }
}

void ModuleScene::QueueMoveAmongSiblings(GameObject* go, int offset) {
    if (!go || go == rootGameObject.get() || offset == 0) return;
    pendingMoves.push_back({ go, offset });
}

void ModuleScene::ProcessDeferredActions() {
    bool staticAffected = false;

    // 1. Quitar componentes (antes de borrar GameObjects: el componente podria ser de uno de ellos)
    for (Component* comp : pendingComponentRemovals) {
        GameObject* owner = comp->GetOwner();
        if (!owner) continue;
        if (comp->GetType() == ComponentType::Mesh) {
            // Sin malla deja de ser geometria: fuera del Octree
            if (octree) octree->Remove(owner);
            if (owner->IsStatic()) staticAffected = true;
        }
        owner->RemoveComponent(comp);
    }
    pendingComponentRemovals.clear();

    // 2. Reordenar hermanos
    for (const auto& req : pendingMoves) {
        if (req.go && req.go->GetParent()) {
            req.go->GetParent()->MoveChild(req.go, req.offset);
        }
    }
    pendingMoves.clear();

    // 3. Reemparentar
    for (const auto& req : pendingReparents) {
        if (req.child) {
            if (req.child->IsStaticInHierarchy() || req.child->HasStaticDescendant()) {
                staticAffected = true;
            }
            req.child->SetParent(req.newParent);
        }
    }
    pendingReparents.clear();

    // 4. Destruir GameObjects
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
        if (go && (go->IsStatic() || go->HasStaticDescendant())) {
            staticAffected = true;
        }
        DestroyGameObject(go);
    }
    pendingDestroys.clear();

    if (staticAffected) {
        RebuildOctree();
    }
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
    std::vector<GameObject*> staticMeshObjects;
    if (rootGameObject) {
        CollectStaticGeometryGameObjects(rootGameObject.get(), staticMeshObjects);
    }
    octree->Build(staticMeshObjects);
    LOG("[Octree] Rebuilt with {} static objects across {} nodes (Max depth reached: {})",
        octree->GetObjectCount(), octree->GetNodeCount(), octree->GetMaxDepthReached());
}

void ModuleScene::OnStaticStateChanged() {
    if (!isBulkLoading) {
        RebuildOctree();
    }
}

void ModuleScene::SetAllStatic(bool isStatic) {
    if (!rootGameObject) return;
    isBulkLoading = true;
    for (const auto& child : rootGameObject->GetChildren()) {
        if (child) {
            child->SetStatic(isStatic, true);
        }
    }
    isBulkLoading = false;
    RebuildOctree();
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

void ModuleScene::CollectStaticGeometryGameObjects(GameObject* go, std::vector<GameObject*>& outList) const {
    if (!go) return;

    if (go->IsStatic() && go->GetComponent<ComponentMesh>()) {
        outList.push_back(go);
    }

    for (const auto& child : go->GetChildren()) {
        CollectStaticGeometryGameObjects(child.get(), outList);
    }
}

void ModuleScene::CollectDynamicGeometryGameObjects(GameObject* go, std::vector<GameObject*>& outList) const {
    if (!go) return;

    if (go->GetComponent<ComponentMesh>() && (!octree || !octree->Contains(go))) {
        outList.push_back(go);
    }

    for (const auto& child : go->GetChildren()) {
        CollectDynamicGeometryGameObjects(child.get(), outList);
    }
}

size_t ModuleScene::GetStaticMeshCount() const {
    std::vector<GameObject*> list;
    if (rootGameObject) CollectStaticGeometryGameObjects(rootGameObject.get(), list);
    return list.size();
}

size_t ModuleScene::GetTotalMeshCount() const {
    std::vector<GameObject*> list;
    if (rootGameObject) CollectGeometryGameObjects(rootGameObject.get(), list);
    return list.size();
}

void ModuleScene::InsertGameObject(GameObject* go) {
    if (!octree || !go) return;

    if (go->IsStatic() && go->GetComponent<ComponentMesh>()) {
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

    if (go->IsStatic() && go->GetComponent<ComponentMesh>()) {
        octree->Update(go);
    } else {
        octree->Remove(go);
    }

    for (const auto& child : go->GetChildren()) {
        UpdateGameObject(child.get());
    }
}

GameObject* ModuleScene::CastRay(const Ray& ray, float& outHitDist, bool testTriangles) {
    const auto startTime = std::chrono::high_resolution_clock::now();

    float closestDist = std::numeric_limits<float>::max();
    GameObject* closestGO = nullptr;

    std::vector<GameObject*> allMeshes;
    if (rootGameObject) {
        CollectGeometryGameObjects(rootGameObject.get(), allMeshes);
    }
    lastRayTotalSceneMeshes = allMeshes.size();

    OctreeQueryStats octreeStats;
    std::vector<GameObject*> candidates;
    bool octreeQueried = false;

    // 1. Spatial acceleration query via Octree (for static GameObjects)
    if (useOctree && octree && !octree->IsEmpty() && octree->GetObjectCount() > 0) {
        octree->QueryRay(ray, candidates, &octreeStats);
        octreeQueried = true;

        // Also include dynamic (non-Octree) objects so they remain pickable
        if (rootGameObject) {
            CollectDynamicGeometryGameObjects(rootGameObject.get(), candidates);
        }
    }

    // Fallback if octree is disabled, uninitialized, or contains no static objects
    if (!octreeQueried) {
        candidates = std::move(allMeshes);
    }

    lastRayUsedOctree = octreeQueried;
    lastRayNodeTests = octreeStats.nodeTests;
    lastRayObjectAABBTests = octreeStats.objectTests;
    lastRayMeshTests = 0;

    // 2. Collect and sort candidates by AABB intersection distance (tNear) for early pruning
    struct CandidateHit {
        GameObject* go = nullptr;
        float aabbNear = 0.0f;
    };
    std::vector<CandidateHit> sortedCandidates;
    sortedCandidates.reserve(candidates.size());

    for (GameObject* candidate : candidates) {
        if (!candidate || !candidate->IsActiveInHierarchy()) continue;
        // If Octree wasn't used or this candidate is dynamic (outside Octree), count the Ray-AABB test here
        if (!octreeQueried || !octree->Contains(candidate)) {
            ++lastRayObjectAABBTests;
        }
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
        if (!meshComp || !meshComp->IsActive()) continue;

        ++lastRayMeshTests;
        float hitDist = 0.0f;
        if (meshComp->IntersectRay(ray, hitDist, testTriangles)) {
            if (hitDist >= 0.0f && hitDist < closestDist) {
                closestDist = hitDist;
                closestGO = item.go;
            }
        }
    }

    const auto endTime = std::chrono::high_resolution_clock::now();
    lastRayTimeMs = std::chrono::duration<float, std::milli>(endTime - startTime).count();

    // 4. Update debug ray state
    lastRay = ray;
    hasLastRay = true;
    lastHitGO = closestGO;

    if (closestGO) {
        outHitDist = closestDist;
        lastHitDist = closestDist;
        lastHitPoint = ray.GetPoint(closestDist);
        DebugDraw::RecordRaycast(ray.origin, ray.direction, closestDist, true, closestGO->GetName());
        LOG("[Picking] Hit '{}' ({:.2f} m) | Octree: {} | Tests: {} (Nodes: {}, AABB: {}, Meshes: {}/{}) | {:.3f} ms",
            closestGO->GetName(), closestDist, lastRayUsedOctree ? "ON" : "OFF",
            GetLastRayTotalTests(), lastRayNodeTests, lastRayObjectAABBTests, lastRayMeshTests, lastRayTotalSceneMeshes, lastRayTimeMs);
        return closestGO;
    } else {
        lastHitDist = -1.0f;
        lastHitPoint = glm::vec3(0.0f);
        DebugDraw::RecordRaycast(ray.origin, ray.direction, DebugDraw::defaultRayLength, false, "");
        LOG("[Picking] Miss | Octree: {} | Tests: {} (Nodes: {}, AABB: {}, Meshes: {}/{}) | {:.3f} ms",
            lastRayUsedOctree ? "ON" : "OFF",
            GetLastRayTotalTests(), lastRayNodeTests, lastRayObjectAABBTests, lastRayMeshTests, lastRayTotalSceneMeshes, lastRayTimeMs);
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
    pendingComponentRemovals.clear();
    pendingMoves.clear();

    if (App && App->render) {
        App->render->SetUseEditorCamera();
        App->render->SetCullingCamera(nullptr);
    }
    if (octree) {
        octree->Clear();
    }
}

void ModuleScene::ClearScene() {
    if (!rootGameObject) return;

    isBulkLoading = true;
    ResetSceneReferences();
    while (rootGameObject->GetChildCount() > 0) {
        rootGameObject->DeleteChild(rootGameObject->GetChild(rootGameObject->GetChildCount() - 1));
    }
    currentScenePath.clear();
    isBulkLoading = false;
    RebuildOctree();
    LOG("[Scene] Scene cleared.");
}

bool ModuleScene::SaveScene(const std::string& filePath) {
    if (!rootGameObject) return false;
    if (IsInPlayMode()) {
        LOG("[Scene] Warning: cannot save the scene while in Play mode. Press Stop first.");
        return false;
    }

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

    isBulkLoading = true;
    ResetSceneReferences();
    const bool ok = SceneSerializer::LoadFromFile(rootGameObject.get(), filePath);
    isBulkLoading = false;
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
        if (LoadScene(scenePath)) {
            FocusEditorCameraOnScene();
            return;
        }
    }

    // 2. Primera ejecucion: importar el modelo StreetEnvironment y guardar su escena
    std::string assetsDir = "Assets";
    if (App && App->resources) {
        assetsDir = App->resources->GetAssetsDirectory();
    }
    const std::string modelPath = FindModelAsset(assetsDir, STARTUP_SCENE_NAME);
    if (modelPath.empty()) {
        LOG("[Scene] Warning: no '{}' model in '{}'. Starting with an empty scene.", STARTUP_SCENE_NAME, assetsDir);
        return;
    }

    LOG("[Scene] Startup scene not found, importing '{}'", modelPath);
    if (GameObject* streetGO = App->modelLoader->LoadModel(modelPath)) {
        // El entorno no se mueve: Static para que entre en el Octree (culling y picking)
        isBulkLoading = true;
        streetGO->SetStatic(true, true);
        isBulkLoading = false;
        RebuildOctree();
        SaveScene(scenePath);
        FocusEditorCameraOnScene();
    }
}

void ModuleScene::FocusEditorCameraOnScene() {
    // Sin seleccion, la camara del editor encuadra la escena completa
    selectedGameObject = nullptr;
    if (App && App->camera) {
        App->camera->FocusOnSelected(false);
    }
}

// -------------------------------------------------------------------------
// Simulation state (Play / Pause / Step / Stop)
// -------------------------------------------------------------------------
void ModuleScene::Play() {
    pendingPlayRequest = (playState == PlayState::Paused) ? PlayRequest::Resume : PlayRequest::Play;
}

void ModuleScene::Pause() {
    if (playState == PlayState::Playing) pendingPlayRequest = PlayRequest::Pause;
}

void ModuleScene::TogglePause() {
    if (playState == PlayState::Playing) pendingPlayRequest = PlayRequest::Pause;
    else if (playState == PlayState::Paused) pendingPlayRequest = PlayRequest::Resume;
}

void ModuleScene::Step() {
    pendingPlayRequest = PlayRequest::Step;
}

void ModuleScene::Stop() {
    if (IsInPlayMode()) pendingPlayRequest = PlayRequest::Stop;
}

void ModuleScene::UpdateRealDeltaTime() {
    using namespace std::chrono;
    const uint64_t now = static_cast<uint64_t>(
        duration_cast<microseconds>(steady_clock::now().time_since_epoch()).count());
    if (lastFrameTicks == 0) {
        realDeltaTime = 0.0f;
    } else {
        realDeltaTime = static_cast<float>(now - lastFrameTicks) / 1'000'000.0f;
        // El tiempo real si cuenta entero; el dt que llega al juego se limita para
        // evitar saltos enormes tras un breakpoint o una carga larga
        realTimeSinceStartup += realDeltaTime;
        if (realDeltaTime > 0.25f) realDeltaTime = 0.25f;
    }
    lastFrameTicks = now;
    ++realFrameCount;
}

void ModuleScene::SetTimeScale(float scale) {
    timeScale = std::clamp(scale, MIN_TIME_SCALE, MAX_TIME_SCALE);
}

GameObject* ModuleScene::FindByUID(GameObject* node, uint64_t uid) const {
    if (!node || uid == Castor::INVALID_UID) return nullptr;
    if (node->GetUID() == uid) return node;
    for (const auto& child : node->GetChildren()) {
        if (GameObject* found = FindByUID(child.get(), uid)) return found;
    }
    return nullptr;
}

void ModuleScene::ProcessPlayRequest() {
    const PlayRequest request = pendingPlayRequest;
    pendingPlayRequest = PlayRequest::None;

    switch (request) {
        case PlayRequest::Play:
            if (playState == PlayState::Stopped) EnterPlayMode();
            break;
        case PlayRequest::Resume:
            if (playState == PlayState::Paused) {
                playState = PlayState::Playing;
                LOG("[Play] Resumed");
            }
            break;
        case PlayRequest::Pause:
            if (playState == PlayState::Playing) {
                playState = PlayState::Paused;
                LOG("[Play] Paused at t={:.3f}s (frame {})", gameTime, gameFrameCount);
            }
            break;
        case PlayRequest::Step:
            // Desde edicion: entrar en Play ya en pausa y avanzar un frame
            if (playState == PlayState::Stopped) {
                EnterPlayMode();
                if (playState != PlayState::Playing) break;
            }
            playState = PlayState::Paused;
            stepRequested = true;
            break;
        case PlayRequest::Stop:
            if (IsInPlayMode()) ExitPlayMode();
            break;
        case PlayRequest::None:
            break;
    }
}

void ModuleScene::EnterPlayMode() {
    if (!rootGameObject) return;

    // 1. Guardar el estado exacto de la escena en memoria
    playSnapshot = SceneSerializer::SaveToString(rootGameObject.get());
    if (playSnapshot.empty()) {
        LOG("[Play] Error: could not snapshot the scene, Play cancelled.");
        return;
    }

    // 2. Copia en disco temporal (recuperable si el motor se cierra en Play)
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(PLAY_BACKUP_PATH).parent_path(), ec);
    std::ofstream backup(PLAY_BACKUP_PATH, std::ios::trunc);
    if (backup) {
        backup << playSnapshot;
    } else {
        LOG("[Play] Warning: could not write temporary backup '{}'", PLAY_BACKUP_PATH);
    }

    gameTime = 0.0f;
    gameDeltaTime = 0.0f;
    gameFrameCount = 0;
    stepRequested = false;
    playState = PlayState::Playing;
    LOG("[Play] Entered Play mode (scene state saved)");
}

void ModuleScene::ExitPlayMode() {
    // Salir de Play ANTES de restaurar: en Play los transforms de los objetos Static estan
    // bloqueados y la escena restaurada perderia sus posiciones/rotaciones
    playState = PlayState::Stopped;
    stepRequested = false;
    gameDeltaTime = 0.0f;

    const bool restored = RestorePlaySnapshot();
    playSnapshot.clear();

    if (restored) {
        std::error_code ec;
        std::filesystem::remove(PLAY_BACKUP_PATH, ec);
        LOG("[Play] Stopped after {:.3f}s ({} frames). Scene restored.", gameTime, gameFrameCount);
    } else {
        LOG("[Play] Error: Stopped but the scene could not be restored. Backup kept at '{}'", PLAY_BACKUP_PATH);
    }
}

bool ModuleScene::RestorePlaySnapshot() {
    if (!rootGameObject) return false;

    std::string snapshot = playSnapshot;
    if (snapshot.empty()) {
        // Respaldo en disco si el de memoria no existe
        std::ifstream in(PLAY_BACKUP_PATH);
        if (in) snapshot.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    if (snapshot.empty()) return false;

    // Recordar seleccion y camara activa (por UID, que se guarda en la escena) para recuperarlas
    const Castor::UID selectedUID = selectedGameObject ? selectedGameObject->GetUID() : Castor::INVALID_UID;
    Castor::UID cameraUID = Castor::INVALID_UID;
    if (App->render->GetActiveCamera() && App->render->GetActiveCamera()->GetOwner()) {
        cameraUID = App->render->GetActiveCamera()->GetOwner()->GetUID();
    }

    // Mantener vivos los objetos actuales hasta reconstruir la escena: asi los recursos
    // compartidos no llegan a 0 referencias y no se descargan/recargan de disco.
    std::vector<std::unique_ptr<GameObject>> previousObjects;
    while (rootGameObject->GetChildCount() > 0) {
        previousObjects.push_back(rootGameObject->RemoveChild(rootGameObject->GetChild(rootGameObject->GetChildCount() - 1)));
    }

    isBulkLoading = true;
    ResetSceneReferences();
    const bool ok = SceneSerializer::LoadFromString(rootGameObject.get(), snapshot);
    previousObjects.clear();
    isBulkLoading = false;
    RebuildOctree();

    if (!ok) return false;

    selectedGameObject = FindByUID(rootGameObject.get(), selectedUID);
    if (GameObject* camGO = FindByUID(rootGameObject.get(), cameraUID)) {
        if (auto* cam = camGO->GetComponent<CameraComponent>()) {
            App->render->SetActiveCamera(cam);
        }
    }
    return true;
}

void ModuleScene::DiscardPlayMode() {
    // Cargar otra escena durante Play: se abandona el modo Play sin restaurar
    if (!IsInPlayMode()) return;
    playState = PlayState::Stopped;
    pendingPlayRequest = PlayRequest::None;
    stepRequested = false;
    playSnapshot.clear();
    LOG("[Play] Play mode discarded because another scene was loaded.");
}
