#include "ModuleEditor.h"
#include "Core/Application.h"
#include "ModuleWindow.h"
#include "ModuleRender.h"
#include "ModuleCamera.h"
#include "ModuleInput.h"
#include "ModuleModelLoader.h"
#include "ModuleScene.h"
#include "ModuleResources.h"
#include "Renderer/Texture.h"
#include "Renderer/TextureLoader.h"
#include "Renderer/PrimitiveLibrary.h"
#include "Scene/GameObject.h"
#include "Scene/ComponentTransform.h"
#include "Scene/ComponentMesh.h"
#include "Scene/ComponentTexture.h"
#include "Scene/CameraComponent.h"
#include "Scene/Octree.h"
#include "Scene/SceneSerializer.h"
#include "Renderer/DebugDraw.h"
#include "Resources/MeshImporter.h"
#include "Resources/TextureImporter.h"
#include <functional>
#include <random>
#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_opengl3.h>
#include <glad/glad.h>
#include <imgui_internal.h>
#include <SDL3/SDL.h>
#include <SDL3/SDL_misc.h>
#include <filesystem>
#include <algorithm>
#include <format>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <psapi.h>
#pragma comment(lib, "psapi.lib")

ModuleEditor::ModuleEditor() = default;

ModuleEditor::~ModuleEditor() {
    CleanUp();
}

bool ModuleEditor::Init() {
    LOG("Initializing Dear ImGui with Docking and SDL3/OpenGL3 backends...");

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();

    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;

    // High-DPI crisp vector font configuration (Segoe UI 17px)
    ImFontConfig fontConfig;
    fontConfig.OversampleH = 3;
    fontConfig.OversampleV = 2;
    fontConfig.PixelSnapH = true;

    const char* fontCandidates[] = {
        "C:\\Windows\\Fonts\\segoeui.ttf",
        "C:\\Windows\\Fonts\\arial.ttf",
        "C:\\Windows\\Fonts\\tahoma.ttf"
    };

    bool fontLoaded = false;
    for (const char* fontPath : fontCandidates) {
        if (std::filesystem::exists(fontPath)) {
            io.Fonts->AddFontFromFileTTF(fontPath, 17.0f, &fontConfig);
            fontLoaded = true;
            LOG("[Editor] Loaded high-DPI UI font: '{}' (17px)", fontPath);
            break;
        }
    }
    if (!fontLoaded) {
        io.Fonts->AddFontDefault();
        LOG("[Editor] Using default bitmap font");
    }

    // Modern Engine Style (Dark Slate Palette with crisp borders and rounded tabs)
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding    = 6.0f;
    style.ChildRounding     = 5.0f;
    style.FrameRounding     = 4.0f;
    style.PopupRounding     = 5.0f;
    style.ScrollbarRounding = 6.0f;
    style.GrabRounding      = 4.0f;
    style.TabRounding       = 5.0f;

    style.WindowPadding     = ImVec2(10.0f, 10.0f);
    style.FramePadding      = ImVec2(8.0f, 5.0f);
    style.ItemSpacing       = ImVec2(8.0f, 6.0f);
    style.ItemInnerSpacing  = ImVec2(6.0f, 4.0f);
    style.IndentSpacing     = 20.0f;
    style.ScrollbarSize     = 14.0f;
    style.GrabMinSize       = 12.0f;

    style.WindowBorderSize  = 1.0f;
    style.ChildBorderSize   = 1.0f;
    style.PopupBorderSize   = 1.0f;
    style.FrameBorderSize   = 1.0f;
    style.TabBorderSize     = 1.0f;

    ImVec4* colors = style.Colors;
    colors[ImGuiCol_Text]                  = ImVec4(0.92f, 0.93f, 0.95f, 1.00f);
    colors[ImGuiCol_TextDisabled]          = ImVec4(0.50f, 0.52f, 0.58f, 1.00f);
    colors[ImGuiCol_WindowBg]              = ImVec4(0.12f, 0.12f, 0.15f, 1.00f);
    colors[ImGuiCol_ChildBg]               = ImVec4(0.14f, 0.14f, 0.18f, 1.00f);
    colors[ImGuiCol_PopupBg]               = ImVec4(0.13f, 0.13f, 0.16f, 0.98f);
    colors[ImGuiCol_Border]                = ImVec4(0.24f, 0.25f, 0.32f, 0.80f);
    colors[ImGuiCol_BorderShadow]          = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
    colors[ImGuiCol_FrameBg]               = ImVec4(0.18f, 0.19f, 0.25f, 1.00f);
    colors[ImGuiCol_FrameBgHovered]        = ImVec4(0.26f, 0.28f, 0.36f, 1.00f);
    colors[ImGuiCol_FrameBgActive]         = ImVec4(0.32f, 0.35f, 0.46f, 1.00f);
    colors[ImGuiCol_TitleBg]               = ImVec4(0.10f, 0.10f, 0.13f, 1.00f);
    colors[ImGuiCol_TitleBgActive]         = ImVec4(0.16f, 0.18f, 0.25f, 1.00f);
    colors[ImGuiCol_TitleBgCollapsed]      = ImVec4(0.08f, 0.08f, 0.10f, 0.85f);
    colors[ImGuiCol_MenuBarBg]             = ImVec4(0.13f, 0.14f, 0.18f, 1.00f);
    colors[ImGuiCol_ScrollbarBg]           = ImVec4(0.10f, 0.10f, 0.13f, 0.60f);
    colors[ImGuiCol_ScrollbarGrab]         = ImVec4(0.26f, 0.28f, 0.36f, 1.00f);
    colors[ImGuiCol_ScrollbarGrabHovered]  = ImVec4(0.34f, 0.37f, 0.48f, 1.00f);
    colors[ImGuiCol_ScrollbarGrabActive]   = ImVec4(0.42f, 0.46f, 0.60f, 1.00f);
    colors[ImGuiCol_CheckMark]             = ImVec4(0.38f, 0.65f, 0.98f, 1.00f);
    colors[ImGuiCol_SliderGrab]            = ImVec4(0.38f, 0.65f, 0.98f, 1.00f);
    colors[ImGuiCol_SliderGrabActive]      = ImVec4(0.50f, 0.75f, 1.00f, 1.00f);
    colors[ImGuiCol_Button]                = ImVec4(0.22f, 0.25f, 0.34f, 1.00f);
    colors[ImGuiCol_ButtonHovered]         = ImVec4(0.30f, 0.34f, 0.46f, 1.00f);
    colors[ImGuiCol_ButtonActive]          = ImVec4(0.38f, 0.44f, 0.60f, 1.00f);
    colors[ImGuiCol_Header]                = ImVec4(0.22f, 0.28f, 0.42f, 1.00f);
    colors[ImGuiCol_HeaderHovered]         = ImVec4(0.30f, 0.38f, 0.55f, 1.00f);
    colors[ImGuiCol_HeaderActive]          = ImVec4(0.35f, 0.48f, 0.70f, 1.00f);
    colors[ImGuiCol_Separator]             = ImVec4(0.24f, 0.26f, 0.33f, 1.00f);
    colors[ImGuiCol_SeparatorHovered]      = ImVec4(0.38f, 0.65f, 0.98f, 0.78f);
    colors[ImGuiCol_SeparatorActive]       = ImVec4(0.38f, 0.65f, 0.98f, 1.00f);
    colors[ImGuiCol_ResizeGrip]            = ImVec4(0.26f, 0.28f, 0.36f, 0.50f);
    colors[ImGuiCol_ResizeGripHovered]     = ImVec4(0.38f, 0.65f, 0.98f, 0.67f);
    colors[ImGuiCol_ResizeGripActive]      = ImVec4(0.38f, 0.65f, 0.98f, 0.95f);
    colors[ImGuiCol_Tab]                   = ImVec4(0.16f, 0.18f, 0.24f, 1.00f);
    colors[ImGuiCol_TabHovered]            = ImVec4(0.30f, 0.35f, 0.50f, 1.00f);
    colors[ImGuiCol_TabActive]             = ImVec4(0.24f, 0.42f, 0.72f, 1.00f);
    colors[ImGuiCol_TabUnfocused]          = ImVec4(0.12f, 0.13f, 0.17f, 1.00f);
    colors[ImGuiCol_TabUnfocusedActive]    = ImVec4(0.18f, 0.22f, 0.32f, 1.00f);
    colors[ImGuiCol_DockingPreview]        = ImVec4(0.38f, 0.65f, 0.98f, 0.40f);
    colors[ImGuiCol_DockingEmptyBg]        = ImVec4(0.08f, 0.08f, 0.10f, 1.00f);
    colors[ImGuiCol_PlotLines]             = ImVec4(0.38f, 0.65f, 0.98f, 1.00f);
    colors[ImGuiCol_PlotLinesHovered]      = ImVec4(1.00f, 0.43f, 0.35f, 1.00f);
    colors[ImGuiCol_PlotHistogram]         = ImVec4(0.38f, 0.65f, 0.98f, 1.00f);
    colors[ImGuiCol_PlotHistogramHovered]  = ImVec4(1.00f, 0.60f, 0.00f, 1.00f);
    colors[ImGuiCol_TextSelectedBg]        = ImVec4(0.24f, 0.45f, 0.80f, 0.65f);

    if (!ImGui_ImplSDL3_InitForOpenGL(App->window->GetWindow(), App->render->GetGLContext())) {
        LOG("Error: Failed to initialize ImGui SDL3 backend!");
        return false;
    }

    if (!ImGui_ImplOpenGL3_Init("#version 460 core")) {
        LOG("Error: Failed to initialize ImGui OpenGL3 backend!");
        return false;
    }

    LOG("Dear ImGui initialized successfully.");
    return true;
}

UpdateStatus ModuleEditor::PreUpdate() {
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
    return UPDATE_CONTINUE;
}

namespace {
    bool AssignMeshUIDToGameObject(GameObject* go, Castor::UID meshUID) {
        if (!go || meshUID == Castor::INVALID_UID || !App || !App->resources) return false;
        auto resMesh = App->resources->GetMeshResource(meshUID);
        if (!resMesh) return false;

        auto* mc = go->GetComponent<ComponentMesh>();
        if (!mc) mc = go->AddComponent<ComponentMesh>();
        mc->SetResource(resMesh);
        if (App->scene) {
            App->scene->UpdateGameObject(go);
        }
        LOG("[Drag & Drop] Assigned Mesh '{}' (UID: {}) to '{}'",
            resMesh->GetName(), Castor::UUID::ToHexString(meshUID), go->GetName());
        return true;
    }

    bool AssignTextureUIDToGameObject(GameObject* go, Castor::UID texUID, bool applyToChildren = false) {
        if (!go || texUID == Castor::INVALID_UID || !App || !App->resources) return false;
        auto resTex = App->resources->GetTextureResource(texUID);
        if (!resTex) return false;

        auto applyOne = [&](GameObject* target) {
            auto* tc = target->GetComponent<ComponentTexture>();
            if (!tc) tc = target->AddComponent<ComponentTexture>();
            tc->SetResource(resTex);
            tc->useCheckerboard = false;
        };

        applyOne(go);
        if (applyToChildren) {
            std::function<void(GameObject*)> walk = [&](GameObject* obj) {
                for (const auto& ch : obj->GetChildren()) {
                    if (ch->GetComponent<ComponentTexture>() || ch->GetComponent<ComponentMesh>()) {
                        applyOne(ch.get());
                    }
                    walk(ch.get());
                }
            };
            walk(go);
        }

        if (App->render) {
            App->render->textureEnabled = true;
            if (App->render->textureMode == ModuleRender::TextureMode::None) {
                App->render->textureMode = ModuleRender::TextureMode::DiffuseTexture;
            }
        }
        LOG("[Drag & Drop] Assigned Texture '{}' (UID: {}) to '{}'",
            resTex->GetName(), Castor::UUID::ToHexString(texUID), go->GetName());
        return true;
    }

    // Cabecera comun de los componentes del Inspector: la X de la cabecera quita el
    // componente (de forma diferida, al final del frame) y la casilla lo activa/desactiva.
    // Devuelve true si hay que dibujar el contenido.
    bool DrawComponentHeader(const char* label, Component* comp) {
        bool keep = true;
        ImGui::PushID(comp);
        const bool open = ImGui::CollapsingHeader(label, &keep, ImGuiTreeNodeFlags_DefaultOpen);
        if (open && keep) {
            bool enabled = comp->IsActive();
            if (ImGui::Checkbox("Enabled##ComponentEnabled", &enabled)) {
                comp->SetActive(enabled);
            }
        }
        ImGui::PopID();

        if (!keep && App->scene) {
            App->scene->QueueRemoveComponent(comp);
            return false;
        }
        return open;
    }

    bool AssignModelAssetToMeshSlot(GameObject* go, Castor::UID modelUID) {
        if (!go || modelUID == Castor::INVALID_UID || !App || !App->resources) return false;
        for (const auto& [key, meta] : App->resources->GetAllAssetMetas()) {
            (void)key;
            if (meta.uid == modelUID && !meta.subMeshes.empty()) {
                return AssignMeshUIDToGameObject(go, meta.subMeshes.front().uid);
            }
        }
        return false;
    }
} // namespace
void ModuleEditor::SelectAssetInBrowser(const std::string& assetPath, bool openAssetsPanel) {
    if (assetPath.empty()) return;
    std::filesystem::path p(assetPath);
    std::string normFile = p.lexically_normal().generic_string();
    std::string parentDir = p.parent_path().lexically_normal().generic_string();
    if (!parentDir.empty()) {
        currentAssetsDir = parentDir;
    }
    selectedAssetPath = normFile;
    assetFavoriteFilter = AssetFavoriteFilter::None;
    if (openAssetsPanel) {
        showAssets = true;
    }
}

void ModuleEditor::ImportExternalFiles(const std::vector<std::string>& files) {
    if (files.empty() || !App->resources) return;

    const std::string assetsRoot = App->resources->GetAssetsDirectory();
    const std::string targetDir = currentAssetsDir.empty() ? assetsRoot : currentAssetsDir;

    std::error_code ec;
    std::filesystem::create_directories(targetDir, ec);

    auto toLower = [](std::string s) {
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return s;
    };

    // Orden de importado: 1 = textura (antes que los modelos, para que encuentren su textura),
    // 2 = malla, 3 = modelo, 4 = escena, 0 = no soportado
    auto importPriority = [&](const std::filesystem::path& p) -> int {
        const std::string ext = toLower(p.extension().string());
        if (ext == SceneSerializer::SCENE_EXTENSION) return 4;
        if (ext == ".ctex") return 1;
        if (ext == ".cmodel") return 3;
        switch (Castor::AssetMetaSerializer::DetectAssetType(p.string())) {
            case Castor::ResourceType::Texture: return 1;
            case Castor::ResourceType::Mesh:    return 2;
            case Castor::ResourceType::Model:   return 3;
            default:                            return 0;
        }
    };

    struct PendingAsset {
        std::filesystem::path srcPath;
        int priority = 0;
    };
    std::vector<PendingAsset> toImport;

    for (const auto& rawPath : files) {
        const std::filesystem::path p(rawPath);
        if (std::filesystem::is_directory(p, ec)) {
            for (auto it = std::filesystem::recursive_directory_iterator(p, ec);
                 !ec && it != std::filesystem::recursive_directory_iterator(); it.increment(ec)) {
                if (!it->is_regular_file(ec)) continue;
                if (const int prio = importPriority(it->path()); prio > 0) {
                    toImport.push_back({ it->path(), prio });
                }
            }
        } else if (std::filesystem::is_regular_file(p, ec)) {
            if (const int prio = importPriority(p); prio > 0) {
                toImport.push_back({ p, prio });
            } else {
                LOG("[Drag & Drop Warning] Unsupported file type: '{}'", p.extension().string());
            }
        }
    }
    if (toImport.empty()) return;

    std::stable_sort(toImport.begin(), toImport.end(), [](const PendingAsset& a, const PendingAsset& b) {
        return a.priority < b.priority;
    });

    std::string canonAssets = toLower(std::filesystem::weakly_canonical(assetsRoot, ec).generic_string());
    if (!canonAssets.empty() && canonAssets.back() != '/') canonAssets.push_back('/');

    std::string lastImportedPath;
    Castor::UID lastTextureUID = Castor::INVALID_UID;
    for (const auto& item : toImport) {
        const std::filesystem::path& src = item.srcPath;
        const std::string canonSrc = toLower(std::filesystem::weakly_canonical(src, ec).generic_string());
        const bool alreadyInAssets = !canonAssets.empty() && canonSrc.rfind(canonAssets, 0) == 0;

        std::filesystem::path dest = src;
        if (!alreadyInAssets) {
            // Copia a Assets sin pisar archivos existentes (nombre_1.ext, nombre_2.ext...)
            const std::filesystem::path destDir(targetDir);
            dest = destDir / src.filename();
            for (int counter = 1; std::filesystem::exists(dest, ec); ++counter) {
                dest = destDir / std::format("{}_{}{}", src.stem().string(), counter, src.extension().string());
            }
            if (!std::filesystem::copy_file(src, dest, std::filesystem::copy_options::none, ec) || ec) {
                LOG("[Drag & Drop Error] Failed copying '{}' to '{}': {}", src.string(), dest.string(), ec.message());
                continue;
            }
        }

        const std::string destGeneric = dest.lexically_normal().generic_string();
        if (item.priority != 4) {
            App->resources->ImportAsset(destGeneric, false);
        }
        if (item.priority == 1) {
            if (const Castor::AssetMeta* meta = App->resources->FindAssetMeta(destGeneric)) {
                lastTextureUID = meta->uid;
            }
        }
        lastImportedPath = destGeneric;
        LOG("[Assets] Imported '{}' into '{}'", src.filename().string(), destGeneric);
    }

    // Una textura soltada con un objeto seleccionado se aplica a ese objeto (y a sus hijos con malla)
    GameObject* selected = App->GetSelectedGameObject();
    if (toImport.size() == 1 && lastTextureUID != Castor::INVALID_UID && selected && selected != App->GetRootGameObject()) {
        AssignTextureUIDToGameObject(selected, lastTextureUID, !selected->GetChildren().empty());
    }

    if (!lastImportedPath.empty()) {
        SelectAssetInBrowser(lastImportedPath, true);
    }
}

UpdateStatus ModuleEditor::Update() {
    if (App->input) {
        ImportExternalFiles(App->input->GetDroppedFiles());
    }

    // Registro  de FPS y tiempo por frame (ms)
    float currentFPS = ImGui::GetIO().Framerate;
    float currentMs = 1000.0f / (currentFPS > 0.0f ? currentFPS : 1.0f);
    fpsHistory[historyIndex] = currentFPS;
    msHistory[historyIndex] = currentMs;
    historyIndex = (historyIndex + 1) % PERFORMANCE_HISTORY_SIZE;

    RenderDockspace();

    if (showViewport)      RenderViewportPanel();
    if (showHierarchy)     RenderHierarchyPanel();
    if (showInspector)     RenderInspectorPanel();
    if (showConfiguration) RenderConfigurationPanel();
    if (showConsole)       RenderConsolePanel();
    if (showResources)     RenderResourcesPanel();
    if (showAssets)        RenderAssetsPanel();
    if (showAbout)         RenderAboutModal();
    RenderSaveSceneAsPopup();
    RenderImportSettingsWindow();

    ImGuiIO& io = ImGui::GetIO();
    const bool inPlayMode = App->scene && App->scene->IsInPlayMode();

    // Ctrl+P: Play/Stop, Ctrl+Shift+P: Pausa, Ctrl+Alt+P: Step
    if (App->scene && io.KeyCtrl && !io.WantTextInput && ImGui::IsKeyPressed(ImGuiKey_P, false)) {
        if (io.KeyAlt) {
            App->scene->Step();
        } else if (io.KeyShift) {
            App->scene->TogglePause();
        } else if (inPlayMode) {
            App->scene->Stop();
        } else {
            App->scene->Play();
        }
    }

    // Ctrl+S: guardar escena actual (Ctrl+Shift+S: guardar como). Desactivado en Play.
    if (!inPlayMode && io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_S, false)) {
        if (io.KeyShift || !App->scene || App->scene->GetCurrentScenePath().empty()) {
            openSaveSceneAsPopup = true;
        } else {
            App->scene->SaveScene();
        }
    }

    return UPDATE_CONTINUE;
}

