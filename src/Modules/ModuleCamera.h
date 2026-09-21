#pragma once

#include "Core/Module.h"
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

class ModuleCamera : public Module {
public:
    ModuleCamera();
    ~ModuleCamera() override = default;

    bool Init() override;
    UpdateStatus Update() override;

    glm::mat4 GetViewMatrix() const;
    glm::mat4 GetProjectionMatrix() const;

    void SetAspectRatio(float aspect) { aspectRatio = aspect; }
    float GetAspectRatio() const { return aspectRatio; }

    void Orbit(float deltaYaw, float deltaPitch);
    void Zoom(float deltaDistance);
    void Pan(float deltaX, float deltaY);

    void Reset();

public:
    glm::vec3 position{0.0f, 2.0f, 5.0f};
    glm::vec3 target{0.0f, 0.0f, 0.0f};
    glm::vec3 up{0.0f, 1.0f, 0.0f};

    float fov = 60.0f;
    float nearPlane = 0.1f;
    float farPlane = 1000.0f;
    float aspectRatio = 16.0f / 9.0f;

    // Orbit parameters
    float distance = 6.0f;
    float yaw = -90.0f;
    float pitch = 20.0f;

    bool isInteracting = false;
};
