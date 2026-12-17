#include "Scene/CameraComponent.h"
#include "Scene/GameObject.h"
#include "Scene/ComponentTransform.h"
#include "Renderer/Shader.h"
#include "Core/Application.h"
#include "Modules/ModuleRender.h"
#include <glm/gtc/matrix_transform.hpp>
#include <cmath>
#include <algorithm>

// ─── Static Shader for Frustum Wireframe ───────────────────────────────────────
std::unique_ptr<Shader> CameraComponent::frustumShader = nullptr;
int CameraComponent::shaderRefCount = 0;

static const char* kFrustumVertSrc = R"(
#version 460 core
layout (location = 0) in vec3 aPos;

uniform mat4 u_view;
uniform mat4 u_projection;

void main() {
    gl_Position = u_projection * u_view * vec4(aPos, 1.0);
}
)";

static const char* kFrustumFragSrc = R"(
#version 460 core
out vec4 FragColor;
uniform vec4 u_color;

void main() {
    FragColor = u_color;
}
)";

// ─── Constructor / Destructor ─────────────────────────────────────────────────
CameraComponent::CameraComponent(GameObject* owner)
    : Component(owner, ComponentType::Camera) {
    InitGLBuffers();

    if (++shaderRefCount == 1) {
        frustumShader = std::make_unique<Shader>();
        frustumShader->LoadFromSource(kFrustumVertSrc, kFrustumFragSrc);
    }
}

CameraComponent::~CameraComponent() {
    // El render guarda punteros a la camara activa y a la de culling: no pueden quedar colgando
    if (App && App->render) {
        App->render->ForgetCamera(this);
    }

    CleanGLBuffers();

    if (--shaderRefCount <= 0) {
        frustumShader.reset();
        shaderRefCount = 0;
    }
}

bool CameraComponent::Init() {
    frustumDirty = true;
    return true;
}

void CameraComponent::Update() {
    glm::mat4 currentVP = GetViewProjectionMatrix();
    if (currentVP != cachedVP) {
        frustumDirty = true;
    }
}

bool CameraComponent::CleanUp() {
    CleanGLBuffers();
    return true;
}

// ─── Parameter Setters ────────────────────────────────────────────────────────
void CameraComponent::SetFOV(float fovDegrees) {
    fov = std::clamp(fovDegrees, 1.0f, 179.0f);
    frustumDirty = true;
}

void CameraComponent::SetNearPlane(float nearDistance) {
    nearPlane = std::max(nearDistance, 0.001f);
    if (nearPlane >= farPlane) {
        farPlane = nearPlane + 1.0f;
    }
    frustumDirty = true;
}

void CameraComponent::SetFarPlane(float farDistance) {
    farPlane = std::max(farDistance, nearPlane + 0.01f);
    frustumDirty = true;
}

void CameraComponent::SetAspectRatio(float ratio) {
    if (ratio > 0.0001f) {
        aspectRatio = ratio;
        frustumDirty = true;
    }
}

void CameraComponent::SetOrthographic(bool orthographic) {
    isOrthographic = orthographic;
    frustumDirty = true;
}

void CameraComponent::SetOrthoSize(float size) {
    orthoSize = std::max(size, 0.1f);
    frustumDirty = true;
}

// ─── Field of View Helpers ────────────────────────────────────────────────────
float CameraComponent::GetHorizontalFOV() const {
    float vFovRad = glm::radians(fov);
    float hFovRad = 2.0f * std::atan(std::tan(vFovRad * 0.5f) * aspectRatio);
    return glm::degrees(hFovRad);
}

void CameraComponent::SetHorizontalFOV(float hfovDegrees) {
    float clampedHFov = std::clamp(hfovDegrees, 1.0f, 179.0f);
    float hFovRad = glm::radians(clampedHFov);
    float vFovRad = 2.0f * std::atan(std::tan(hFovRad * 0.5f) / aspectRatio);
    fov = glm::clamp(glm::degrees(vFovRad), 1.0f, 179.0f);
    frustumDirty = true;
}

float CameraComponent::GetNearPlaneHeight() const {
    if (isOrthographic) {
        return orthoSize;
    }
    return 2.0f * nearPlane * std::tan(glm::radians(fov) * 0.5f);
}

float CameraComponent::GetNearPlaneWidth() const {
    return GetNearPlaneHeight() * aspectRatio;
}

float CameraComponent::GetFarPlaneHeight() const {
    if (isOrthographic) {
        return orthoSize;
    }
    return 2.0f * farPlane * std::tan(glm::radians(fov) * 0.5f);
}

float CameraComponent::GetFarPlaneWidth() const {
    return GetFarPlaneHeight() * aspectRatio;
}