void ModuleEditor::RenderDockspace() {
    ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->Pos);
    ImGui::SetNextWindowSize(viewport->Size);
    ImGui::SetNextWindowViewport(viewport->ID);

    ImGuiWindowFlags windowFlags = ImGuiWindowFlags_MenuBar | ImGuiWindowFlags_NoDocking;
    windowFlags |= ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove;
    windowFlags |= ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus;

    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));

    ImGui::Begin("DockSpaceParent", nullptr, windowFlags);
    ImGui::PopStyleVar(3);

    static bool needLayoutReset = false;
    static bool firstLayoutSetup = true;

    ImGuiID dockspaceId = ImGui::GetID("CastorEngineDockSpace");
    ImGui::DockSpace(dockspaceId, ImVec2(0.0f, 0.0f), ImGuiDockNodeFlags_PassthruCentralNode);

    // Build default layout on first run or when reset requested
    if (firstLayoutSetup || needLayoutReset) {
        ImGuiDockNode* node = ImGui::DockBuilderGetNode(dockspaceId);
        // Sin imgui.ini (primer arranque) el nodo no existe y se crea la distribucion por defecto
        const bool shouldRebuild = (needLayoutReset || node == nullptr || node->IsEmpty() || !node->IsSplitNode());

        if (shouldRebuild) {
            ImGui::DockBuilderRemoveNode(dockspaceId);
            ImGui::DockBuilderAddNode(dockspaceId, ImGuiDockNodeFlags_DockSpace | ImGuiDockNodeFlags_PassthruCentralNode);
            ImGui::DockBuilderSetNodeSize(dockspaceId, viewport->WorkSize);

            ImGuiID dockMain = dockspaceId;
            ImGuiID dockBottom = ImGui::DockBuilderSplitNode(dockMain, ImGuiDir_Down, 0.25f, nullptr, &dockMain);
            ImGuiID dockLeft = ImGui::DockBuilderSplitNode(dockMain, ImGuiDir_Left, 0.22f, nullptr, &dockMain);
            ImGuiID dockRight = ImGui::DockBuilderSplitNode(dockMain, ImGuiDir_Right, 0.32f, nullptr, &dockMain);

            ImGui::DockBuilderDockWindow("Scene Viewport", dockMain);
            ImGui::DockBuilderDockWindow("Hierarchy", dockLeft);
            ImGui::DockBuilderDockWindow("Inspector", dockRight);
            ImGui::DockBuilderDockWindow("Configuration", dockRight);
            ImGui::DockBuilderDockWindow("Console Log", dockBottom);
            ImGui::DockBuilderDockWindow("Assets", dockBottom);
            ImGui::DockBuilderDockWindow("Resources", dockBottom);

            ImGui::DockBuilderFinish(dockspaceId);
        }

        firstLayoutSetup = false;
        needLayoutReset = false;
    }

    // Barra de menu tintada mientras se esta en modo Play (como recordatorio de que los cambios se perderan)
    const bool inPlayMode = App->scene && App->scene->IsInPlayMode();
    if (inPlayMode) {
        ImGui::PushStyleColor(ImGuiCol_MenuBarBg, App->scene->IsPaused()
            ? ImVec4(0.32f, 0.27f, 0.10f, 1.0f)
            : ImVec4(0.12f, 0.30f, 0.18f, 1.0f));
    }
    const bool menuBarOpen = ImGui::BeginMenuBar();
    if (inPlayMode) {
        ImGui::PopStyleColor();
    }

    if (menuBarOpen) {
        if (ImGui::BeginMenu("File")) {
            if (App->scene) {
                const std::string& scenePath = App->scene->GetCurrentScenePath();
                ImGui::TextDisabled("Escena: %s", scenePath.empty() ? "(sin guardar)" : scenePath.c_str());
                ImGui::Separator();

                if (ImGui::MenuItem("New Scene")) {
                    App->scene->RequestNewScene();
                }
                // No se guarda en Play: se guardaria el estado de la simulacion, no la escena editada
                ImGui::BeginDisabled(inPlayMode);
                if (ImGui::MenuItem("Save Scene", "Ctrl+S")) {
                    if (scenePath.empty()) {
                        openSaveSceneAsPopup = true;
                    } else {
                        App->scene->SaveScene();
                    }
                }
                if (ImGui::MenuItem("Save Scene As...", "Ctrl+Shift+S")) {
                    openSaveSceneAsPopup = true;
                }
                ImGui::EndDisabled();
                if (inPlayMode && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
                    ImGui::SetTooltip("Pulsa Stop para poder guardar la escena");
                }
                if (ImGui::BeginMenu("Load Scene")) {
                    const auto sceneFiles = ModuleScene::ListSceneFiles();
                    if (sceneFiles.empty()) {
                        ImGui::TextDisabled("No hay escenas en %s", ModuleScene::SCENES_DIRECTORY);
                    }
                    for (const auto& file : sceneFiles) {
                        const std::string label = std::filesystem::path(file).stem().string();
                        if (ImGui::MenuItem(label.c_str(), nullptr, file == scenePath)) {
                            App->scene->RequestLoadScene(file);
                        }
                        if (ImGui::IsItemHovered()) {
                            ImGui::SetTooltip("%s", file.c_str());
                        }
                    }
                    ImGui::EndMenu();
                }
                ImGui::Separator();
            }
            if (ImGui::MenuItem("Exit", "Alt+F4")) {
                SDL_Event quitEvent;
                quitEvent.type = SDL_EVENT_QUIT;
                SDL_PushEvent(&quitEvent);
            }
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("View")) {
            ImGui::MenuItem("Viewport", nullptr, &showViewport);
            ImGui::MenuItem("Console", nullptr, &showConsole);
            ImGui::MenuItem("Hierarchy", nullptr, &showHierarchy);
            ImGui::MenuItem("Inspector", nullptr, &showInspector);
            ImGui::MenuItem("Configuration", nullptr, &showConfiguration);
            ImGui::MenuItem("Assets", nullptr, &showAssets);
            ImGui::MenuItem("Resources", nullptr, &showResources);
            ImGui::Separator();
            if (ImGui::BeginMenu("Modo de Ventana")) {
                if (App->window) {
                    WindowMode mode = App->window->GetWindowMode();
                    if (ImGui::MenuItem("Ventana (Windowed)", nullptr, mode == WindowMode::Windowed)) {
                        App->window->SetWindowMode(WindowMode::Windowed);
                    }
                    if (ImGui::MenuItem("Ventana Completa sin Bordes (Windowed Fullscreen)", "F11", mode == WindowMode::WindowedFullscreen)) {
                        App->window->SetWindowMode(WindowMode::WindowedFullscreen);
                    }
                    if (ImGui::MenuItem("Pantalla Completa Exclusiva (Fullscreen)", nullptr, mode == WindowMode::Fullscreen)) {
                        App->window->SetWindowMode(WindowMode::Fullscreen);
                    }
                }
                ImGui::EndMenu();
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Reset Layout")) {
                needLayoutReset = true;
                showViewport = true;
                showHierarchy = true;
                showInspector = true;
                showConfiguration = true;
                showAssets = true;
                showResources = true;
                showConsole = true;
            }
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("GameObject")) {
            if (ImGui::MenuItem("Create Empty")) {
                GameObject* root = App ? App->GetRootGameObject() : nullptr;
                if (root) {
                    GameObject* parent = App->GetSelectedGameObject() ? App->GetSelectedGameObject() : root;
                    GameObject* newChild = parent->CreateChild("GameObject");
                    App->SetSelectedGameObject(newChild);
                }
            }
            if (ImGui::MenuItem("Camera")) {
                GameObject* root = App ? App->GetRootGameObject() : nullptr;
                if (root) {
                    GameObject* parent = App->GetSelectedGameObject() ? App->GetSelectedGameObject() : root;
                    GameObject* camGO = parent->CreateChild("Camera");
                    camGO->AddComponent<CameraComponent>();
                    if (auto* t = camGO->GetTransform()) {
                        t->SetPosition(glm::vec3(0.0f, 2.0f, 5.0f));
                    }
                    App->SetSelectedGameObject(camGO);
                }
            }
            if (ImGui::BeginMenu("3D Object")) {
                if (ImGui::MenuItem("Cube")) {
                    CreatePrimitiveObject("Cube", Castor::ProceduralPrimitiveKind::CubeIndexed);
                }
                if (ImGui::MenuItem("Sphere")) {
                    CreatePrimitiveObject("Sphere", Castor::ProceduralPrimitiveKind::Sphere);
                }
                if (ImGui::MenuItem("Cylinder")) {
                    CreatePrimitiveObject("Cylinder", Castor::ProceduralPrimitiveKind::Cylinder);
                }
                if (ImGui::MenuItem("Pyramid")) {
                    CreatePrimitiveObject("Pyramid", Castor::ProceduralPrimitiveKind::Pyramid);
                }
                ImGui::EndMenu();
            }
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Debug")) {
            if (App && App->scene) {
                if (ImGui::MenuItem("Visualizar Líneas de Raycast", nullptr, App->scene->showDebugRay)) {
                    App->scene->showDebugRay = !App->scene->showDebugRay;
                    DebugDraw::showRaycastLines = App->scene->showDebugRay;
                }
                if (ImGui::MenuItem("Visualizar Wireframe del Octree", nullptr, App->scene->showOctree)) {
                    App->scene->showOctree = !App->scene->showOctree;
                }
            }
            if (App && App->render) {
                ImGui::Separator();
                if (ImGui::MenuItem("Visualizar Aristas del Frustum Culling", nullptr, DebugDraw::showFrustumCullingEdges)) {
                    DebugDraw::showFrustumCullingEdges = !DebugDraw::showFrustumCullingEdges;
                }
                if (ImGui::MenuItem("Congelar Frustum (Freeze Debug)", nullptr, App->render->freezeFrustum)) {
                    App->render->freezeFrustum = !App->render->freezeFrustum;
                }
                if (ImGui::MenuItem("Colorear por Visibilidad (Frustum Culling)", nullptr, App->render->showCullingColors)) {
                    App->render->showCullingColors = !App->render->showCullingColors;
                }
                ImGui::Separator();
                if (ImGui::MenuItem("Mostrar AABB del Objeto Seleccionado", nullptr, DebugDraw::showSelectedAABB)) {
                    DebugDraw::showSelectedAABB = !DebugDraw::showSelectedAABB;
                }
                if (ImGui::MenuItem("Mostrar Todos los AABB Globales", nullptr, App->render->showAllAABBs)) {
                    App->render->showAllAABBs = !App->render->showAllAABBs;
                }
                if (ImGui::MenuItem("Mostrar Todos los OBB Orientados", nullptr, App->render->showAllOBBs)) {
                    App->render->showAllOBBs = !App->render->showAllOBBs;
                }
            }
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Camera")) {
            bool isFree = (App->render && App->render->IsUsingEditorCamera());
            if (ImGui::MenuItem("Free Camera (Editor)", nullptr, isFree)) {
                if (App->render) App->render->SetUseEditorCamera();
            }

            auto sceneCameras = App->scene ? App->scene->GetAllCameras() : std::vector<CameraComponent*>();
            if (!sceneCameras.empty()) {
                ImGui::Separator();
                ImGui::TextDisabled("Scene Cameras:");
                for (auto* cam : sceneCameras) {
                    bool isActiveCam = (App->render && App->render->GetActiveCamera() == cam);
                    std::string label = cam->GetOwner() ? cam->GetOwner()->GetName() : "Camera";
                    if (ImGui::MenuItem(label.c_str(), nullptr, isActiveCam)) {
                        if (App->render) App->render->SetActiveCamera(cam);
                    }
                }
            }

            ImGui::Separator();
            if (ImGui::MenuItem("Reset Free Camera")) {
                if (App->camera) App->camera->Reset();
            }
            if (ImGui::MenuItem("Focus on Selected [F]")) {
                if (App->camera) App->camera->FocusOnSelected(true);
            }
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Help")) {
            if (ImGui::MenuItem("Documentation")) {
                SDL_OpenURL("https://github.com/bruno0135/Castor-Engine");
            }
            if (ImGui::MenuItem("Report Bug")) {
                SDL_OpenURL("https://github.com/bruno0135/Castor-Engine/issues");
            }
            if (ImGui::MenuItem("Download Latest")) {
                SDL_OpenURL("https://github.com/bruno0135/Castor-Engine/releases");
            }
            ImGui::Separator();
            if (ImGui::MenuItem("About Castor Engine...")) {
                showAbout = true;
            }
            ImGui::EndMenu();
        }

        RenderPlayToolbar();

        ImGui::EndMenuBar();
    }

    // F11 global shortcut to toggle between Windowed and Windowed Fullscreen
    if (ImGui::IsKeyPressed(ImGuiKey_F11, false) && !ImGui::GetIO().WantTextInput) {
        if (App->window) {
            App->window->ToggleFullscreen();
        }
    }

    ImGui::End();
}

void ModuleEditor::RenderViewportPanel() {
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::Begin("Scene Viewport", &showViewport, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar();

    ImVec2 viewSize = ImGui::GetContentRegionAvail();

    if (viewSize.x < 64.0f) viewSize.x = 64.0f;
    if (viewSize.y < 64.0f) viewSize.y = 64.0f;

    if (App->render && App->render->GetFramebuffer()) {
        Framebuffer* fbo = App->render->GetFramebuffer();
        int targetW = static_cast<int>(viewSize.x);
        int targetH = static_cast<int>(viewSize.y);

        if (fbo->GetWidth() != targetW || fbo->GetHeight() != targetH) {
            fbo->Resize(targetW, targetH);
            float aspect = static_cast<float>(targetW) / static_cast<float>(targetH);
            if (App->camera) {
                App->camera->SetAspectRatio(aspect);
            }
            if (App->render && App->render->GetActiveCamera()) {
                if (App->render->GetActiveCamera()->IsMatchingViewportAspectRatio()) {
                    App->render->GetActiveCamera()->SetAspectRatio(aspect);
                }
            }
        }

        GLuint texId = fbo->GetTextureID();
        if (texId != 0) {
            ImGui::Image((ImTextureID)(intptr_t)texId, viewSize, ImVec2(0, 1), ImVec2(1, 0));

            if (ImGui::BeginDragDropTarget()) {
                if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("ASSET_MODEL")) {
                    const char* assetPathCStr = static_cast<const char*>(payload->Data);
                    if (assetPathCStr && App && App->modelLoader) {
                        if (GameObject* modelGO = App->modelLoader->LoadModel(assetPathCStr)) {
                            App->SetSelectedGameObject(modelGO);
                        }
                    }
                }
                if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("ASSET_MESH")) {
                    Castor::UID meshUID = *static_cast<const Castor::UID*>(payload->Data);
                    if (App && App->resources && App->GetRootGameObject()) {
                        if (auto resMesh = App->resources->GetMeshResource(meshUID)) {
                            std::string goName = resMesh->GetName().empty() ? "MeshObject" : resMesh->GetName();
                            GameObject* go = App->GetRootGameObject()->CreateChild(goName);
                            AssignMeshUIDToGameObject(go, meshUID);
                            App->SetSelectedGameObject(go);
                        }
                    }
                }
                if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("ASSET_TEXTURE")) {
                    Castor::UID texUID = *static_cast<const Castor::UID*>(payload->Data);
                    GameObject* targetGO = nullptr;

                    // Try picking the GameObject directly under the drop cursor in the viewport
                    ImVec2 mousePos = ImGui::GetMousePos();
                    ImVec2 imageMin = ImGui::GetItemRectMin();
                    ImVec2 imageSize = ImGui::GetItemRectSize();
                    if (imageSize.x > 0.0f && imageSize.y > 0.0f && App && App->scene) {
                        float u = (mousePos.x - imageMin.x) / imageSize.x;
                        float v = (mousePos.y - imageMin.y) / imageSize.y;
                        if (u >= 0.0f && u <= 1.0f && v >= 0.0f && v <= 1.0f) {
                            float ndcX = u * 2.0f - 1.0f;
                            float ndcY = 1.0f - v * 2.0f;
                            Ray worldRay;
                            if (App->render && App->render->GetActiveCamera()) {
                                worldRay = App->render->GetActiveCamera()->CastRay(ndcX, ndcY);
                            } else if (App->camera) {
                                worldRay = App->camera->CastRayFromScreen(ndcX, ndcY);
                            }
                            float hitDist = 0.0f;
                            targetGO = App->scene->CastRay(worldRay, hitDist, App->scene->testRayTriangles);
                        }
                    }

                    if (!targetGO && App) {
                        targetGO = App->GetSelectedGameObject();
                    }
                    if (targetGO) {
                        AssignTextureUIDToGameObject(targetGO, texUID, true);
                        App->SetSelectedGameObject(targetGO);
                    }
                }
                ImGui::EndDragDropTarget();
            }
        }

        bool hovered = ImGui::IsItemHovered();
        if (App->camera) {
            App->camera->SetViewportHovered(hovered);
        }

        // ─── 3D Mouse Picking via Screen Raycast & Octree / Ray-AABB / Ray-Triangle ───
        if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            bool cameraBusy = App->camera && (App->camera->IsInteracting() || App->camera->IsTransitioning());
            if (!cameraBusy) {
                ImVec2 mousePos = ImGui::GetMousePos();
                ImVec2 imageMin = ImGui::GetItemRectMin();
                ImVec2 imageSize = ImGui::GetItemRectSize();

                if (imageSize.x > 0.0f && imageSize.y > 0.0f) {
                    float u = (mousePos.x - imageMin.x) / imageSize.x;
                    float v = (mousePos.y - imageMin.y) / imageSize.y;

                    if (u >= 0.0f && u <= 1.0f && v >= 0.0f && v <= 1.0f) {
                        float ndcX = u * 2.0f - 1.0f;
                        float ndcY = 1.0f - v * 2.0f; // Invert Y for OpenGL NDC

                        Ray worldRay;
                        if (App->render && App->render->GetActiveCamera()) {
                            worldRay = App->render->GetActiveCamera()->CastRay(ndcX, ndcY);
                        } else if (App->camera) {
                            worldRay = App->camera->CastRayFromScreen(ndcX, ndcY);
                        }

                        float hitDist = 0.0f;
                        bool testTriangles = App->scene ? App->scene->testRayTriangles : true;
                        GameObject* hitObj = App->scene ? App->scene->CastRay(worldRay, hitDist, testTriangles) : nullptr;
                        if (hitObj) {
                            App->SetSelectedGameObject(hitObj);
                            LOG("[Picking] Raycast hit '%s' at distance %.2f m (%s)",
                                hitObj->GetName().c_str(), hitDist, testTriangles ? "Ray-Triangle" : "Ray-AABB");
                        } else {
                            App->SetSelectedGameObject(nullptr);
                        }
                    }
                }
            }
        }

        if ((hovered || ImGui::IsWindowFocused()) && ImGui::IsKeyPressed(ImGuiKey_F, false) && !ImGui::GetIO().WantTextInput) {
            if (App->camera) {
                App->camera->FocusOnSelected(true);
            }
        }

        // Overlay: Active Camera status and quick switch button
        CameraComponent* activeCam = App->render ? App->render->GetActiveCamera() : nullptr;
        ImVec2 overlayPos = ImGui::GetWindowPos();
        overlayPos.x += 12.0f;
        overlayPos.y += 32.0f;
        ImGui::SetNextWindowPos(overlayPos);
        ImGui::SetNextWindowBgAlpha(0.65f);
        ImGuiWindowFlags overlayFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                                        ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
                                        ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove;
        if (ImGui::Begin("##ViewportCameraOverlay", nullptr, overlayFlags)) {
            if (activeCam) {
                std::string camName = activeCam->GetOwner() ? activeCam->GetOwner()->GetName() : "Camera";
                ImGui::TextColored(ImVec4(0.2f, 1.0f, 0.4f, 1.0f), "[Camara: %s]", camName.c_str());
                ImGui::SameLine();
                if (ImGui::SmallButton("Volver a Camara Libre")) {
                    App->render->SetUseEditorCamera();
                }
            } else {
                ImGui::TextColored(ImVec4(0.4f, 0.8f, 1.0f, 1.0f), "[Camara: Libre (Editor)]");
                auto sceneCameras = App->scene ? App->scene->GetAllCameras() : std::vector<CameraComponent*>();
                if (!sceneCameras.empty()) {
                    ImGui::SameLine();
                    if (ImGui::BeginCombo("##QuickCamSwitch", "Cambiar...", ImGuiComboFlags_NoArrowButton)) {
                        for (auto* cam : sceneCameras) {
                            std::string label = cam->GetOwner() ? cam->GetOwner()->GetName() : "Camera";
                            if (ImGui::Selectable(label.c_str(), false)) {
                                App->render->SetActiveCamera(cam);
                            }
                        }
                        ImGui::EndCombo();
                    }
                    if (App->render) {
                        ImGui::SameLine();
                        bool cullSceneCam = App->render->cullWithSceneCamera;
                        if (cullSceneCam) {
                            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.18f, 0.55f, 0.28f, 1.0f));
                        }
                        if (ImGui::SmallButton(cullSceneCam ? "Cull: Cam Escena" : "Cull: Libre")) {
                            App->render->cullWithSceneCamera = !cullSceneCam;
                        }
                        if (cullSceneCam) {
                            ImGui::PopStyleColor();
                        }
                        if (ImGui::IsItemHovered()) {
                            ImGui::SetTooltip("Si esta activo, lo que quede fuera del frustum/rango de la camara de la escena no se dibuja en el viewport.");
                        }
                    }
                }
            }
        }
        ImGui::End();

        // Overlay: Quick Debug Draw Toolbar (top-right of viewport)
        ImVec2 debugOverlayPos = ImGui::GetWindowPos();
        ImVec2 winSize = ImGui::GetWindowSize();
        if (winSize.x > 400.0f) {
            debugOverlayPos.x += winSize.x - 390.0f;
            debugOverlayPos.y += 32.0f;
            ImGui::SetNextWindowPos(debugOverlayPos);
            ImGui::SetNextWindowBgAlpha(0.65f);
            if (ImGui::Begin("##ViewportDebugOverlay", nullptr, overlayFlags)) {
                ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.2f, 1.0f), "Debug Draw:");
                ImGui::SameLine();
                if (App->scene) {
                    bool ray = App->scene->showDebugRay;
                    if (ImGui::SmallButton(ray ? "Ray: ON" : "Ray: OFF")) {
                        App->scene->showDebugRay = !ray;
                        DebugDraw::showRaycastLines = App->scene->showDebugRay;
                    }
                    ImGui::SameLine();
                }
                if (App->render) {
                    bool fr = DebugDraw::showFrustumCullingEdges;
                    if (ImGui::SmallButton(fr ? "Frustum: ON" : "Frustum: OFF")) {
                        DebugDraw::showFrustumCullingEdges = !fr;
                    }
                    ImGui::SameLine();
                    bool aabb = App->render->showAllAABBs || DebugDraw::showSelectedAABB;
                    if (ImGui::SmallButton(aabb ? "AABB: ON" : "AABB: OFF")) {
                        App->render->showAllAABBs = !App->render->showAllAABBs;
                    }
                    ImGui::SameLine();
                }
                if (App->scene) {
                    bool oct = App->scene->showOctree;
                    if (ImGui::SmallButton(oct ? "Octree: ON" : "Octree: OFF")) {
                        App->scene->showOctree = !oct;
                    }
                }
            }
            ImGui::End();
        }
    }

    ImGui::End();
}

// ============================================================================
//  VENTANA DE JERARQUIA 
// ============================================================================
void ModuleEditor::RenderHierarchyPanel() {
    if (!ImGui::Begin("Hierarchy", &showHierarchy)) {
        ImGui::End();
        return;
    }

    static char searchFilter[128] = "";
    ImGui::InputTextWithHint("##HierarchySearch", "Search...", searchFilter, IM_ARRAYSIZE(searchFilter));
    ImGui::SameLine();
    if (ImGui::Button("Clear")) {
        searchFilter[0] = '\0';
    }

    GameObject* root = App ? App->GetRootGameObject() : nullptr;
    if (!root) {
        ImGui::TextDisabled("No active scene.");
        ImGui::End();
        return;
    }

    // Toolbar buttons
    if (ImGui::Button("+ Create Empty")) {
        GameObject* parent = App->GetSelectedGameObject() ? App->GetSelectedGameObject() : root;
        GameObject* newChild = parent->CreateChild("GameObject");
        App->SetSelectedGameObject(newChild);
    }
    ImGui::SameLine();
    bool canDelete = (App->GetSelectedGameObject() != nullptr && App->GetSelectedGameObject() != root);
    if (!canDelete) ImGui::BeginDisabled();
    if (ImGui::Button("Delete Selected")) {
        GameObject* selected = App->GetSelectedGameObject();
        if (selected && selected->GetParent()) {
            App->scene->QueueDestroy(selected);
        }
    }
    if (!canDelete) ImGui::EndDisabled();

    ImGui::Separator();

    ImGui::BeginChild("HierarchyTreeRegion", ImVec2(0, 0), false, ImGuiWindowFlags_HorizontalScrollbar);

    GameObject* toDelete = nullptr;
    GameObject* reparentChild = nullptr;
    GameObject* reparentTarget = nullptr;
    RenderHierarchyNode(root, searchFilter, toDelete, reparentChild, reparentTarget);

    // Los cambios de jerarquia se aplican fuera del recorrido del arbol
    if (toDelete) {
        App->scene->QueueDestroy(toDelete);
    }
    if (reparentChild && reparentTarget) {
        App->scene->QueueReparent(reparentChild, reparentTarget);
    }

    // Zona vacia bajo el arbol: un item propio que hace de destino "soltar en el root",
    // de menu contextual y de deseleccion (antes el drop target caia sobre el ultimo nodo)
    ImVec2 emptyArea = ImGui::GetContentRegionAvail();
    emptyArea.x = std::max(emptyArea.x, 1.0f);
    emptyArea.y = std::max(emptyArea.y, 40.0f);
    ImGui::InvisibleButton("##HierarchyEmptyArea", emptyArea);
    if (ImGui::IsItemClicked(ImGuiMouseButton_Left)) {
        App->SetSelectedGameObject(nullptr);
    }
    if (ImGui::BeginDragDropTarget()) {
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("HIERARCHY_GAMEOBJECT")) {
            GameObject* droppedGO = *(GameObject**)payload->Data;
            if (droppedGO && droppedGO != root) {
                App->scene->QueueReparent(droppedGO, root);
            }
        }
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("ASSET_MODEL")) {
            const char* assetPathCStr = static_cast<const char*>(payload->Data);
            if (assetPathCStr && App && App->modelLoader) {
                if (GameObject* modelGO = App->modelLoader->LoadModel(assetPathCStr)) {
                    App->SetSelectedGameObject(modelGO);
                }
            }
        }
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("ASSET_MESH")) {
            Castor::UID meshUID = *static_cast<const Castor::UID*>(payload->Data);
            if (App && App->resources && root) {
                if (auto resMesh = App->resources->GetMeshResource(meshUID)) {
                    std::string goName = resMesh->GetName().empty() ? "MeshObject" : resMesh->GetName();
                    GameObject* go = root->CreateChild(goName);
                    AssignMeshUIDToGameObject(go, meshUID);
                    App->SetSelectedGameObject(go);
                }
            }
        }
        ImGui::EndDragDropTarget();
    }

    // Clic derecho en la zona vacia
    if (ImGui::BeginPopupContextItem("HierarchyEmptyContext")) {
        if (ImGui::MenuItem("Create Empty GameObject")) {
            GameObject* newGO = root->CreateChild("GameObject");
            App->SetSelectedGameObject(newGO);
        }
        if (ImGui::MenuItem("Create Camera")) {
            GameObject* camGO = root->CreateChild("Camera");
            camGO->AddComponent<CameraComponent>();
            if (auto* t = camGO->GetTransform()) {
                t->SetPosition(glm::vec3(0.0f, 2.0f, 5.0f));
            }
            App->SetSelectedGameObject(camGO);
        }
        if (ImGui::BeginMenu("3D Object")) {
            if (ImGui::MenuItem("Cube")) {
                CreatePrimitiveObject("Cube", Castor::ProceduralPrimitiveKind::CubeIndexed, root);
            }
            if (ImGui::MenuItem("Sphere")) {
                CreatePrimitiveObject("Sphere", Castor::ProceduralPrimitiveKind::Sphere, root);
            }
            if (ImGui::MenuItem("Cylinder")) {
                CreatePrimitiveObject("Cylinder", Castor::ProceduralPrimitiveKind::Cylinder, root);
            }
            if (ImGui::MenuItem("Pyramid")) {
                CreatePrimitiveObject("Pyramid", Castor::ProceduralPrimitiveKind::Pyramid, root);
            }
            ImGui::EndMenu();
        }
        ImGui::EndPopup();
    }

    ImGui::EndChild();
    ImGui::End();
}

