#pragma once

#include "Core/Module.h"
#include "Renderer/Frustum.h"
#include <glm/glm.hpp>
#include <cstdint>
#include <memory>

class GameObject;
class CameraComponent;

// Camara libre del editor. No tiene matematicas de proyeccion propias: usa un
// CameraComponent colgado de un GameObject interno (que no forma parte de la escena)
// y se limita a mover su transform segun el input.
class ModuleCamera : public Module {
public:
    ModuleCamera();
    ~ModuleCamera() override;

    bool Init() override;
    UpdateStatus Update() override;
    bool CleanUp() override;

    CameraComponent* GetCamera() const { return camera; }

    glm::mat4 GetViewMatrix() const;
    glm::mat4 GetProjectionMatrix() const;
    Frustum GetFrustum() const;
    Ray CastRayFromScreen(float ndcX, float ndcY) const;

    void SetAspectRatio(float aspect);
    float GetAspectRatio() const;

    const glm::vec3& GetPosition() const { return position; }
    const glm::vec3& GetTarget() const { return target; }
    float GetDistance() const { return distance; }
    // Coloca la camara en 'pos' mirando hacia 'lookAt'
    void SetLookAt(const glm::vec3& pos, const glm::vec3& lookAt);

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

private:
    // Vuelca position/target al transform del GameObject de la camara
    void ApplyToTransform();
    void UpdateAnglesFromDirection();

    std::unique_ptr<GameObject> cameraObject;
    CameraComponent* camera = nullptr;

    glm::vec3 position{0.0f, 2.0f, 7.0f};
    glm::vec3 target{0.0f, 1.0f, 0.0f};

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
