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
#include "Scene/ComponentMesh.h"
#include <functional>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_opengl3.h>
#include <glad/glad.h>
#include <imgui_internal.h>
#include <SDL3/SDL.h>
#include <filesystem>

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
    colors[ImGuiCol_Header]                = ImVec4(0.20f, 0.23f, 0.32f, 1.00f);
    colors[ImGuiCol_HeaderHovered]         = ImVec4(0.28f, 0.33f, 0.45f, 1.00f);
    colors[ImGuiCol_HeaderActive]          = ImVec4(0.35f, 0.42f, 0.56f, 1.00f);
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
    colors[ImGuiCol_TextSelectedBg]        = ImVec4(0.24f, 0.42f, 0.72f, 0.50f);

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
    if (showSettings)  RenderSettingsPanel();
    if (showHardware)  RenderHardwarePanel();
    if (showInspector) RenderInspectorPanel();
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
            ImGuiID dockRight = ImGui::DockBuilderSplitNode(dockMain, ImGuiDir_Right, 0.30f, nullptr, &dockMain);

            ImGui::DockBuilderDockWindow("Scene Viewport", dockMain);
            ImGui::DockBuilderDockWindow("Primitive Inspector", dockRight);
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
            ImGui::MenuItem("OpenGL & Render Settings", nullptr, &showSettings);
            ImGui::MenuItem("Hardware & Driver Info", nullptr, &showHardware);
            ImGui::MenuItem("Primitive Inspector", nullptr, &showInspector);
            ImGui::MenuItem("Console Log", nullptr, &showConsole);
            ImGui::Separator();
            if (ImGui::MenuItem("Reset Layout")) {
                needLayoutReset = true;
                showViewport = true;
                showSettings = true;
                showHardware = true;
                showInspector = true;
                showConsole = true;
            }
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Camera")) {
            if (ImGui::MenuItem("Reset Camera")) {
                if (App->camera) App->camera->Reset();
            }
            ImGui::EndMenu();
        }

        ImGui::EndMenuBar();
    }

    ImGui::End();
}

void ModuleEditor::RenderViewportPanel() {
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::SetNextWindowSize(ImVec2(800, 600), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSizeConstraints(ImVec2(128, 128), ImVec2(FLT_MAX, FLT_MAX));
    ImGui::Begin("Scene Viewport", &showViewport);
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

        // Camera interaction on viewport (handled in ModuleCamera::Update)
        bool hovered = ImGui::IsItemHovered();
        if (App->camera) {
            App->camera->SetViewportHovered(hovered);
        }

        // Tecla F directa cuando el cursor está sobre el Viewport o la ventana tiene el foco
        if ((hovered || ImGui::IsWindowFocused()) && ImGui::IsKeyPressed(ImGuiKey_F, false) && !ImGui::GetIO().WantTextInput) {
            if (App->camera) {
                App->camera->FocusOnSelected(true);
            }
        }
    }

    ImGui::End();
}

void ModuleEditor::RenderSettingsPanel() {
    ImGui::Begin("OpenGL & Render Settings", &showSettings);

    if (App->render) {
        ImGui::TextColored(ImVec4(0.3f, 0.8f, 1.0f, 1.0f), "OpenGL State Control");
        ImGui::Separator();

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
        ImGui::TextColored(ImVec4(0.3f, 0.8f, 1.0f, 1.0f), "Rasterization Mode");
        ImGui::Separator();

        ImGui::Checkbox("Wireframe Mode (glPolygonMode)", &App->render->wireframe);
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Switches between GL_FILL (solid faces) and GL_LINE (wireframe edges).");
        }

        ImGui::Spacing();
        ImGui::TextColored(ImVec4(0.3f, 0.8f, 1.0f, 1.0f), "Background Color");
        ImGui::Separator();

        ImGui::ColorEdit4("Clear Color", &App->render->clearColor.x);
    }

    ImGui::End();
}