void ModuleEditor::RenderHierarchyNode(GameObject* go, const char* searchFilter, GameObject*& toDelete, GameObject*& reparentChild, GameObject*& reparentTarget) {
    if (!go) return;

    // Filter check helper (matches name or any descendant name)
    auto matchesFilter = [](auto self, GameObject* obj, const std::string& query) -> bool {
        if (query.empty()) return true;
        std::string nameLower = obj->GetName();
        std::string queryLower = query;
        std::transform(nameLower.begin(), nameLower.end(), nameLower.begin(), ::tolower);
        std::transform(queryLower.begin(), queryLower.end(), queryLower.begin(), ::tolower);
        if (nameLower.find(queryLower) != std::string::npos) return true;
        for (const auto& child : obj->GetChildren()) {
            if (self(self, child.get(), query)) return true;
        }
        return false;
    };

    if (searchFilter[0] != '\0' && !matchesFilter(matchesFilter, go, searchFilter)) {
        return;
    }

    bool isSelected = (App->GetSelectedGameObject() == go);
    bool isRoot = (go == App->GetRootGameObject());

    ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;
    if (isSelected) {
        flags |= ImGuiTreeNodeFlags_Selected;
    }
    if (go->GetChildren().empty()) {
        flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
    }
    if (isRoot) {
        flags |= ImGuiTreeNodeFlags_DefaultOpen;
    }

    ImGui::PushID(go);

    bool hasPushedColor = false;
    if (!go->IsActive()) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.5f, 0.52f, 0.58f, 0.8f));
        hasPushedColor = true;
    }

    std::string displayName = go->GetName();
    if (displayName.empty()) displayName = "GameObject";

    if (searchFilter[0] != '\0') {
        ImGui::SetNextItemOpen(true);
    }

    bool nodeOpen = ImGui::TreeNodeEx("##node", flags, "%s", displayName.c_str());

    if (hasPushedColor) {
        ImGui::PopStyleColor();
    }

    // Permitir hacer clic sobre cualquier objeto para marcarlo como activo (selectedGameObject)
    if (ImGui::IsItemClicked(ImGuiMouseButton_Left)) {
        App->SetSelectedGameObject(go);
    }

    // Double click to focus camera
    if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
        App->SetSelectedGameObject(go);
        if (App->camera) {
            App->camera->FocusOnSelected(true);
        }
    }

    // Drag and Drop reparenting
    if (!isRoot && ImGui::BeginDragDropSource()) {
        GameObject* payload = go;
        ImGui::SetDragDropPayload("HIERARCHY_GAMEOBJECT", &payload, sizeof(GameObject*));
        ImGui::Text("Move %s", displayName.c_str());
        ImGui::EndDragDropSource();
    }
    if (ImGui::BeginDragDropTarget()) {
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("HIERARCHY_GAMEOBJECT")) {
            GameObject* droppedGO = *(GameObject**)payload->Data;
            if (droppedGO && droppedGO != go) {
                reparentChild = droppedGO;
                reparentTarget = go;
            }
        }
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("ASSET_MESH")) {
            Castor::UID meshUID = *static_cast<const Castor::UID*>(payload->Data);
            if (App && App->resources) {
                if (auto resMesh = App->resources->GetMeshResource(meshUID)) {
                    std::string goName = resMesh->GetName().empty() ? "MeshObject" : resMesh->GetName();
                    GameObject* childGO = go->CreateChild(goName);
                    AssignMeshUIDToGameObject(childGO, meshUID);
                    App->SetSelectedGameObject(childGO);
                }
            }
        }
        ImGui::EndDragDropTarget();
    }

    // Right-click context menu
    if (ImGui::BeginPopupContextItem()) {
        App->SetSelectedGameObject(go);
        if (ImGui::MenuItem("Focus Camera [F]")) {
            if (App->camera) App->camera->FocusOnSelected(true);
        }
        if (ImGui::MenuItem("Create Child GameObject")) {
            GameObject* child = go->CreateChild("GameObject");
            App->SetSelectedGameObject(child);
        }
        if (ImGui::BeginMenu("3D Object")) {
            if (ImGui::MenuItem("Cube")) {
                CreatePrimitiveObject("Cube", Castor::ProceduralPrimitiveKind::CubeIndexed, go);
            }
            if (ImGui::MenuItem("Sphere")) {
                CreatePrimitiveObject("Sphere", Castor::ProceduralPrimitiveKind::Sphere, go);
            }
            if (ImGui::MenuItem("Cylinder")) {
                CreatePrimitiveObject("Cylinder", Castor::ProceduralPrimitiveKind::Cylinder, go);
            }
            if (ImGui::MenuItem("Pyramid")) {
                CreatePrimitiveObject("Pyramid", Castor::ProceduralPrimitiveKind::Pyramid, go);
            }
            ImGui::EndMenu();
        }
        if (!isRoot) {
            if (ImGui::MenuItem(go->IsActive() ? "Disable GameObject" : "Enable GameObject")) {
                go->SetActive(!go->IsActive());
            }
            ImGui::Separator();
            const auto& siblings = go->GetParent()->GetChildren();
            const bool isFirst = !siblings.empty() && siblings.front().get() == go;
            const bool isLast = !siblings.empty() && siblings.back().get() == go;
            if (ImGui::MenuItem("Move Up", nullptr, false, !isFirst)) {
                App->scene->QueueMoveAmongSiblings(go, -1);
            }
            if (ImGui::MenuItem("Move Down", nullptr, false, !isLast)) {
                App->scene->QueueMoveAmongSiblings(go, +1);
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Delete GameObject")) {
                toDelete = go;
            }
        }
        ImGui::EndPopup();
    }

    if (nodeOpen && !go->GetChildren().empty()) {
        for (const auto& child : go->GetChildren()) {
            RenderHierarchyNode(child.get(), searchFilter, toDelete, reparentChild, reparentTarget);
        }
        ImGui::TreePop();
    }

    ImGui::PopID();
}

// ============================================================================
//  VENTANA DE INSPECTOR (INSPECTOR PANEL)
// ============================================================================
void ModuleEditor::RenderInspectorPanel() {
    if (!ImGui::Begin("Inspector", &showInspector)) {
        ImGui::End();
        return;
    }

    GameObject* selected = App ? App->GetSelectedGameObject() : nullptr;
    if (!selected) {
        ImGui::Spacing();
        ImGui::TextDisabled("(No hay ningun GameObject seleccionado)");
        ImGui::Spacing();
        ImGui::TextWrapped("Selecciona un GameObject en el panel Hierarchy para ver y modificar sus componentes (Transform, Mesh, Texture).");
        ImGui::End();
        return;
    }

    // ================= GAMEOBJECT HEADER =================
    ImGui::PushID(selected);
    const bool isRoot = (selected == App->GetRootGameObject());

    bool active = selected->IsActive();
    ImGui::BeginDisabled(isRoot);
    if (ImGui::Checkbox("##GOActive", &active)) {
        selected->SetActive(active);
    }
    ImGui::EndDisabled();
    ImGui::SameLine();

    char nameBuf[128];
    strncpy_s(nameBuf, sizeof(nameBuf), selected->GetName().c_str(), sizeof(nameBuf) - 1);
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 70.0f);
    if (ImGui::InputText("##GOName", nameBuf, sizeof(nameBuf), ImGuiInputTextFlags_EnterReturnsTrue)) {
        if (nameBuf[0] != '\0') selected->SetName(nameBuf);
    }
    if (ImGui::IsItemDeactivatedAfterEdit() && nameBuf[0] != '\0') {
        selected->SetName(nameBuf);
    }
    ImGui::SameLine();
    if (ImGui::Button("Focus [F]")) {
        if (App->camera) App->camera->FocusOnSelected(true);
    }

    ImGui::TextDisabled("UID: %s | Parent: %s", Castor::UUID::ToHexString(selected->GetUID()).c_str(),
                        selected->GetParent() ? selected->GetParent()->GetName().c_str() : "(Scene Root)");

    bool isStatic = selected->IsStatic();
    ImGui::BeginDisabled(isRoot);
    if (ImGui::Checkbox("Static (Octree)", &isStatic)) {
        if (selected->GetChildCount() > 0) {
            pendingStaticTarget = selected;
            pendingStaticValue = isStatic;
            openStaticChildrenPopup = true;
        } else {
            selected->SetStatic(isStatic, false);
        }
    }
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
        ImGui::SetTooltip("Los GameObjects estaticos entran en el Octree y no pueden moverse/rotarse/escalarse durante el modo Play.\nEn modo Edicion se pueden mover libremente.");
    }
    if (selected->IsStaticInHierarchy()) {
        ImGui::SameLine();
        if (App && App->scene && App->scene->IsInPlayMode()) {
            ImGui::TextColored(ImVec4(1.0f, 0.78f, 0.25f, 1.0f), "[Bloqueado en Play]");
        } else if (!selected->IsStatic()) {
            ImGui::TextDisabled("(Static por padre)");
        }
    } else if (selected->HasStaticDescendant()) {
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(1.0f, 0.78f, 0.25f, 1.0f), "(Hijos estaticos)");
    }

    if (openStaticChildrenPopup) {
        openStaticChildrenPopup = false;
        ImGui::OpenPopup("Cambiar Static en Hijos##StaticChildrenPopup");
    }
    if (ImGui::BeginPopupModal("Cambiar Static en Hijos##StaticChildrenPopup", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        const char* targetName = (pendingStaticTarget ? pendingStaticTarget->GetName().c_str() : "GameObject");
        ImGui::Text("Deseas %s el flag Static tambien en todos los hijos de '%s'?",
                    pendingStaticValue ? "activar" : "desactivar", targetName);
        ImGui::Spacing();
        if (ImGui::Button("Si, cambiar hijos", ImVec2(150.0f, 0.0f))) {
            if (pendingStaticTarget) pendingStaticTarget->SetStatic(pendingStaticValue, true);
            pendingStaticTarget = nullptr;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("No, solo este", ImVec2(130.0f, 0.0f))) {
            if (pendingStaticTarget) pendingStaticTarget->SetStatic(pendingStaticValue, false);
            pendingStaticTarget = nullptr;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancelar", ImVec2(100.0f, 0.0f))) {
            pendingStaticTarget = nullptr;
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    ImGui::Separator();

    // ================= 1. TRANSFORM COMPONENT =================
    
    if (ComponentTransform* transform = selected->GetTransform()) {
        if (ImGui::CollapsingHeader("Transform", ImGuiTreeNodeFlags_DefaultOpen)) {
            glm::vec3 pos = transform->GetPosition();
            glm::vec3 rot = transform->GetEulerAngles();
            glm::vec3 scl = transform->GetScale();
            bool changed = false;
            const bool lockStaticInPlay = transform->IsLockedByStaticInPlayMode();

            if (lockStaticInPlay) {
                ImGui::TextColored(ImVec4(1.0f, 0.78f, 0.25f, 1.0f),
                                   "Objeto Static: transform bloqueado durante Play (edicion libre al pulsar Stop).");
            }

            ImGui::BeginDisabled(isRoot || lockStaticInPlay);
            ImGui::TextDisabled("Local (respecto al padre)");

            if (ImGui::DragFloat3("Position", &pos.x, 0.05f)) {
                transform->SetPosition(pos);
                changed = true;
            }

            if (ImGui::DragFloat3("Rotation", &rot.x, 0.5f)) {
                transform->SetEulerAngles(rot);
                changed = true;
            }

            if (ImGui::DragFloat3("Scale", &scl.x, 0.05f)) {
                // Una escala 0 hace la matriz no invertible y rompe el reemparentado
                for (int i = 0; i < 3; ++i) {
                    if (std::abs(scl[i]) < 0.001f) scl[i] = scl[i] < 0.0f ? -0.001f : 0.001f;
                }
                transform->SetScale(scl);
                changed = true;
            }

            if (ImGui::Button("Reset Transform")) {
                transform->Reset();
                changed = true;
            }
            ImGui::EndDisabled();

            glm::vec3 worldPos, worldScl;
            glm::quat worldQuat;
            ComponentTransform::Decompose(transform->GetGlobalMatrix(), worldPos, worldQuat, worldScl);
            glm::vec3 worldRot = ComponentTransform::QuatToEuler(worldQuat);
            ImGui::Spacing();
            ImGui::TextDisabled("Global (mundo, solo lectura)");
            ImGui::BeginDisabled();
            ImGui::DragFloat3("Position##World", &worldPos.x);
            ImGui::DragFloat3("Rotation##World", &worldRot.x);
            ImGui::DragFloat3("Scale##World", &worldScl.x);
            ImGui::EndDisabled();

            if (changed && App && App->scene) {
                App->scene->UpdateGameObject(selected);
            }
        }
    }
    ImGui::PopID();

    // ================= 2. MESH COMPONENT =================
    // 
    ComponentMesh* meshComp = selected->GetComponent<ComponentMesh>();
    if (meshComp) {
        if (DrawComponentHeader("Mesh", meshComp)) {
            // Drag & Drop Slot for Mesh
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.18f, 0.24f, 0.34f, 1.0f));
            std::string meshSlotLabel = std::format("Slot Malla: {}  [Arrastra Malla aqui]##MeshDropSlot",
                                                    meshComp->GetMeshName().empty() ? "(Vacio)" : meshComp->GetMeshName());
            ImGui::Button(meshSlotLabel.c_str(), ImVec2(-1.0f, 28.0f));
            ImGui::PopStyleColor();
            if (ImGui::BeginDragDropTarget()) {
                if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("ASSET_MESH")) {
                    Castor::UID meshUID = *static_cast<const Castor::UID*>(payload->Data);
                    AssignMeshUIDToGameObject(selected, meshUID);
                }
                if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("ASSET_MODEL")) {
                    const char* modelPath = static_cast<const char*>(payload->Data);
                    if (modelPath && App && App->resources) {
                        if (const auto* meta = App->resources->FindAssetMeta(modelPath)) {
                            if (!meta->subMeshes.empty()) {
                                AssignMeshUIDToGameObject(selected, meta->subMeshes.front().uid);
                            }
                        }
                    }
                }
                ImGui::EndDragDropTarget();
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("Arrastra una malla (.cmesh o sub-malla de modelo) desde la ventana Assets.");
            }
            ImGui::Spacing();

            ImGui::TextColored(ImVec4(0.35f, 0.75f, 1.0f, 1.0f), "Estadisticas de la Malla:");
            ImGui::BulletText("Mesh Name: %s", meshComp->GetMeshName().c_str());
            ImGui::BulletText("Vertices:  %zu", meshComp->GetVertexCount());
            ImGui::BulletText("Caras:     %zu", meshComp->GetFaceCount());
            ImGui::BulletText("Indices:   %zu", meshComp->GetIndexCount());
            if (auto resMesh = meshComp->GetResource()) {
                ImGui::BulletText("Resource UID: %s", Castor::UUID::ToHexString(resMesh->GetUID()).c_str());
                ImGui::BulletText("Refs Vivas:   %u", resMesh->GetReferenceCount());
            }

            ImGui::Spacing();
            ImGui::TextColored(ImVec4(0.35f, 0.75f, 1.0f, 1.0f), "Bounding Volumes (AABB):");
            const AABB& localAABB = meshComp->GetLocalAABB();
            const AABB& globalAABB = meshComp->GetGlobalAABB();

            if (localAABB.IsValid()) {
                if (ImGui::TreeNodeEx("Local AABB", ImGuiTreeNodeFlags_DefaultOpen)) {
                    ImGui::Text("Min: (%.2f, %.2f, %.2f)", localAABB.minPoint.x, localAABB.minPoint.y, localAABB.minPoint.z);
                    ImGui::Text("Max: (%.2f, %.2f, %.2f)", localAABB.maxPoint.x, localAABB.maxPoint.y, localAABB.maxPoint.z);
                    glm::vec3 lSize = localAABB.GetSize();
                    glm::vec3 lCenter = localAABB.GetCenter();
                    ImGui::Text("Size:   (%.2f, %.2f, %.2f)", lSize.x, lSize.y, lSize.z);
                    ImGui::Text("Center: (%.2f, %.2f, %.2f)", lCenter.x, lCenter.y, lCenter.z);
                    ImGui::TreePop();
                }

                if (ImGui::TreeNodeEx("Global AABB", ImGuiTreeNodeFlags_DefaultOpen)) {
                    ImGui::Text("Min: (%.2f, %.2f, %.2f)", globalAABB.minPoint.x, globalAABB.minPoint.y, globalAABB.minPoint.z);
                    ImGui::Text("Max: (%.2f, %.2f, %.2f)", globalAABB.maxPoint.x, globalAABB.maxPoint.y, globalAABB.maxPoint.z);
                    glm::vec3 gSize = globalAABB.GetSize();
                    glm::vec3 gCenter = globalAABB.GetCenter();
                    ImGui::Text("Size:   (%.2f, %.2f, %.2f)", gSize.x, gSize.y, gSize.z);
                    ImGui::Text("Center: (%.2f, %.2f, %.2f)", gCenter.x, gCenter.y, gCenter.z);
                    ImGui::TreePop();
                }

                ImGui::Checkbox("Mostrar AABB Global (Verde)", &meshComp->showAABB);
                ImGui::Checkbox("Mostrar OBB Orientado (Azul)", &meshComp->showOBB);

                if (App && App->render && App->render->frustumCulling) {
                    bool inFrustum = App->render->GetActiveFrustum().ContainsAABB(globalAABB);
                    ImGui::Spacing();
                    ImGui::Text("Frustum Culling:");
                    ImGui::SameLine();
                    if (inFrustum) {
                        ImGui::TextColored(ImVec4(0.2f, 1.0f, 0.2f, 1.0f), "[VISIBLE]");
                    } else {
                        ImGui::TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f), "[CULLED / FUERA DE VISION]");
                    }
                }
            } else {
                ImGui::TextDisabled("AABB no disponible para esta malla.");
            }

            ImGui::Spacing();
            ImGui::TextColored(ImVec4(0.35f, 0.75f, 1.0f, 1.0f), "Visualizador de Normales:");
            ImGui::Checkbox("Normales de Vertice (Magenta)", &meshComp->showVertexNormals);
            ImGui::Checkbox("Normales de Cara (Cyan)", &meshComp->showFaceNormals);
            if (meshComp->showVertexNormals || meshComp->showFaceNormals) {
                ImGui::SliderFloat("Longitud Normales", &meshComp->normalLineLength, 0.01f, 1.0f, "%.2f");
            }

            if (meshComp->GetMesh()) {
                ImGui::Spacing();
                if (ImGui::Button("Exportar a Binario (.cmesh)")) {
                    std::string meshFile = meshComp->GetMeshName().empty() ? selected->GetName() : meshComp->GetMeshName();
                    std::string outPath = std::format("Library/Meshes/{}.cmesh", meshFile);
                    Castor::MeshImporter::Save(*meshComp->GetMesh(), outPath);
                }
            }
        }
    } else {
        // Fallback for parent GameObjects that contain mesh children
        std::vector<ComponentMesh*> childMeshes;
        size_t totalVerts = 0, totalFaces = 0, totalIndices = 0;
        std::function<void(GameObject*)> collectMeshes = [&](GameObject* go) {
            if (!go) return;
            if (auto* mc = go->GetComponent<ComponentMesh>()) {
                childMeshes.push_back(mc);
                totalVerts += mc->GetVertexCount();
                totalFaces += mc->GetFaceCount();
                totalIndices += mc->GetIndexCount();
            }
            for (const auto& ch : go->GetChildren()) collectMeshes(ch.get());
        };
        for (const auto& ch : selected->GetChildren()) collectMeshes(ch.get());

        if (!childMeshes.empty()) {
            if (ImGui::CollapsingHeader("Mesh (Mallas Hijas)", ImGuiTreeNodeFlags_DefaultOpen)) {
                ImGui::TextDisabled("Este objeto contiene %zu malla(s) en su jerarquia:", childMeshes.size());
                ImGui::BulletText("Vertices totales: %zu", totalVerts);
                ImGui::BulletText("Caras totales:    %zu", totalFaces);
                ImGui::BulletText("Indices totales:  %zu", totalIndices);

                AABB hierarchyAABB = selected->GetGlobalAABB();
                if (hierarchyAABB.IsValid()) {
                    ImGui::Spacing();
                    ImGui::TextColored(ImVec4(0.35f, 0.75f, 1.0f, 1.0f), "Bounding Box Global de Jerarquia (AABB):");
                    ImGui::Text("Min: (%.2f, %.2f, %.2f)", hierarchyAABB.minPoint.x, hierarchyAABB.minPoint.y, hierarchyAABB.minPoint.z);
                    ImGui::Text("Max: (%.2f, %.2f, %.2f)", hierarchyAABB.maxPoint.x, hierarchyAABB.maxPoint.y, hierarchyAABB.maxPoint.z);
                    glm::vec3 hSize = hierarchyAABB.GetSize();
                    glm::vec3 hCenter = hierarchyAABB.GetCenter();
                    ImGui::Text("Size:   (%.2f, %.2f, %.2f)", hSize.x, hSize.y, hSize.z);
                    ImGui::Text("Center: (%.2f, %.2f, %.2f)", hCenter.x, hCenter.y, hCenter.z);
                }

                ImGui::Spacing();
                ImGui::TextColored(ImVec4(0.35f, 0.75f, 1.0f, 1.0f), "Visualizador de Normales (Todas las Mallas Hijas):");
                static bool childVNormals = false;
                static bool childFNormals = false;
                static float childNormLen = 0.15f;

                if (ImGui::Checkbox("Normales de Vertice (hijas)", &childVNormals)) {
                    for (auto* mc : childMeshes) mc->showVertexNormals = childVNormals;
                }
                if (ImGui::Checkbox("Normales de Cara (hijas)", &childFNormals)) {
                    for (auto* mc : childMeshes) mc->showFaceNormals = childFNormals;
                }
                if (childVNormals || childFNormals) {
                    if (ImGui::SliderFloat("Longitud Normales", &childNormLen, 0.01f, 1.0f, "%.2f")) {
                        for (auto* mc : childMeshes) mc->normalLineLength = childNormLen;
                    }
                }
            }
        }
    }

    // ================= 3. TEXTURE COMPONENT =================
  
    ComponentTexture* texComp = selected->GetComponent<ComponentTexture>();
    if (texComp) {
        if (DrawComponentHeader("Texture", texComp)) {
            const std::string& path = texComp->GetPath();

            // Drag & Drop Slot for Texture
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.24f, 0.22f, 0.16f, 1.0f));
            std::string texFileName = path.empty() ? "(Sin Textura)" : std::filesystem::path(path).filename().string();
            std::string texSlotLabel = std::format("Slot Textura: {}  [Arrastra Textura aqui]##TexDropSlot", texFileName);
            ImGui::Button(texSlotLabel.c_str(), ImVec2(-1.0f, 28.0f));
            ImGui::PopStyleColor();
            if (ImGui::BeginDragDropTarget()) {
                if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("ASSET_TEXTURE")) {
                    Castor::UID texUID = *static_cast<const Castor::UID*>(payload->Data);
                    AssignTextureUIDToGameObject(selected, texUID, false);
                }
                ImGui::EndDragDropTarget();
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("Arrastra una textura desde la ventana Assets para aplicarla.");
            }
            ImGui::Spacing();

            ImGui::BulletText("Ruta:       %s", path.empty() ? "(Sin ruta / En memoria)" : path.c_str());
            ImGui::BulletText("Tamano:     %d x %d px", texComp->GetWidth(), texComp->GetHeight());
            if (auto resTex = texComp->GetResource()) {
                ImGui::BulletText("Resource UID: %s", Castor::UUID::ToHexString(resTex->GetUID()).c_str());
                ImGui::BulletText("Refs Vivas:   %u", resTex->GetReferenceCount());
            }

            ImGui::Spacing();
            if (ImGui::Checkbox("Activar Textura de Damero (Checkerboard)", &texComp->useCheckerboard)) {
                for (const auto& child : selected->GetChildren()) {
                    if (auto* cTex = child->GetComponent<ComponentTexture>()) {
                        cTex->useCheckerboard = texComp->useCheckerboard;
                    }
                }
                if (App && App->render) {
                    App->render->textureEnabled = true;
                    if (App->render->textureMode == ModuleRender::TextureMode::None) {
                        App->render->textureMode = ModuleRender::TextureMode::DiffuseTexture;
                    }
                }
            }
            if (ImGui::Button(texComp->useCheckerboard ? "Desactivar Damero" : "Activar Damero")) {
                texComp->ToggleCheckerboard();
                for (const auto& child : selected->GetChildren()) {
                    if (auto* cTex = child->GetComponent<ComponentTexture>()) {
                        cTex->useCheckerboard = texComp->useCheckerboard;
                    }
                }
                if (App && App->render) {
                    App->render->textureEnabled = true;
                    if (App->render->textureMode == ModuleRender::TextureMode::None) {
                        App->render->textureMode = ModuleRender::TextureMode::DiffuseTexture;
                    }
                }
            }

            GLuint texId = texComp->GetActiveTextureID();
            if (texId != 0) {
                ImGui::Spacing();
                ImGui::TextColored(ImVec4(0.35f, 0.75f, 1.0f, 1.0f), "Previsualizacion de Textura:");
                float maxThumb = 140.0f;
                int w = texComp->GetWidth();
                int h = texComp->GetHeight();
                float aspect = (w > 0 && h > 0) ? (float)w / (float)h : 1.0f;
                ImVec2 thumbSize(maxThumb, maxThumb / (aspect > 0.0f ? aspect : 1.0f));
                if (aspect > 1.0f) {
                    thumbSize = ImVec2(maxThumb, maxThumb / aspect);
                } else {
                    thumbSize = ImVec2(maxThumb * aspect, maxThumb);
                }
                ImGui::Image((ImTextureID)(intptr_t)texId, thumbSize, ImVec2(0, 1), ImVec2(1, 0),
                             ImVec4(1, 1, 1, 1), ImVec4(0.35f, 0.75f, 1.0f, 0.6f));
            }

            if (!path.empty() && std::filesystem::exists(path)) {
                ImGui::Spacing();
                std::string stem = std::filesystem::path(path).stem().string();
                if (ImGui::Button("Exportar Binario (.ctex)")) {
                    Castor::TextureImporter::ExportFromFile(path, std::format("Library/Textures/{}.ctex", stem));
                }
                ImGui::SameLine();
                if (ImGui::Button("Exportar DDS (.dds)")) {
                    Castor::TextureImporter::ExportToDDS(path, std::format("Library/Textures/{}.dds", stem));
                }

                if (App && App->resources) {
                    if (Castor::AssetMeta* meta = App->resources->FindAssetMetaMutable(path)) {
                        if (meta->type == Castor::ResourceType::Texture) {
                            ImGui::Spacing();
                            ImGui::Separator();
                            ImGui::TextColored(ImVec4(0.35f, 0.75f, 1.0f, 1.0f), "Opciones de Importacion (.meta):");
                            ImGui::Checkbox("Generar Mipmaps##meta", &meta->textureOptions.generateMipmaps);
                            ImGui::Checkbox("Invertir Horizontal (Flip X)##meta", &meta->textureOptions.flipHorizontal);
                            ImGui::Checkbox("Invertir Vertical (Flip Y)##meta", &meta->textureOptions.flipVertical);
                            ImGui::Checkbox("Filtro Lineal (vs Nearest)##meta", &meta->textureOptions.linearFilter);
                            ImGui::Checkbox("Wrap Repeat (vs Clamp)##meta", &meta->textureOptions.repeatWrap);
                            if (ImGui::Button("Guardar .meta y Reimportar")) {
                                Castor::AssetMeta copyMeta = *meta;
                                if (App->resources->UpdateAssetMeta(copyMeta, true)) {
                                    if (auto reloadedRes = App->resources->GetTextureResource(copyMeta.uid)) {
                                        std::function<void(GameObject*)> refreshTexComps = [&](GameObject* go) {
                                            if (!go) return;
                                            if (auto* tc = go->GetComponent<ComponentTexture>()) {
                                                if (tc->GetResourceUID() == copyMeta.uid) {
                                                    tc->SetResource(reloadedRes);
                                                }
                                            }
                                            for (const auto& ch : go->GetChildren()) refreshTexComps(ch.get());
                                        };
                                        refreshTexComps(App->GetRootGameObject());
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    } else {
        // Fallback for parent GameObjects that contain texture children
        std::vector<ComponentTexture*> childTextures;
        std::function<void(GameObject*)> collectTextures = [&](GameObject* go) {
            if (!go) return;
            if (auto* tc = go->GetComponent<ComponentTexture>()) {
                childTextures.push_back(tc);
            }
            for (const auto& ch : go->GetChildren()) collectTextures(ch.get());
        };
        for (const auto& ch : selected->GetChildren()) collectTextures(ch.get());

        if (!childTextures.empty()) {
            if (ImGui::CollapsingHeader("Texture (Texturas Hijas)", ImGuiTreeNodeFlags_DefaultOpen)) {
                ImGui::TextDisabled("Este objeto contiene %zu textura(s) en su jerarquia:", childTextures.size());
                const std::string& path = childTextures.front()->GetPath();
                ImGui::BulletText("Ruta:       %s", path.empty() ? "(Sin ruta / En memoria)" : path.c_str());
                ImGui::BulletText("Tamano:     %d x %d px", childTextures.front()->GetWidth(), childTextures.front()->GetHeight());

                ImGui::Spacing();
                static bool childCheckerboard = false;
                if (ImGui::Checkbox("Activar Textura de Damero (todas las hijas)", &childCheckerboard)) {
                    for (auto* tc : childTextures) tc->useCheckerboard = childCheckerboard;
                    if (App && App->render) {
                        App->render->textureEnabled = true;
                        if (App->render->textureMode == ModuleRender::TextureMode::None) {
                            App->render->textureMode = ModuleRender::TextureMode::DiffuseTexture;
                        }
                    }
                }
            }
        }
    }

    // ================= 3. CAMERA COMPONENT =================
    CameraComponent* camComp = selected->GetComponent<CameraComponent>();
    if (camComp) {
        if (DrawComponentHeader("Camera (Frustum Matematico)", camComp)) {
            bool isActiveCam = (App->render && App->render->GetActiveCamera() == camComp);

            // 1. Active Camera Selection
            if (isActiveCam) {
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.2f, 1.0f, 0.4f, 1.0f));
                ImGui::Text("(*) Camara Activa del Viewport");
                ImGui::PopStyleColor();
                ImGui::SameLine();
                if (ImGui::SmallButton("Volver a Camara Libre (Editor)")) {
                    App->render->SetUseEditorCamera();
                }
            } else {
                if (ImGui::Button("Asignar como Camara Activa (Renderizar Escena)")) {
                    App->render->SetActiveCamera(camComp);
                }
                bool isCullCam = (App->render && App->render->cullWithSceneCamera && App->render->GetCullingCamera() == camComp);
                if (ImGui::Checkbox("Usar para Frustum Culling en Editor (ocultar fuera de rango)", &isCullCam)) {
                    if (App->render) {
                        App->render->cullWithSceneCamera = isCullCam;
                        App->render->SetCullingCamera(isCullCam ? camComp : nullptr);
                    }
                }
            }

            // 2. Live Camera Preview
            if (App->render) {
                App->render->RenderCameraPreview(camComp);
                GLuint previewTex = App->render->GetCameraPreviewTexture();
                if (previewTex != 0) {
                    ImGui::Spacing();
                    ImGui::TextColored(ImVec4(0.35f, 0.75f, 1.0f, 1.0f), "Previsualizacion en Tiempo Real:");
                    float previewW = 280.0f;
                    float previewH = 280.0f * (static_cast<float>(App->render->GetPreviewHeight()) / static_cast<float>(App->render->GetPreviewWidth()));
                    ImGui::Image((ImTextureID)(intptr_t)previewTex, ImVec2(previewW, previewH), ImVec2(0, 1), ImVec2(1, 0),
                                 ImVec4(1, 1, 1, 1), isActiveCam ? ImVec4(0.2f, 1.0f, 0.4f, 1.0f) : ImVec4(0.4f, 0.4f, 0.4f, 1.0f));
                }
            }

            ImGui::Spacing();
            ImGui::Separator();

            // 3. Projection type combo
            const char* projModes[] = { "Perspective", "Orthographic" };
            int currentMode = camComp->IsOrthographic() ? 1 : 0;
            if (ImGui::Combo("Proyeccion", &currentMode, projModes, IM_ARRAYSIZE(projModes))) {
                camComp->SetOrthographic(currentMode == 1);
            }

            // 4. Frustum Parameters (FOV, Planes, Aspect Ratio)
            if (!camComp->IsOrthographic()) {
                float vfov = camComp->GetFOV();
                if (ImGui::SliderFloat("FOV Vertical", &vfov, 1.0f, 179.0f, "%.1f deg")) {
                    camComp->SetFOV(vfov);
                }
                float hfov = camComp->GetHorizontalFOV();
                if (ImGui::SliderFloat("FOV Horizontal", &hfov, 1.0f, 179.0f, "%.1f deg")) {
                    camComp->SetHorizontalFOV(hfov);
                }
            } else {
                float oSize = camComp->GetOrthoSize();
                if (ImGui::DragFloat("Tamano Ortografico", &oSize, 0.1f, 0.1f, 100.0f, "%.1f")) {
                    camComp->SetOrthoSize(oSize);
                }
            }

            float nearP = camComp->GetNearPlane();
            float farP = camComp->GetFarPlane();
            if (ImGui::DragFloat("Plano Cercano (Near)", &nearP, 0.05f, 0.001f, farP - 0.01f, "%.3f")) {
                camComp->SetNearPlane(nearP);
            }
            if (ImGui::DragFloat("Plano Lejano (Far)", &farP, 1.0f, nearP + 0.1f, 10000.0f, "%.1f")) {
                camComp->SetFarPlane(farP);
            }

            bool matchAspect = camComp->IsMatchingViewportAspectRatio();
            if (ImGui::Checkbox("Vincular Aspect Ratio al Viewport", &matchAspect)) {
                camComp->SetMatchViewportAspectRatio(matchAspect);
                if (matchAspect && App->camera) {
                    camComp->SetAspectRatio(App->camera->GetAspectRatio());
                }
            }

            if (!matchAspect) {
                float aspect = camComp->GetAspectRatio();
                if (ImGui::DragFloat("Aspect Ratio", &aspect, 0.01f, 0.1f, 10.0f, "%.3f")) {
                    camComp->SetAspectRatio(aspect);
                }
                ImGui::SameLine();
                if (ImGui::SmallButton("16:9")) camComp->SetAspectRatio(16.0f / 9.0f);
                ImGui::SameLine();
                if (ImGui::SmallButton("4:3"))  camComp->SetAspectRatio(4.0f / 3.0f);
                ImGui::SameLine();
                if (ImGui::SmallButton("1:1"))  camComp->SetAspectRatio(1.0f);
                ImGui::SameLine();
                if (ImGui::SmallButton("21:9")) camComp->SetAspectRatio(21.0f / 9.0f);
            }

            // 5. Frustum Gizmo Visualization
            ImGui::Spacing();
            ImGui::TextColored(ImVec4(0.35f, 0.75f, 1.0f, 1.0f), "Visualizacion de Frustum (Gizmo):");
            ImGui::Checkbox("Mostrar Frustum en Escena", &camComp->showFrustum);
            if (camComp->showFrustum) {
                ImGui::ColorEdit4("Color de Frustum", &camComp->frustumColor.r);
            }

            // 6. Frustum Mathematical Properties
            ImGui::Spacing();
            ImGui::TextColored(ImVec4(0.35f, 0.75f, 1.0f, 1.0f), "Propiedades Matematicas del Frustum:");
            ImGui::BulletText("FOV Horizontal: %.2f deg", camComp->GetHorizontalFOV());
            ImGui::BulletText("FOV Vertical:   %.2f deg", camComp->GetFOV());
            ImGui::BulletText("Aspect Ratio:   %.3f", camComp->GetAspectRatio());
            ImGui::BulletText("Near Plane:     %.2f x %.2f (Distancia: %.3f)", camComp->GetNearPlaneWidth(), camComp->GetNearPlaneHeight(), camComp->GetNearPlane());
            ImGui::BulletText("Far Plane:      %.2f x %.2f (Distancia: %.1f)", camComp->GetFarPlaneWidth(), camComp->GetFarPlaneHeight(), camComp->GetFarPlane());

            // 6 clipping planes (Gribb-Hartmann)
            if (ImGui::TreeNode("Ecuaciones de los 6 Planos (Gribb-Hartmann)")) {
                const auto& planes = camComp->GetPlanes();
                const char* planeNames[6] = { "Near", "Far", "Left", "Right", "Top", "Bottom" };
                for (int i = 0; i < 6; ++i) {
                    ImGui::Text("%-6s: N(%.3f, %.3f, %.3f) D: %.3f", planeNames[i],
                                planes[i].normal.x, planes[i].normal.y, planes[i].normal.z, planes[i].distance);
                }
                ImGui::TreePop();
            }

            // 7. Interactive Frustum Containment Testing Tool
            if (ImGui::TreeNode("Test Matematico de Contencion (Culling)")) {
                static glm::vec3 testPt{0.0f, 0.0f, 0.0f};
                ImGui::DragFloat3("Punto 3D", &testPt.x, 0.1f);
                bool ptInside = camComp->ContainsPoint(testPt);
                ImGui::SameLine();
                if (ptInside) {
                    ImGui::TextColored(ImVec4(0.2f, 1.0f, 0.4f, 1.0f), "[DENTRO]");
                } else {
                    ImGui::TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f), "[FUERA]");
                }

                static glm::vec3 sphereCenter{0.0f, 0.0f, 0.0f};
                static float sphereRadius = 1.0f;
                ImGui::DragFloat3("Centro Esfera", &sphereCenter.x, 0.1f);
                ImGui::DragFloat("Radio Esfera", &sphereRadius, 0.05f, 0.01f, 50.0f);
                bool sphereInside = camComp->ContainsSphere(sphereCenter, sphereRadius);
                ImGui::SameLine();
                if (sphereInside) {
                    ImGui::TextColored(ImVec4(0.2f, 1.0f, 0.4f, 1.0f), "[DENTRO]");
                } else {
                    ImGui::TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f), "[FUERA]");
                }
                ImGui::TreePop();
            }

            // 8. Convenience Alignment Tools
            ImGui::Spacing();
            ImGui::TextColored(ImVec4(0.35f, 0.75f, 1.0f, 1.0f), "Herramientas de Alineacion:");
            if (ImGui::Button("Alinear con Camara del Editor")) {
                if (App && App->camera && App->camera->GetCamera() && selected->GetTransform()) {
                    // Copia la matriz de mundo de la camara del editor como matriz local
                    // respecto al padre del objeto seleccionado
                    const glm::mat4& editorWorld = App->camera->GetCamera()->GetOwner()->GetTransform()->GetGlobalMatrix();
                    GameObject* parent = selected->GetParent();
                    const glm::mat4 parentWorld = (parent && parent->GetTransform()) ? parent->GetTransform()->GetGlobalMatrix() : glm::mat4(1.0f);
                    selected->GetTransform()->SetLocalMatrix(glm::inverse(parentWorld) * editorWorld);
                }
            }
            ImGui::SameLine();
            if (ImGui::Button("Copiar a Camara del Editor")) {
                if (App && App->camera && App->camera->GetCamera() && selected->GetTransform()) {
                    const glm::vec3 pos = selected->GetTransform()->GetGlobalPosition();
                    const glm::vec3 fwd = selected->GetTransform()->GetForward();
                    App->camera->SetLookAt(pos, pos + fwd * App->camera->GetDistance());
                    CameraComponent* editorCam = App->camera->GetCamera();
                    editorCam->SetFOV(camComp->GetFOV());
                    editorCam->SetNearPlane(camComp->GetNearPlane());
                    editorCam->SetFarPlane(camComp->GetFarPlane());
                }
            }

        }
    }

    // ================= UNIVERSAL ASSET DROP ZONE =================
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.16f, 0.20f, 0.26f, 1.0f));
    ImGui::Button("Arrastra Malla o Textura de Assets aqui##InspectorAssetDrop", ImVec2(-1.0f, 30.0f));
    ImGui::PopStyleColor();
    if (ImGui::BeginDragDropTarget()) {
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("ASSET_MESH")) {
            Castor::UID meshUID = *static_cast<const Castor::UID*>(payload->Data);
            AssignMeshUIDToGameObject(selected, meshUID);
        }
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("ASSET_MODEL")) {
            const char* modelPath = static_cast<const char*>(payload->Data);
            if (modelPath && App && App->resources) {
                if (const auto* meta = App->resources->FindAssetMeta(modelPath)) {
                    if (!meta->subMeshes.empty()) {
                        AssignMeshUIDToGameObject(selected, meta->subMeshes.front().uid);
                    }
                }
            }
        }
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("ASSET_TEXTURE")) {
            Castor::UID texUID = *static_cast<const Castor::UID*>(payload->Data);
            AssignTextureUIDToGameObject(selected, texUID, !selected->GetChildren().empty());
        }
        ImGui::EndDragDropTarget();
    }

    // ================= ADD COMPONENT BUTTON =================
    ImGui::Spacing();
    if (ImGui::Button("+ Add Component")) {
        ImGui::OpenPopup("AddComponentPopup");
    }
    if (ImGui::BeginPopup("AddComponentPopup")) {
        if (!selected->GetComponent<ComponentMesh>() && ImGui::MenuItem("Mesh Component")) {
            selected->AddComponent<ComponentMesh>();
            if (App && App->scene) {
                App->scene->InsertGameObject(selected);
            }
        }
        if (!selected->GetComponent<ComponentTexture>() && ImGui::MenuItem("Texture Component")) {
            selected->AddComponent<ComponentTexture>();
        }
        if (!selected->GetComponent<CameraComponent>() && ImGui::MenuItem("Camera Component")) {
            selected->AddComponent<CameraComponent>();
        }
        ImGui::EndPopup();
    }

    ImGui::End();
}

