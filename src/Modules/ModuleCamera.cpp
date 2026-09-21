#include "ModuleCamera.h"
#include <algorithm>
#include <cmath>

ModuleCamera::ModuleCamera() {
    Reset();
}

bool ModuleCamera::Init() {
    LOG("Initializing Camera Module");
    Reset();
    return true;
}

void ModuleCamera::Reset() {
    target = glm::vec3(0.0f, 0.0f, 0.0f);
    distance = 7.0f;
    yaw = 45.0f;
    pitch = 25.0f;
    fov = 60.0f;
    nearPlane = 0.1f;
    farPlane = 1000.0f;

    Orbit(0.0f, 0.0f);
}

void ModuleCamera::Orbit(float deltaYaw, float deltaPitch) {
    yaw += deltaYaw;
    pitch += deltaPitch;

    pitch = std::clamp(pitch, -89.0f, 89.0f);

    float radYaw = glm::radians(yaw);
    float radPitch = glm::radians(pitch);

    glm::vec3 offset;
    offset.x = distance * std::cos(radPitch) * std::sin(radYaw);
    offset.y = distance * std::sin(radPitch);
    offset.z = distance * std::cos(radPitch) * std::cos(radYaw);

    position = target + offset;
}

void ModuleCamera::Zoom(float deltaDistance) {
    distance -= deltaDistance;
    if (distance < 0.5f) distance = 0.5f;
    if (distance > 200.0f) distance = 200.0f;

    Orbit(0.0f, 0.0f);
}

void ModuleCamera::Pan(float deltaX, float deltaY) {
    glm::vec3 forward = glm::normalize(target - position);
    glm::vec3 right = glm::normalize(glm::cross(forward, up));
    glm::vec3 camUp = glm::normalize(glm::cross(right, forward));

    target += (-right * deltaX * (distance * 0.003f)) + (camUp * deltaY * (distance * 0.003f));
    Orbit(0.0f, 0.0f);
}

UpdateStatus ModuleCamera::Update() {
    return UPDATE_CONTINUE;
}

glm::mat4 ModuleCamera::GetViewMatrix() const {
    return glm::lookAt(position, target, up);
}

glm::mat4 ModuleCamera::GetProjectionMatrix() const {
    return glm::perspective(glm::radians(fov), aspectRatio, nearPlane, farPlane);
}
