#pragma once

#include "Core/Module.h"
#include "Renderer/AABB.h"
#include <glm/glm.hpp>
#include <memory>
#include <string>
#include <vector>

class GameObject;
class Octree;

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

    // --- Spatial Acceleration Structure (Octree) ---
    Octree* GetOctree() const { return octree.get(); }
    void RebuildOctree();
    void InsertGameObject(GameObject* go);
    void RemoveGameObject(GameObject* go);
    void UpdateGameObject(GameObject* go);

    // Raycasting & Mouse Picking (3D selection via Octree and Ray-AABB / Ray-Triangle)
    GameObject* CastRay(const struct Ray& ray, float& outHitDist, bool testTriangles = true);

    bool useOctree = true;       // Usar Octree para aceleración espacial / Frustum culling / Picking
    bool showOctree = false;     // Visualizar la estructura de nodos del Octree
    bool testRayTriangles = true;// Ray-Triangle preciso (true) vs Ray-AABB rápido (false)
    bool showDebugRay = true;    // Visualizar el rayo de selección en el viewport
    glm::vec4 octreeColor{0.0f, 0.85f, 0.95f, 1.0f}; // Cyan para Octree
    glm::vec4 debugRayColor{0.15f, 1.0f, 0.35f, 1.0f}; // Color para Rayo de Picking

    // Debug ray state and rendering
    const Ray& GetLastRay() const { return lastRay; }
    bool HasLastRay() const { return hasLastRay; }
    const glm::vec3& GetLastHitPoint() const { return lastHitPoint; }
    float GetLastHitDistance() const { return lastHitDist; }
    GameObject* GetLastHitGameObject() const { return lastHitGO; }
    void DrawDebugRay(const glm::mat4& view, const glm::mat4& projection) const;

    // Queue deferred operations to prevent modifying hierarchy during traversal
    void QueueReparent(GameObject* child, GameObject* newParent);
    void QueueDestroy(GameObject* go);
    void ProcessDeferredActions();

    // --- Scene serialization (JSON .scene files) ---
    static constexpr const char* SCENES_DIRECTORY = "Assets/Scenes";
    static constexpr const char* STARTUP_SCENE_NAME = "StreetEnvironment";

    // Guarda la escena completa en disco. Si filePath esta vacio usa la escena actual.
    bool SaveScene(const std::string& filePath = "");
    // Carga inmediata: solo llamar fuera de recorridos de la jerarquia
    bool LoadScene(const std::string& filePath);
    // Carga diferida al inicio del siguiente frame (seguro desde la UI del editor)
    void RequestLoadScene(const std::string& filePath);
    // Borra todos los GameObjects de la escena (el root se conserva)
    void ClearScene();
    // Escena nueva vacia, diferida al inicio del siguiente frame
    void RequestNewScene() { pendingNewScene = true; }

    const std::string& GetCurrentScenePath() const { return currentScenePath; }
    static std::string MakeScenePath(const std::string& sceneName);
    static std::vector<std::string> ListSceneFiles();

private:
    void CollectGeometryGameObjects(GameObject* go, std::vector<GameObject*>& outList) const;
    void ResetSceneReferences();
    void LoadStartupScene();

private:
    std::unique_ptr<GameObject> rootGameObject;
    GameObject* selectedGameObject = nullptr;
    std::unique_ptr<Octree> octree;

    struct ReparentRequest {
        GameObject* child = nullptr;
        GameObject* newParent = nullptr;
    };
    std::vector<ReparentRequest> pendingReparents;
    std::vector<GameObject*> pendingDestroys;
    bool isCleanedUp = false;

    std::string currentScenePath;
    std::string pendingLoadScenePath;
    bool pendingNewScene = false;

    // Last raycast selection data
    Ray lastRay;
    bool hasLastRay = false;
    glm::vec3 lastHitPoint{ 0.0f };
    float lastHitDist = -1.0f;
    GameObject* lastHitGO = nullptr;
};