// ============================================================================
//  VENTANA DE CONFIGURACION (CONFIGURATION PANEL)
// ============================================================================
void ModuleEditor::RenderConfigurationPanel() {
    if (!ImGui::Begin("Configuration", &showConfiguration)) {
        ImGui::End();
        return;
    }

    // ------------------------------------------------------------------------
    // 1. GRAFICO DE RENDIMIENTO (PERFORMANCE)
    // ------------------------------------------------------------------------
    if (ImGui::CollapsingHeader("Gráfico de Rendimiento (Performance)", ImGuiTreeNodeFlags_DefaultOpen)) {
        float currentFPS = ImGui::GetIO().Framerate;
        float currentMs = 1000.0f / (currentFPS > 0.0f ? currentFPS : 1.0f);

        float minFPS = 1e9f, maxFPS = 0.0f, sumFPS = 0.0f;
        float minMs = 1e9f, maxMs = 0.0f, sumMs = 0.0f;
        int validCount = 0;

        for (size_t i = 0; i < PERFORMANCE_HISTORY_SIZE; ++i) {
            float f = fpsHistory[i];
            float m = msHistory[i];
            if (f > 0.0f) {
                if (f < minFPS) minFPS = f;
                if (f > maxFPS) maxFPS = f;
                sumFPS += f;

                if (m < minMs) minMs = m;
                if (m > maxMs) maxMs = m;
                sumMs += m;

                validCount++;
            }
        }
        float avgFPS = validCount > 0 ? (sumFPS / validCount) : currentFPS;
        float avgMs = validCount > 0 ? (sumMs / validCount) : currentMs;
        if (minFPS > 1e8f) minFPS = currentFPS;
        if (minMs > 1e8f) minMs = currentMs;

        ImGui::TextColored(ImVec4(0.38f, 0.65f, 0.98f, 1.0f), "Framerate:");
        ImGui::SameLine();
        ImGui::Text("%.1f FPS (Min: %.1f | Max: %.1f | Avg: %.1f)", currentFPS, minFPS, maxFPS, avgFPS);

        ImGui::TextColored(ImVec4(0.98f, 0.65f, 0.38f, 1.0f), "Tiempo por frame:");
        ImGui::SameLine();
        ImGui::Text("%.2f ms (Min: %.2f | Max: %.2f | Avg: %.2f)", currentMs, minMs, maxMs, avgMs);

        ImGui::Spacing();
        ImGui::Text("Tipo de Gráfico:");
        ImGui::SameLine();
        ImGui::RadioButton("Histograma", &plotMode, 0);
        ImGui::SameLine();
        ImGui::RadioButton("Líneas", &plotMode, 1);

        char fpsOverlay[64];
        snprintf(fpsOverlay, sizeof(fpsOverlay), "FPS: %.1f (Avg: %.1f)", currentFPS, avgFPS);
        float graphMaxFPS = maxFPS > 60.0f ? maxFPS * 1.15f : 80.0f;

        if (plotMode == 0) {
            ImGui::PlotHistogram("##FPSGraph", fpsHistory, static_cast<int>(PERFORMANCE_HISTORY_SIZE),
                                 static_cast<int>(historyIndex), fpsOverlay, 0.0f, graphMaxFPS, ImVec2(0, 75.0f));
        } else {
            ImGui::PlotLines("##FPSGraph", fpsHistory, static_cast<int>(PERFORMANCE_HISTORY_SIZE),
                             static_cast<int>(historyIndex), fpsOverlay, 0.0f, graphMaxFPS, ImVec2(0, 75.0f));
        }

        char msOverlay[64];
        snprintf(msOverlay, sizeof(msOverlay), "Frame Time: %.2f ms (Avg: %.2f)", currentMs, avgMs);
        float graphMaxMs = maxMs > 20.0f ? maxMs * 1.25f : 33.3f;

        if (plotMode == 0) {
            ImGui::PlotHistogram("##MsGraph", msHistory, static_cast<int>(PERFORMANCE_HISTORY_SIZE),
                                 static_cast<int>(historyIndex), msOverlay, 0.0f, graphMaxMs, ImVec2(0, 75.0f));
        } else {
            ImGui::PlotLines("##MsGraph", msHistory, static_cast<int>(PERFORMANCE_HISTORY_SIZE),
                             static_cast<int>(historyIndex), msOverlay, 0.0f, graphMaxMs, ImVec2(0, 75.0f));
        }

        if (App && App->render) {
            bool vsync = App->render->GetVSync();
            if (ImGui::Checkbox("Sincronización Vertical (VSync)", &vsync)) {
                App->render->SetVSync(vsync);
            }
        }
    }

    ImGui::Spacing();

    // ------------------------------------------------------------------------
    // 2. AJUSTES DE MODULOS POR PESTAÑAS (RENDERER, WINDOW, INPUT, TEXTURAS)
    // ------------------------------------------------------------------------
    if (ImGui::CollapsingHeader("Ajustes de Módulos", ImGuiTreeNodeFlags_DefaultOpen)) {
        if (ImGui::BeginTabBar("ConfigurationTabBar", ImGuiTabBarFlags_None)) {
            // ================= PESTAÑA 1: RENDERER =================
            if (ImGui::BeginTabItem("Renderer")) {
                ImGui::Spacing();
                ImGui::TextColored(ImVec4(0.35f, 0.75f, 1.0f, 1.0f), "Control de Estados OpenGL:");
                ImGui::Separator();

                if (App && App->render) {
                    // GL_DEPTH_TEST is automatically enabled per render pass as needed
                    ImGui::Checkbox("GL_CULL_FACE", &App->render->cullFace);
                    if (App->render->cullFace) {
                        ImGui::Indent();
                        ImGui::RadioButton("Cull Back Face (GL_BACK)", (int*)&App->render->cullBack, 1);
                        ImGui::RadioButton("Cull Front Face (GL_FRONT)", (int*)&App->render->cullBack, 0);
                        ImGui::Unindent();
                    }

                    ImGui::Spacing();
                    ImGui::Checkbox("Modo Wireframe (glPolygonMode)", &App->render->wireframe);
                    ImGui::ColorEdit4("Color de Fondo (Clear Color)", &App->render->clearColor.x);

                    ImGui::Spacing();
                    ImGui::TextColored(ImVec4(0.35f, 0.75f, 1.0f, 1.0f), "Frustum Culling & Visibilidad:");
                    ImGui::Separator();
                    ImGui::Checkbox("Activar Frustum Culling", &App->render->frustumCulling);
                    if (App->render->frustumCulling) {
                        ImGui::Indent();
                        bool useOct = App->render->useOctree && (!App->scene || App->scene->useOctree);
                        if (ImGui::Checkbox("Apoyado en Octree (Aceleración Espacial)", &useOct)) {
                            App->render->useOctree = useOct;
                            if (App->scene) App->scene->useOctree = useOct;
                        }
                        ImGui::Checkbox("Culling desde Cámara de Escena (ocultar fuera de rango)", &App->render->cullWithSceneCamera);
                        ImGui::Checkbox("Congelar Frustum (Freeze Debug)", &App->render->freezeFrustum);
                        if (App->render->freezeFrustum) {
                            ImGui::SameLine();
                            ImGui::Checkbox("Mostrar Frustum Congelado", &App->render->showFrozenFrustum);
                        }
                        ImGui::Checkbox("Colorear Visibilidad AABB (Verde = Visible, Rojo = Culled)", &App->render->showCullingColors);
                        ImGui::Unindent();

                        ImGui::Spacing();
                        ImGui::TextColored(ImVec4(0.2f, 1.0f, 0.4f, 1.0f), "Estadísticas de Culling:");
                        ImGui::BulletText("Mallas Totales:      %d", App->render->GetTotalMeshes());
                        ImGui::BulletText("Mallas Renderizadas: %d", App->render->GetRenderedMeshes());
                        ImGui::BulletText("Mallas Descartadas:  %d (%.1f%% culled)", App->render->GetCulledMeshes(), App->render->GetCullingPercentage());
                        ImGui::BulletText("Tests Frustum-AABB:  %zu (Nodos: %zu, Objetos: %zu) | %.3f ms",
                                          App->render->GetFrustumTotalTests(),
                                          App->render->GetFrustumNodeTests(),
                                          App->render->GetFrustumObjectTests(),
                                          App->render->GetFrustumCullingTimeMs());
                    }

                    ImGui::Spacing();
                    ImGui::TextColored(ImVec4(0.35f, 0.75f, 1.0f, 1.0f), "Escena y Cuadrícula:");
                    ImGui::Separator();
                    ImGui::Checkbox("Mostrar Cuadrícula 3D (Grid Floor)", &App->render->showGrid);
                    ImGui::Checkbox("Mostrar todos los AABB (Globales)", &App->render->showAllAABBs);
                    ImGui::Checkbox("Mostrar todos los OBB (Orientados)", &App->render->showAllOBBs);

                    if (App->camera && App->camera->GetCamera()) {
                        CameraComponent* editorCam = App->camera->GetCamera();
                        ImGui::Spacing();
                        ImGui::TextColored(ImVec4(0.35f, 0.75f, 1.0f, 1.0f), "Parámetros de Cámara del Editor:");
                        ImGui::Separator();
                        float fov = editorCam->GetFOV();
                        if (ImGui::SliderFloat("Campo de Visión (FOV)", &fov, 30.0f, 120.0f, "%.1f deg")) {
                            editorCam->SetFOV(fov);
                        }
                        float nearP = editorCam->GetNearPlane();
                        if (ImGui::SliderFloat("Plano Cercano (Near)", &nearP, 0.01f, 10.0f, "%.2f")) {
                            editorCam->SetNearPlane(nearP);
                        }
                        float farP = editorCam->GetFarPlane();
                        if (ImGui::SliderFloat("Plano Lejano (Far)", &farP, 1.0f, 5000.0f, "%.1f")) {
                            editorCam->SetFarPlane(farP);
                        }
                        if (ImGui::Button("Resetear Cámara")) {
                            App->camera->Reset();
                        }
                    }
                }
                ImGui::EndTabItem();
            }

            // ================= PESTAÑA: TIME =================
            if (ImGui::BeginTabItem("Time")) {
                ModuleScene* scene = App->scene;
                ImGui::Spacing();
                ImGui::TextColored(ImVec4(0.35f, 0.75f, 1.0f, 1.0f), "Reloj de Juego (solo avanza en Play):");
                ImGui::Separator();
                float scale = scene->GetTimeScale();
                if (ImGui::SliderFloat("Time Scale", &scale, ModuleScene::MIN_TIME_SCALE, ModuleScene::MAX_TIME_SCALE, "%.2fx")) {
                    scene->SetTimeScale(scale);
                }
                ImGui::SameLine();
                if (ImGui::SmallButton("1x")) scene->SetTimeScale(1.0f);
                ImGui::BulletText("Estado:        %s", scene->IsPaused() ? "Pausa" : (scene->IsInPlayMode() ? "Play" : "Edicion (parado)"));
                ImGui::BulletText("Frame Count:   %llu", static_cast<unsigned long long>(scene->GetGameFrameCount()));
                ImGui::BulletText("Game Time:     %.3f s", scene->GetGameTime());
                ImGui::BulletText("Game dt:       %.4f s", scene->GetGameDeltaTime());

                ImGui::Spacing();
                ImGui::TextColored(ImVec4(0.35f, 0.75f, 1.0f, 1.0f), "Reloj Real (desde el arranque del motor):");
                ImGui::Separator();
                ImGui::BulletText("Frame Count:   %llu", static_cast<unsigned long long>(scene->GetRealFrameCount()));
                ImGui::BulletText("Real Time:     %.3f s", scene->GetRealTimeSinceStartup());
                ImGui::BulletText("Real dt:       %.4f s", scene->GetRealDeltaTime());
                ImGui::EndTabItem();
            }

            // ================= PESTAÑA 2: WINDOW =================
            if (ImGui::BeginTabItem("Window")) {
                ImGui::Spacing();
                ImGui::TextColored(ImVec4(0.35f, 0.75f, 1.0f, 1.0f), "Propiedades de la Ventana:");
                ImGui::Separator();

                if (App && App->window) {
                    static char titleBuf[128] = "";
                    if (titleBuf[0] == '\0') {
                        strncpy_s(titleBuf, sizeof(titleBuf), App->window->GetTitle(), sizeof(titleBuf) - 1);
                    }
                    if (ImGui::InputText("Título de la Ventana", titleBuf, sizeof(titleBuf), ImGuiInputTextFlags_EnterReturnsTrue)) {
                        App->window->SetTitle(titleBuf);
                    }
                    ImGui::SameLine();
                    if (ImGui::Button("Aplicar Título")) {
                        App->window->SetTitle(titleBuf);
                    }

                    ImGui::Spacing();
                    ImGui::BulletText("Resolución Actual: %d x %d px", App->window->GetWidth(), App->window->GetHeight());

                    static int winW = App->window->GetWidth();
                    static int winH = App->window->GetHeight();

                    ImGui::SliderInt("Ancho (Width)", &winW, 800, 3840);
                    ImGui::SliderInt("Alto (Height)", &winH, 600, 2160);

                    if (ImGui::Button("Aplicar Tamaño")) {
                        App->window->SetSize(winW, winH);
                    }

                    ImGui::SameLine();
                    if (ImGui::Button("1280x720 (HD)")) {
                        winW = 1280; winH = 720;
                        App->window->SetSize(winW, winH);
                    }
                    ImGui::SameLine();
                    if (ImGui::Button("1920x1080 (FHD)")) {
                        winW = 1920; winH = 1080;
                        App->window->SetSize(winW, winH);
                    }

                    ImGui::Spacing();
                    ImGui::TextColored(ImVec4(0.35f, 0.75f, 1.0f, 1.0f), "Modo de Ventana:");
                    const char* windowModes[] = {
                        "Ventana (Windowed)",
                        "Ventana Completa sin Bordes (Windowed Fullscreen)",
                        "Pantalla Completa Exclusiva (Fullscreen)"
                    };
                    int currentModeIdx = App->window ? static_cast<int>(App->window->GetWindowMode()) : 0;
                    if (ImGui::Combo("Modo de Pantalla", &currentModeIdx, windowModes, IM_ARRAYSIZE(windowModes))) {
                        if (App->window) {
                            App->window->SetWindowMode(static_cast<WindowMode>(currentModeIdx));
                        }
                    }
                    ImGui::TextDisabled("Atajo rapido: Pulsa F11 para alternar entre Ventana y Pantalla Completa.");

                    bool resizable = App->window->IsResizable();
                    if (ImGui::Checkbox("Redimensionable (Resizable)", &resizable)) {
                        App->window->SetResizable(resizable);
                    }

                    float opacity = App->window->GetOpacity();
                    if (ImGui::SliderFloat("Opacidad de Ventana", &opacity, 0.2f, 1.0f, "%.2f")) {
                        App->window->SetOpacity(opacity);
                    }
                }
                ImGui::EndTabItem();
            }

            // ================= PESTAÑA 3: INPUT =================
            if (ImGui::BeginTabItem("Input")) {
                ImGui::Spacing();
                ImGui::TextColored(ImVec4(0.35f, 0.75f, 1.0f, 1.0f), "Monitor de Ratón (Mouse):");
                ImGui::Separator();

                if (App && App->input) {
                    glm::vec2 mPos = App->input->GetMousePos();
                    glm::vec2 mDelta = App->input->GetMouseDelta();
                    float mWheel = App->input->GetMouseWheel();

                    ImGui::BulletText("Posición del Cursor: (%.1f, %.1f)", mPos.x, mPos.y);
                    ImGui::BulletText("Delta de Movimiento: (%.1f, %.1f)", mDelta.x, mDelta.y);
                    ImGui::BulletText("Rueda de Desplazamiento: %.1f", mWheel);

                    ImGui::Spacing();
                    ImGui::Text("Botones del Ratón:");

                    auto drawButtonBadge = [](const char* name, bool pressed) {
                        if (pressed) {
                            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.2f, 0.7f, 0.3f, 1.0f));
                            ImGui::Button(name);
                            ImGui::PopStyleColor();
                        } else {
                            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.25f, 0.25f, 0.28f, 1.0f));
                            ImGui::Button(name);
                            ImGui::PopStyleColor();
                        }
                    };

                    drawButtonBadge("Clic Izquierdo", App->input->IsLeftMouseDown());
                    ImGui::SameLine();
                    drawButtonBadge("Clic Central", App->input->IsMiddleMouseDown());
                    ImGui::SameLine();
                    drawButtonBadge("Clic Derecho", App->input->IsRightMouseDown());

                    ImGui::Spacing();
                    ImGui::TextColored(ImVec4(0.35f, 0.75f, 1.0f, 1.0f), "Monitor de Teclado & Contexto:");
                    ImGui::Separator();

                    ImGuiIO& io = ImGui::GetIO();
                    ImGui::BulletText("Modificadores: %s%s%s",
                                      io.KeyCtrl  ? "[Ctrl] " : "",
                                      io.KeyShift ? "[Shift] " : "",
                                      io.KeyAlt   ? "[Alt] " : "(Ninguno)");

                    ImGui::BulletText("Captura de teclado ImGui: %s", io.WantCaptureKeyboard ? "Sí (ImGui)" : "No (Motor)");
                    ImGui::BulletText("Captura de ratón ImGui:   %s", io.WantCaptureMouse ? "Sí (ImGui)" : "No (Motor)");

                    if (App->camera) {
                        ImGui::BulletText("Cámara Interactuando:    %s", App->camera->IsInteracting() ? "Sí" : "No");
                    }
                }
                ImGui::EndTabItem();
            }

            // ================= PESTAÑA 4: TEXTURAS =================
            if (ImGui::BeginTabItem("Texturas")) {
                ImGui::Spacing();
                ImGui::TextColored(ImVec4(0.35f, 0.75f, 1.0f, 1.0f), "Configuración Global de Texturas:");
                ImGui::Separator();

                if (App && App->render) {
                    ImGui::Checkbox("Habilitar Texturas en la Escena", &App->render->textureEnabled);

                    ImGui::Spacing();
                    ImGui::Text("Modo de Textura Global:");
                    int currentMode = static_cast<int>(App->render->textureMode);
                    if (ImGui::RadioButton("Textura Difusa (Imagen)", &currentMode, static_cast<int>(ModuleRender::TextureMode::DiffuseTexture))) {
                        App->render->textureMode = ModuleRender::TextureMode::DiffuseTexture;
                    }
                    ImGui::SameLine();
                    if (ImGui::RadioButton("Damero (Checkerboard)", &currentMode, static_cast<int>(ModuleRender::TextureMode::Checkerboard))) {
                        App->render->textureMode = ModuleRender::TextureMode::Checkerboard;
                    }
                    ImGui::SameLine();
                    if (ImGui::RadioButton("Sin Textura", &currentMode, static_cast<int>(ModuleRender::TextureMode::None))) {
                        App->render->textureMode = ModuleRender::TextureMode::None;
                    }

                    ImGui::Spacing();
                    if (ImGui::Button("Activar Textura de Damero (Checkerboard)")) {
                        App->render->textureMode = ModuleRender::TextureMode::Checkerboard;
                        App->render->textureEnabled = true;
                    }

                    ImGui::Spacing();
                    ImGui::TextDisabled("Flip UVs y demas opciones de importacion: en el .meta de cada asset (Inspector > Texture o ventana Import Settings).");

                    ImGui::Spacing();
                    ImGui::TextColored(ImVec4(0.35f, 0.75f, 1.0f, 1.0f), "Textura del Objeto Seleccionado:");
                    ImGui::Separator();

                    std::shared_ptr<Texture> previewTex = nullptr;
                    if (App->render->textureMode == ModuleRender::TextureMode::Checkerboard) {
                        previewTex = TextureLoader::GetCheckerboardTexture();
                    } else if (GameObject* sel = App->GetSelectedGameObject()) {
                        if (auto* tc = sel->GetComponent<ComponentTexture>()) {
                            previewTex = tc->GetTextureShared();
                        }
                    }

                    if (previewTex && previewTex->IsValid()) {
                        ImGui::BulletText("Ruta:       %s", previewTex->GetPath().c_str());
                        ImGui::BulletText("Resolución: %d x %d px (%s, %d bpp)",
                                          previewTex->GetWidth(), previewTex->GetHeight(),
                                          previewTex->GetFormat().c_str(), previewTex->GetBpp());
                        ImGui::BulletText("GL Tex ID:  %u", previewTex->GetID());

                        ImGui::Spacing();
                        ImGui::Text("Previsualización:");
                        float maxThumbSize = 130.0f;
                        float aspect = (float)previewTex->GetWidth() / (float)(previewTex->GetHeight() > 0 ? previewTex->GetHeight() : 1);
                        ImVec2 thumbSize(maxThumbSize, maxThumbSize / (aspect > 0.0f ? aspect : 1.0f));
                        if (aspect > 1.0f) {
                            thumbSize = ImVec2(maxThumbSize, maxThumbSize / aspect);
                        } else {
                            thumbSize = ImVec2(maxThumbSize * aspect, maxThumbSize);
                        }
                        ImGui::Image((ImTextureID)(intptr_t)previewTex->GetID(), thumbSize, ImVec2(0, 1), ImVec2(1, 0),
                                     ImVec4(1, 1, 1, 1), ImVec4(0.35f, 0.75f, 1.0f, 0.6f));
                    } else {
                        ImGui::TextDisabled("(El objeto seleccionado no tiene textura)");
                    }
                }
                ImGui::EndTabItem();
            }

            // ================= PESTAÑA 5: OCTREE =================
            if (ImGui::BeginTabItem("Octree")) {
                ImGui::Spacing();
                ImGui::TextColored(ImVec4(0.35f, 0.75f, 1.0f, 1.0f), "Estructura de Aceleración Espacial (Octree - Solo Static):");
                ImGui::Separator();

                if (App && App->scene) {
                    if (ImGui::Checkbox("Activar Aceleración Espacial Octree", &App->scene->useOctree)) {
                        if (App->render) App->render->useOctree = App->scene->useOctree;
                    }
                    ImGui::Checkbox("Mostrar Octree Wireframe", &App->scene->showOctree);
                    if (App->scene->showOctree) {
                        ImGui::ColorEdit4("Color Wireframe", &App->scene->octreeColor.x);
                    }

                    Octree* octree = App->scene->GetOctree();
                    if (octree) {
                        ImGui::Spacing();
                        ImGui::TextColored(ImVec4(0.35f, 0.75f, 1.0f, 1.0f), "Parámetros de Subdivisión:");
                        ImGui::Separator();

                        int maxObj = octree->GetMaxObjects();
                        if (ImGui::SliderInt("Umbral Objetos / Nodo", &maxObj, 1, 16)) {
                            octree->SetMaxObjects(maxObj);
                        }

                        int maxD = octree->GetMaxDepth();
                        if (ImGui::SliderInt("Profundidad Máxima (Max Depth)", &maxD, 1, 10)) {
                            octree->SetMaxDepth(maxD);
                        }

                        ImGui::Spacing();
                        if (ImGui::Button("Reconstruir Octree (Rebuild)")) {
                            App->scene->RebuildOctree();
                        }
                        ImGui::SameLine();
                        if (ImGui::Button("Limpiar Octree")) {
                            octree->Clear();
                        }
                        ImGui::SameLine();
                        if (ImGui::Button("Añadir Cubo Estático Aleatorio")) {
                            static std::mt19937 rng(std::random_device{}());
                            std::uniform_real_distribution<float> distXZ(-18.0f, 18.0f);
                            std::uniform_real_distribution<float> distY(0.5f, 10.0f);
                            std::uniform_real_distribution<float> distScale(0.6f, 2.2f);
                            if (GameObject* cube = CreatePrimitiveObject("StaticBox", Castor::ProceduralPrimitiveKind::CubeIndexed, App->GetRootGameObject())) {
                                if (auto* t = cube->GetTransform()) {
                                    t->SetPosition(glm::vec3(distXZ(rng), distY(rng), distXZ(rng)));
                                    t->SetScale(glm::vec3(distScale(rng)));
                                }
                                cube->SetStatic(true, false);
                            }
                        }

                        if (ImGui::Button("Marcar Toda la Escena Static")) {
                            App->scene->SetAllStatic(true);
                        }
                        ImGui::SameLine();
                        if (ImGui::Button("Marcar Toda la Escena Dynamic")) {
                            App->scene->SetAllStatic(false);
                        }

                        ImGui::Spacing();
                        ImGui::TextColored(ImVec4(0.35f, 0.75f, 1.0f, 1.0f), "Frustum Culling apoyado en Octree:");
                        ImGui::Separator();
                        if (App && App->render) {
                            ImGui::Checkbox("Activar Frustum Culling##OctreeTab", &App->render->frustumCulling);
                            ImGui::Checkbox("Congelar Frustum (Freeze Debug)##OctreeTab", &App->render->freezeFrustum);
                            if (App->render->freezeFrustum) {
                                ImGui::SameLine();
                                ImGui::Checkbox("Mostrar Frustum Congelado##OctreeTab", &App->render->showFrozenFrustum);
                            }
                            ImGui::Checkbox("Colorear Visibilidad (Verde/Rojo)##OctreeTab", &App->render->showCullingColors);

                            ImGui::Spacing();
                            ImGui::TextColored(ImVec4(0.2f, 1.0f, 0.4f, 1.0f), "Rendimiento y Tests de Colisión (Frustum):");
                            ImGui::BulletText("Mallas Totales:       %d (Static en Octree: %zu)",
                                              App->render->GetTotalMeshes(), App->scene->GetStaticMeshCount());
                            ImGui::BulletText("Mallas Renderizadas:  %d", App->render->GetRenderedMeshes());
                            ImGui::BulletText("Mallas Descartadas:   %d (%.1f%% culled)", App->render->GetCulledMeshes(), App->render->GetCullingPercentage());
                            ImGui::BulletText("Tests Frustum-AABB:   %zu (Nodos: %zu + Objetos: %zu) en %.3f ms",
                                              App->render->GetFrustumTotalTests(),
                                              App->render->GetFrustumNodeTests(),
                                              App->render->GetFrustumObjectTests(),
                                              App->render->GetFrustumCullingTimeMs());
                            if (App->render->GetTotalMeshes() > 0 && App->scene->useOctree && App->render->useOctree && octree->GetObjectCount() > 0) {
                                float gain = (1.0f - static_cast<float>(App->render->GetFrustumTotalTests()) / static_cast<float>(App->render->GetTotalMeshes())) * 100.0f;
                                ImGui::BulletText("Comparativa vs Fuerza Bruta (%d tests): %.1f%% %s",
                                                  App->render->GetTotalMeshes(),
                                                  std::abs(gain),
                                                  gain >= 0.0f ? "menos tests" : "overhead (pocos objetos)");
                            }
                        }

                        ImGui::Spacing();
                        ImGui::TextColored(ImVec4(0.35f, 0.75f, 1.0f, 1.0f), "Estadísticas del Octree:");
                        ImGui::Separator();
                        ImGui::BulletText("Nodos Totales:                %zu", octree->GetNodeCount());
                        ImGui::BulletText("Objetos Estáticos Indexados:  %zu", octree->GetObjectCount());
                        ImGui::BulletText("Profundidad Máxima Alcanzada: %d / %d", octree->GetMaxDepthReached(), octree->GetMaxDepth());

                        const AABB& rootB = octree->GetBounds();
                        if (rootB.IsValid()) {
                            ImGui::Spacing();
                            ImGui::TextColored(ImVec4(0.35f, 0.75f, 1.0f, 1.0f), "Límites del Nodo Raíz (AABB):");
                            ImGui::Text("  Min:    (%.2f, %.2f, %.2f)", rootB.minPoint.x, rootB.minPoint.y, rootB.minPoint.z);
                            ImGui::Text("  Max:    (%.2f, %.2f, %.2f)", rootB.maxPoint.x, rootB.maxPoint.y, rootB.maxPoint.z);
                            glm::vec3 rSize = rootB.GetSize();
                            glm::vec3 rCenter = rootB.GetCenter();
                            ImGui::Text("  Size:   (%.2f, %.2f, %.2f)", rSize.x, rSize.y, rSize.z);
                            ImGui::Text("  Center: (%.2f, %.2f, %.2f)", rCenter.x, rCenter.y, rCenter.z);
                        }

                        ImGui::Spacing();
                        ImGui::TextColored(ImVec4(0.35f, 0.75f, 1.0f, 1.0f), "Mouse Picking (Selección 3D):");
                        ImGui::Separator();
                        ImGui::Checkbox("Intersección Ray-Triángulo Precisa", &App->scene->testRayTriangles);
                        if (ImGui::IsItemHovered()) {
                            ImGui::SetTooltip("Activado: prueba triángulo a triángulo con Möller-Trumbore (preciso).\nDesactivado: prueba contra el bounding box AABB (rápido).");
                        }

                        if (ImGui::Checkbox("Aceleración Espacial con Octree##Picking", &App->scene->useOctree)) {
                            if (App->render) App->render->useOctree = App->scene->useOctree;
                        }
                        if (ImGui::IsItemHovered()) {
                            ImGui::SetTooltip("Usa la jerarquía espacial del Octree para filtrar rápidamente los objetos estáticos antes del test geométrico.");
                        }

                        ImGui::Checkbox("Visualizar Rayo de Selección (Debug Ray)", &App->scene->showDebugRay);
                        if (ImGui::IsItemHovered()) {
                            ImGui::SetTooltip("Dibuja una línea 3D en el viewport representando el último rayo lanzado desde la cámara y su punto de impacto.");
                        }

                        if (App->scene->showDebugRay) {
                            ImGui::ColorEdit4("Color del Rayo", (float*)&App->scene->debugRayColor, ImGuiColorEditFlags_NoInputs);
                        }

                        if (App->scene->HasLastRay()) {
                            ImGui::Spacing();
                            ImGui::TextDisabled("Último Raycast (%s):", App->scene->DidLastRayUseOctree() ? "Octree ON" : "Octree OFF");
                            if (App->scene->GetLastHitGameObject()) {
                                ImGui::BulletText("Objeto:    %s", App->scene->GetLastHitGameObject()->GetName().c_str());
                                ImGui::BulletText("Distancia: %.2f m", App->scene->GetLastHitDistance());
                                const glm::vec3& hp = App->scene->GetLastHitPoint();
                                ImGui::BulletText("Impacto:   (%.2f, %.2f, %.2f)", hp.x, hp.y, hp.z);
                            } else {
                                ImGui::BulletText("Resultado: Sin impacto (espacio vacío)");
                            }
                            ImGui::BulletText("Tests Ray-AABB: %zu (Nodos: %zu + Objetos: %zu) | Mallas: %zu/%zu | %.3f ms",
                                              App->scene->GetLastRayTotalTests(),
                                              App->scene->GetLastRayNodeTests(),
                                              App->scene->GetLastRayObjectAABBTests(),
                                              App->scene->GetLastRayMeshTests(),
                                              App->scene->GetLastRayTotalSceneMeshes(),
                                              App->scene->GetLastRayTimeMs());
                        }
                    }
                }
                ImGui::EndTabItem();
            }

            // ================= PESTAÑA 6: DEBUG DRAW =================
            if (ImGui::BeginTabItem("Debug Draw")) {
                ImGui::Spacing();
                ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.2f, 1.0f), "Visualización Gráfica para Depuración (Debug Draw)");
                ImGui::Separator();

                // ─── 1. RAYCAST (LÍNEAS Y PUNTOS DE IMPACTO) ───────────────────────────
                if (ImGui::CollapsingHeader("1. Raycast (Líneas y Puntos de Impacto)", ImGuiTreeNodeFlags_DefaultOpen)) {
                    if (App && App->scene) {
                        bool rayVis = App->scene->showDebugRay;
                        if (ImGui::Checkbox("Visualizar Línea de Raycast", &rayVis)) {
                            App->scene->showDebugRay = rayVis;
                            DebugDraw::showRaycastLines = rayVis;
                        }
                        if (ImGui::IsItemHovered()) {
                            ImGui::SetTooltip("Dibuja una línea 3D en el viewport representando el raycast del ratón.");
                        }

                        ImGui::Checkbox("Marcador en Punto de Impacto (Hit Point)", &DebugDraw::showHitPointMarker);
                        ImGui::ColorEdit4("Color Raycast con Impacto (Hit)", &DebugDraw::rayHitColor.x, ImGuiColorEditFlags_NoInputs);
                        ImGui::ColorEdit4("Color Raycast sin Impacto (Miss)", &DebugDraw::rayMissColor.x, ImGuiColorEditFlags_NoInputs);
                        ImGui::SliderFloat("Longitud de Rayo sin Impacto", &DebugDraw::defaultRayLength, 10.0f, 200.0f, "%.1f m");
                        ImGui::SliderFloat("Tamaño Marcador de Impacto", &DebugDraw::hitMarkerSize, 0.05f, 1.0f, "%.2f m");

                        ImGui::Spacing();
                        if (ImGui::Button("Lanzar Raycast de Prueba (Centro Pantalla)")) {
                            Ray testRay;
                            if (App->render && App->render->GetActiveCamera()) {
                                testRay = App->render->GetActiveCamera()->CastRay(0.0f, 0.0f);
                            } else if (App->camera) {
                                testRay = App->camera->CastRayFromScreen(0.0f, 0.0f);
                            }
                            float hitDist = 0.0f;
                            bool testTriangles = App->scene ? App->scene->testRayTriangles : true;
                            GameObject* hitObj = App->scene ? App->scene->CastRay(testRay, hitDist, testTriangles) : nullptr;
                            if (hitObj) {
                                App->SetSelectedGameObject(hitObj);
                                LOG("[DebugDraw] Test Raycast hit '%s' at distance %.2f m", hitObj->GetName().c_str(), hitDist);
                            } else {
                                LOG("[DebugDraw] Test Raycast did not hit any object");
                            }
                        }

                        if (App->scene->HasLastRay()) {
                            ImGui::Spacing();
                            ImGui::TextColored(ImVec4(0.35f, 0.75f, 1.0f, 1.0f), "Detalles del Último Raycast:");
                            const Ray& r = App->scene->GetLastRay();
                            ImGui::BulletText("Origen:    (%.2f, %.2f, %.2f)", r.origin.x, r.origin.y, r.origin.z);
                            ImGui::BulletText("Dirección: (%.2f, %.2f, %.2f)", r.direction.x, r.direction.y, r.direction.z);
                            if (App->scene->GetLastHitGameObject()) {
                                ImGui::BulletText("Objeto:    %s", App->scene->GetLastHitGameObject()->GetName().c_str());
                                ImGui::BulletText("Distancia: %.2f m", App->scene->GetLastHitDistance());
                                const glm::vec3& hp = App->scene->GetLastHitPoint();
                                ImGui::BulletText("Impacto:   (%.2f, %.2f, %.2f)", hp.x, hp.y, hp.z);
                            } else {
                                ImGui::BulletText("Resultado: Sin impacto (espacio libre)");
                            }
                        }
                    }
                }

                ImGui::Spacing();

                // ─── 2. FRUSTUM CULLING (ARISTAS DEL FRUSTUM) ──────────────────────────
                if (ImGui::CollapsingHeader("2. Frustum Culling (Aristas del Frustum)", ImGuiTreeNodeFlags_DefaultOpen)) {
                    if (App && App->render) {
                        ImGui::Checkbox("Visualizar Aristas del Frustum de Culling", &DebugDraw::showFrustumCullingEdges);
                        ImGui::ColorEdit4("Color Aristas del Frustum", &DebugDraw::frustumColor.x, ImGuiColorEditFlags_NoInputs);
                        ImGui::Checkbox("Activar Frustum Culling", &App->render->frustumCulling);
                        ImGui::Checkbox("Congelar Frustum (Freeze Debug)", &App->render->freezeFrustum);
                        if (App->render->freezeFrustum) {
                            ImGui::Indent();
                            ImGui::Checkbox("Mostrar Frustum Congelado", &App->render->showFrozenFrustum);
                            ImGui::Unindent();
                        }
                        ImGui::Checkbox("Colorear AABBs por Visibilidad (Verde = Visible, Rojo = Culled)", &App->render->showCullingColors);

                        ImGui::Spacing();
                        ImGui::TextColored(ImVec4(0.2f, 1.0f, 0.4f, 1.0f), "Métricas de Descarte (Culling Stats):");
                        ImGui::BulletText("Mallas Totales:      %d", App->render->GetTotalMeshes());
                        ImGui::BulletText("Mallas Renderizadas: %d", App->render->GetRenderedMeshes());
                        ImGui::BulletText("Mallas Descartadas:  %d", App->render->GetCulledMeshes());
                        float frac = (App->render->GetTotalMeshes() > 0) ? (static_cast<float>(App->render->GetCulledMeshes()) / static_cast<float>(App->render->GetTotalMeshes())) : 0.0f;
                        char overlayBuf[32];
                        snprintf(overlayBuf, sizeof(overlayBuf), "%.1f%% Descarte", App->render->GetCullingPercentage());
                        ImGui::ProgressBar(frac, ImVec2(0.0f, 0.0f), overlayBuf);
                    }
                }

                ImGui::Spacing();

                // ─── 3. CAJAS AABB Y OBB (BOUNDING BOXES) ──────────────────────────────
                if (ImGui::CollapsingHeader("3. Cajas AABB y OBB (Bounding Boxes)", ImGuiTreeNodeFlags_DefaultOpen)) {
                    ImGui::Checkbox("Mostrar AABB del Objeto Seleccionado", &DebugDraw::showSelectedAABB);
                    ImGui::ColorEdit4("Color AABB Seleccionado", &DebugDraw::selectedAABBColor.x, ImGuiColorEditFlags_NoInputs);

                    if (App && App->render) {
                        ImGui::Checkbox("Mostrar Todos los AABB Globales de la Escena", &App->render->showAllAABBs);
                        ImGui::Checkbox("Mostrar Todos los OBB Orientados de la Escena", &App->render->showAllOBBs);
                    }

                    GameObject* selGO = App ? App->GetSelectedGameObject() : nullptr;
                    if (selGO) {
                        ImGui::Spacing();
                        ImGui::TextColored(ImVec4(0.35f, 0.75f, 1.0f, 1.0f), "AABB del Objeto Seleccionado ('%s'):", selGO->GetName().c_str());
                        AABB globalBox = selGO->GetGlobalAABB();
                        if (globalBox.IsValid()) {
                            ImGui::BulletText("Min:    (%.2f, %.2f, %.2f)", globalBox.minPoint.x, globalBox.minPoint.y, globalBox.minPoint.z);
                            ImGui::BulletText("Max:    (%.2f, %.2f, %.2f)", globalBox.maxPoint.x, globalBox.maxPoint.y, globalBox.maxPoint.z);
                            glm::vec3 sz = globalBox.GetSize();
                            glm::vec3 ct = globalBox.GetCenter();
                            ImGui::BulletText("Tamaño: (%.2f, %.2f, %.2f)", sz.x, sz.y, sz.z);
                            ImGui::BulletText("Centro: (%.2f, %.2f, %.2f)", ct.x, ct.y, ct.z);
                        } else {
                            ImGui::TextDisabled("  (Sin malla activa o límites válidos)");
                        }
                    }
                }

                ImGui::Spacing();

                // ─── 4. WIREFRAME DE LOS NODOS DEL OCTREE ───────────────────────────────
                if (ImGui::CollapsingHeader("4. Wireframe de los Nodos del Octree", ImGuiTreeNodeFlags_DefaultOpen)) {
                    if (App && App->scene) {
                        ImGui::Checkbox("Mostrar Wireframe del Octree", &App->scene->showOctree);
                        ImGui::Checkbox("Colorear Nodos por Nivel de Profundidad (Depth Colors)", &DebugDraw::octreeColorByDepth);

                        if (DebugDraw::octreeColorByDepth) {
                            ImGui::TextDisabled("Leyenda de Niveles:");
                            ImGui::TextColored(ImVec4(1.0f, 0.25f, 0.25f, 1.0f), "[Nivel 0: Rojo]");
                            ImGui::SameLine();
                            ImGui::TextColored(ImVec4(1.0f, 0.60f, 0.10f, 1.0f), "[N1: Naranja]");
                            ImGui::SameLine();
                            ImGui::TextColored(ImVec4(1.0f, 0.90f, 0.15f, 1.0f), "[N2: Amarillo]");
                            ImGui::SameLine();
                            ImGui::TextColored(ImVec4(0.20f, 1.0f, 0.35f, 1.0f), "[N3: Verde]");
                            ImGui::SameLine();
                            ImGui::TextColored(ImVec4(0.10f, 0.85f, 1.0f, 1.0f), "[N4: Cyan]");
                            ImGui::SameLine();
                            ImGui::TextColored(ImVec4(0.35f, 0.50f, 1.0f, 1.0f), "[N5: Azul]");
                            ImGui::SameLine();
                            ImGui::TextColored(ImVec4(0.90f, 0.30f, 0.90f, 1.0f), "[N6+: Magenta]");
                        } else {
                            ImGui::ColorEdit4("Color Wireframe Uniforme", &App->scene->octreeColor.x, ImGuiColorEditFlags_NoInputs);
                        }

                        ImGui::Spacing();
                        ImGui::Text("Modo de Dibujo:");
                        int drawModeInt = static_cast<int>(DebugDraw::octreeDrawMode);
                        ImGui::RadioButton("Todos los Nodos", &drawModeInt, 0);
                        ImGui::SameLine();
                        ImGui::RadioButton("Solo con Objetos", &drawModeInt, 1);
                        ImGui::SameLine();
                        ImGui::RadioButton("Solo Nodos Hoja", &drawModeInt, 2);
                        DebugDraw::octreeDrawMode = static_cast<OctreeDrawMode>(drawModeInt);

                        Octree* oct = App->scene->GetOctree();
                        if (oct) {
                            ImGui::Spacing();
                            if (ImGui::Button("Reconstruir Octree (Rebuild)")) {
                                App->scene->RebuildOctree();
                            }
                            ImGui::BulletText("Nodos Totales:                %zu", oct->GetNodeCount());
                            ImGui::BulletText("Objetos Almacenados:          %zu", oct->GetObjectCount());
                            ImGui::BulletText("Profundidad Máxima Alcanzada: %d / %d", oct->GetMaxDepthReached(), oct->GetMaxDepth());

                            const AABB& rootB = oct->GetBounds();
                            if (rootB.IsValid()) {
                                glm::vec3 rSize = rootB.GetSize();
                                ImGui::BulletText("Límites Raíz (Size): (%.2f, %.2f, %.2f)", rSize.x, rSize.y, rSize.z);
                            }
                        }
                    }
                }

                ImGui::EndTabItem();
            }

            ImGui::EndTabBar();
        }
    }

    ImGui::Spacing();

    // ------------------------------------------------------------------------
    // 3. INFORMACION DEL SISTEMA (RAM, GPU, LIBRERIAS)
    // ------------------------------------------------------------------------
    if (ImGui::CollapsingHeader("Información del Sistema (System Info)", ImGuiTreeNodeFlags_DefaultOpen)) {
        
        ImGui::TextColored(ImVec4(0.35f, 0.75f, 1.0f, 1.0f), "Consumo de Memoria RAM:");
        ImGui::Separator();

        PROCESS_MEMORY_COUNTERS_EX pmc;
        if (GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*)&pmc, sizeof(pmc))) {
            size_t ramUsedMB = pmc.WorkingSetSize / (1024 * 1024);
            size_t ramPeakMB = pmc.PeakWorkingSetSize / (1024 * 1024);
            ImGui::BulletText("RAM Usada por el Proceso (Working Set): %zu MB", ramUsedMB);
            ImGui::BulletText("Pico Máximo de RAM del Proceso:          %zu MB", ramPeakMB);
        }

        MEMORYSTATUSEX memStatus;
        memStatus.dwLength = sizeof(MEMORYSTATUSEX);
        if (GlobalMemoryStatusEx(&memStatus)) {
            float totalGB = (float)memStatus.ullTotalPhys / (1024.0f * 1024.0f * 1024.0f);
            float availGB = (float)memStatus.ullAvailPhys / (1024.0f * 1024.0f * 1024.0f);
            float usedGB  = totalGB - availGB;
            float memUsagePercent = (float)memStatus.dwMemoryLoad / 100.0f;

            ImGui::BulletText("RAM Física Total del Sistema:  %.2f GB", totalGB);
            ImGui::BulletText("RAM Disponible del Sistema:    %.2f GB", availGB);
            ImGui::BulletText("RAM Usada en el Sistema:       %.2f GB", usedGB);

            char memOverlay[64];
            snprintf(memOverlay, sizeof(memOverlay), "Uso de RAM: %lu%% (%.2f / %.2f GB)", memStatus.dwMemoryLoad, usedGB, totalGB);
            ImGui::ProgressBar(memUsagePercent, ImVec2(0, 0), memOverlay);
        }

        // --- Datos de la GPU ---
        ImGui::Spacing();
        ImGui::TextColored(ImVec4(0.35f, 0.75f, 1.0f, 1.0f), "Datos de la GPU y Driver:");
        ImGui::Separator();

        if (App && App->render) {
            ImGui::BulletText("Fabricante (Vendor): %s", App->render->GetGLVendor().c_str());
            ImGui::BulletText("Tarjeta Gráfica:     %s", App->render->GetGLRenderer().c_str());
            ImGui::BulletText("Versión OpenGL:      %s", App->render->GetGLVersion().c_str());
            ImGui::BulletText("Versión GLSL:        %s", App->render->GetGLSLVersion().c_str());

            // VRAM Detection (if NVIDIA)
            if (App->render->GetGLVendor().find("NVIDIA") != std::string::npos) {
                GLint totalVRAM_KB = 0;
                GLint availVRAM_KB = 0;
                glGetIntegerv(0x9048, &totalVRAM_KB); // GPU_MEMORY_INFO_TOTAL_AVAILABLE_MEMORY_NVX
                glGetIntegerv(0x9049, &availVRAM_KB); // GPU_MEMORY_INFO_CURRENT_AVAILABLE_VIDMEM_NVX
                if (totalVRAM_KB > 0) {
                    ImGui::BulletText("VRAM Total Dedicada: %d MB", totalVRAM_KB / 1024);
                    ImGui::BulletText("VRAM Disponible:     %d MB", availVRAM_KB / 1024);
                }
            }
        }

        // ---  Versiones de Librerías ---
        ImGui::Spacing();
        ImGui::TextColored(ImVec4(0.35f, 0.75f, 1.0f, 1.0f), "Versiones de Librerías Utilizadas:");
        ImGui::Separator();

        int sdlVer = SDL_GetVersion();
        std::string sdlVerStr = std::format("{}.{}.{}", sdlVer / 1000000, (sdlVer / 1000) % 1000, sdlVer % 1000);
        ImGui::BulletText("SDL3:       %s", sdlVerStr.c_str());
        ImGui::BulletText("OpenGL:     GLAD Loader (Core 4.6)", App->render ? App->render->GetGLVersion().c_str() : "4.6");
        ImGui::BulletText("DevIL:      %s", (App->modelLoader ? App->modelLoader->GetDevILVersion().c_str() : "N/A"));
        ImGui::BulletText("Assimp:     %s", (App->modelLoader ? App->modelLoader->GetAssimpVersion().c_str() : "N/A"));
        ImGui::BulletText("Dear ImGui: %s (Docking)", IMGUI_VERSION);
        ImGui::BulletText("GLM:        0.9.9.x");
        ImGui::BulletText("Estándar:   C++20");
    }

    ImGui::End();
}


