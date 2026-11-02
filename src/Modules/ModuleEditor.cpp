#include "ModuleEditor.h"
#include "Core/Application.h"
#include "ModuleWindow.h"
#include "ModuleRender.h"
#include "ModuleCamera.h"
#include "ModuleInput.h"
#include "ModuleModelLoader.h"
#include "Renderer/Texture.h"
#include "Renderer/TextureLoader.h"
#include "Scene/GameObject.h"
#include "Scene/ComponentTransform.h"
#include "Scene/ComponentMesh.h"
#include "Scene/ComponentTexture.h"
#include <functional>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_opengl3.h>
#include <glad/glad.h>
#include <imgui_internal.h>
#include <SDL3/SDL.h>
#include <filesystem>
#include <algorithm>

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

UpdateStatus ModuleEditor::Update() {
    RenderDockspace();

    if (showViewport)  RenderViewportPanel();
    if (showHierarchy) RenderHierarchyPanel();
    if (showInspector) RenderInspectorPanel();
    if (showSettings)  RenderSettingsPanel();
    if (showHardware)  RenderHardwarePanel();
    if (showConsole)   RenderConsolePanel();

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
        firstLayoutSetup = false;
        needLayoutReset = false;

        ImGuiDockNode* node = ImGui::DockBuilderGetNode(dockspaceId);
        if (node == nullptr || node->IsEmpty() || !node->IsSplitNode()) {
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
            ImGui::DockBuilderDockWindow("OpenGL & Render Settings", dockRight);
            ImGui::DockBuilderDockWindow("Hardware & Driver Info", dockRight);
            ImGui::DockBuilderDockWindow("Console Log", dockBottom);

            ImGui::DockBuilderFinish(dockspaceId);
        }
    }

    if (ImGui::BeginMenuBar()) {
        if (ImGui::BeginMenu("File")) {
            if (ImGui::MenuItem("Exit", "Alt+F4")) {
                SDL_Event quitEvent;
                quitEvent.type = SDL_EVENT_QUIT;
                SDL_PushEvent(&quitEvent);
            }
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("View")) {
            ImGui::MenuItem("Scene Viewport", nullptr, &showViewport);
            ImGui::MenuItem("Hierarchy", nullptr, &showHierarchy);
            ImGui::MenuItem("Inspector", nullptr, &showInspector);
            ImGui::MenuItem("OpenGL & Render Settings", nullptr, &showSettings);
            ImGui::MenuItem("Hardware & Driver Info", nullptr, &showHardware);
            ImGui::MenuItem("Console Log", nullptr, &showConsole);
            ImGui::Separator();
            if (ImGui::MenuItem("Reset Layout")) {
                needLayoutReset = true;
                showViewport = true;
                showHierarchy = true;
                showInspector = true;
                showSettings = true;
                showHardware = true;
                showConsole = true;
            }
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Camera")) {
            if (ImGui::MenuItem("Reset Camera")) {
                if (App->camera) App->camera->Reset();
            }
            if (ImGui::MenuItem("Focus on Selected [F]")) {
                if (App->camera) App->camera->FocusOnSelected(true);
            }
            ImGui::EndMenu();
        }

        ImGui::EndMenuBar();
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
            if (App->camera) {
                App->camera->SetAspectRatio(static_cast<float>(targetW) / static_cast<float>(targetH));
            }
        }

        GLuint texId = fbo->GetTextureID();
        if (texId != 0) {
            ImGui::Image((ImTextureID)(intptr_t)texId, viewSize, ImVec2(0, 1), ImVec2(1, 0));
        }

        bool hovered = ImGui::IsItemHovered();
        if (App->camera) {
            App->camera->SetViewportHovered(hovered);
        }

        if ((hovered || ImGui::IsWindowFocused()) && ImGui::IsKeyPressed(ImGuiKey_F, false) && !ImGui::GetIO().WantTextInput) {
            if (App->camera) {
                App->camera->FocusOnSelected(true);
            }
        }
    }

    ImGui::End();
}