void ModuleEditor::RenderHardwarePanel() {
    ImGui::Begin("Hardware & Driver Info", &showHardware);

    if (App->render) {
        ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.2f, 1.0f), "GPU Hardware & Driver");
        ImGui::Separator();
        ImGui::Text("GPU Vendor:    %s", App->render->glVendor.c_str());
        ImGui::Text("GPU Renderer:  %s", App->render->glRenderer.c_str());
        ImGui::Text("GL Version:    %s", App->render->glVersion.c_str());
        ImGui::Text("GLSL Version:  %s", App->render->glslVersion.c_str());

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

void ModuleEditor::RenderInspectorPanel() {
    ImGui::Begin("Primitive Inspector", &showInspector);

    if (App->render && ImGui::BeginTabBar("InspectorTabBar", ImGuiTabBarFlags_None)) {
        // ================= TAB 1: MODEL TRANSFORM =================
        if (ImGui::BeginTabItem("Transform")) {
            ImGui::Spacing();
            ImGui::TextColored(ImVec4(0.4f, 1.0f, 0.4f, 1.0f), "Escena y Transformacion del Modelo");
            ImGui::Separator();

            ImGui::Checkbox("Mostrar Cuadricula 3D (Grid Floor)", &App->render->showGrid);

            ImGui::Spacing();
            ImGui::TextColored(ImVec4(0.4f, 1.0f, 0.4f, 1.0f), "Model Transform (GLM)");
            ImGui::Separator();

            ImGui::DragFloat3("Position", &App->render->modelPosition.x, 0.05f);
            ImGui::DragFloat3("Rotation (X, Y, Z)", &App->render->modelRotation.x, 1.0f, -360.0f, 360.0f);
            ImGui::DragFloat3("Scale", &App->render->modelScale.x, 0.05f, 0.01f, 10.0f);

            if (ImGui::Button("Reset Transform")) {
                App->render->modelPosition = glm::vec3(0.0f);
                App->render->modelRotation = glm::vec3(0.0f);
                App->render->modelScale = glm::vec3(1.0f);
            }

            ImGui::Spacing();
            ImGui::TextColored(ImVec4(0.4f, 1.0f, 0.4f, 1.0f), "Auto-Rotation");
            ImGui::Separator();

            ImGui::Checkbox("Auto-Rotate Model", &App->render->autoRotate);
            if (App->render->autoRotate) {
                ImGui::SliderFloat("Speed", &App->render->rotationSpeed, 5.0f, 180.0f, "%.1f deg/s");
                ImGui::DragFloat3("Rotate Axis (X, Y, Z)", &App->render->autoRotateAxis.x, 0.1f, -1.0f, 1.0f);
                if (ImGui::Button("Axis: X (Pitch)")) App->render->autoRotateAxis = glm::vec3(1.0f, 0.0f, 0.0f);
                ImGui::SameLine();
                if (ImGui::Button("Axis: Y (Yaw)")) App->render->autoRotateAxis = glm::vec3(0.0f, 1.0f, 0.0f);
                ImGui::SameLine();
                if (ImGui::Button("Axis: Z (Roll)")) App->render->autoRotateAxis = glm::vec3(0.0f, 0.0f, 1.0f);
                ImGui::SameLine();
                if (ImGui::Button("Axis: X+Y (Diag)")) App->render->autoRotateAxis = glm::vec3(1.0f, 1.0f, 0.0f);
            }

            ImGui::EndTabItem();
        }

        // ================= TAB 2: ASSIMP 3D MODEL LOADER =================
        if (ImGui::BeginTabItem("Assimp Model")) {
            ImGui::Spacing();
            ImGui::TextColored(ImVec4(0.35f, 0.75f, 1.0f, 1.0f), "Assimp Model Importer");
            ImGui::Separator();

            if (App->modelLoader && App->modelLoader->GetCurrentModel()) {
                const auto& model = App->modelLoader->GetCurrentModel();
                ImGui::TextColored(ImVec4(0.2f, 1.0f, 0.4f, 1.0f), "[Modelo Activo] %s", model->name.c_str());
                ImGui::Text("Ruta: %s", model->filePath.c_str());

                ImGui::Separator();
                ImGui::BulletText("Meshes:   %zu", model->meshes.size());
                ImGui::BulletText("Vertices: %zu", model->totalVertices);
                ImGui::BulletText("Faces:    %zu", model->totalFaces);
                ImGui::BulletText("Indices:  %zu", model->totalIndices);

                ImGui::Spacing();
                if (ImGui::TreeNodeEx("Model & Scene Hierarchy", ImGuiTreeNodeFlags_DefaultOpen)) {
                    std::function<void(GameObject*)> drawNode = [&](GameObject* go) {
                        if (!go) return;
                        bool isSelected = (App->GetSelectedGameObject() == go);
                        ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;
                        if (isSelected) flags |= ImGuiTreeNodeFlags_Selected;
                        if (go->GetChildren().empty()) flags |= ImGuiTreeNodeFlags_Leaf;

                        bool nodeOpen = ImGui::TreeNodeEx(go->GetName().c_str(), flags);
                        if (ImGui::IsItemClicked()) {
                            App->SetSelectedGameObject(go);
                        }
                        if (nodeOpen) {
                            for (const auto& child : go->GetChildren()) {
                                drawNode(child.get());
                            }
                            ImGui::TreePop();
                        }
                    };

                    if (model->modelGameObject) {
                        drawNode(model->modelGameObject);
                    } else if (App->GetRootGameObject()) {
                        for (const auto& child : App->GetRootGameObject()->GetChildren()) {
                            drawNode(child.get());
                        }
                    }
                    ImGui::TreePop();
                }

                ImGui::Spacing();
                if (App->GetSelectedGameObject()) {
                    ImGui::TextColored(ImVec4(0.4f, 0.8f, 1.0f, 1.0f), "[Seleccionado] %s", App->GetSelectedGameObject()->GetName().c_str());
                    if (ImGui::Button("Enfocar Objeto Seleccionado [Tecla F]")) {
                        if (App->camera) App->camera->FocusOnSelected(true);
                    }
                } else {
                    if (ImGui::Button("Enfocar Modelo Completo [Tecla F]")) {
                        if (App->camera) App->camera->FocusOnSelected(true);
                    }
                }

                ImGui::Spacing();
                ImGui::Separator();
                ImGui::TextColored(ImVec4(1.0f, 0.4f, 1.0f, 1.0f), "Visualizador de Normales (Tarea 2.6):");
                static bool allVertexNormals = false;
                static bool allFaceNormals = false;
                static float normalLength = 0.15f;

                auto updateAllMeshNormals = [&](GameObject* go) {
                    if (!go) return;
                    std::function<void(GameObject*)> recurse = [&](GameObject* obj) {
                        if (auto* meshComp = obj->GetComponent<ComponentMesh>()) {
                            meshComp->showVertexNormals = allVertexNormals;
                            meshComp->showFaceNormals = allFaceNormals;
                            meshComp->normalLineLength = normalLength;
                        }
                        for (const auto& ch : obj->GetChildren()) recurse(ch.get());
                    };
                    recurse(go);
                };

                if (ImGui::Checkbox("Mostrar Normales de Vertice (Magenta)", &allVertexNormals)) {
                    updateAllMeshNormals(App->GetRootGameObject());
                }
                if (ImGui::Checkbox("Mostrar Normales de Cara (Cyan)", &allFaceNormals)) {
                    updateAllMeshNormals(App->GetRootGameObject());
                }
                if (ImGui::SliderFloat("Longitud Normales", &normalLength, 0.01f, 1.0f, "%.2f")) {
                    updateAllMeshNormals(App->GetRootGameObject());
                }
            } else {
                ImGui::TextDisabled("(Ningun modelo 3D cargado)");
                ImGui::Spacing();
                ImGui::TextWrapped("Tip: Arrastra y suelta (Drag & Drop) cualquier archivo .FBX u .OBJ directamente dentro de la ventana para cargarlo.");
            }

            ImGui::Spacing();
            if (App->modelLoader) {
                bool flip = App->modelLoader->GetFlipUVs();
                if (ImGui::Checkbox("Invertir Coordenadas UV / V (Flip UVs)", &flip)) {
                    App->modelLoader->SetFlipUVs(flip);
                }
            }

            ImGui::Spacing();
            if (ImGui::Button("Cargar test_cube.obj de prueba")) {
                if (App->modelLoader) {
                    App->modelLoader->LoadModel("Assets/test_cube.obj");
                }
            }

            ImGui::EndTabItem();
        }

        // ================= TAB 3: TEXTURE & MATERIAL (DEVIL) =================
        if (ImGui::BeginTabItem("Texture & Material")) {
            ImGui::Spacing();
            ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.3f, 1.0f), "Componente Textura");
            ImGui::Separator();

            // Toggle Textures globally
            ImGui::Checkbox("Habilitar Texturas en la Escena", &App->render->textureEnabled);



            ImGui::Spacing();
            ImGui::TextColored(ImVec4(0.35f, 0.75f, 1.0f, 1.0f), "Modo de Textura:");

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

            // Quick toggle button for checkerboard (Requisito PDF)
            if (ImGui::Button("Activar Textura de Damero (Checkerboard)")) {
                App->render->textureMode = ModuleRender::TextureMode::Checkerboard;
                App->render->textureEnabled = true;
            }

            if (App->modelLoader) {
                bool flip = App->modelLoader->GetFlipUVs();
                if (ImGui::Checkbox("Invertir Coordenadas UV / V del Modelo (Flip UVs)", &flip)) {
                    App->modelLoader->SetFlipUVs(flip);
                }
            }

            ImGui::Spacing();
            ImGui::TextColored(ImVec4(0.35f, 0.75f, 1.0f, 1.0f), "Informacion de la Textura (Componente):");
            ImGui::Separator();

            // Determine texture to preview
            std::shared_ptr<Texture> previewTex = nullptr;
            if (App->render->textureMode == ModuleRender::TextureMode::Checkerboard) {
                previewTex = TextureLoader::GetCheckerboardTexture();
            } else if (App->render->activeTexture && App->render->activeTexture->IsValid()) {
                previewTex = App->render->activeTexture;
            }

            if (previewTex && previewTex->IsValid()) {
                ImGui::BulletText("Path:       %s", previewTex->GetPath().c_str());
                ImGui::BulletText("Tamano:     %d x %d px (%s, %d bpp)",
                                  previewTex->GetWidth(), previewTex->GetHeight(),
                                  previewTex->GetFormat().c_str(), previewTex->GetBpp());
                ImGui::BulletText("GL Tex ID:  %u", previewTex->GetID());

                ImGui::Spacing();
                ImGui::TextColored(ImVec4(0.35f, 0.75f, 1.0f, 1.0f), "Previsualizacion:");

                // Thumbnail image preview with aspect ratio preservation
                float maxThumbSize = 160.0f;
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
                ImGui::TextDisabled("(No hay textura difusa activa)");
            }

            ImGui::Spacing();
            ImGui::Separator();
            ImGui::TextColored(ImVec4(0.6f, 0.6f, 0.6f, 1.0f), "Como aplicar una textura:");
            ImGui::TextWrapped("Arrastra y suelta (Drag & Drop) cualquier archivo .PNG, .DDS o .TGA directamente sobre la ventana para aplicarlo.");

            ImGui::EndTabItem();
        }

        // ================= TAB 4: RENDER & SHADING SETTINGS =================
        if (ImGui::BeginTabItem("Settings")) {
            ImGui::Spacing();
            ImGui::TextColored(ImVec4(0.3f, 0.8f, 1.0f, 1.0f), "OpenGL State Control");
            ImGui::Separator();

            ImGui::Checkbox("GL_DEPTH_TEST", &App->render->depthTest);
            ImGui::Checkbox("GL_CULL_FACE", &App->render->cullFace);
            if (App->render->cullFace) {
                ImGui::Indent();
                ImGui::RadioButton("Cull Back Face (GL_BACK)", (int*)&App->render->cullBack, 1);
                ImGui::RadioButton("Cull Front Face (GL_FRONT)", (int*)&App->render->cullBack, 0);
                ImGui::Unindent();
            }

            ImGui::Spacing();
            ImGui::TextColored(ImVec4(0.3f, 0.8f, 1.0f, 1.0f), "Rasterization & Color");
            ImGui::Separator();

            ImGui::Checkbox("Wireframe Mode (glPolygonMode)", &App->render->wireframe);
            ImGui::ColorEdit4("Clear Color", &App->render->clearColor.x);

            ImGui::EndTabItem();
        }

        ImGui::EndTabBar();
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