// ─── Matrix Calculations ──────────────────────────────────────────────────────
glm::mat4 CameraComponent::GetViewMatrix() const {
    if (owner) {
        if (ComponentTransform* t = owner->GetTransform()) {
            glm::vec3 pos = t->GetGlobalPosition();
            glm::vec3 forward = t->GetForward();
            glm::vec3 up = t->GetUp();
            return glm::lookAt(pos, pos + forward, up);
        }
    }
    return glm::mat4(1.0f);
}

glm::mat4 CameraComponent::GetProjectionMatrix() const {
    if (isOrthographic) {
        float halfW = orthoSize * aspectRatio * 0.5f;
        float halfH = orthoSize * 0.5f;
        return glm::ortho(-halfW, halfW, -halfH, halfH, nearPlane, farPlane);
    }
    return glm::perspective(glm::radians(fov), aspectRatio, nearPlane, farPlane);
}

glm::mat4 CameraComponent::GetViewProjectionMatrix() const {
    return GetProjectionMatrix() * GetViewMatrix();
}

Ray CameraComponent::CastRay(float ndcX, float ndcY) const {
    glm::mat4 invVP = glm::inverse(GetViewProjectionMatrix());

    glm::vec4 nearPointNDC(ndcX, ndcY, -1.0f, 1.0f);
    glm::vec4 nearPointWorld = invVP * nearPointNDC;
    if (std::abs(nearPointWorld.w) > 1e-7f) {
        nearPointWorld /= nearPointWorld.w;
    }

    glm::vec4 farPointNDC(ndcX, ndcY, 1.0f, 1.0f);
    glm::vec4 farPointWorld = invVP * farPointNDC;
    if (std::abs(farPointWorld.w) > 1e-7f) {
        farPointWorld /= farPointWorld.w;
    }

    glm::vec3 rayOrigin = glm::vec3(nearPointWorld);
    glm::vec3 rayDir = glm::normalize(glm::vec3(farPointWorld - nearPointWorld));

    return Ray(rayOrigin, rayDir);
}

// ─── Mathematical Frustum Extraction ──────────────────────────────────────────
void CameraComponent::UpdateFrustum() const {
    glm::mat4 vp = GetViewProjectionMatrix();
    cachedVP = vp;

    // 1. Extract 8 frustum corners in world-space by unprojecting NDC cube
    glm::mat4 invVP = glm::inverse(vp);
    static const glm::vec4 ndcCorners[8] = {
        {-1.0f, -1.0f, -1.0f, 1.0f}, // 0: Near Bottom-Left
        { 1.0f, -1.0f, -1.0f, 1.0f}, // 1: Near Bottom-Right
        { 1.0f,  1.0f, -1.0f, 1.0f}, // 2: Near Top-Right
        {-1.0f,  1.0f, -1.0f, 1.0f}, // 3: Near Top-Left
        {-1.0f, -1.0f,  1.0f, 1.0f}, // 4: Far Bottom-Left
        { 1.0f, -1.0f,  1.0f, 1.0f}, // 5: Far Bottom-Right
        { 1.0f,  1.0f,  1.0f, 1.0f}, // 6: Far Top-Right
        {-1.0f,  1.0f,  1.0f, 1.0f}  // 7: Far Top-Left
    };

    for (int i = 0; i < 8; ++i) {
        glm::vec4 worldPt = invVP * ndcCorners[i];
        if (std::abs(worldPt.w) > 0.000001f) {
            corners[i] = glm::vec3(worldPt) / worldPt.w;
        } else {
            corners[i] = glm::vec3(worldPt);
        }
    }

    // 2. Extract 6 clipping planes (Gribb-Hartmann method)
    // Note: GLM matrix indexing is column-major: vp[col][row]
    glm::vec4 row0(vp[0][0], vp[1][0], vp[2][0], vp[3][0]);
    glm::vec4 row1(vp[0][1], vp[1][1], vp[2][1], vp[3][1]);
    glm::vec4 row2(vp[0][2], vp[1][2], vp[2][2], vp[3][2]);
    glm::vec4 row3(vp[0][3], vp[1][3], vp[2][3], vp[3][3]);

    // Near: OpenGL NDC depth is [-1, 1], so near plane is row3 + row2
    planes[static_cast<size_t>(FrustumPlaneIndex::Near)] =
        FrustumPlane(row3.x + row2.x, row3.y + row2.y, row3.z + row2.z, row3.w + row2.w);

    // Far: row3 - row2
    planes[static_cast<size_t>(FrustumPlaneIndex::Far)] =
        FrustumPlane(row3.x - row2.x, row3.y - row2.y, row3.z - row2.z, row3.w - row2.w);

    // Left: row3 + row0
    planes[static_cast<size_t>(FrustumPlaneIndex::Left)] =
        FrustumPlane(row3.x + row0.x, row3.y + row0.y, row3.z + row0.z, row3.w + row0.w);

    // Right: row3 - row0
    planes[static_cast<size_t>(FrustumPlaneIndex::Right)] =
        FrustumPlane(row3.x - row0.x, row3.y - row0.y, row3.z - row0.z, row3.w - row0.w);

    // Bottom: row3 + row1
    planes[static_cast<size_t>(FrustumPlaneIndex::Bottom)] =
        FrustumPlane(row3.x + row1.x, row3.y + row1.y, row3.z + row1.z, row3.w + row1.w);

    // Top: row3 - row1
    planes[static_cast<size_t>(FrustumPlaneIndex::Top)] =
        FrustumPlane(row3.x - row1.x, row3.y - row1.y, row3.z - row1.z, row3.w - row1.w);

    frustumDirty = false;
}