// ============================================================================
// TASK 3.3: VENTANA DE JERARQUIA (HIERARCHY PANEL)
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
            GameObject* p = selected->GetParent();
            App->SetSelectedGameObject(nullptr);
            p->DeleteChild(selected);
        }
    }
    if (!canDelete) ImGui::EndDisabled();

    ImGui::Separator();

    ImGui::BeginChild("HierarchyTreeRegion", ImVec2(0, 0), false, ImGuiWindowFlags_HorizontalScrollbar);

    GameObject* toDelete = nullptr;
    RenderHierarchyNode(root, searchFilter, toDelete);

    if (toDelete && toDelete->GetParent()) {
        if (App->GetSelectedGameObject() == toDelete) {
            App->SetSelectedGameObject(nullptr);
        }
        toDelete->GetParent()->DeleteChild(toDelete);
    }

    // Right-click on empty area in Hierarchy window
    if (ImGui::BeginPopupContextWindow("HierarchyEmptyContext", ImGuiPopupFlags_MouseButtonRight | ImGuiPopupFlags_NoOpenOverItems)) {
        if (ImGui::MenuItem("Create Empty GameObject")) {
            GameObject* newGO = root->CreateChild("GameObject");
            App->SetSelectedGameObject(newGO);
        }
        ImGui::EndPopup();
    }

    // Deselect if left clicking on empty area
    if (ImGui::IsWindowHovered() && !ImGui::IsAnyItemHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        App->SetSelectedGameObject(nullptr);
    }

    ImGui::EndChild();
    ImGui::End();
}

void ModuleEditor::RenderHierarchyNode(GameObject* go, const char* searchFilter, GameObject*& toDelete) {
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

    ImGui::PushID(static_cast<int>(go->GetID()));

    bool hasPushedColor = false;
    if (!go->IsActive()) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.5f, 0.52f, 0.58f, 0.8f));
        hasPushedColor = true;
    }

    std::string displayName = go->GetName();
    if (displayName.empty()) displayName = "GameObject";

    bool nodeOpen = ImGui::TreeNodeEx((void*)(intptr_t)go->GetID(), flags, "%s", displayName.c_str());

    if (hasPushedColor) {
        ImGui::PopStyleColor();
    }

    // 3.3: Permitir hacer clic sobre cualquier objeto para marcarlo como activo (selectedGameObject)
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
                droppedGO->SetParent(go);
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
        if (!isRoot) {
            if (ImGui::MenuItem(go->IsActive() ? "Disable GameObject" : "Enable GameObject")) {
                go->SetActive(!go->IsActive());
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
            RenderHierarchyNode(child.get(), searchFilter, toDelete);
        }
        ImGui::TreePop();
    }

    ImGui::PopID();
}

