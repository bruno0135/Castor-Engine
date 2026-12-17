#pragma once

#include "Core/Module.h"
#include "Renderer/Framebuffer.h"
#include "Renderer/Shader.h"
#include "Renderer/Mesh.h"
#include "Renderer/Frustum.h"
#include <SDL3/SDL.h>
#include <glm/glm.hpp>
#include <memory>
#include <string>
#include <unordered_set>

class GameObject;

class ModuleRender : public Module {
public:
    ModuleRender();
    ~ModuleRender() override;

    bool Init() override;
    UpdateStatus PreUpdate() override;
    UpdateStatus Update() override;
    UpdateStatus PostUpdate() override;
    bool CleanUp() override;

    SDL_GLContext GetGLContext() const { return glContext; }
    Framebuffer* GetFramebuffer() const { return framebuffer.get(); }

    // Render configuration
    bool cullFace = false; // Desactivado por defecto para evitar descartar caras accidentales
    bool cullBack = true; // true = GL_BACK, false = GL_FRONT
    bool wireframe = false;
    bool showGrid = true;
    bool showAllAABBs = false; // Visualizar todos los AABB de la escena
    bool showAllOBBs  = false; // Visualizar todos los OBB de la escena
    glm::vec4 clearColor{0.10f, 0.10f, 0.12f, 1.0f};

    // Frustum Culling & Visibility configuration
    bool frustumCulling = true;           // Activar / desactivar Frustum Culling
    bool useOctree = true;                // Utilizar aceleración espacial Octree para el culling
    bool cullWithSceneCamera = true;      // Si hay cámara de escena en Editor, usar su frustum para descartar objetos fuera de rango
    bool freezeFrustum = false;           // Congelar el frustum para depuración visual
    bool showFrozenFrustum = true;        // Dibujar el frustum congelado en wireframe
    bool showCullingColors = false;       // Colorear AABBs según visibilidad (Verde = visible, Rojo = descartado)

    // Estadísticas de renderizado / descarte (Frustum Culling), solo lectura
    int GetTotalMeshes() const { return totalMeshes; }
    int GetRenderedMeshes() const { return renderedMeshes; }
    int GetCulledMeshes() const { return culledMeshes; }
    float GetCullingPercentage() const { return cullingPercentage; }
    size_t GetFrustumNodeTests() const { return frustumNodeTests; }
    size_t GetFrustumObjectTests() const { return frustumObjectTests; }
    size_t GetFrustumTotalTests() const { return frustumNodeTests + frustumObjectTests; }
    float GetFrustumCullingTimeMs() const { return frustumCullingTimeMs; }

    const Frustum& GetActiveFrustum() const { return activeFrustum; }
    const Frustum& GetFrozenFrustum() const { return frozenFrustum; }
    bool IsFrustumFrozen() const { return freezeFrustum && hasFrozenFrustum; }

    // VSync configuration
    void SetVSync(bool enable);
    bool GetVSync() const { return vsync; }

    // Driver information accessors
    const std::string& GetGLVendor() const { return glVendor; }
    const std::string& GetGLRenderer() const { return glRenderer; }
    const std::string& GetGLVersion() const { return glVersion; }
    const std::string& GetGLSLVersion() const { return glslVersion; }

    // Camera management (Editor Free Camera vs GameObject CameraComponent)
    class CameraComponent* GetActiveCamera() const { return activeCamera; }
    void SetActiveCamera(class CameraComponent* cam) { activeCamera = cam; }
    bool IsUsingEditorCamera() const { return activeCamera == nullptr; }
    void SetUseEditorCamera() { activeCamera = nullptr; }

    // Scene Camera used for Frustum Culling when viewing from Editor Free Camera
    class CameraComponent* GetCullingCamera() const { return cullingCamera; }
    void SetCullingCamera(class CameraComponent* cam) { cullingCamera = cam; }
    class CameraComponent* ResolveCullingCamera();

    // Live Camera Preview
    void RenderCameraPreview(class CameraComponent* cam);
    GLuint GetCameraPreviewTexture() const;
    int GetPreviewWidth() const;
    int GetPreviewHeight() const;

    // Texture configuration
    enum class TextureMode {
        DiffuseTexture = 0,
        Checkerboard,
        None
    };

    TextureMode textureMode = TextureMode::DiffuseTexture;
    bool textureEnabled = true;

    // Olvida las referencias a camaras de este GameObject (y sus hijos) antes de destruirlo
    void ForgetCamerasOf(GameObject* go);
    void ForgetCamera(class CameraComponent* cam);

private:
    void RenderSceneGraph(GameObject* go);
    void InitPrimitives();
    void RenderScene();

    class CameraComponent* activeCamera = nullptr;
    class CameraComponent* cullingCamera = nullptr;
    std::unique_ptr<Framebuffer> previewFramebuffer;
    glm::mat4 currentViewMatrix{1.0f};
    glm::mat4 currentProjectionMatrix{1.0f};

    Frustum activeFrustum;
    Frustum frozenFrustum;
    bool hasFrozenFrustum = false;
    std::unordered_set<GameObject*> visibleGameObjects;
    bool usingOctreeForCulling = false;

    int totalMeshes = 0;
    int renderedMeshes = 0;
    int culledMeshes = 0;
    float cullingPercentage = 0.0f;
    size_t frustumNodeTests = 0;
    size_t frustumObjectTests = 0;
    float frustumCullingTimeMs = 0.0f;

    SDL_GLContext glContext = nullptr;
    std::unique_ptr<Framebuffer> framebuffer;
    std::unique_ptr<Shader> defaultShader;

    std::shared_ptr<Mesh> gridMesh;

    // Driver strings (private, accessible via getters)
    std::string glVendor;
    std::string glRenderer;
    std::string glVersion;
    std::string glslVersion;

    bool vsync = true;
    bool isCleanedUp = false;
};