void ModuleEditor::RenderAssetsFolderTree(const std::string& dirPath) {
    std::error_code ec;
    if (!std::filesystem::exists(dirPath, ec) || !std::filesystem::is_directory(dirPath, ec)) return;

    std::filesystem::path p(dirPath);
    std::string label = p.filename().string();
    if (label.empty()) label = dirPath;

    std::vector<std::string> subDirs;
    for (const auto& entry : std::filesystem::directory_iterator(p, ec)) {
        if (!ec && entry.is_directory()) {
            subDirs.push_back(entry.path().lexically_normal().generic_string());
        }
    }
    std::sort(subDirs.begin(), subDirs.end());

    std::string normThis = p.lexically_normal().generic_string();
    bool isSelected = (assetFavoriteFilter == AssetFavoriteFilter::None && currentAssetsDir == normThis);

    ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;
    if (isSelected) flags |= ImGuiTreeNodeFlags_Selected;
    if (subDirs.empty()) flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
    if (normThis == App->resources->GetAssetsDirectory()) flags |= ImGuiTreeNodeFlags_DefaultOpen;

    bool opened = ImGui::TreeNodeEx(normThis.c_str(), flags, "%s", label.c_str());
    if (ImGui::IsItemClicked(ImGuiMouseButton_Left)) {
        currentAssetsDir = normThis;
        assetFavoriteFilter = AssetFavoriteFilter::None;
        selectedAssetPath.clear();
    }

    if (opened && !subDirs.empty()) {
        for (const auto& sub : subDirs) {
            RenderAssetsFolderTree(sub);
        }
        ImGui::TreePop();
    }
}