// ============================================================================
// TASK 3.4: VENTANA DE INSPECTOR (INSPECTOR PANEL)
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
    bool active = selected->IsActive();
    if (ImGui::Checkbox("##GOActive", &active)) {
        selected->SetActive(active);
    }
    ImGui::SameLine();

    char nameBuf[128];
    strncpy_s(nameBuf, sizeof(nameBuf), selected->GetName().c_str(), sizeof(nameBuf) - 1);
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 70.0f);
    if (ImGui::InputText("##GOName", nameBuf, sizeof(nameBuf), ImGuiInputTextFlags_EnterReturnsTrue)) {
        selected->SetName(nameBuf);
    }
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        selected->SetName(nameBuf);
    }
    ImGui::SameLine();
    if (ImGui::Button("Focus [F]")) {
        if (App->camera) App->camera->FocusOnSelected(true);
    }

    ImGui::TextDisabled("ID: %u | Parent: %s", selected->GetID(),
                        selected->GetParent() ? selected->GetParent()->GetName().c_str() : "(Scene Root)");

    ImGui::Separator();

    // ================= 1. TRANSFORM COMPONENT =================
    // Requisito 3.4: Transform: campos numericos de posicion, rotacion y escala (ImGui::DragFloat3)
    if (ComponentTransform* transform = selected->GetTransform()) {
        if (ImGui::CollapsingHeader("Transform", ImGuiTreeNodeFlags_DefaultOpen)) {
            glm::vec3 pos = transform->GetPosition();
            glm::vec3 rot = transform->GetRotation();
            glm::vec3 scl = transform->GetScale();

            if (ImGui::DragFloat3("Position", &pos.x, 0.05f)) {
                transform->SetPosition(pos);
            }

            if (ImGui::DragFloat3("Rotation", &rot.x, 0.5f)) {
                transform->SetRotation(rot);
            }

            if (ImGui::DragFloat3("Scale", &scl.x, 0.05f, 0.001f, 100.0f)) {
                transform->SetScale(scl);
            }

            if (ImGui::Button("Reset Transform")) {
                transform->Reset();
            }
        }
    }

    // ================= 2. MESH COMPONENT =================
    // Requisito 3.4: Mesh: estadisticas de la malla (vertices y caras) y checkboxes para ver normales (por vertice / por cara)
    ComponentMesh* meshComp = selected->GetComponent<ComponentMesh>();
    if (meshComp) {
        if (ImGui::CollapsingHeader("Mesh", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::TextColored(ImVec4(0.35f, 0.75f, 1.0f, 1.0f), "Estadisticas de la Malla:");
            ImGui::BulletText("Mesh Name: %s", meshComp->GetMeshName().c_str());
            ImGui::BulletText("Vertices:  %zu", meshComp->GetVertexCount());
            ImGui::BulletText("Caras:     %zu", meshComp->GetFaceCount());
            ImGui::BulletText("Indices:   %zu", meshComp->GetIndexCount());

            ImGui::Spacing();
            ImGui::TextColored(ImVec4(0.35f, 0.75f, 1.0f, 1.0f), "Visualizador de Normales:");
            ImGui::Checkbox("Normales de Vertice (Magenta)", &meshComp->showVertexNormals);
            ImGui::Checkbox("Normales de Cara (Cyan)", &meshComp->showFaceNormals);
            if (meshComp->showVertexNormals || meshComp->showFaceNormals) {
                ImGui::SliderFloat("Longitud Normales", &meshComp->normalLineLength, 0.01f, 1.0f, "%.2f");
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
    // Requisito 3.4: Texture: ruta de la textura, tamaño en pixeles y toggle para activar la textura de damero
    ComponentTexture* texComp = selected->GetComponent<ComponentTexture>();
    if (texComp) {
        if (ImGui::CollapsingHeader("Texture", ImGuiTreeNodeFlags_DefaultOpen)) {
            const std::string& path = texComp->GetPath();
            ImGui::BulletText("Ruta:       %s", path.empty() ? "(Sin ruta / En memoria)" : path.c_str());
            ImGui::BulletText("Tamano:     %d x %d px", texComp->GetWidth(), texComp->GetHeight());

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

    // ================= ADD COMPONENT BUTTON =================
    ImGui::Spacing();
    ImGui::Separator();
    if (ImGui::Button("+ Add Component")) {
        ImGui::OpenPopup("AddComponentPopup");
    }
    if (ImGui::BeginPopup("AddComponentPopup")) {
        if (!selected->GetComponent<ComponentMesh>() && ImGui::MenuItem("Mesh Component")) {
            selected->AddComponent<ComponentMesh>();
        }
        if (!selected->GetComponent<ComponentTexture>() && ImGui::MenuItem("Texture Component")) {
            selected->AddComponent<ComponentTexture>();
        }
        ImGui::EndPopup();
    }

    ImGui::End();
}

void ModuleEditor::RenderSettingsPanel() {
    ImGui::Begin("OpenGL & Render Settings", &showSettings);

    if (App->render) {
        if (ImGui::CollapsingHeader("OpenGL State Control", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::Checkbox("GL_DEPTH_TEST", &App->render->depthTest);
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("Enables depth comparisons and updates to the depth buffer.");
            }

            ImGui::Checkbox("GL_CULL_FACE", &App->render->cullFace);
            if (App->render->cullFace) {
                ImGui::Indent();
                ImGui::RadioButton("Cull Back Face (GL_BACK)", (int*)&App->render->cullBack, 1);
                ImGui::RadioButton("Cull Front Face (GL_FRONT)", (int*)&App->render->cullBack, 0);
                ImGui::Unindent();
            }

            ImGui::Spacing();
            ImGui::Checkbox("Wireframe Mode (glPolygonMode)", &App->render->wireframe);
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("Switches between GL_FILL (solid faces) and GL_LINE (wireframe edges).");
            }

            ImGui::Spacing();
            ImGui::ColorEdit4("Clear Color", &App->render->clearColor.x);
        }

        if (ImGui::CollapsingHeader("Global Scene Transform & Grid", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::Checkbox("Mostrar Cuadricula 3D (Grid Floor)", &App->render->showGrid);

            ImGui::Spacing();
            ImGui::DragFloat3("Global Position", &App->render->modelPosition.x, 0.05f);
            ImGui::DragFloat3("Global Rotation", &App->render->modelRotation.x, 1.0f, -360.0f, 360.0f);
            ImGui::DragFloat3("Global Scale", &App->render->modelScale.x, 0.05f, 0.01f, 10.0f);

            if (ImGui::Button("Reset Global Transform")) {
                App->render->modelPosition = glm::vec3(0.0f);
                App->render->modelRotation = glm::vec3(0.0f);
                App->render->modelScale = glm::vec3(1.0f);
            }

            ImGui::Spacing();
            ImGui::Checkbox("Auto-Rotate Scene", &App->render->autoRotate);
            if (App->render->autoRotate) {
                ImGui::SliderFloat("Speed", &App->render->rotationSpeed, 5.0f, 180.0f, "%.1f deg/s");
                ImGui::DragFloat3("Rotate Axis (X, Y, Z)", &App->render->autoRotateAxis.x, 0.1f, -1.0f, 1.0f);
            }
        }

        if (ImGui::CollapsingHeader("Texture Settings (Global)")) {
            ImGui::Checkbox("Habilitar Texturas en la Escena", &App->render->textureEnabled);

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
        }

        if (ImGui::CollapsingHeader("3D Model Importer (Assimp)")) {
            if (App->modelLoader && App->modelLoader->GetCurrentModel()) {
                const auto& model = App->modelLoader->GetCurrentModel();
                ImGui::TextColored(ImVec4(0.2f, 1.0f, 0.4f, 1.0f), "[Modelo Activo] %s", model->name.c_str());
                ImGui::Text("Ruta: %s", model->filePath.c_str());
                ImGui::BulletText("Meshes:   %zu", model->meshes.size());
                ImGui::BulletText("Vertices: %zu", model->totalVertices);
                ImGui::BulletText("Faces:    %zu", model->totalFaces);
                ImGui::BulletText("Indices:  %zu", model->totalIndices);
            } else {
                ImGui::TextDisabled("(Ningun modelo 3D cargado)");
            }

            ImGui::Spacing();
            if (App->modelLoader) {
                bool flip = App->modelLoader->GetFlipUVs();
                if (ImGui::Checkbox("Invertir Coordenadas UV / V (Flip UVs)", &flip)) {
                    App->modelLoader->SetFlipUVs(flip);
                }
            }

            if (ImGui::Button("Cargar test_cube.obj de prueba")) {
                if (App->modelLoader) {
                    App->modelLoader->LoadModel("Assets/test_cube.obj");
                }
            }
        }
    }

    ImGui::End();
}

void ModuleEditor::RenderHardwarePanel() {
    ImGui::Begin("Hardware & Driver Info", &showHardware);

    if (App->render) {
        ImGui::TextColored(ImVec4(0.4f, 0.8f, 1.0f, 1.0f), "GPU Information");
        ImGui::Separator();
        ImGui::Text("Vendor:   %s", App->render->glVendor.c_str());
        ImGui::Text("Renderer: %s", App->render->glRenderer.c_str());
        ImGui::Text("Version:  %s", App->render->glVersion.c_str());
        ImGui::Text("GLSL:     %s", App->render->glslVersion.c_str());

        ImGui::Spacing();
        ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.2f, 1.0f), "Third-Party Libraries");
        ImGui::Separator();
        ImGui::Text("Assimp (3D):   %s", (App->modelLoader ? App->modelLoader->GetAssimpVersion().c_str() : "N/A"));
        ImGui::Text("DevIL (Image): %s", (App->modelLoader ? App->modelLoader->GetDevILVersion().c_str() : "N/A"));
        ImGui::Text("SDL Version:   3.4.x");
        ImGui::Text("OpenGL Loader: GLAD (Core 4.6)");

        ImGui::Spacing();
        ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.2f, 1.0f), "Performance");
        ImGui::Separator();
        ImGuiIO& io = ImGui::GetIO();
        ImGui::Text("Application FPS: %.1f FPS", io.Framerate);
        ImGui::Text("Frame Time:      %.3f ms", 1000.0f / (io.Framerate > 0.0f ? io.Framerate : 1.0f));

        if (App->camera) {
            ImGui::Spacing();
            ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.2f, 1.0f), "Camera Transform");
            ImGui::Separator();
            ImGui::Text("Position: (%.2f, %.2f, %.2f)", App->camera->position.x, App->camera->position.y, App->camera->position.z);
            ImGui::Text("Target:   (%.2f, %.2f, %.2f)", App->camera->target.x, App->camera->target.y, App->camera->target.z);
            ImGui::Text("Distance: %.2f | FOV: %.1f deg", App->camera->distance, App->camera->fov);
        }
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

    auto logs = Logger::Get().GetLogs();
    for (const auto& msg : logs) {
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
    LOG("Cleaning up Dear ImGui");
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    return true;
}
