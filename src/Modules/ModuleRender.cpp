#include "ModuleRender.h"
#include "Core/Application.h"
#include "ModuleWindow.h"
#include "ModuleCamera.h"
#include "ModuleModelLoader.h"
#include "Modules/ModuleScene.h"
#include "Scene/Octree.h"
#include "Renderer/PrimitiveLibrary.h"
#include "Renderer/Texture.h"
#include "Renderer/TextureLoader.h"
#include "Renderer/AABB.h"
#include "Renderer/DebugDraw.h"
#include "Scene/ComponentMesh.h"
#include "Scene/ComponentTexture.h"
#include "Scene/ComponentTransform.h"
#include "Scene/CameraComponent.h"
#include "Scene/GameObject.h"
#include <glad/glad.h>
#include <glm/gtc/matrix_transform.hpp>
#include <chrono>

ModuleRender::ModuleRender() = default;

ModuleRender::~ModuleRender() {
    CleanUp();
}

bool ModuleRender::Init() {
    LOG("Initializing OpenGL 4.6 Core with SDL3...");

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 6);

    glContext = SDL_GL_CreateContext(App->window->GetWindow());
    if (!glContext) {
        LOG("Failed to create OpenGL Context! SDL_Error: {}", SDL_GetError());
        return false;
    }

    if (!gladLoadGLLoader((GLADloadproc)SDL_GL_GetProcAddress)) {
        LOG("Failed to initialize GLAD library!");
        return false;
    }

    // Configure VSync
    SetVSync(vsync);

    // Retrieve Driver and Hardware Info
    const GLubyte* vendor = glGetString(GL_VENDOR);
    const GLubyte* renderer = glGetString(GL_RENDERER);
    const GLubyte* version = glGetString(GL_VERSION);
    const GLubyte* glsl = glGetString(GL_SHADING_LANGUAGE_VERSION);

    glVendor = vendor ? reinterpret_cast<const char*>(vendor) : "Unknown";
    glRenderer = renderer ? reinterpret_cast<const char*>(renderer) : "Unknown";
    glVersion = version ? reinterpret_cast<const char*>(version) : "Unknown";
    glslVersion = glsl ? reinterpret_cast<const char*>(glsl) : "Unknown";

    LOG("================== OPENGL DRIVER INFO ==================");
    LOG("Vendor:       {}", glVendor);
    LOG("Renderer:     {}", glRenderer);
    LOG("Version:      {}", glVersion);
    LOG("GLSL Version: {}", glslVersion);
    LOG("========================================================");

    // Initial state
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE); // Desactivado por defecto
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);

    // Create Framebuffer (FBO)
    framebuffer = std::make_unique<Framebuffer>();
    if (!framebuffer->Create(App->window->GetWidth(), App->window->GetHeight())) {
        LOG("Warning: Failed to create Scene Framebuffer!");
    }

    previewFramebuffer = std::make_unique<Framebuffer>();
    if (!previewFramebuffer->Create(320, 180)) {
        LOG("Warning: Failed to create Camera Preview Framebuffer!");
    }

    // Load Default Shader
    defaultShader = std::make_unique<Shader>();
    if (!defaultShader->LoadFromSource(Shader::GetDefaultVertexShader(), Shader::GetDefaultFragmentShader())) {
        LOG("Error: Failed to compile default shader program!");
        return false;
    }

    // Initialize 3D Geometry Library
    InitPrimitives();

    return true;
}

void ModuleRender::SetVSync(bool enable) {
    vsync = enable;
    SDL_GL_SetSwapInterval(enable ? 1 : 0);
}

void ModuleRender::InitPrimitives() {
    LOG("Generating 3D Grid floor...");
    gridMesh = PrimitiveLibrary::CreateGrid(25, 1.0f);
}

UpdateStatus ModuleRender::PreUpdate() {
    // Delta time calculation for auto-rotation
    static uint64_t lastTicks = SDL_GetTicks();
    uint64_t currentTicks = SDL_GetTicks();
    float dt = (currentTicks - lastTicks) / 1000.0f;
    lastTicks = currentTicks;

    if (autoRotate) {
        float angleDelta = rotationSpeed * dt;
        if (autoRotateAxis.x != 0.0f) modelRotation.x += autoRotateAxis.x * angleDelta;
        if (autoRotateAxis.y != 0.0f) modelRotation.y += autoRotateAxis.y * angleDelta;
        if (autoRotateAxis.z != 0.0f) modelRotation.z += autoRotateAxis.z * angleDelta;

        if (modelRotation.x > 360.0f) modelRotation.x -= 360.0f;
        if (modelRotation.y > 360.0f) modelRotation.y -= 360.0f;
        if (modelRotation.z > 360.0f) modelRotation.z -= 360.0f;
    }

    // Scene rendering moved to Update() so it happens after FBO resize
    return UPDATE_CONTINUE;
}

