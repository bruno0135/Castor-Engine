#pragma once

#include "Core/Module.h"
#include "Renderer/AABB.h"
#include <glm/glm.hpp>
#include <memory>
#include <string>
#include <vector>

class GameObject;
class Octree;

// Estado de simulacion del editor
enum class PlayState {
    Stopped = 0, // Modo edicion
    Playing,
    Paused
};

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
    void OnStaticStateChanged();
    void SetAllStatic(bool isStatic);
    void InsertGameObject(GameObject* go);
    void RemoveGameObject(GameObject* go);
    void UpdateGameObject(GameObject* go);
    size_t GetStaticMeshCount() const;
    size_t GetTotalMeshCount() const;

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
    size_t GetLastRayNodeTests() const { return lastRayNodeTests; }
    size_t GetLastRayObjectAABBTests() const { return lastRayObjectAABBTests; }
    size_t GetLastRayTotalTests() const { return lastRayNodeTests + lastRayObjectAABBTests; }
    size_t GetLastRayMeshTests() const { return lastRayMeshTests; }
    size_t GetLastRayTotalSceneMeshes() const { return lastRayTotalSceneMeshes; }
    float GetLastRayTimeMs() const { return lastRayTimeMs; }
    bool DidLastRayUseOctree() const { return lastRayUsedOctree; }
    void DrawDebugRay(const glm::mat4& view, const glm::mat4& projection) const;

    // Operaciones diferidas: la UI las pide mientras recorre la jerarquia y se aplican
    // al final del frame, cuando nadie esta iterando sobre hijos o componentes
    void QueueReparent(GameObject* child, GameObject* newParent);
    void QueueDestroy(GameObject* go);
    void QueueRemoveComponent(class Component* component);
    void QueueMoveAmongSiblings(GameObject* go, int offset); // -1 = subir, +1 = bajar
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

    // --- Simulation state (Play / Pause / Step / Stop) ---
    // Las peticiones se aplican al inicio del siguiente frame (PreUpdate)
    static constexpr const char* PLAY_BACKUP_PATH = "Library/Temp/PlayModeBackup.scene";

    void Play();        // Guarda la escena y empieza a simular (o reanuda si esta en pausa)
    void Pause();       // Congela la simulacion
    void TogglePause();
    void Step();        // Avanza exactamente un frame y queda en pausa
    void Stop();        // Para y restaura la escena guardada al pulsar Play

    PlayState GetPlayState() const { return playState; }
    bool IsInPlayMode() const { return playState != PlayState::Stopped; }
    bool IsPaused() const { return playState == PlayState::Paused; }

    // Reloj de juego: solo avanza mientras se simula, escalado por timeScale
    float GetGameTime() const { return gameTime; }
    float GetGameDeltaTime() const { return gameDeltaTime; }
    uint64_t GetGameFrameCount() const { return gameFrameCount; }
    float GetTimeScale() const { return timeScale; }
    void SetTimeScale(float scale); // se limita a [MIN_TIME_SCALE, MAX_TIME_SCALE]
    static constexpr float MIN_TIME_SCALE = 0.0f;
    static constexpr float MAX_TIME_SCALE = 4.0f;
    static constexpr float STEP_DELTA_TIME = 1.0f / 60.0f;

    // Reloj real: avanza siempre desde que arranca el motor
    float GetRealTimeSinceStartup() const { return realTimeSinceStartup; }
    float GetRealDeltaTime() const { return realDeltaTime; }
    uint64_t GetRealFrameCount() const { return realFrameCount; }
    static std::string MakeScenePath(const std::string& sceneName);
    static std::vector<std::string> ListSceneFiles();

private:
    void CollectGeometryGameObjects(GameObject* go, std::vector<GameObject*>& outList) const;
    void CollectStaticGeometryGameObjects(GameObject* go, std::vector<GameObject*>& outList) const;
    void CollectDynamicGeometryGameObjects(GameObject* go, std::vector<GameObject*>& outList) const;
    void ResetSceneReferences();
    void LoadStartupScene();
    void FocusEditorCameraOnScene();
    GameObject* FindByUID(GameObject* node, uint64_t uid) const;

    enum class PlayRequest { None, Play, Pause, Resume, Step, Stop };
    void ProcessPlayRequest();
    void EnterPlayMode();
    void ExitPlayMode();
    bool RestorePlaySnapshot();
    void DiscardPlayMode();
    void UpdateRealDeltaTime();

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
    std::vector<class Component*> pendingComponentRemovals;
    struct MoveRequest {
        GameObject* go = nullptr;
        int offset = 0;
    };
    std::vector<MoveRequest> pendingMoves;
    bool isCleanedUp = false;
    bool isBulkLoading = false;

    std::string currentScenePath;
    std::string pendingLoadScenePath;
    bool pendingNewScene = false;

    // Simulation state
    PlayState playState = PlayState::Stopped;
    PlayRequest pendingPlayRequest = PlayRequest::None;
    bool stepRequested = false;
    std::string playSnapshot;        // Escena en memoria antes de pulsar Play
    float timeScale = 1.0f;
    float gameTime = 0.0f;
    float gameDeltaTime = 0.0f;
    uint64_t gameFrameCount = 0;
    float realTimeSinceStartup = 0.0f;
    float realDeltaTime = 0.0f;
    uint64_t realFrameCount = 0;
    uint64_t lastFrameTicks = 0;

    // Last raycast selection data
    Ray lastRay;
    bool hasLastRay = false;
    glm::vec3 lastHitPoint{ 0.0f };
    float lastHitDist = -1.0f;
    GameObject* lastHitGO = nullptr;
    size_t lastRayNodeTests = 0;
    size_t lastRayObjectAABBTests = 0;
    size_t lastRayMeshTests = 0;
    size_t lastRayTotalSceneMeshes = 0;
    float lastRayTimeMs = 0.0f;
    bool lastRayUsedOctree = false;
};