void ModuleEditor::RenderAssetsPanel() {
    if (!ImGui::Begin("Assets", &showAssets)) {
        ImGui::End();
        return;
    }

    if (!App || !App->resources) {
        ImGui::TextDisabled("Resource Manager no disponible.");
        ImGui::End();
        return;
    }

    const std::string& assetsRoot = App->resources->GetAssetsDirectory();
    std::error_code ec;
    if (currentAssetsDir.empty() || !std::filesystem::exists(currentAssetsDir, ec)) {
        currentAssetsDir = std::filesystem::path(assetsRoot).lexically_normal().generic_string();
    }

    // ─── Top Toolbar (Unity Project-style) ────────────────────────────────────
    std::string normRoot = std::filesystem::path(assetsRoot).lexically_normal().generic_string();
    bool canGoUp = (assetFavoriteFilter == AssetFavoriteFilter::None && currentAssetsDir != normRoot);
    if (!canGoUp) ImGui::BeginDisabled();
    if (ImGui::Button("Subir (..)")) {
        currentAssetsDir = std::filesystem::path(currentAssetsDir).parent_path().lexically_normal().generic_string();
        selectedAssetPath.clear();
    }
    if (!canGoUp) ImGui::EndDisabled();

    ImGui::SameLine();
    if (assetFavoriteFilter != AssetFavoriteFilter::None) {
        const char* favTitle = "Favorites";
        switch (assetFavoriteFilter) {
            case AssetFavoriteFilter::AllAssets: favTitle = "Favorites > All Assets"; break;
            case AssetFavoriteFilter::Models:    favTitle = "Favorites > All Models"; break;
            case AssetFavoriteFilter::Meshes:    favTitle = "Favorites > All Meshes"; break;
            case AssetFavoriteFilter::Textures:  favTitle = "Favorites > All Textures"; break;
            case AssetFavoriteFilter::Scenes:    favTitle = "Favorites > All Scenes"; break;
            default: break;
        }
        ImGui::TextColored(ImVec4(0.98f, 0.82f, 0.35f, 1.0f), "%s", favTitle);
    } else {
        ImGui::TextColored(ImVec4(0.38f, 0.65f, 0.98f, 1.0f), "%s", currentAssetsDir.c_str());
    }

    ImGui::SameLine();
    static char assetSearch[128] = "";
    ImGui::SetNextItemWidth(190.0f);
    ImGui::InputTextWithHint("##AssetSearch", "Buscar asset...", assetSearch, IM_ARRAYSIZE(assetSearch));

    static bool showMetaFiles = false;
    ImGui::SameLine();
    ImGui::Checkbox("Mostrar .meta", &showMetaFiles);

    ImGui::SameLine();
    if (ImGui::Button("Refrescar")) {
        App->resources->SyncAssets();
    }

    bool canDeleteSel = (!selectedAssetPath.empty() && selectedAssetPath != normRoot &&
                         std::filesystem::exists(selectedAssetPath, ec));
    ImGui::SameLine();
    if (!canDeleteSel) ImGui::BeginDisabled();
    if (ImGui::Button("Eliminar Asset")) {
        pendingDeleteAssetPath = selectedAssetPath;
        ImGui::OpenPopup("Confirmar Eliminacion##Assets");
    }
    if (!canDeleteSel) ImGui::EndDisabled();

    const Castor::AssetMeta* selectedMetaForImport = selectedAssetPath.empty() ? nullptr : App->resources->FindAssetMeta(selectedAssetPath);
    const bool canEditImport = selectedMetaForImport &&
        (selectedMetaForImport->type == Castor::ResourceType::Model || selectedMetaForImport->type == Castor::ResourceType::Texture);
    ImGui::SameLine();
    if (!canEditImport) ImGui::BeginDisabled();
    if (ImGui::Button("Opciones de Importado")) {
        OpenImportSettings(selectedAssetPath);
    }
    if (!canEditImport) ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
        ImGui::SetTooltip("Editar las opciones de importado (.meta) del modelo o textura seleccionado");
    }

    ImGui::Separator();

    // ─── Two-Pane Layout: Left (Favorites + Folder Tree) | Right (Grid + Bar)
    float treeWidth = 210.0f;
    ImGui::BeginChild("AssetsFolderTree", ImVec2(treeWidth, 0.0f), true);
    if (ImGui::TreeNodeEx("Favorites", ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_SpanAvailWidth)) {
        auto favItem = [&](const char* label, AssetFavoriteFilter filter) {
            bool sel = (assetFavoriteFilter == filter);
            if (ImGui::Selectable(label, sel)) {
                assetFavoriteFilter = filter;
                selectedAssetPath.clear();
            }
        };
        favItem("All Assets",   AssetFavoriteFilter::AllAssets);
        favItem("All Models",   AssetFavoriteFilter::Models);
        favItem("All Meshes",   AssetFavoriteFilter::Meshes);
        favItem("All Textures", AssetFavoriteFilter::Textures);
        favItem("All Scenes",   AssetFavoriteFilter::Scenes);
        ImGui::TreePop();
    }
    ImGui::Separator();
    RenderAssetsFolderTree(assetsRoot);
    ImGui::EndChild();

    ImGui::SameLine();

    ImGui::BeginChild("AssetsRightPane", ImVec2(0.0f, 0.0f), false);

    // Reserve space for optional selected-model sub-meshes bar + bottom status bar
    const Castor::AssetMeta* selectedModelMeta = nullptr;
    if (!selectedAssetPath.empty()) {
        if (const auto* m = App->resources->FindAssetMeta(selectedAssetPath)) {
            if (m->type == Castor::ResourceType::Model && !m->subMeshes.empty()) {
                selectedModelMeta = m;
            }
        }
    }
    float footerHeight = selectedModelMeta ? 64.0f : 28.0f;

    ImGui::BeginChild("AssetsFileList", ImVec2(0.0f, -footerHeight), true);

    std::vector<std::filesystem::directory_entry> dirs;
    std::vector<std::filesystem::directory_entry> files;

    if (assetFavoriteFilter != AssetFavoriteFilter::None) {
        if (std::filesystem::exists(assetsRoot, ec)) {
            for (auto it = std::filesystem::recursive_directory_iterator(assetsRoot, ec);
                 !ec && it != std::filesystem::recursive_directory_iterator(); it.increment(ec)) {
                if (!it->is_regular_file(ec)) continue;
                std::string ext = it->path().extension().string();
                std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
                if (!showMetaFiles && ext == ".meta") continue;

                std::string fullP = it->path().lexically_normal().generic_string();
                const Castor::AssetMeta* m = App->resources->FindAssetMeta(fullP);
                Castor::ResourceType rt = m ? m->type : Castor::AssetMetaSerializer::DetectAssetType(fullP);
                bool match = false;
                switch (assetFavoriteFilter) {
                    case AssetFavoriteFilter::AllAssets: match = (ext != ".meta"); break;
                    case AssetFavoriteFilter::Models:    match = (rt == Castor::ResourceType::Model); break;
                    case AssetFavoriteFilter::Meshes:    match = (rt == Castor::ResourceType::Mesh); break;
                    case AssetFavoriteFilter::Textures:  match = (rt == Castor::ResourceType::Texture); break;
                    case AssetFavoriteFilter::Scenes:    match = (ext == SceneSerializer::SCENE_EXTENSION); break;
                    default: break;
                }
                if (match) files.push_back(*it);
            }
        }
    } else if (std::filesystem::exists(currentAssetsDir, ec)) {
        for (const auto& entry : std::filesystem::directory_iterator(currentAssetsDir, ec)) {
            if (ec) continue;
            if (entry.is_directory()) {
                dirs.push_back(entry);
            } else if (entry.is_regular_file()) {
                std::string ext = entry.path().extension().string();
                std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
                if (!showMetaFiles && ext == ".meta") continue;
                files.push_back(entry);
            }
        }
    }

    std::sort(dirs.begin(), dirs.end(), [](const auto& a, const auto& b) {
        return a.path().filename().string() < b.path().filename().string();
    });
    std::sort(files.begin(), files.end(), [](const auto& a, const auto& b) {
        return a.path().filename().string() < b.path().filename().string();
    });

    std::string searchLower = assetSearch;
    std::transform(searchLower.begin(), searchLower.end(), searchLower.begin(), ::tolower);

    auto matchesSearch = [&](const std::string& name) {
        if (searchLower.empty()) return true;
        std::string nl = name;
        std::transform(nl.begin(), nl.end(), nl.begin(), ::tolower);
        return nl.find(searchLower) != std::string::npos;
    };

    const bool useGridView = (assetTileSize > 28.0f);
    const float cellSpacing = 10.0f;
    const float tileW = assetTileSize + 18.0f;
    const float tileH = assetTileSize + 34.0f;
    const float availW = ImGui::GetContentRegionAvail().x;
    const int columns = useGridView ? std::max(1, static_cast<int>((availW + cellSpacing) / (tileW + cellSpacing))) : 1;
    int itemIdx = 0;

    auto advanceGridCell = [&]() {
        if (!useGridView) return;
        ++itemIdx;
        if (itemIdx % columns != 0) {
            ImGui::SameLine(0.0f, cellSpacing);
        }
    };

    auto drawFolderIcon = [](ImDrawList* dl, ImVec2 minP, ImVec2 maxP) {
        float w = maxP.x - minP.x;
        float h = maxP.y - minP.y;
        ImVec2 tabMin(minP.x + w * 0.12f, minP.y + h * 0.20f);
        ImVec2 tabMax(minP.x + w * 0.48f, minP.y + h * 0.36f);
        ImVec2 bodyMin(minP.x + w * 0.12f, minP.y + h * 0.30f);
        ImVec2 bodyMax(minP.x + w * 0.88f, minP.y + h * 0.82f);
        dl->AddRectFilled(tabMin, tabMax, IM_COL32(130, 134, 142, 255), 4.0f);
        dl->AddRectFilled(bodyMin, bodyMax, IM_COL32(160, 164, 174, 255), 5.0f);
        dl->AddRect(bodyMin, bodyMax, IM_COL32(205, 210, 220, 160), 5.0f, 0, 1.2f);
    };

    auto drawTileLabel = [&](ImDrawList* dl, ImVec2 tileMin, ImVec2 tileMax, const std::string& label) {
        float maxTextW = (tileMax.x - tileMin.x) - 6.0f;
        std::string shown = label;
        if (ImGui::CalcTextSize(shown.c_str()).x > maxTextW && shown.size() > 5) {
            while (shown.size() > 4 && ImGui::CalcTextSize((shown + "...").c_str()).x > maxTextW) {
                shown.pop_back();
            }
            shown += "...";
        }
        ImVec2 tSz = ImGui::CalcTextSize(shown.c_str());
        float tx = tileMin.x + ((tileMax.x - tileMin.x) - tSz.x) * 0.5f;
        float ty = tileMax.y - 22.0f;
        dl->AddText(ImVec2(tx, ty), IM_COL32(235, 238, 245, 255), shown.c_str());
    };

    // 1. Subdirectories
    for (const auto& d : dirs) {
        std::string fullPath = d.path().lexically_normal().generic_string();
        std::string name = d.path().filename().string();
        if (!matchesSearch(name)) continue;

        bool isSel = (selectedAssetPath == fullPath);
        ImGui::PushID(fullPath.c_str());

        if (useGridView) {
            bool clicked = ImGui::Selectable("##FolderTile", isSel, ImGuiSelectableFlags_AllowDoubleClick, ImVec2(tileW, tileH));
            ImVec2 rMin = ImGui::GetItemRectMin();
            ImVec2 rMax = ImGui::GetItemRectMax();
            ImDrawList* dl = ImGui::GetWindowDrawList();
            drawFolderIcon(dl, rMin, ImVec2(rMax.x, rMax.y - 22.0f));
            drawTileLabel(dl, rMin, rMax, name);

            if (clicked) {
                selectedAssetPath = fullPath;
                if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                    currentAssetsDir = fullPath;
                    selectedAssetPath.clear();
                }
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("Carpeta: %s", fullPath.c_str());
            }
            advanceGridCell();
        } else {
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.95f, 0.85f, 0.45f, 1.0f));
            if (ImGui::Selectable(std::format("[DIR]  {}", name).c_str(), isSel, ImGuiSelectableFlags_AllowDoubleClick)) {
                selectedAssetPath = fullPath;
                if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                    currentAssetsDir = fullPath;
                    selectedAssetPath.clear();
                }
            }
            ImGui::PopStyleColor();
        }
        ImGui::PopID();
    }

    // 2. Files + Drag & Drop + Context Menu
    for (const auto& f : files) {
        std::string fullPath = f.path().lexically_normal().generic_string();
        std::string name = f.path().filename().string();
        if (!matchesSearch(name)) continue;

        std::string ext = f.path().extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);

        const Castor::AssetMeta* meta = App->resources->FindAssetMeta(fullPath);
        Castor::ResourceType resType = meta ? meta->type : Castor::AssetMetaSerializer::DetectAssetType(fullPath);

        const char* badge = "FILE";
        ImVec4 color(0.75f, 0.78f, 0.82f, 1.0f);
        if (resType == Castor::ResourceType::Model) {
            badge = "MODEL";
            color = ImVec4(0.45f, 0.85f, 1.0f, 1.0f);
        } else if (resType == Castor::ResourceType::Mesh) {
            badge = "MESH";
            color = ImVec4(0.40f, 0.95f, 0.75f, 1.0f);
        } else if (resType == Castor::ResourceType::Texture) {
            badge = "TEX";
            color = ImVec4(1.0f, 0.75f, 0.35f, 1.0f);
        } else if (ext == SceneSerializer::SCENE_EXTENSION) {
            badge = "SCENE";
            color = ImVec4(0.85f, 0.60f, 1.0f, 1.0f);
        } else if (ext == ".meta") {
            badge = "META";
            color = ImVec4(0.55f, 0.58f, 0.65f, 1.0f);
        }

        ImGui::PushID(fullPath.c_str());

        bool isSel = (selectedAssetPath == fullPath);
        bool clicked = false;

        if (useGridView) {
            clicked = ImGui::Selectable("##AssetTile", isSel, ImGuiSelectableFlags_AllowDoubleClick, ImVec2(tileW, tileH));
            ImVec2 rMin = ImGui::GetItemRectMin();
            ImVec2 rMax = ImGui::GetItemRectMax();
            ImDrawList* dl = ImGui::GetWindowDrawList();

            ImVec2 iconMin(rMin.x + 10.0f, rMin.y + 8.0f);
            ImVec2 iconMax(rMax.x - 10.0f, rMax.y - 26.0f);
            ImVec2 iconCenter((iconMin.x + iconMax.x) * 0.5f, (iconMin.y + iconMax.y) * 0.5f);
            float iconSize = std::min(iconMax.x - iconMin.x, iconMax.y - iconMin.y);

            ImU32 accentCol = ImGui::ColorConvertFloat4ToU32(color);
            dl->AddRectFilled(iconMin, iconMax, IM_COL32(36, 39, 48, 220), 6.0f);
            dl->AddRect(iconMin, iconMax, isSel ? IM_COL32(96, 165, 250, 255) : IM_COL32(65, 70, 86, 180), 6.0f, 0, isSel ? 2.0f : 1.0f);

            GLuint thumbGL = 0;
            if (resType == Castor::ResourceType::Texture && meta) {
                if (auto texRes = App->resources->GetTextureResource(meta->uid)) {
                    if (texRes->IsLoadedInMemory()) {
                        thumbGL = texRes->GetGLID();
                    }
                }
            }

            if (thumbGL != 0) {
                float pad = 4.0f;
                ImVec2 imgMin(iconCenter.x - iconSize * 0.5f + pad, iconCenter.y - iconSize * 0.5f + pad);
                ImVec2 imgMax(iconCenter.x + iconSize * 0.5f - pad, iconCenter.y + iconSize * 0.5f - pad);
                dl->AddImage((ImTextureID)(intptr_t)thumbGL, imgMin, imgMax, ImVec2(0, 1), ImVec2(1, 0));
            } else if (resType == Castor::ResourceType::Model) {
                float r = iconSize * 0.28f;
                ImVec2 p0(iconCenter.x, iconCenter.y - r);
                ImVec2 p1(iconCenter.x + r * 0.9f, iconCenter.y - r * 0.45f);
                ImVec2 p2(iconCenter.x + r * 0.9f, iconCenter.y + r * 0.55f);
                ImVec2 p3(iconCenter.x, iconCenter.y + r);
                ImVec2 p4(iconCenter.x - r * 0.9f, iconCenter.y + r * 0.55f);
                ImVec2 p5(iconCenter.x - r * 0.9f, iconCenter.y - r * 0.45f);
                ImVec2 hex[6] = { p0, p1, p2, p3, p4, p5 };
                dl->AddPolyline(hex, 6, accentCol, ImDrawFlags_Closed, 1.6f);
                dl->AddLine(p5, iconCenter, accentCol, 1.4f);
                dl->AddLine(p1, iconCenter, accentCol, 1.4f);
                dl->AddLine(p3, iconCenter, accentCol, 1.4f);
            } else if (resType == Castor::ResourceType::Texture) {
                float r = iconSize * 0.30f;
                ImVec2 picMin(iconCenter.x - r, iconCenter.y - r * 0.78f);
                ImVec2 picMax(iconCenter.x + r, iconCenter.y + r * 0.78f);
                dl->AddRect(picMin, picMax, accentCol, 3.0f, 0, 1.6f);
                dl->AddCircleFilled(ImVec2(iconCenter.x - r * 0.42f, iconCenter.y - r * 0.25f), r * 0.18f, accentCol);
                dl->AddTriangleFilled(
                    ImVec2(picMin.x + 3.0f, picMax.y - 3.0f),
                    ImVec2(iconCenter.x + r * 0.05f, iconCenter.y - r * 0.05f),
                    ImVec2(picMax.x - 3.0f, picMax.y - 3.0f),
                    IM_COL32(255, 190, 90, 170));
            } else {
                ImVec2 bSz = ImGui::CalcTextSize(badge);
                dl->AddText(ImVec2(iconCenter.x - bSz.x * 0.5f, iconCenter.y - bSz.y * 0.5f), accentCol, badge);
            }

            // Extension tag in corner of tile
            std::string extTag = ext;
            if (!extTag.empty() && extTag[0] == '.') extTag.erase(0, 1);
            std::transform(extTag.begin(), extTag.end(), extTag.begin(), ::toupper);
            if (!extTag.empty()) {
                ImVec2 eSz = ImGui::CalcTextSize(extTag.c_str());
                dl->AddText(ImVec2(iconMax.x - eSz.x - 5.0f, iconMin.y + 3.0f), IM_COL32(190, 198, 215, 190), extTag.c_str());
            }

            drawTileLabel(dl, rMin, rMax, name);
            advanceGridCell();
        } else {
            ImGui::PushStyleColor(ImGuiCol_Text, color);
            std::string rowLabel = std::format("[{}] {}", badge, name);
            clicked = ImGui::Selectable(rowLabel.c_str(), isSel, ImGuiSelectableFlags_AllowDoubleClick);
            ImGui::PopStyleColor();
        }

        if (clicked) {
            selectedAssetPath = fullPath;
            if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                if (ext == SceneSerializer::SCENE_EXTENSION && App->scene) {
                    App->scene->RequestLoadScene(fullPath);
                } else if (resType == Castor::ResourceType::Model && App->modelLoader) {
                    App->modelLoader->LoadModel(fullPath);
                } else if (resType == Castor::ResourceType::Mesh && App->modelLoader) {
                    App->modelLoader->LoadModel(fullPath);
                } else if (resType == Castor::ResourceType::Texture && meta) {
                    if (GameObject* selGO = App->GetSelectedGameObject()) {
                        AssignTextureUIDToGameObject(selGO, meta->uid, true);
                    }
                }
            }
        }

        // Drag & Drop Source from Assets Explorer
        if (ext != ".meta" && ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID)) {
            if (resType == Castor::ResourceType::Texture && meta) {
                Castor::UID texUID = meta->uid;
                ImGui::SetDragDropPayload("ASSET_TEXTURE", &texUID, sizeof(Castor::UID));
                ImGui::Text("Textura: %s", name.c_str());
            } else if (resType == Castor::ResourceType::Mesh && meta) {
                Castor::UID meshUID = meta->uid;
                ImGui::SetDragDropPayload("ASSET_MESH", &meshUID, sizeof(Castor::UID));
                ImGui::Text("Malla: %s", name.c_str());
            } else if (resType == Castor::ResourceType::Model) {
                ImGui::SetDragDropPayload("ASSET_MODEL", fullPath.c_str(), fullPath.size() + 1);
                ImGui::Text("Modelo: %s", name.c_str());
            }
            ImGui::EndDragDropSource();
        }

        if (ImGui::IsItemHovered()) {
            ImGui::BeginTooltip();
            ImGui::Text("Archivo: %s", fullPath.c_str());
            if (meta) {
                ImGui::Text("UUID:    %s", Castor::UUID::ToHexString(meta->uid).c_str());
                ImGui::Text("Library: %s", meta->libraryFile.empty() ? "(N/A)" : meta->libraryFile.c_str());
                if (!meta->subMeshes.empty()) {
                    ImGui::Text("Sub-mallas: %zu (selecciona el modelo para arrastrar sub-mallas)", meta->subMeshes.size());
                }
            }
            if (resType == Castor::ResourceType::Model || resType == Castor::ResourceType::Mesh) {
                ImGui::TextDisabled("Arrastra al Viewport / Hierarchy o haz doble clic para cargar en escena.");
            } else if (resType == Castor::ResourceType::Texture) {
                ImGui::TextDisabled("Arrastra sobre un GameObject en el Viewport o al Inspector para aplicar.");
            }
            ImGui::EndTooltip();
        }

        // Context Menu (Load, Assign, Reimport, Delete)
        if (ImGui::BeginPopupContextItem()) {
            selectedAssetPath = fullPath;
            if (resType == Castor::ResourceType::Model && ImGui::MenuItem("Cargar en Escena")) {
                if (App->modelLoader) App->modelLoader->LoadModel(fullPath);
            }
            if (resType == Castor::ResourceType::Texture && meta) {
                GameObject* selGO = App->GetSelectedGameObject();
                if (selGO && ImGui::MenuItem("Aplicar al GameObject Seleccionado")) {
                    AssignTextureUIDToGameObject(selGO, meta->uid, true);
                }
            }
            if (resType == Castor::ResourceType::Mesh && meta) {
                GameObject* selGO = App->GetSelectedGameObject();
                if (selGO && ImGui::MenuItem("Asignar Malla al Seleccionado")) {
                    AssignMeshUIDToGameObject(selGO, meta->uid);
                }
            }
            if ((resType == Castor::ResourceType::Model || resType == Castor::ResourceType::Texture) && meta &&
                ImGui::MenuItem("Opciones de Importado...")) {
                OpenImportSettings(fullPath);
            }
            if (ext != ".meta" && ImGui::MenuItem("Reimportar (.meta -> /Library)")) {
                App->resources->ReimportAsset(fullPath);
            }
            ImGui::Separator();
            if (ext != ".meta" && ImGui::MenuItem("Eliminar Archivo (+ /Library)")) {
                pendingDeleteAssetPath = fullPath;
            }
            ImGui::EndPopup();
        }

        // In compact list view, keep sub-meshes indented right under the model
        if (!useGridView && resType == Castor::ResourceType::Model && meta && !meta->subMeshes.empty()) {
            ImGui::Indent(20.0f);
            for (size_t smIdx = 0; smIdx < meta->subMeshes.size(); ++smIdx) {
                const auto& sm = meta->subMeshes[smIdx];
                if (sm.uid == Castor::INVALID_UID) continue;

                ImGui::PushID(static_cast<int>(smIdx));
                std::string subLabel = std::format("[SUB-MESH] {}", sm.name.empty() ? std::format("Mesh_{}", smIdx) : sm.name);
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.45f, 0.95f, 0.75f, 0.90f));
                ImGui::Selectable(subLabel.c_str(), false);
                ImGui::PopStyleColor();

                if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID)) {
                    Castor::UID subUID = sm.uid;
                    ImGui::SetDragDropPayload("ASSET_MESH", &subUID, sizeof(Castor::UID));
                    ImGui::Text("Malla: %s (%s)", sm.name.c_str(), name.c_str());
                    ImGui::EndDragDropSource();
                }
                if (ImGui::IsItemHovered()) {
                    ImGui::SetTooltip("Arrastra esta malla hacia el slot Mesh del Inspector.\nUID: %s\nLibrary: %s",
                                      Castor::UUID::ToHexString(sm.uid).c_str(), sm.libraryFile.c_str());
                }
                ImGui::PopID();
            }
            ImGui::Unindent(20.0f);
        }

        ImGui::PopID();
    }

    if (dirs.empty() && files.empty()) {
        ImGui::TextDisabled("(Carpeta vacia - arrastra archivos .fbx o texturas desde tu PC aqui para importarlos)");
    }

    ImGui::EndChild(); // AssetsFileList

    // Sub-meshes quick drag strip when a Model is selected in Grid View
    if (selectedModelMeta) {
        ImGui::BeginChild("SelectedModelSubMeshes", ImVec2(0.0f, 32.0f), false, ImGuiWindowFlags_HorizontalScrollbar);
        ImGui::TextDisabled("Sub-mallas:");
        for (size_t smIdx = 0; smIdx < selectedModelMeta->subMeshes.size(); ++smIdx) {
            const auto& sm = selectedModelMeta->subMeshes[smIdx];
            if (sm.uid == Castor::INVALID_UID) continue;
            ImGui::SameLine();
            ImGui::PushID(static_cast<int>(smIdx));
            std::string chip = sm.name.empty() ? std::format("Mesh_{}", smIdx) : sm.name;
            ImGui::SmallButton(chip.c_str());
            if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID)) {
                Castor::UID subUID = sm.uid;
                ImGui::SetDragDropPayload("ASSET_MESH", &subUID, sizeof(Castor::UID));
                ImGui::Text("Malla: %s", chip.c_str());
                ImGui::EndDragDropSource();
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("Arrastra esta sub-malla al Viewport, Hierarchy o Inspector.");
            }
            ImGui::PopID();
        }
        ImGui::EndChild();
    }

    // Bottom status bar + Unity-style icon zoom slider
    ImGui::Separator();
    ImGui::TextDisabled("%s", selectedAssetPath.empty() ? "Arrastra .fbx / texturas a la ventana para anadirlos a Assets" : selectedAssetPath.c_str());
    float sliderWidth = 110.0f;
    float rightX = ImGui::GetWindowWidth() - sliderWidth - 10.0f;
    if (rightX > ImGui::GetItemRectMax().x - ImGui::GetWindowPos().x + 12.0f) {
        ImGui::SameLine(rightX);
        ImGui::SetNextItemWidth(sliderWidth);
        ImGui::SliderFloat("##AssetTileZoom", &assetTileSize, 20.0f, 120.0f, "");
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Tamano de iconos (izquierda = lista compacta)");
        }
    }

    ImGui::EndChild(); // AssetsRightPane

    // Open confirmation popup when deletion was requested from context menu
    if (!pendingDeleteAssetPath.empty() && !ImGui::IsPopupOpen("Confirmar Eliminacion##Assets")) {
        ImGui::OpenPopup("Confirmar Eliminacion##Assets");
    }

    if (ImGui::BeginPopupModal("Confirmar Eliminacion##Assets", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.45f, 1.0f), "Deseas eliminar permanentemente este archivo?");
        ImGui::Spacing();
        ImGui::BulletText("Asset: %s", pendingDeleteAssetPath.c_str());
        ImGui::TextWrapped("Tambien se eliminaran su archivo .meta y sus binarios compilados asociados en /Library.");
        ImGui::Spacing();
        ImGui::Separator();

        if (ImGui::Button("Eliminar definitivamente", ImVec2(180.0f, 0.0f))) {
            App->resources->DeleteAssetAndLibrary(pendingDeleteAssetPath);
            if (selectedAssetPath == pendingDeleteAssetPath) {
                selectedAssetPath.clear();
            }
            pendingDeleteAssetPath.clear();
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancelar", ImVec2(100.0f, 0.0f))) {
            pendingDeleteAssetPath.clear();
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    ImGui::End();
}
void ModuleEditor::RenderConsolePanel() {
    ImGui::Begin("Console Log", &showConsole);

    if (ImGui::Button("Clear Logs")) {
        Logger::Get().Clear();
    }
    ImGui::SameLine();
    ImGui::Checkbox("Auto-Scroll", &autoScrollConsole);

    ImGui::Separator();
    ImGui::BeginChild("LogScrollRegion", ImVec2(0, 0), false, ImGuiWindowFlags_HorizontalScrollbar);

    for (const std::string& msg : Logger::Get().GetLogs()) {
        if (msg.find("[Error") != std::string::npos || msg.find("Failed") != std::string::npos) {
            ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "%s", msg.c_str());
        } else if (msg.find("Warning") != std::string::npos) {
            ImGui::TextColored(ImVec4(1.0f, 0.9f, 0.3f, 1.0f), "%s", msg.c_str());
        } else if (msg.find("OPENGL DRIVER") != std::string::npos) {
            ImGui::TextColored(ImVec4(0.4f, 0.8f, 1.0f, 1.0f), "%s", msg.c_str());
        } else {
            ImGui::TextUnformatted(msg.c_str());
        }
    }

    if (autoScrollConsole && ImGui::GetScrollY() >= ImGui::GetScrollMaxY()) {
        ImGui::SetScrollHereY(1.0f);
    }

    ImGui::EndChild();
    ImGui::End();
}

