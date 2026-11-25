#pragma once

#include "Core/Module.h"
#include "Renderer/Frustum.h"
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <cstdint>

class ModuleCamera : public Module {
public:
    ModuleCamera();
    ~ModuleCamera() override = default;

    bool Init() override;
    UpdateStatus Update() override;

    glm::mat4 GetViewMatrix() const;
    glm::mat4 GetProjectionMatrix() const;
    Frustum GetFrustum() const { return Frustum(GetProjectionMatrix() * GetViewMatrix()); }
    Ray CastRayFromScreen(float ndcX, float ndcY) const;

    void SetAspectRatio(float aspect) { aspectRatio = aspect; }
    float GetAspectRatio() const { return aspectRatio; }

    // Core camera actions
    void Orbit(float deltaYaw, float deltaPitch);
    void FreeLook(float deltaYaw, float deltaPitch);
    void Zoom(float deltaDistance);
    void Pan(float deltaX, float deltaY);
    void Reset();

    // Focus & Framing 
    void Focus(const glm::vec3& focusTarget, float focusDistance = 5.0f, bool smooth = true);
    void FocusOnSelected(bool smooth = true);
    bool IsTransitioning() const { return isTransitioning; }

    // Viewport interaction flags
    void SetViewportHovered(bool hovered) { viewportHovered = hovered; }
    bool IsInteracting() const { return isFreeLooking || isOrbiting || isPanning; }

public:
    glm::vec3 position{0.0f, 2.0f, 7.0f};
    glm::vec3 target{0.0f, 1.0f, 0.0f};
    glm::vec3 up{0.0f, 1.0f, 0.0f};

    float fov = 60.0f;
    float nearPlane = 0.1f;
    float farPlane = 1000.0f;
    float aspectRatio = 16.0f / 9.0f;

    // Orbit parameters
    float distance = 7.0f;
    float yaw = 45.0f;
    float pitch = 25.0f;

    // Movement speeds & sensitivities
    float moveSpeed = 6.0f;
    float mouseSensitivity = 0.25f;
    float orbitSensitivity = 0.3f;
    float zoomSpeed = 0.8f;

    bool isFreeLooking = false;
    bool isOrbiting = false;
    bool isPanning = false;
    bool viewportHovered = false;

private:
    uint64_t lastTicks = 0;

    // Smooth transition state 
    bool isTransitioning = false;
    float transitionTimer = 0.0f;
    float transitionDuration = 0.45f;
    glm::vec3 startTarget{0.0f};
    glm::vec3 destTarget{0.0f};
    float startDistance = 7.0f;
    float destDistance = 5.0f;
    float startPitch = 25.0f;
    float destPitch = 25.0f;
};
