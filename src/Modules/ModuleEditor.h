#pragma once

#include "Core/Module.h"
#include <imgui.h>
#include <cstddef>
#include <memory>
#include <string>
#include "Resources/ResourceMesh.h"

class GameObject;

class ModuleEditor : public Module {
public:
    ModuleEditor();
    ~ModuleEditor() override;

    bool Init() override;
    UpdateStatus PreUpdate() override;
    UpdateStatus Update() override;
    UpdateStatus PostUpdate() override;
    bool CleanUp() override;

private:
    void RenderDockspace();
    void RenderViewportPanel();
    void RenderHierarchyPanel();
    void RenderInspectorPanel();
    void RenderConfigurationPanel();
    void RenderConsolePanel();
    void RenderResourcesPanel();
    void RenderAssetsPanel();
    void RenderAssetsFolderTree(const std::string& dirPath);
    void RenderAboutModal();
    void RenderSaveSceneAsPopup();
    void RenderPlayToolbar();

    GameObject* CreatePrimitiveObject(const std::string& name, Castor::ProceduralPrimitiveKind kind, GameObject* parent = nullptr);
    GameObject* CreatePrimitiveObject(const std::string& name, std::shared_ptr<class Mesh> mesh, GameObject* parent = nullptr);

    void RenderHierarchyNode(GameObject* go, const char* searchFilter, GameObject*& toDelete, GameObject*& reparentChild, GameObject*& reparentTarget);

    // Performance tracking history
    static constexpr size_t PERFORMANCE_HISTORY_SIZE = 120;
    float fpsHistory[PERFORMANCE_HISTORY_SIZE] = {};
    float msHistory[PERFORMANCE_HISTORY_SIZE] = {};
    size_t historyIndex = 0;
    int plotMode = 0; // 0 = Histogram, 1 = Lines

    bool showHierarchy = true;
    bool showInspector = true;
    bool showConfiguration = true;
    bool showViewport = true;
    bool showConsole = true;
    bool showResources = true;
    bool showAssets = true;
    bool showAbout = false;
    bool autoScrollConsole = true;
    bool isCleanedUp = false;

    // Assets browser state
    std::string currentAssetsDir;
    std::string selectedAssetPath;
    std::string pendingDeleteAssetPath;

    // Scene save/load UI state
    bool openSaveSceneAsPopup = false;
    char saveSceneNameBuffer[128] = {};
};