GameObject* ModuleEditor::CreatePrimitiveObject(const std::string& name, Castor::ProceduralPrimitiveKind kind, GameObject* parent) {
    GameObject* root = App ? App->GetRootGameObject() : nullptr;
    if (!root) return nullptr;

    if (!parent) {
        parent = App->GetSelectedGameObject() ? App->GetSelectedGameObject() : root;
    }

    std::shared_ptr<Castor::ResourceMesh> resMesh = (App && App->resources)
        ? App->resources->GetOrCreateProceduralMesh(kind)
        : nullptr;

    GameObject* newGO = parent->CreateChild(name);
    if (newGO) {
        if (resMesh) {
            newGO->AddComponent<ComponentMesh>(resMesh);
        } else {
            std::shared_ptr<Mesh> fallback;
            switch (kind) {
                case Castor::ProceduralPrimitiveKind::CubeIndexed: fallback = PrimitiveLibrary::CreateCubeIndexed(1.0f); break;
                case Castor::ProceduralPrimitiveKind::CubeArrays:  fallback = PrimitiveLibrary::CreateCubeArrays(1.0f); break;
                case Castor::ProceduralPrimitiveKind::Sphere:      fallback = PrimitiveLibrary::CreateSphere(0.8f, 24, 32); break;
                case Castor::ProceduralPrimitiveKind::Pyramid:     fallback = PrimitiveLibrary::CreatePyramid(1.0f, 1.2f); break;
                case Castor::ProceduralPrimitiveKind::Cylinder:    fallback = PrimitiveLibrary::CreateCylinder(0.6f, 1.2f, 24); break;
                default: break;
            }
            auto* meshComp = newGO->AddComponent<ComponentMesh>();
            if (meshComp && fallback) {
                meshComp->SetMesh(fallback);
                meshComp->SetMeshName(name);
            }
        }
        if (App && App->scene) {
            App->scene->InsertGameObject(newGO);
        }
        App->SetSelectedGameObject(newGO);
        LOG("[Scene] Instantiated primitive '{}' (UID: {})", name, Castor::UUID::ToHexString(newGO->GetUID()));
    }
    return newGO;
}

GameObject* ModuleEditor::CreatePrimitiveObject(const std::string& name, std::shared_ptr<Mesh> mesh, GameObject* parent) {
    GameObject* root = App ? App->GetRootGameObject() : nullptr;
    if (!root) return nullptr;

    if (!parent) {
        parent = App->GetSelectedGameObject() ? App->GetSelectedGameObject() : root;
    }

    GameObject* newGO = parent->CreateChild(name);
    if (newGO) {
        if (App && App->resources && mesh) {
            auto resMesh = App->resources->GetOrRegisterMesh(std::format("Primitive::{}", name), mesh);
            newGO->AddComponent<ComponentMesh>(resMesh);
        } else {
            auto* meshComp = newGO->AddComponent<ComponentMesh>();
            if (meshComp) {
                meshComp->SetMesh(mesh);
                meshComp->SetMeshName(name);
            }
        }
        if (App && App->scene) {
            App->scene->InsertGameObject(newGO);
        }
        App->SetSelectedGameObject(newGO);
        LOG("[Scene] Instantiated primitive '{}' (UID: {})", name, Castor::UUID::ToHexString(newGO->GetUID()));
    }
    return newGO;
}