const std::array<FrustumPlane, 6>& CameraComponent::GetPlanes() const {
    glm::mat4 currentVP = GetViewProjectionMatrix();
    if (frustumDirty || currentVP != cachedVP) {
        UpdateFrustum();
    }
    return planes;
}

const std::array<glm::vec3, 8>& CameraComponent::GetCorners() const {
    glm::mat4 currentVP = GetViewProjectionMatrix();
    if (frustumDirty || currentVP != cachedVP) {
        UpdateFrustum();
    }
    return corners;
}

// ─── Spatial Containment / Culling Tests ──────────────────────────────────────
bool CameraComponent::ContainsPoint(const glm::vec3& point) const {
    const auto& currentPlanes = GetPlanes();
    for (const auto& plane : currentPlanes) {
        if (plane.DistanceToPoint(point) < 0.0f) {
            return false;
        }
    }
    return true;
}

bool CameraComponent::ContainsSphere(const glm::vec3& center, float radius) const {
    const auto& currentPlanes = GetPlanes();
    for (const auto& plane : currentPlanes) {
        if (plane.DistanceToPoint(center) < -radius) {
            return false;
        }
    }
    return true;
}

bool CameraComponent::ContainsAABB(const glm::vec3& min, const glm::vec3& max) const {
    const auto& currentPlanes = GetPlanes();
    for (const auto& plane : currentPlanes) {
        // Find positive vertex (farthest along normal direction)
        glm::vec3 pVertex = min;
        if (plane.normal.x >= 0.0f) pVertex.x = max.x;
        if (plane.normal.y >= 0.0f) pVertex.y = max.y;
        if (plane.normal.z >= 0.0f) pVertex.z = max.z;

        if (plane.DistanceToPoint(pVertex) < 0.0f) {
            return false;
        }
    }
    return true;
}

bool CameraComponent::ContainsAABB(const AABB& aabb) const {
    if (!aabb.IsValid()) return false;
    return ContainsAABB(aabb.minPoint, aabb.maxPoint);
}

// ─── OpenGL Frustum Wireframe Rendering ───────────────────────────────────────
void CameraComponent::InitGLBuffers() {
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glGenBuffers(1, &ebo);

    glBindVertexArray(vao);

    // 8 3D vertices (corners)
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(glm::vec3) * 8, nullptr, GL_DYNAMIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(glm::vec3), (void*)0);
    glEnableVertexAttribArray(0);

    // 12 lines connect 8 corners:
    // Near face: 0-1, 1-2, 2-3, 3-0
    // Far face:  4-5, 5-6, 6-7, 7-4
    // Connecting edges: 0-4, 1-5, 2-6, 3-7
    static const unsigned int indices[24] = {
        0, 1,  1, 2,  2, 3,  3, 0,
        4, 5,  5, 6,  6, 7,  7, 4,
        0, 4,  1, 5,  2, 6,  3, 7
    };

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);

    glBindVertexArray(0);
}

void CameraComponent::CleanGLBuffers() {
    if (ebo != 0) {
        glDeleteBuffers(1, &ebo);
        ebo = 0;
    }
    if (vbo != 0) {
        glDeleteBuffers(1, &vbo);
        vbo = 0;
    }
    if (vao != 0) {
        glDeleteVertexArrays(1, &vao);
        vao = 0;
    }
}

void CameraComponent::UpdateGLBuffers(const std::array<glm::vec3, 8>& cornerPoints) const {
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(glm::vec3) * 8, cornerPoints.data());
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void CameraComponent::DrawFrustum(const glm::mat4& view, const glm::mat4& projection) const {
    if (!showFrustum || !frustumShader || vao == 0) return;

    const auto& cornerPoints = GetCorners();
    UpdateGLBuffers(cornerPoints);

    frustumShader->Use();
    frustumShader->SetMat4("u_view", view);
    frustumShader->SetMat4("u_projection", projection);
    frustumShader->SetVec4("u_color", frustumColor);

    glBindVertexArray(vao);
    glDrawElements(GL_LINES, 24, GL_UNSIGNED_INT, 0);
    glBindVertexArray(0);

    frustumShader->Unuse();
}
