#include "ModuleRender.h"
#include "Core/Application.h"
#include "ModuleWindow.h"
#include "ModuleCamera.h"
#include "ModuleModelLoader.h"
#include "Renderer/PrimitiveLibrary.h"
#include "Renderer/Texture.h"
#include "Renderer/TextureLoader.h"
#include "Scene/ComponentMesh.h"
#include "Scene/ComponentTexture.h"
#include "Scene/ComponentTransform.h"
#include "Scene/GameObject.h"
#include <glad/glad.h>
#include <glm/gtc/matrix_transform.hpp>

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

void ModuleRender::InitPrimitives() {
    LOG("Generating 3D Primitive Library (Grid, Cube, Sphere, Pyramid, Cylinder)...");
    gridMesh        = PrimitiveLibrary::CreateGrid(25, 1.0f);
    cubeIndexedMesh = PrimitiveLibrary::CreateCubeIndexed(1.5f);
    cubeArraysMesh  = PrimitiveLibrary::CreateCubeArrays(1.5f);
    sphereMesh      = PrimitiveLibrary::CreateSphere(1.0f, 32, 32);
    pyramidMesh     = PrimitiveLibrary::CreatePyramid(1.5f, 1.8f);
    cylinderMesh    = PrimitiveLibrary::CreateCylinder(0.8f, 1.8f, 32);
    LOG("Primitive Library initialized successfully.");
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

void ModuleRender::RenderScene() {
    if (!framebuffer) return;

    framebuffer->Bind();

    // Configure OpenGL States
    if (depthTest) {
        glEnable(GL_DEPTH_TEST);
    } else {
        glDisable(GL_DEPTH_TEST);
    }

    if (cullFace) {
        glEnable(GL_CULL_FACE);
        glCullFace(cullBack ? GL_BACK : GL_FRONT);
    } else {
        glDisable(GL_CULL_FACE);
    }

    glClearColor(clearColor.r, clearColor.g, clearColor.b, clearColor.a);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glm::mat4 view = App->camera ? App->camera->GetViewMatrix() : glm::mat4(1.0f);
    glm::mat4 projection = App->camera ? App->camera->GetProjectionMatrix() : glm::mat4(1.0f);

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

    auto applyTextureFor = [&](TextureTarget target) {
        bool shouldTexture = textureEnabled && hasValidTexture &&
            (textureTarget == TextureTarget::AllObjects || textureTarget == target);
        defaultShader->SetBool("useTexture", shouldTexture);
    };

    // 3. Draw Primitives
    glm::mat4 model = glm::mat4(1.0f);
    model = glm::translate(model, modelPosition);
    model = glm::rotate(model, glm::radians(modelRotation.x), glm::vec3(1.0f, 0.0f, 0.0f));
    model = glm::rotate(model, glm::radians(modelRotation.y), glm::vec3(0.0f, 1.0f, 0.0f));
    model = glm::rotate(model, glm::radians(modelRotation.z), glm::vec3(0.0f, 0.0f, 1.0f));
    model = glm::scale(model, modelScale);

    if (selectedPrimitive == PrimitiveType::AllPrimitives) {
        // Draw showcase scene with all primitives on the grid
        auto drawObject = [&](const std::shared_ptr<Mesh>& mesh, const glm::vec3& pos, const glm::vec3& rot, const glm::vec3& scl, TextureTarget target, bool useArrays = false) {
            glm::mat4 m = glm::mat4(1.0f);
            m = glm::translate(m, pos);
            m = glm::rotate(m, glm::radians(rot.x), glm::vec3(1.0f, 0.0f, 0.0f));
            m = glm::rotate(m, glm::radians(rot.y), glm::vec3(0.0f, 1.0f, 0.0f));
            m = glm::rotate(m, glm::radians(rot.z), glm::vec3(0.0f, 0.0f, 1.0f));
            m = glm::scale(m, scl);
            defaultShader->SetMat4("model_matrix", m);
            applyTextureFor(target);
            if (useArrays) mesh->DrawArrays();
            else mesh->Draw();
        };

        // Red Cube (Arrays)
        if (cubeArraysMesh) {
            drawObject(cubeArraysMesh, glm::vec3(-3.0f, 0.75f, 0.0f) + modelPosition, modelRotation, modelScale, TextureTarget::CubeArrays, true);
        }
        // Cube (Indexed)
        if (cubeIndexedMesh) {
            drawObject(cubeIndexedMesh, glm::vec3(0.0f, 0.75f, 0.0f) + modelPosition, modelRotation, modelScale, TextureTarget::CubeIndexed);
        }
        // Sphere
        if (sphereMesh) {
            drawObject(sphereMesh, glm::vec3(3.0f, 1.0f, 0.0f) + modelPosition, modelRotation, modelScale, TextureTarget::Sphere);
        }
        // Pyramid
        if (pyramidMesh) {
            drawObject(pyramidMesh, glm::vec3(-2.0f, 0.9f, -3.0f) + modelPosition, modelRotation, modelScale, TextureTarget::Pyramid);
        }
        // Cylinder
        if (cylinderMesh) {
            drawObject(cylinderMesh, glm::vec3(2.0f, 0.9f, -3.0f) + modelPosition, modelRotation, modelScale, TextureTarget::Cylinder);
        }

        // Also render imported model if loaded in showcase scene
        if (App->modelLoader && App->modelLoader->GetCurrentModel()) {
            glm::mat4 m = glm::mat4(1.0f);
            m = glm::translate(m, glm::vec3(0.0f, 0.0f, 2.5f) + modelPosition);
            m = glm::rotate(m, glm::radians(modelRotation.x), glm::vec3(1.0f, 0.0f, 0.0f));
            m = glm::rotate(m, glm::radians(modelRotation.y), glm::vec3(0.0f, 1.0f, 0.0f));
            m = glm::rotate(m, glm::radians(modelRotation.z), glm::vec3(0.0f, 0.0f, 1.0f));
            m = glm::scale(m, modelScale);
            defaultShader->SetMat4("model_matrix", m);
            applyTextureFor(TextureTarget::ImportedModel);
            for (const auto& mesh : App->modelLoader->GetCurrentModel()->meshes) {
                if (mesh) mesh->Draw();
            }
        }
    } else {
        // Single primitive inspection
        defaultShader->SetMat4("model_matrix", model);

        TextureTarget currentTarget = TextureTarget::AllObjects;
        switch (selectedPrimitive) {
        case PrimitiveType::CubeIndexed:   currentTarget = TextureTarget::CubeIndexed; break;
        case PrimitiveType::CubeArrays:    currentTarget = TextureTarget::CubeArrays; break;
        case PrimitiveType::Sphere:        currentTarget = TextureTarget::Sphere; break;
        case PrimitiveType::Pyramid:       currentTarget = TextureTarget::Pyramid; break;
        case PrimitiveType::Cylinder:      currentTarget = TextureTarget::Cylinder; break;
        case PrimitiveType::ImportedModel: currentTarget = TextureTarget::ImportedModel; break;
        default: break;
        }

        applyTextureFor(currentTarget);

        switch (selectedPrimitive) {
        case PrimitiveType::CubeIndexed:
            if (cubeIndexedMesh) cubeIndexedMesh->DrawElements();
            break;
        case PrimitiveType::CubeArrays:
            if (cubeArraysMesh) cubeArraysMesh->DrawArrays();
            break;
        case PrimitiveType::Sphere:
            if (sphereMesh) sphereMesh->Draw();
            break;
        case PrimitiveType::Pyramid:
            if (pyramidMesh) pyramidMesh->Draw();
            break;
        case PrimitiveType::Cylinder:
            if (cylinderMesh) cylinderMesh->Draw();
            break;
        case PrimitiveType::ImportedModel:
            // El modelo se dibuja estructurado en el Scene Graph (paso 4)
            break;

        default:
            break;
        }
    }

    // 4. Render Scene Graph (modelos importados como GameObjects, con normales)
    if (App->GetRootGameObject() && selectedPrimitive == PrimitiveType::ImportedModel) {
        glPolygonMode(GL_FRONT_AND_BACK, wireframe ? GL_LINE : GL_FILL);
        RenderSceneGraph(App->GetRootGameObject(), model);
    }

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
    LOG("Cleaning up Render Module");
    activeTexture.reset();
    cubeIndexedMesh.reset();
    cubeArraysMesh.reset();
    sphereMesh.reset();
    pyramidMesh.reset();
    cylinderMesh.reset();
    defaultShader.reset();
    framebuffer.reset();

    if (glContext) {
        SDL_GL_DestroyContext(glContext);
        glContext = nullptr;
    }
    return true;
}

// ─── Scene Graph Rendering (Task 2.5 + 2.6) ──────────────────────────────────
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
        defaultShader->SetMat4("model_matrix", worldMat);

        // Aplicar textura según modo y destino configurados
        bool shouldTexture = textureEnabled &&
            (textureTarget == TextureTarget::AllObjects || textureTarget == TextureTarget::ImportedModel) &&
            (textureMode != TextureMode::None);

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
                if (tid == 0 && activeTexture && activeTexture->IsValid()) {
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

        // Dibuja normales si algún flag está activo (2.6)
        if (meshComp->showVertexNormals || meshComp->showFaceNormals) {
            glm::mat4 view = App->camera ? App->camera->GetViewMatrix() : glm::mat4(1.0f);
            glm::mat4 proj = App->camera ? App->camera->GetProjectionMatrix() : glm::mat4(1.0f);
            meshComp->DrawNormals(worldMat, view, proj);
            // Re-activar el shader por defecto tras dibujar normales (usan su propio shader)
            defaultShader->Use();
        }

        if (tid != 0) {
            glBindTexture(GL_TEXTURE_2D, 0);
        }
    }

    for (const auto& child : go->GetChildren()) {
        RenderSceneGraph(child.get(), baseTransform);
    }
}