void ModuleEditor::RenderResourcesPanel() {
    if (!ImGui::Begin("Resources", &showResources)) {
        ImGui::End();
        return;
    }

    if (!App || !App->resources) {
        ImGui::TextDisabled("Resource Manager no disponible.");
        ImGui::End();
        return;
    }

    const auto& allResources = App->resources->GetAllResources();
    size_t totalCount = App->resources->GetTotalResourceCount();
    size_t loadedCount = App->resources->GetLoadedResourceCount();
    uint32_t totalRefs = App->resources->GetTotalReferenceCount();

    const AssetSyncReport& syncRep = App->resources->GetLastSyncReport();
    ImGui::TextColored(ImVec4(0.38f, 0.65f, 0.98f, 1.0f), "Resource Manager");
    ImGui::SameLine();
    ImGui::Text("| Registrados: %zu | En Memoria: %zu | Referencias Vivas: %u | Sync (/Assets): %zu escaneados, %zu nuevos .meta, %zu compilados",
                totalCount, loadedCount, totalRefs,
                syncRep.scannedFiles, syncRep.newMetasCreated, syncRep.compiledAssets);

    static int typeFilter = 0; // 0 = All, 1 = Mesh, 2 = Texture
    static char searchBuf[128] = "";

    ImGui::SetNextItemWidth(220.0f);
    ImGui::InputTextWithHint("##ResourceSearch", "Filtrar nombre o UUID...", searchBuf, IM_ARRAYSIZE(searchBuf));
    ImGui::SameLine();
    ImGui::RadioButton("Todos", &typeFilter, 0); ImGui::SameLine();
    ImGui::RadioButton("Mallas", &typeFilter, 1); ImGui::SameLine();
    ImGui::RadioButton("Texturas", &typeFilter, 2); ImGui::SameLine();

    if (ImGui::Button("Escanear /Assets")) {
        App->resources->SyncAssets();
    }
    ImGui::SameLine();
    if (ImGui::Button("Regenerar /Library")) {
        App->resources->RegenerateLibrary();
    }
    ImGui::SameLine();
    if (ImGui::Button("Liberar Sin Uso (0 Refs)")) {
        App->resources->UnloadUnusedResources();
    }
    ImGui::SameLine();
    // Demostracion del conteo de referencias: 10 GameObjects comparten un unico ResourceMesh
    if (ImGui::Button("Demo: 10 Cubos Compartidos")) {
        GameObject* root = App->GetRootGameObject();
        if (root) {
            GameObject* groupGO = root->CreateChild("Demo_10_Cubos_Compartidos");
            auto sharedMesh = App->resources->GetOrCreateProceduralMesh(Castor::ProceduralPrimitiveKind::CubeIndexed);
            for (int idx = 0; idx < 10; ++idx) {
                GameObject* cube = groupGO->CreateChild(std::format("SharedCube_{}", idx + 1));
                cube->GetTransform()->SetPosition(glm::vec3((idx - 4.5f) * 1.5f, 0.5f, -4.0f));
                cube->AddComponent<ComponentMesh>(sharedMesh);
            }
            if (App->scene) {
                App->scene->RebuildOctree();
            }
            App->SetSelectedGameObject(groupGO);
            LOG("[ResourceManager Test] Instanced 10 Cubes sharing 1 ResourceMesh (Refs={})!",
                sharedMesh ? sharedMesh->GetReferenceCount() : 0);
        }
    }

    ImGui::Separator();

    std::vector<std::shared_ptr<Castor::Resource>> sortedList;
    sortedList.reserve(allResources.size());
    std::string queryLower = searchBuf;
    std::transform(queryLower.begin(), queryLower.end(), queryLower.begin(), ::tolower);

    for (const auto& [uid, res] : allResources) {
        if (!res) continue;
        if (typeFilter == 1 && res->GetType() != Castor::ResourceType::Mesh) continue;
        if (typeFilter == 2 && res->GetType() != Castor::ResourceType::Texture) continue;

        if (!queryLower.empty()) {
            std::string nameLower = res->GetName() + " " + res->GetAssetsFile() + " " + Castor::UUID::ToHexString(uid);
            std::transform(nameLower.begin(), nameLower.end(), nameLower.begin(), ::tolower);
            if (nameLower.find(queryLower) == std::string::npos) continue;
        }
        sortedList.push_back(res);
    }

    std::sort(sortedList.begin(), sortedList.end(), [](const auto& a, const auto& b) {
        if (a->GetType() != b->GetType()) return static_cast<int>(a->GetType()) < static_cast<int>(b->GetType());
        return a->GetName() < b->GetName();
    });

    ImGuiTableFlags tableFlags = ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg |
                                 ImGuiTableFlags_Resizable | ImGuiTableFlags_ScrollY;
    if (ImGui::BeginTable("ResourcesTable", 7, tableFlags, ImVec2(0.0f, 0.0f))) {
        ImGui::TableSetupColumn("Tipo",     ImGuiTableColumnFlags_WidthFixed, 75.0f);
        ImGui::TableSetupColumn("Nombre",   ImGuiTableColumnFlags_WidthStretch, 0.28f);
        ImGui::TableSetupColumn("UUID",     ImGuiTableColumnFlags_WidthFixed, 145.0f);
        ImGui::TableSetupColumn("Estado",   ImGuiTableColumnFlags_WidthFixed, 95.0f);
        ImGui::TableSetupColumn("Refs",     ImGuiTableColumnFlags_WidthFixed, 55.0f);
        ImGui::TableSetupColumn("Detalles", ImGuiTableColumnFlags_WidthStretch, 0.28f);
        ImGui::TableSetupColumn("Accion",   ImGuiTableColumnFlags_WidthFixed, 120.0f);
        ImGui::TableHeadersRow();

        for (const auto& res : sortedList) {
            ImGui::TableNextRow();
            ImGui::PushID(static_cast<int>(res->GetUID() & 0x7FFFFFFFULL));

            // 1. Type
            ImGui::TableNextColumn();
            if (res->GetType() == Castor::ResourceType::Mesh) {
                ImGui::TextColored(ImVec4(0.4f, 0.85f, 1.0f, 1.0f), "[Mesh]");
            } else if (res->GetType() == Castor::ResourceType::Texture) {
                ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.3f, 1.0f), "[Texture]");
            } else {
                ImGui::TextUnformatted(res->GetTypeString());
            }

            // 2. Name
            ImGui::TableNextColumn();
            const std::string& dispName = res->GetName().empty() ? res->GetAssetsFile() : res->GetName();
            ImGui::TextUnformatted(dispName.c_str());
            if (ImGui::IsItemHovered()) {
                ImGui::BeginTooltip();
                ImGui::Text("Assets:  %s", res->GetAssetsFile().empty() ? "(N/A)" : res->GetAssetsFile().c_str());
                ImGui::Text("Library: %s", res->GetLibraryFile().empty() ? "(N/A)" : res->GetLibraryFile().c_str());
                ImGui::EndTooltip();
            }

            // 3. UUID
            ImGui::TableNextColumn();
            ImGui::TextDisabled("%s", Castor::UUID::ToHexString(res->GetUID()).c_str());

            // 4. Memory status
            ImGui::TableNextColumn();
            bool isLoaded = res->IsLoadedInMemory();
            if (isLoaded) {
                ImGui::TextColored(ImVec4(0.25f, 0.95f, 0.4f, 1.0f), "En Memoria");
            } else {
                ImGui::TextDisabled("Descargado");
            }

            // 5. Reference Count
            ImGui::TableNextColumn();
            uint32_t refs = res->GetReferenceCount();
            if (refs > 0) {
                ImGui::TextColored(ImVec4(0.35f, 0.95f, 0.55f, 1.0f), "%u", refs);
            } else {
                ImGui::TextColored(ImVec4(0.6f, 0.6f, 0.6f, 1.0f), "0");
            }

            // 6. Details
            ImGui::TableNextColumn();
            if (res->GetType() == Castor::ResourceType::Mesh) {
                auto rm = std::static_pointer_cast<Castor::ResourceMesh>(res);
                GLuint vaoId = rm->GetMesh() ? rm->GetMesh()->GetVAO() : 0;
                ImGui::Text("%zu verts, %zu tri (VAO:%u)", rm->GetVertexCount(), rm->GetFaceCount(), vaoId);
            } else if (res->GetType() == Castor::ResourceType::Texture) {
                auto rt = std::static_pointer_cast<Castor::ResourceTexture>(res);
                ImGui::Text("%dx%d px (GL_ID:%u)", rt->GetWidth(), rt->GetHeight(), rt->GetGLID());
            }

            // 7. Action
            ImGui::TableNextColumn();
            GameObject* sel = App->GetSelectedGameObject();
            if (sel && sel != App->GetRootGameObject()) {
                if (ImGui::SmallButton("Asignar")) {
                    if (res->GetType() == Castor::ResourceType::Mesh) {
                        auto* mc = sel->GetComponent<ComponentMesh>();
                        if (!mc) mc = sel->AddComponent<ComponentMesh>();
                        mc->SetResource(std::static_pointer_cast<Castor::ResourceMesh>(res));
                        if (App->scene) App->scene->UpdateGameObject(sel);
                    } else if (res->GetType() == Castor::ResourceType::Texture) {
                        auto* tc = sel->GetComponent<ComponentTexture>();
                        if (!tc) tc = sel->AddComponent<ComponentTexture>();
                        tc->SetResource(std::static_pointer_cast<Castor::ResourceTexture>(res));
                        tc->useCheckerboard = false;
                    }
                }
            }
            if (refs == 0 && isLoaded) {
                if (sel && sel != App->GetRootGameObject()) ImGui::SameLine();
                if (ImGui::SmallButton("Descargar")) {
                    res->UnloadFromMemory();
                }
            }

            ImGui::PopID();
        }
        ImGui::EndTable();
    }

    ImGui::End();
}

void ModuleEditor::RenderPlayToolbar() {
    ModuleScene* scene = App ? App->scene : nullptr;
    if (!scene) return;

    const PlayState state = scene->GetPlayState();
    const bool inPlay = state != PlayState::Stopped;
    const ImGuiStyle& style = ImGui::GetStyle();

    // Centrar los 4 botones en la barra de menu
    const float buttonWidth = 56.0f;
    const float toolbarWidth = buttonWidth * 4.0f + style.ItemSpacing.x * 3.0f;
    const float centeredX = (ImGui::GetWindowWidth() - toolbarWidth) * 0.5f;
    if (centeredX > ImGui::GetCursorPosX()) {
        ImGui::SetCursorPosX(centeredX);
    }

    auto ToolbarButton = [&](const char* label, bool highlighted, const ImVec4& color, bool enabled, const char* tooltip) {
        if (highlighted) {
            ImGui::PushStyleColor(ImGuiCol_Button, color);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(color.x * 1.2f, color.y * 1.2f, color.z * 1.2f, 1.0f));
        }
        ImGui::BeginDisabled(!enabled);
        const bool pressed = ImGui::Button(label, ImVec2(buttonWidth, 0.0f));
        ImGui::EndDisabled();
        if (highlighted) {
            ImGui::PopStyleColor(2);
        }
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
            ImGui::SetTooltip("%s", tooltip);
        }
        return pressed;
    };

    const ImVec4 green(0.18f, 0.55f, 0.28f, 1.0f);
    const ImVec4 amber(0.70f, 0.52f, 0.12f, 1.0f);
    const ImVec4 red(0.65f, 0.20f, 0.20f, 1.0f);

    if (ToolbarButton("Play", state == PlayState::Playing, green, state != PlayState::Playing,
                      state == PlayState::Paused ? "Reanudar (Ctrl+P)" : "Guardar la escena y empezar a simular (Ctrl+P)")) {
        scene->Play();
    }
    ImGui::SameLine();
    if (ToolbarButton("Pause", state == PlayState::Paused, amber, inPlay, "Pausar / reanudar (Ctrl+Shift+P)")) {
        scene->TogglePause();
    }
    ImGui::SameLine();
    if (ToolbarButton("Step", false, amber, true, "Avanzar un frame y pausar (Ctrl+Alt+P)")) {
        scene->Step();
    }
    ImGui::SameLine();
    if (ToolbarButton("Stop", inPlay, red, inPlay, "Parar y restaurar la escena original (Ctrl+P)")) {
        scene->Stop();
    }

    // Estado y reloj de juego
    ImGui::SameLine(0.0f, style.ItemSpacing.x * 3.0f);
    if (state == PlayState::Playing) {
        ImGui::TextColored(ImVec4(0.45f, 0.95f, 0.55f, 1.0f), "PLAY");
    } else if (state == PlayState::Paused) {
        ImGui::TextColored(ImVec4(1.0f, 0.80f, 0.30f, 1.0f), "PAUSA");
    } else {
        ImGui::TextDisabled("EDICION");
    }
    if (inPlay) {
        ImGui::SameLine();
        ImGui::TextDisabled("t=%.2fs  frame %llu", scene->GetGameTime(),
                            static_cast<unsigned long long>(scene->GetGameFrameCount()));
    }
}

void ModuleEditor::OpenImportSettings(const std::string& assetPath) {
    if (!App || !App->resources) return;
    const Castor::AssetMeta* meta = App->resources->FindAssetMeta(assetPath);
    if (!meta || (meta->type != Castor::ResourceType::Model && meta->type != Castor::ResourceType::Texture)) return;
    importSettingsPath = assetPath;
    importSettingsDraft = *meta;
}

void ModuleEditor::RefreshTextureComponents(Castor::UID textureUID) {
    auto reloadedRes = App->resources->GetTextureResource(textureUID);
    if (!reloadedRes) return;
    std::function<void(GameObject*)> refresh = [&](GameObject* go) {
        if (!go) return;
        if (auto* tc = go->GetComponent<ComponentTexture>()) {
            if (tc->GetResourceUID() == textureUID) {
                tc->SetResource(reloadedRes);
            }
        }
        for (const auto& child : go->GetChildren()) refresh(child.get());
    };
    refresh(App->GetRootGameObject());
}

void ModuleEditor::RenderImportSettingsWindow() {
    if (importSettingsPath.empty() || !App || !App->resources) return;
    if (!App->resources->FindAssetMeta(importSettingsPath)) {
        importSettingsPath.clear(); // El asset se ha borrado
        return;
    }

    bool open = true;
    ImGui::SetNextWindowSize(ImVec2(430.0f, 0.0f), ImGuiCond_Appearing);
    if (!ImGui::Begin("Import Settings", &open, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::End();
        if (!open) importSettingsPath.clear();
        return;
    }

    Castor::AssetMeta& draft = importSettingsDraft;
    ImGui::TextColored(ImVec4(0.35f, 0.75f, 1.0f, 1.0f), "%s", importSettingsPath.c_str());
    ImGui::TextDisabled("UID: %s | Library: %s", Castor::UUID::ToHexString(draft.uid).c_str(), draft.libraryFile.c_str());
    ImGui::Separator();

    if (draft.type == Castor::ResourceType::Texture) {
        auto& opt = draft.textureOptions;
        ImGui::Text("Filtrado");
        int filter = opt.linearFilter ? 0 : 1;
        ImGui::RadioButton("Lineal##ImpFilter", &filter, 0); ImGui::SameLine();
        ImGui::RadioButton("Nearest (pixel art)##ImpFilter", &filter, 1);
        opt.linearFilter = (filter == 0);
        ImGui::Checkbox("Generar Mipmaps##Imp", &opt.generateMipmaps);

        ImGui::Spacing();
        ImGui::Text("Wrapping");
        int wrap = opt.repeatWrap ? 0 : 1;
        ImGui::RadioButton("Repeat##ImpWrap", &wrap, 0); ImGui::SameLine();
        ImGui::RadioButton("Clamp to Edge##ImpWrap", &wrap, 1);
        opt.repeatWrap = (wrap == 0);

        ImGui::Spacing();
        ImGui::Text("Flip");
        ImGui::Checkbox("Flip X (horizontal)##Imp", &opt.flipHorizontal); ImGui::SameLine();
        ImGui::Checkbox("Flip Y (vertical)##Imp", &opt.flipVertical);
    } else if (draft.type == Castor::ResourceType::Model) {
        auto& opt = draft.modelOptions;
        ImGui::DragFloat("Escala Global##Imp", &opt.importScale, 0.01f, 0.001f, 1000.0f, "%.3f");
        if (opt.importScale <= 0.0f) opt.importScale = 0.001f;

        const char* axisItems[] = { "Original (sin cambios)", "Z-Up -> Y-Up (rotar -90 en X)", "Y-Up -> Z-Up (rotar +90 en X)" };
        int axis = static_cast<int>(opt.axisConversion);
        if (ImGui::Combo("Ejes##Imp", &axis, axisItems, IM_ARRAYSIZE(axisItems))) {
            opt.axisConversion = static_cast<Castor::ModelAxisConversion>(axis);
        }

        ImGui::Checkbox("Ignorar Camaras##Imp", &opt.ignoreCameras);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Si se desactiva, cada camara del fichero se crea como GameObject con un componente Camera");
        ImGui::SameLine();
        ImGui::Checkbox("Ignorar Luces##Imp", &opt.ignoreLights);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Si se desactiva, cada luz del fichero se crea como GameObject vacio (marcador)");

        ImGui::Spacing();
        ImGui::Checkbox("Importar Texturas##Imp", &opt.importTextures);
        ImGui::Checkbox("Flip UVs##Imp", &opt.flipUVs);
        ImGui::Checkbox("Normales Suaves##Imp", &opt.genSmoothNormals); ImGui::SameLine();
        ImGui::Checkbox("Unir Vertices##Imp", &opt.joinIdenticalVertices);

        ImGui::Spacing();
        ImGui::TextWrapped("La escala, los ejes y las camaras/luces se aplican a las nuevas instancias del modelo "
                           "(vuelve a arrastrarlo a la escena tras reimportar).");
    }

    ImGui::Separator();
    if (ImGui::Button("Aplicar y Reimportar")) {
        Castor::AssetMeta applied = draft;
        if (App->resources->UpdateAssetMeta(applied, true)) {
            if (const Castor::AssetMeta* updated = App->resources->FindAssetMeta(importSettingsPath)) {
                importSettingsDraft = *updated;
            }
            if (applied.type == Castor::ResourceType::Texture) {
                RefreshTextureComponents(applied.uid);
            }
            LOG("[Assets] Import settings applied and '{}' reimported into /Library", importSettingsPath);
        } else {
            LOG("[Assets] Error: could not apply import settings for '{}'", importSettingsPath);
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Revertir")) {
        OpenImportSettings(importSettingsPath);
    }
    ImGui::SameLine();
    if (ImGui::Button("Cerrar")) {
        open = false;
    }

    ImGui::End();
    if (!open) importSettingsPath.clear();
}

void ModuleEditor::RenderSaveSceneAsPopup() {
    if (openSaveSceneAsPopup) {
        openSaveSceneAsPopup = false;
        std::string initial = "NewScene";
        if (App->scene && !App->scene->GetCurrentScenePath().empty()) {
            initial = std::filesystem::path(App->scene->GetCurrentScenePath()).stem().string();
        }
        std::snprintf(saveSceneNameBuffer, sizeof(saveSceneNameBuffer), "%s", initial.c_str());
        ImGui::OpenPopup("Save Scene As");
    }

    if (ImGui::BeginPopupModal("Save Scene As", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("Nombre de la escena (se guarda en %s):", ModuleScene::SCENES_DIRECTORY);
        if (ImGui::IsWindowAppearing()) {
            ImGui::SetKeyboardFocusHere();
        }
        const bool submitted = ImGui::InputText("##SceneName", saveSceneNameBuffer, sizeof(saveSceneNameBuffer),
                                                ImGuiInputTextFlags_EnterReturnsTrue);

        const std::string name = saveSceneNameBuffer;
        const bool validName = !name.empty() && name.find_first_of("\\/:*?\"<>|") == std::string::npos;
        if (!validName) {
            ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "Nombre no valido");
        } else {
            const std::string path = ModuleScene::MakeScenePath(name);
            std::error_code ec;
            ImGui::TextDisabled("%s%s", path.c_str(), std::filesystem::exists(path, ec) ? "  (se sobrescribira)" : "");
        }

        ImGui::BeginDisabled(!validName);
        if (ImGui::Button("Guardar", ImVec2(120.0f, 0.0f)) || (submitted && validName)) {
            if (App->scene) {
                App->scene->SaveScene(ModuleScene::MakeScenePath(name));
            }
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button("Cancelar", ImVec2(120.0f, 0.0f)) || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

void ModuleEditor::RenderAboutModal() {
    if (!showAbout) return;

    ImGui::SetNextWindowSize(ImVec2(620.0f, 540.0f), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("About Castor Engine", &showAbout, ImGuiWindowFlags_NoCollapse)) {
        ImGui::TextColored(ImVec4(0.38f, 0.65f, 0.98f, 1.0f), "Castor Engine");
        ImGui::SameLine();
        ImGui::TextDisabled("v0.3");

        ImGui::Spacing();
        ImGui::TextWrapped("Castor Engine es un motor de videojuegos en C++20 con arquitectura modular (Application / Modules), renderizado moderno en OpenGL 4.6 Core, SDL3 y editor integrado con Dear ImGui.");

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        ImGui::TextColored(ImVec4(0.38f, 0.65f, 0.98f, 1.0f), "Miembros del Equipo:");
        ImGui::Spacing();

        auto RenderHyperlink = [](const char* name, const char* url, const char* extra = nullptr) {
            ImGui::Bullet();
            if (extra && extra[0] != '\0') {
                ImGui::Text("%s (%s): ", name, extra);
            } else {
                ImGui::Text("%s: ", name);
            }
            ImGui::SameLine();
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.35f, 0.70f, 1.0f, 1.0f));
            ImGui::Text("%s", url);
            if (ImGui::IsItemHovered()) {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Abrir enlace en el navegador: %s", url);
            }
            if (ImGui::IsItemClicked()) {
                SDL_OpenURL(url);
            }
            ImGui::PopStyleColor();
        };

        RenderHyperlink("Bruno Gomez", "https://github.com/bruno0135");
        RenderHyperlink("Victor Perez", "https://github.com/victorpeor");
        RenderHyperlink("Mario Torrents", "https://github.com/MarioTorrentsRodriguez");

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        ImGui::TextColored(ImVec4(0.38f, 0.65f, 0.98f, 1.0f), "Librerias Utilizadas:");
        ImGui::Spacing();

        int sdlVer = SDL_GetVersion();
        std::string sdlVerStr = std::format("{}.{}.{}", sdlVer / 1000000, (sdlVer / 1000) % 1000, sdlVer % 1000);
        RenderHyperlink("SDL3", "https://wiki.libsdl.org/SDL3", sdlVerStr.c_str());
        RenderHyperlink("OpenGL / GLAD", "https://glad.dav1d.de/", App->render ? App->render->GetGLVersion().c_str() : "Core 4.6");
        RenderHyperlink("Dear ImGui", "https://github.com/ocornut/imgui", IMGUI_VERSION);
        RenderHyperlink("Assimp", "https://www.assimp.org/", App->modelLoader ? App->modelLoader->GetAssimpVersion().c_str() : "5.4");
        RenderHyperlink("DevIL", "https://openil.sourceforge.net/", App->modelLoader ? App->modelLoader->GetDevILVersion().c_str() : "1.8.0");
        RenderHyperlink("GLM", "https://github.com/g-truc/glm", "0.9.9.x");
        // fmt library removed in favor of C++20 std::format

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        ImGui::TextColored(ImVec4(0.38f, 0.65f, 0.98f, 1.0f), "Licencia MIT:");
        ImGui::Text("Copyright (c) 2026 Castor-Engine (Bruno Gomez, Victor Perez, Mario Torrents)");
        ImGui::Spacing();

        if (ImGui::CollapsingHeader("Ver texto completo de la Licencia MIT")) {
            ImGui::BeginChild("LicenseTextRegion", ImVec2(0, 120), true);
            ImGui::TextUnformatted(
                "MIT License\n\n"
                "Copyright (c) 2026 Castor-Engine\n\n"
                "Permission is hereby granted, free of charge, to any person obtaining a copy\n"
                "of this software and associated documentation files (the \"Software\"), to deal\n"
                "in the Software without restriction, including without limitation the rights\n"
                "to use, copy, modify, merge, publish, distribute, sublicense, and/or sell\n"
                "copies of the Software, and to permit persons to whom the Software is\n"
                "furnished to do so, subject to the following conditions:\n\n"
                "The above copyright notice and this permission notice shall be included in all\n"
                "copies or substantial portions of the Software.\n\n"
                "THE SOFTWARE IS PROVIDED \"AS IS\", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR\n"
                "IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,\n"
                "FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE\n"
                "AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER\n"
                "LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,\n"
                "OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE\n"
                "SOFTWARE."
            );
            ImGui::EndChild();
        }

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        if (ImGui::Button("Cerrar", ImVec2(120, 0))) {
            showAbout = false;
        }
    }
    ImGui::End();
}

UpdateStatus ModuleEditor::PostUpdate() {
    ImGui::Render();

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, App->window->GetWidth(), App->window->GetHeight());
    glClear(GL_COLOR_BUFFER_BIT);

    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

    // Swap AFTER ImGui has drawn everything
    SDL_GL_SwapWindow(App->window->GetWindow());
    return UPDATE_CONTINUE;
}

bool ModuleEditor::CleanUp() {
    if (isCleanedUp) return true;
    isCleanedUp = true;

    LOG("Cleaning up Dear ImGui");
    if (ImGui::GetCurrentContext() != nullptr) {
        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplSDL3_Shutdown();
        ImGui::DestroyContext();
    }
    return true;
}
