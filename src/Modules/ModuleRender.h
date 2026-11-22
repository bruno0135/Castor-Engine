#pragma once

#include "Core/Module.h"
#include "Renderer/Framebuffer.h"
#include "Renderer/Shader.h"
#include "Renderer/Mesh.h"
#include <SDL3/SDL.h>
#include <glm/glm.hpp>
#include <memory>
#include <string>

class GameObject;

enum class PrimitiveType {
    AllPrimitives = 0,
    CubeIndexed,
    CubeArrays,
    Sphere,
    Pyramid,
    Cylinder,
    ImportedModel,
    COUNT
};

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
    glm::vec4 clearColor{0.10f, 0.10f, 0.12f, 1.0f};

    // VSync configuration
    void SetVSync(bool enable);
    bool GetVSync() const { return vsync; }

    // Driver information accessors
    const std::string& GetGLVendor() const { return glVendor; }
    const std::string& GetGLRenderer() const { return glRenderer; }
    const std::string& GetGLVersion() const { return glVersion; }
    const std::string& GetGLSLVersion() const { return glslVersion; }

    // Texture configuration
    enum class TextureMode {
        DiffuseTexture = 0,
        Checkerboard,
        None
    };

    TextureMode textureMode = TextureMode::DiffuseTexture;
    std::shared_ptr<class Texture> activeTexture = nullptr;
    bool textureEnabled = true;

    // Model transform (GLM)
    glm::vec3 modelPosition{0.0f, 0.0f, 0.0f};
    glm::vec3 modelRotation{0.0f, 0.0f, 0.0f};
    glm::vec3 modelScale{1.0f, 1.0f, 1.0f};
    bool autoRotate = false;
    glm::vec3 autoRotateAxis{1.0f, 1.0f, 0.0f};
    float rotationSpeed = 30.0f; // degrees per second

    // Scene Graph Rendering
    void RenderSceneGraph(GameObject* go, const glm::mat4& baseTransform = glm::mat4(1.0f));

private:
    void InitPrimitives();
    void RenderScene();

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