CameraComponent* ModuleRender::ResolveCullingCamera() {
    auto isValidCam = [](CameraComponent* cam) -> bool {
        return cam && cam->IsActive() && cam->GetOwner() && cam->GetOwner()->IsActiveInHierarchy();
    };

    if (activeCamera && isValidCam(activeCamera)) {
        return activeCamera;
    }

    if (!cullWithSceneCamera) {
        return nullptr;
    }

    if (cullingCamera && !isValidCam(cullingCamera)) {
        cullingCamera = nullptr;
    }

    if (!cullingCamera && App && App->scene) {
        auto cams = App->scene->GetAllCameras();
        for (CameraComponent* cam : cams) {
            if (isValidCam(cam)) {
                cullingCamera = cam;
                break;
            }
        }
    }

    return cullingCamera;
}

void ModuleRender::RenderScene() {
    if (!framebuffer) return;

    // Validate active camera
    if (activeCamera) {
        if (!activeCamera->IsActive() || !activeCamera->GetOwner() || !activeCamera->GetOwner()->IsActiveInHierarchy()) {
            activeCamera = nullptr;
        }
    }
    if (cullingCamera) {
        if (!cullingCamera->IsActive() || !cullingCamera->GetOwner() || !cullingCamera->GetOwner()->IsActiveInHierarchy()) {
            cullingCamera = nullptr;
        }
    }

    framebuffer->Bind();

    // Configure OpenGL States
    // Depth testing enabled for 3D render pass
    glEnable(GL_DEPTH_TEST);

    if (cullFace) {
        glEnable(GL_CULL_FACE);
        glCullFace(cullBack ? GL_BACK : GL_FRONT);
    } else {
        glDisable(GL_CULL_FACE);
    }

    glClearColor(clearColor.r, clearColor.g, clearColor.b, clearColor.a);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glm::mat4 view = glm::mat4(1.0f);
    glm::mat4 projection = glm::mat4(1.0f);

    if (activeCamera) {
        if (activeCamera->IsMatchingViewportAspectRatio()) {
            activeCamera->SetAspectRatio(static_cast<float>(framebuffer->GetWidth()) / static_cast<float>(framebuffer->GetHeight()));
        }
        view = activeCamera->GetViewMatrix();
        projection = activeCamera->GetProjectionMatrix();
    } else {
        view = App->camera ? App->camera->GetViewMatrix() : glm::mat4(1.0f);
        projection = App->camera ? App->camera->GetProjectionMatrix() : glm::mat4(1.0f);
    }

    currentViewMatrix = view;
    currentProjectionMatrix = projection;

    defaultShader->Use();
    defaultShader->SetMat4("view", view);
    defaultShader->SetMat4("projection", projection);
    defaultShader->SetBool("useVertexColor", true);

    // 1. Draw 3D Grid floor (untextured)
    defaultShader->SetBool("useTexture", false);
    if (showGrid && gridMesh) {
        glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
        defaultShader->SetMat4("model_matrix", glm::mat4(1.0f));
        gridMesh->DrawLines();
    }

    // 2. Set Polygon Mode for Primitives
    glPolygonMode(GL_FRONT_AND_BACK, wireframe ? GL_LINE : GL_FILL);

    // Bind texture if enabled
    std::shared_ptr<Texture> texToBind = nullptr;
    if (textureEnabled) {
        if (textureMode == TextureMode::Checkerboard) {
            texToBind = TextureLoader::GetCheckerboardTexture();
        } else if (textureMode == TextureMode::DiffuseTexture && activeTexture && activeTexture->IsValid()) {
            texToBind = activeTexture;
        }
    }

    bool hasValidTexture = (texToBind && texToBind->IsValid());
    if (hasValidTexture) {
        texToBind->Bind(0);
        defaultShader->SetInt("diffuseTexture", 0);
    }

    // 3. Matriz de transformación del modelo 3D (Posición, Rotación, Escala)
    glm::mat4 model = glm::mat4(1.0f);
    model = glm::translate(model, modelPosition);
    model = glm::rotate(model, glm::radians(modelRotation.x), glm::vec3(1.0f, 0.0f, 0.0f));
    model = glm::rotate(model, glm::radians(modelRotation.y), glm::vec3(0.0f, 1.0f, 0.0f));
    model = glm::rotate(model, glm::radians(modelRotation.z), glm::vec3(0.0f, 0.0f, 1.0f));
    model = glm::scale(model, modelScale);

    // ─── Frustum Culling Setup ───────────────────────────────────────────────
    CameraComponent* resolvedCullCam = ResolveCullingCamera();
    if (resolvedCullCam && resolvedCullCam != activeCamera && resolvedCullCam->IsMatchingViewportAspectRatio() && framebuffer && framebuffer->GetHeight() > 0) {
        resolvedCullCam->SetAspectRatio(static_cast<float>(framebuffer->GetWidth()) / static_cast<float>(framebuffer->GetHeight()));
    }
    Frustum cameraFrustum = resolvedCullCam
        ? resolvedCullCam->GetFrustum()
        : Frustum(projection * view);
    if (freezeFrustum) {
        if (!hasFrozenFrustum) {
            frozenFrustum = cameraFrustum;
            hasFrozenFrustum = true;
        }
        activeFrustum = frozenFrustum;
    } else {
        hasFrozenFrustum = false;
        activeFrustum = cameraFrustum;
    }

    totalMeshes = 0;
    renderedMeshes = 0;
    culledMeshes = 0;
    frustumNodeTests = 0;
    frustumObjectTests = 0;
    frustumTotalTests = 0;

    visibleGameObjects.clear();
    usingOctreeForCulling = false;

    const auto cullStartTime = std::chrono::high_resolution_clock::now();

    // Use Octree acceleration structure for Frustum Culling when enabled
    if (frustumCulling && useOctree && App->scene && App->scene->useOctree &&
        App->scene->GetOctree() && !App->scene->GetOctree()->IsEmpty() && App->scene->GetOctree()->GetObjectCount() > 0) {
        std::vector<GameObject*> visibleList;
        OctreeQueryStats fStats;
        App->scene->GetOctree()->QueryFrustum(activeFrustum, visibleList, &fStats);
        visibleGameObjects.insert(visibleList.begin(), visibleList.end());
        frustumNodeTests = fStats.nodeTests;
        frustumObjectTests = fStats.objectTests;
        usingOctreeForCulling = true;
    }

    // 4. Render Scene Graph: Únicamente el modelo 3D importado con sus mallas, texturas y normales
    if (App->GetRootGameObject()) {
        glPolygonMode(GL_FRONT_AND_BACK, wireframe ? GL_LINE : GL_FILL);
        RenderSceneGraph(App->GetRootGameObject(), model);
    }

    const auto cullEndTime = std::chrono::high_resolution_clock::now();
    frustumCullingTimeMs = std::chrono::duration<float, std::milli>(cullEndTime - cullStartTime).count();
    frustumTotalTests = frustumNodeTests + frustumObjectTests;
    cullingPercentage = (totalMeshes > 0) ? (static_cast<float>(culledMeshes) / static_cast<float>(totalMeshes) * 100.0f) : 0.0f;

    // 5. Render Octree debug wireframe if enabled
    if (App->scene && App->scene->showOctree && App->scene->GetOctree()) {
        DebugDraw::DrawOctree(App->scene->GetOctree(), DebugDraw::octreeDrawMode, DebugDraw::octreeColorByDepth, App->scene->octreeColor);
    }

    // 5b. Render Raycast Picking debug line if enabled
    if (App->scene && (App->scene->showDebugRay || DebugDraw::showRaycastLines)) {
        App->scene->DrawDebugRay(currentViewMatrix, currentProjectionMatrix);
    }

    // 6. Render Frustum culling wireframe edges (Frozen or Active)
    if (freezeFrustum && showFrozenFrustum && hasFrozenFrustum) {
        DebugDraw::DrawFrustum(frozenFrustum, DebugDraw::frustumColor);
    } else if (DebugDraw::showFrustumCullingEdges && frustumCulling) {
        DebugDraw::DrawFrustum(activeFrustum, DebugDraw::frustumColor);
    }

    // 7. Render Selected GameObject AABB if enabled
    if (DebugDraw::showSelectedAABB && App->GetSelectedGameObject()) {
        AABB selAABB = App->GetSelectedGameObject()->GetGlobalAABB();
        if (selAABB.IsValid()) {
            DebugDraw::DrawBox(selAABB, DebugDraw::selectedAABBColor);
        }
    }

    // 8. Render all buffered debug draw lines to the framebuffer
    DebugDraw::Render(currentViewMatrix, currentProjectionMatrix);

    defaultShader->Unuse();

    if (texToBind) {
        texToBind->Unbind();
    }

    // Reset wireframe for ImGui rendering
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

    framebuffer->Unbind();
}

