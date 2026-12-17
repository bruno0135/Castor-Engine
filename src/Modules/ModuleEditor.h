#pragma once

#include "Core/Module.h"
#include <cstddef>
#include <memory>
#include <string>
#include <vector>
#include "Resources/ResourceMesh.h"
#include "Resources/AssetMeta.h"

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

    void SelectAssetInBrowser(const std::string& assetPath, bool openAssetsPanel = true);

private:
    // Archivos soltados desde el explorador de Windows: se copian a la carpeta actual de
    // Assets y se importan. Si es una sola textura y hay un GameObject seleccionado,
    // ademas se le aplica (igual que al arrastrarla desde la ventana Assets).
    void ImportExternalFiles(const std::vector<std::string>& files);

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

    // Opciones de importado (.meta) de un modelo o textura de /Assets
    void OpenImportSettings(const std::string& assetPath);
    void RenderImportSettingsWindow();
    void RefreshTextureComponents(Castor::UID textureUID);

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
    enum class AssetFavoriteFilter {
        None = 0,
        AllAssets,
        Models,
        Meshes,
        Textures,
        Scenes
    };
    std::string currentAssetsDir;
    std::string selectedAssetPath;
    std::string pendingDeleteAssetPath;
    std::string importSettingsPath;          // Asset cuyas opciones se estan editando ("" = ventana cerrada)
    Castor::AssetMeta importSettingsDraft;   // Copia editable del .meta (se aplica al pulsar Aplicar)
    AssetFavoriteFilter assetFavoriteFilter = AssetFavoriteFilter::None;
    float assetTileSize = 76.0f;

    // Static parenting confirmation popup state
    GameObject* pendingStaticTarget = nullptr;
    bool pendingStaticValue = false;
    bool openStaticChildrenPopup = false;

    // Scene save/load UI state
    bool openSaveSceneAsPopup = false;
    char saveSceneNameBuffer[128] = {};
};
