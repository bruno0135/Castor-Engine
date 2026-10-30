#include "ModuleEditor.h"
#include "Core/Application.h"
#include "ModuleWindow.h"
#include "ModuleRender.h"
#include "ModuleCamera.h"
#include "ModuleInput.h"
#include "ModuleModelLoader.h"
#include <imgui_impl_sdl3.h>
#include <imgui_impl_opengl3.h>
#include <glad/glad.h>
#include <imgui_internal.h>
#include <SDL3/SDL.h>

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

    // Setup style
    ImGui::StyleColorsDark();

    // Custom styling for a polished modern engine look
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 5.0f;
    style.FrameRounding = 4.0f;
    style.PopupRounding = 4.0f;
    style.GrabRounding = 4.0f;
    style.TabRounding = 4.0f;
    style.FrameBorderSize = 1.0f;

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
        // If node doesn't have splits or reset was requested, build the default dock layout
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

    // Ensure valid minimum size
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

        // Camera interaction on viewport
        if (ImGui::IsItemHovered() && App->camera && App->input) {
            float wheel = App->input->GetMouseWheel();
            if (wheel != 0.0f) {
                App->camera->Zoom(wheel * 0.5f);
            }

            if (App->input->IsMouseButtonDown(1)) { // Left Click: Orbit
                glm::vec2 delta = App->input->GetMouseDelta();
                App->camera->Orbit(delta.x * 0.3f, -delta.y * 0.3f);
            } else if (App->input->IsMouseButtonDown(3)) { // Right Click: Pan
                glm::vec2 delta = App->input->GetMouseDelta();
                App->camera->Pan(delta.x, delta.y);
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

        // Depth test checkbox
        ImGui::Checkbox("GL_DEPTH_TEST", &App->render->depthTest);
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Enables depth comparisons and updates to the depth buffer.");
        }

        // Cull face checkbox & options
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

        // Wireframe toggle
        ImGui::Checkbox("Wireframe Mode (glPolygonMode)", &App->render->wireframe);
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Switches between GL_FILL (solid faces) and GL_LINE (wireframe edges).");
        }

        ImGui::Spacing();
        ImGui::TextColored(ImVec4(0.3f, 0.8f, 1.0f, 1.0f), "Background Color");
        ImGui::Separator();

        // Clear color picker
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

    if (App->render) {
        ImGui::TextColored(ImVec4(0.4f, 1.0f, 0.4f, 1.0f), "3D Geometry Library");
        ImGui::Separator();

        const char* primitiveNames[] = {
            "All Primitives (Showcase Scene)",
            "Cube (Indexed - 8 Vertices)",
            "Cube (Arrays - 36 Vertices)",
            "Sphere (UV Sphere)",
            "Pyramid (Square Base)",
            "Cylinder",
            "Imported Model (Assimp)"
        };

        int currentPrim = static_cast<int>(App->render->selectedPrimitive);
        if (ImGui::Combo("Select Shape", &currentPrim, primitiveNames, IM_ARRAYSIZE(primitiveNames))) {
            App->render->selectedPrimitive = static_cast<PrimitiveType>(currentPrim);
        }

        ImGui::Checkbox("Show 3D Grid & Axes", &App->render->showGrid);

        ImGui::Spacing();
        ImGui::TextColored(ImVec4(0.4f, 1.0f, 0.4f, 1.0f), "Model Transform (GLM)");
        ImGui::Separator();

        ImGui::DragFloat3("Position", &App->render->modelPosition.x, 0.05f);
        ImGui::DragFloat3("Rotation (X, Y, Z)", &App->render->modelRotation.x, 1.0f, -360.0f, 360.0f);
        ImGui::DragFloat3("Scale", &App->render->modelScale.x, 0.05f, 0.01f, 10.0f);

        ImGui::Spacing();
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
            if (ImGui::Button("Axis: X+Y (Diagonal)")) App->render->autoRotateAxis = glm::vec3(1.0f, 1.0f, 0.0f);
        }

        if (ImGui::Button("Reset Transform")) {
            App->render->modelPosition = glm::vec3(0.0f);
            App->render->modelRotation = glm::vec3(0.0f);
            App->render->modelScale = glm::vec3(1.0f);
        }

        ImGui::Spacing();
        ImGui::TextColored(ImVec4(0.4f, 0.8f, 1.0f, 1.0f), "Assimp 3D Model Loader");
        ImGui::Separator();

        static char modelPathBuf[260] = "Assets/BakerHouse.fbx";
        ImGui::InputText("Model File", modelPathBuf, sizeof(modelPathBuf));
        if (ImGui::Button("Load Model into Scene")) {
            if (App->modelLoader) {
                if (App->modelLoader->LoadModel(modelPathBuf)) {
                    App->render->selectedPrimitive = PrimitiveType::ImportedModel;
                }
            }
        }

        if (App->modelLoader && App->modelLoader->GetCurrentModel()) {
            const auto& model = App->modelLoader->GetCurrentModel();
            ImGui::TextColored(ImVec4(0.2f, 1.0f, 0.4f, 1.0f), "Active: %s", model->name.c_str());
            ImGui::BulletText("Meshes:   %zu", model->meshes.size());
            ImGui::BulletText("Vertices: %zu", model->totalVertices);
            ImGui::BulletText("Faces:    %zu", model->totalFaces);
            ImGui::BulletText("Indices:  %zu", model->totalIndices);

            if (ImGui::TreeNode("Model Meshes Hierarchy")) {
                for (size_t i = 0; i < model->meshes.size(); ++i) {
                    const auto& m = model->meshes[i];
                    if (m) {
                        ImGui::BulletText("[%zu] %s: %zu verts, %zu faces",
                                          i, m->GetName().c_str(), m->GetVertexCount(), m->GetFaceCount());
                    }
                }
                ImGui::TreePop();
            }
        } else {
            ImGui::TextDisabled("(No model loaded yet)");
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