UpdateStatus ModuleRender::Update() {
    // Render the 3D scene into the FBO (after editor has resized it if needed)
    RenderScene();
    return UPDATE_CONTINUE;
}

UpdateStatus ModuleRender::PostUpdate() {
    // SwapWindow is handled by ModuleEditor::PostUpdate after ImGui renders
    return UPDATE_CONTINUE;
}

bool ModuleRender::CleanUp() {
    if (isCleanedUp) return true;
    isCleanedUp = true;

    LOG("Cleaning up Render Module");
    activeCamera = nullptr;
    cullingCamera = nullptr;
    previewFramebuffer.reset();
    activeTexture.reset();
    gridMesh.reset();
    defaultShader.reset();
    framebuffer.reset();
    AABB::CleanUpGL();
    DebugDraw::CleanUp();

    if (glContext) {
        SDL_GL_DestroyContext(glContext);
        glContext = nullptr;
    }
    return true;
}

// ─── Scene Graph Rendering  ──────────────────────────────────
// Recorre el árbol de GameObjects y renderiza cada malla con su textura y normales.
void ModuleRender::RenderSceneGraph(GameObject* go, const glm::mat4& baseTransform) {
    if (!go || !go->IsActive()) return;

    auto* meshComp      = go->GetComponent<ComponentMesh>();
    auto* transformComp = go->GetTransform();

    glm::mat4 worldMat = baseTransform;
    if (transformComp) {
        worldMat = baseTransform * transformComp->GetGlobalMatrix();
    }

    if (meshComp && meshComp->IsActive()) {
        totalMeshes++;

        // Calculate world-space AABB for Frustum culling and visual debug
        AABB worldAABB = (baseTransform == glm::mat4(1.0f))
            ? meshComp->GetGlobalAABB()
            : meshComp->GetLocalAABB().GetTransformed(worldMat);

        // ─── Frustum Culling & Visibility Test (apoyado en Octree) ───────────
        bool isVisible = true;
        if (frustumCulling) {
            if (usingOctreeForCulling) {
                // Hierarchical Octree Frustum Culling
                if (visibleGameObjects.find(go) != visibleGameObjects.end()) {
                    isVisible = true;
                } else if (App->scene && App->scene->GetOctree() && !App->scene->GetOctree()->Contains(go)) {
                    // Dynamic / non-indexed object: test Frustum vs AABB directly
                    ++frustumObjectTests;
                    isVisible = activeFrustum.ContainsAABB(worldAABB);
                } else {
                    // Object was indexed in the Octree and discarded by Octree spatial query
                    isVisible = false;
                }
            } else {
                // Direct Frustum vs AABB intersection test
                ++frustumObjectTests;
                isVisible = activeFrustum.ContainsAABB(worldAABB);
            }
        }

        // Render mesh ONLY if visible inside the Frustum
        if (isVisible) {
            renderedMeshes++;

            defaultShader->SetMat4("model_matrix", worldMat);

            // Aplicar textura según modo configurado
            bool shouldTexture = textureEnabled && (textureMode != TextureMode::None);

            GLuint tid = 0;
            if (shouldTexture) {
                if (textureMode == TextureMode::Checkerboard) {
                    auto checker = TextureLoader::GetCheckerboardTexture();
                    if (checker && checker->IsValid()) tid = checker->GetID();
                } else {
                    auto* texComp = go->GetComponent<ComponentTexture>();
                    if (texComp) {
                        tid = texComp->GetActiveTextureID();
                    }
                    if (tid == 0 && go->GetParent()) {
                        auto* parentTex = go->GetParent()->GetComponent<ComponentTexture>();
                        if (parentTex) tid = parentTex->GetActiveTextureID();
                    }
                    // Textura global solo para objetos sin componente Texture propio: una malla
                    // importada sin material debe verse sin textura, no con la de otro modelo
                    if (tid == 0 && !texComp && activeTexture && activeTexture->IsValid()) {
                        tid = activeTexture->GetID();
                    }
                }
            }

            if (tid != 0) {
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, tid);
                defaultShader->SetInt("diffuseTexture", 0);
                defaultShader->SetBool("useTexture", true);
            } else {
                defaultShader->SetBool("useTexture", false);
            }

            meshComp->Draw();

            // Dibuja normales si algún flag está activo 
            if (meshComp->showVertexNormals || meshComp->showFaceNormals) {
                meshComp->DrawNormals(worldMat, currentViewMatrix, currentProjectionMatrix);
                // Re-activar el shader por defecto tras dibujar normales (usan su propio shader)
                defaultShader->Use();
            }

            if (tid != 0) {
                glBindTexture(GL_TEXTURE_2D, 0);
            }
        } else {
            // Mesh is discarded (culled) before rendering!
            culledMeshes++;
        }

        // Dibuja Bounding Volumes (AABB / OBB)
        bool shouldDrawAABB = showAllAABBs || meshComp->showAABB;
        bool shouldDrawOBB  = showAllOBBs  || meshComp->showOBB;
        if (shouldDrawAABB || shouldDrawOBB) {
            glm::vec4 aabbColor = meshComp->aabbColor;
            if (showCullingColors) {
                // Color-coding: Green if rendered, Red if culled
                aabbColor = isVisible ? glm::vec4(0.2f, 1.0f, 0.2f, 1.0f) : glm::vec4(1.0f, 0.25f, 0.25f, 0.85f);
            }

            if (shouldDrawAABB) {
                worldAABB.Draw(currentViewMatrix, currentProjectionMatrix, aabbColor);
            }
            if (shouldDrawOBB) {
                if (baseTransform == glm::mat4(1.0f)) {
                    AABB::DrawWireframe(meshComp->GetOBBCorners(), currentViewMatrix, currentProjectionMatrix, meshComp->obbColor);
                } else {
                    auto localCorners = meshComp->GetLocalAABB().GetCorners();
                    std::array<glm::vec3, 8> obbCorners{};
                    for (size_t i = 0; i < 8; ++i) {
                        obbCorners[i] = glm::vec3(worldMat * glm::vec4(localCorners[i], 1.0f));
                    }
                    AABB::DrawWireframe(obbCorners, currentViewMatrix, currentProjectionMatrix, meshComp->obbColor);
                }
            }
            defaultShader->Use();
        }
    }

    // Dibuja frustum si el GameObject contiene CameraComponent activo (excepto si estamos renderizando desde esta misma cámara)
    auto* camComp = go->GetComponent<CameraComponent>();
    if (camComp && camComp->IsActive() && camComp->showFrustum && camComp != activeCamera) {
        if (camComp->IsMatchingViewportAspectRatio() && App->camera) {
            camComp->SetAspectRatio(App->camera->GetAspectRatio());
        }
        camComp->DrawFrustum(currentViewMatrix, currentProjectionMatrix);
        defaultShader->Use();
    }

    for (const auto& child : go->GetChildren()) {
        RenderSceneGraph(child.get(), baseTransform);
    }
}

