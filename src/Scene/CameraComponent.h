#pragma once

#include "Scene/Component.h"
#include "Renderer/AABB.h"
#include "Renderer/Frustum.h"
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glad/glad.h>
#include <array>
#include <memory>

class Shader;

// ─── Camera Component ─────────────────────────────────────────────────────────
class CameraComponent : public Component {
public:
    CameraComponent(GameObject* owner);
    ~CameraComponent() override;

    // Component lifecycle
    bool Init() override;
    void Update() override;
    bool CleanUp() override;

    // --- Core Frustum Parameters ---
    float GetFOV() const { return fov; }
    void SetFOV(float fovDegrees);

    float GetNearPlane() const { return nearPlane; }
    void SetNearPlane(float nearDistance);

    float GetFarPlane() const { return farPlane; }
    void SetFarPlane(float farDistance);

    float GetAspectRatio() const { return aspectRatio; }
    void SetAspectRatio(float ratio);

    // Horizontal FOV calculation and setter
    float GetHorizontalFOV() const;
    void SetHorizontalFOV(float hfovDegrees);

    // Near & Far Plane Dimensions (Width / Height)
    float GetNearPlaneHeight() const;
    float GetNearPlaneWidth() const;
    float GetFarPlaneHeight() const;
    float GetFarPlaneWidth() const;

    // Projection Mode (Perspective vs Orthographic)
    bool IsOrthographic() const { return isOrthographic; }
    void SetOrthographic(bool orthographic);

    float GetOrthoSize() const { return orthoSize; }
    void SetOrthoSize(float size);

    // Viewport auto-synchronization
    bool IsMatchingViewportAspectRatio() const { return matchViewportAspectRatio; }
    void SetMatchViewportAspectRatio(bool match) { matchViewportAspectRatio = match; }

    // --- Matrix Calculations ---
    glm::mat4 GetViewMatrix() const;
    glm::mat4 GetProjectionMatrix() const;
    glm::mat4 GetViewProjectionMatrix() const;
    Ray CastRay(float ndcX, float ndcY) const;

    // --- Mathematical Frustum Queries & Culling ---
    void UpdateFrustum() const;
    Frustum GetFrustum() const { return Frustum(GetViewProjectionMatrix()); }
    const std::array<FrustumPlane, 6>& GetPlanes() const;
    const std::array<glm::vec3, 8>& GetCorners() const;

    // Culling intersection tests
    bool ContainsPoint(const glm::vec3& point) const;
    bool ContainsSphere(const glm::vec3& center, float radius) const;
    bool ContainsAABB(const glm::vec3& min, const glm::vec3& max) const;
    bool ContainsAABB(const AABB& aabb) const;

    // --- Frustum Gizmo / Debug Rendering ---
    bool showFrustum = true;
    glm::vec4 frustumColor{1.0f, 0.85f, 0.2f, 1.0f}; // Default warm yellow
    void DrawFrustum(const glm::mat4& view, const glm::mat4& projection) const;

private:
    void InitGLBuffers();
    void CleanGLBuffers();
    void UpdateGLBuffers(const std::array<glm::vec3, 8>& corners) const;

    // Projection parameters
    float fov = 60.0f;               // Vertical FOV in degrees
    float nearPlane = 0.1f;          // Near clipping distance
    float farPlane = 1000.0f;        // Far clipping distance
    float aspectRatio = 16.0f / 9.0f;// Aspect ratio (width / height)

    bool isOrthographic = false;     // Perspective by default
    float orthoSize = 10.0f;         // Half-height of orthographic view volume
    bool matchViewportAspectRatio = true;

    // Cached frustum representation (mutable for lazy evaluation)
    mutable bool frustumDirty = true;
    mutable std::array<FrustumPlane, 6> planes;
    mutable std::array<glm::vec3, 8> corners;
    mutable glm::mat4 cachedVP{1.0f};

    // OpenGL resources for frustum wireframe visualization
    GLuint vao = 0;
    GLuint vbo = 0;
    GLuint ebo = 0;
    static std::unique_ptr<Shader> frustumShader;
    static int shaderRefCount;
};

// Convenient alias for code style consistency
using ComponentCamera = CameraComponent;