// ─── Camera Preview Rendering ─────────────────────────────────
GLuint ModuleRender::GetCameraPreviewTexture() const {
    return previewFramebuffer ? previewFramebuffer->GetTextureID() : 0;
}

int ModuleRender::GetPreviewWidth() const {
    return previewFramebuffer ? previewFramebuffer->GetWidth() : 320;
}

int ModuleRender::GetPreviewHeight() const {
    return previewFramebuffer ? previewFramebuffer->GetHeight() : 180;
}

void ModuleRender::RenderCameraPreview(CameraComponent* cam) {
    if (!cam || !previewFramebuffer) return;

    previewFramebuffer->Bind();
    glViewport(0, 0, previewFramebuffer->GetWidth(), previewFramebuffer->GetHeight());

    glEnable(GL_DEPTH_TEST);
    if (cullFace) {
        glEnable(GL_CULL_FACE);
        glCullFace(cullBack ? GL_BACK : GL_FRONT);
    } else {
        glDisable(GL_CULL_FACE);
    }

    glClearColor(clearColor.r, clearColor.g, clearColor.b, clearColor.a);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // Save previous state
    glm::mat4 prevView = currentViewMatrix;
    glm::mat4 prevProj = currentProjectionMatrix;
    CameraComponent* prevActiveCam = activeCamera;
    Frustum prevActiveFrustum = activeFrustum;
    std::unordered_set<GameObject*> prevVisibleObjects = std::move(visibleGameObjects);
    bool prevUsingOctree = usingOctreeForCulling;
    int prevTotalMeshes = totalMeshes;
    int prevRenderedMeshes = renderedMeshes;
    int prevCulledMeshes = culledMeshes;
    size_t prevNodeTests = frustumNodeTests;
    size_t prevObjTests = frustumObjectTests;

    activeCamera = cam;

    float oldAspect = cam->GetAspectRatio();
    if (cam->IsMatchingViewportAspectRatio()) {
        cam->SetAspectRatio(static_cast<float>(previewFramebuffer->GetWidth()) / static_cast<float>(previewFramebuffer->GetHeight()));
    }

    currentViewMatrix = cam->GetViewMatrix();
    currentProjectionMatrix = cam->GetProjectionMatrix();
    activeFrustum = Frustum(currentProjectionMatrix * currentViewMatrix);
    visibleGameObjects.clear();
    usingOctreeForCulling = false;
    if (frustumCulling && useOctree && App->scene && App->scene->useOctree &&
        App->scene->GetOctree() && !App->scene->GetOctree()->IsEmpty() && App->scene->GetOctree()->GetObjectCount() > 0) {
        std::vector<GameObject*> visibleList;
        App->scene->GetOctree()->QueryFrustum(activeFrustum, visibleList);
        visibleGameObjects.insert(visibleList.begin(), visibleList.end());
        usingOctreeForCulling = true;
    }

    defaultShader->Use();
    defaultShader->SetMat4("view", currentViewMatrix);
    defaultShader->SetMat4("projection", currentProjectionMatrix);
    defaultShader->SetBool("useVertexColor", true);

    defaultShader->SetBool("useTexture", false);
    if (showGrid && gridMesh) {
        glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
        defaultShader->SetMat4("model_matrix", glm::mat4(1.0f));
        gridMesh->DrawLines();
    }

    glPolygonMode(GL_FRONT_AND_BACK, wireframe ? GL_LINE : GL_FILL);

    // Bind texture if enabled
    std::shared_ptr<Texture> texToBind = nullptr;
    if (textureEnabled) {
        if (textureMode == TextureMode::Checkerboard) {
            texToBind = TextureLoader::GetCheckerboardTexture();
        } else if (textureMode == TextureMode::DiffuseTexture && activeTexture && activeTexture->IsValid()) {
            texToBind = activeTexture;
        }
    }
    if (texToBind && texToBind->IsValid()) {
        texToBind->Bind(0);
        defaultShader->SetInt("diffuseTexture", 0);
        defaultShader->SetBool("useTexture", true);
    }

    glm::mat4 model = glm::mat4(1.0f);
    model = glm::translate(model, modelPosition);
    model = glm::rotate(model, glm::radians(modelRotation.x), glm::vec3(1.0f, 0.0f, 0.0f));
    model = glm::rotate(model, glm::radians(modelRotation.y), glm::vec3(0.0f, 1.0f, 0.0f));
    model = glm::rotate(model, glm::radians(modelRotation.z), glm::vec3(0.0f, 0.0f, 1.0f));
    model = glm::scale(model, modelScale);

    if (App->GetRootGameObject()) {
        RenderSceneGraph(App->GetRootGameObject(), model);
    }

    if (App->scene && App->scene->showOctree && App->scene->GetOctree()) {
        App->scene->GetOctree()->Draw(currentViewMatrix, currentProjectionMatrix, App->scene->octreeColor);
    }

    defaultShader->Unuse();
    if (texToBind) {
        texToBind->Unbind();
    }
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

    if (cam->IsMatchingViewportAspectRatio()) {
        cam->SetAspectRatio(oldAspect);
    }

    currentViewMatrix = prevView;
    currentProjectionMatrix = prevProj;
    activeCamera = prevActiveCam;
    activeFrustum = prevActiveFrustum;
    visibleGameObjects = std::move(prevVisibleObjects);
    usingOctreeForCulling = prevUsingOctree;
    totalMeshes = prevTotalMeshes;
    renderedMeshes = prevRenderedMeshes;
    culledMeshes = prevCulledMeshes;
    frustumNodeTests = prevNodeTests;
    frustumObjectTests = prevObjTests;

    previewFramebuffer->Unbind();

    if (framebuffer) {
        glViewport(0, 0, framebuffer->GetWidth(), framebuffer->GetHeight());
    }
}
