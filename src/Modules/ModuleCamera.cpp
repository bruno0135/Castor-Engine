#include "ModuleCamera.h"
#include "Core/Application.h"
#include "Modules/ModuleInput.h"
#include "Modules/ModuleRender.h"
#include "Scene/GameObject.h"
#include "Scene/ComponentTransform.h"
#include "Scene/CameraComponent.h"
#include <imgui.h>
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>

namespace {
    constexpr glm::vec3 WORLD_UP{0.0f, 1.0f, 0.0f};
    constexpr float EDITOR_FAR_PLANE = 1000.0f;
}

ModuleCamera::ModuleCamera() = default;

ModuleCamera::~ModuleCamera() {
    CleanUp();
}

bool ModuleCamera::Init() {
    LOG("Initializing editor camera (CameraComponent)...");

    // GameObject propio de la camara del editor: no cuelga del root, asi que no se
    // ve en la jerarquia, no se serializa y no participa en el picking.
    cameraObject = std::make_unique<GameObject>("EditorCamera");
    camera = cameraObject->AddComponent<CameraComponent>();
    camera->SetFarPlane(EDITOR_FAR_PLANE);
    camera->showFrustum = false;

    Reset();
    lastTicks = SDL_GetTicks();
    return true;
}

bool ModuleCamera::CleanUp() {
    camera = nullptr;
    cameraObject.reset();
    return true;
}

void ModuleCamera::ApplyToTransform() {
    if (!cameraObject) return;
    const glm::vec3 forward = target - position;
    if (glm::length(forward) < 1e-5f) return;
    ComponentTransform* t = cameraObject->GetTransform();
    t->SetPosition(position);
    t->SetRotation(glm::quatLookAt(glm::normalize(forward), WORLD_UP));
}

void ModuleCamera::UpdateAnglesFromDirection() {
    glm::vec3 offset = position - target;
    distance = std::max(glm::length(offset), 0.5f);
    offset /= distance;
    pitch = glm::degrees(std::asin(std::clamp(offset.y, -1.0f, 1.0f)));
    yaw = glm::degrees(std::atan2(offset.x, offset.z));
}

void ModuleCamera::SetLookAt(const glm::vec3& pos, const glm::vec3& lookAt) {
    position = pos;
    target = lookAt;
    isTransitioning = false;
    UpdateAnglesFromDirection();
    ApplyToTransform();
}

void ModuleCamera::Reset() {
    target = glm::vec3(0.0f, 1.0f, 0.0f);
    distance = 7.0f;
    yaw = 45.0f;
    pitch = 25.0f;
    if (camera) {
        camera->SetFOV(60.0f);
        camera->SetNearPlane(0.1f);
        camera->SetFarPlane(EDITOR_FAR_PLANE);
    }
    Orbit(0.0f, 0.0f);
}

void ModuleCamera::Orbit(float deltaYaw, float deltaPitch) {
    yaw += deltaYaw;
    pitch = std::clamp(pitch + deltaPitch, -89.0f, 89.0f);

    const float radYaw = glm::radians(yaw);
    const float radPitch = glm::radians(pitch);
    const glm::vec3 offset(distance * std::cos(radPitch) * std::sin(radYaw),
                           distance * std::sin(radPitch),
                           distance * std::cos(radPitch) * std::cos(radYaw));
    position = target + offset;
    ApplyToTransform();
}

void ModuleCamera::FreeLook(float deltaYaw, float deltaPitch) {
    // En Free Look la posicion es el pivote y lo que gira es la direccion de la vista
    yaw -= deltaYaw;
    pitch = std::clamp(pitch - deltaPitch, -89.0f, 89.0f);

    const float radYaw = glm::radians(yaw);
    const float radPitch = glm::radians(pitch);
    const glm::vec3 offset(distance * std::cos(radPitch) * std::sin(radYaw),
                           distance * std::sin(radPitch),
                           distance * std::cos(radPitch) * std::cos(radYaw));
    target = position - offset;
    ApplyToTransform();
}

void ModuleCamera::Zoom(float deltaDistance) {
    distance = std::clamp(distance - deltaDistance, 0.5f, 200.0f);
    Orbit(0.0f, 0.0f);
}

void ModuleCamera::Pan(float deltaX, float deltaY) {
    if (!cameraObject) return;
    const ComponentTransform* t = cameraObject->GetTransform();
    const float factor = distance * 0.003f;
    const glm::vec3 panDelta = (-t->GetRight() * deltaX * factor) + (t->GetUp() * deltaY * factor);
    target += panDelta;
    position += panDelta;
    ApplyToTransform();
}

void ModuleCamera::Focus(const glm::vec3& focusTarget, float focusDistance, bool smooth) {
    if (!smooth) {
        target = focusTarget;
        distance = focusDistance;
        isTransitioning = false;
        Orbit(0.0f, 0.0f);
        return;
    }

    startTarget = target;
    destTarget = focusTarget;
    startDistance = distance;
    destDistance = focusDistance;
    startPitch = pitch;
    destPitch = std::clamp(pitch, 15.0f, 40.0f);

    transitionTimer = 0.0f;
    isTransitioning = true;
}

void ModuleCamera::FocusOnSelected(bool smooth) {
    GameObject* selected = App->GetSelectedGameObject();
    GameObject* targetGO = selected ? selected : App->GetRootGameObject();

    const AABB bounds = targetGO ? targetGO->GetGlobalAABB() : AABB();
    glm::vec3 focusCenter(0.0f, 1.0f, 0.0f);
    float focusDist = 6.0f;

    if (bounds.IsValid()) {
        focusCenter = bounds.GetCenter();
        float radius = glm::length(bounds.GetSize()) * 0.5f;
        if (radius < 0.2f) radius = 1.0f;

        // Distancia a la que una esfera de ese radio cabe en el FOV vertical
        const float halfFovRad = glm::radians(camera ? camera->GetFOV() * 0.5f : 30.0f);
        focusDist = std::clamp((radius / std::sin(halfFovRad)) * 1.25f, 1.5f, 100.0f);
    } else if (selected && selected->GetTransform()) {
        focusCenter = selected->GetTransform()->GetGlobalPosition();
    }

    LOG("[Camera] Focus on '{}' ({:.2f}, {:.2f}, {:.2f}), dist {:.2f}",
        selected ? selected->GetName() : "Scene", focusCenter.x, focusCenter.y, focusCenter.z, focusDist);
    Focus(focusCenter, focusDist, smooth);
}

UpdateStatus ModuleCamera::Update() {
    const uint64_t currentTicks = SDL_GetTicks();
    float dt = (currentTicks - lastTicks) / 1000.0f;
    lastTicks = currentTicks;
    if (dt > 0.1f) dt = 0.1f; // Evitar saltos tras un frame muy largo

    if (!App->input || !camera) return UPDATE_CONTINUE;

    // Si el viewport muestra una camara de la escena, la camara del editor no se mueve
    if (App->render && !App->render->IsUsingEditorCamera()) {
        return UPDATE_CONTINUE;
    }

    const bool rightMouseDown  = App->input->IsMouseButtonDown(3);
    const bool leftMouseDown   = App->input->IsMouseButtonDown(1);
    const bool middleMouseDown = App->input->IsMouseButtonDown(2);
    const bool altDown   = App->input->IsKeyDown(SDL_SCANCODE_LALT)   || App->input->IsKeyDown(SDL_SCANCODE_RALT);
    const bool shiftDown = App->input->IsKeyDown(SDL_SCANCODE_LSHIFT) || App->input->IsKeyDown(SDL_SCANCODE_RSHIFT);

    const glm::vec2 mouseDelta = App->input->GetMouseDelta();
    const float wheel = App->input->GetMouseWheel();

    const bool isTyping = ImGui::GetCurrentContext() && ImGui::GetIO().WantTextInput;
    if (App->input->IsKeyPressed(SDL_SCANCODE_F) && !isTyping) {
        FocusOnSelected(true);
    }

    // Cancelar la transicion suave si el usuario mueve la camara a mano
    if (isFreeLooking || isOrbiting || isPanning || (viewportHovered && wheel != 0.0f)) {
        isTransitioning = false;
    }

    if (isTransitioning) {
        transitionTimer += dt;
        const float t = std::clamp(transitionTimer / transitionDuration, 0.0f, 1.0f);
        const float smoothT = t * t * (3.0f - 2.0f * t); // smoothstep

        target = glm::mix(startTarget, destTarget, smoothT);
        distance = glm::mix(startDistance, destDistance, smoothT);
        pitch = glm::mix(startPitch, destPitch, smoothT);
        Orbit(0.0f, 0.0f);

        if (t >= 1.0f) {
            isTransitioning = false;
        }
    }

    // Rueda: zoom hacia el objetivo (solo con el raton sobre el viewport)
    if (viewportHovered && wheel != 0.0f) {
        Zoom(wheel * zoomSpeed);
    }

    // Las interacciones empiezan con el cursor sobre el viewport...
    if (viewportHovered) {
        if (rightMouseDown && !isOrbiting && !isPanning) {
            isFreeLooking = true;
        }
        if (altDown && leftMouseDown && !isFreeLooking && !isPanning) {
            isOrbiting = true;
            if (GameObject* selected = App->GetSelectedGameObject()) {
                target = selected->GetTransform()->GetGlobalPosition();
                distance = std::clamp(glm::length(position - target), 1.0f, 100.0f);
            }
        }
        if (middleMouseDown && !isFreeLooking && !isOrbiting) {
            isPanning = true;
        }
    }

    // ...y siguen mientras el boton este pulsado
    if (isFreeLooking && !rightMouseDown) isFreeLooking = false;
    if (isOrbiting && (!leftMouseDown || !altDown)) isOrbiting = false;
    if (isPanning && !middleMouseDown) isPanning = false;

    if (isFreeLooking) {
        if (mouseDelta.x != 0.0f || mouseDelta.y != 0.0f) {
            FreeLook(mouseDelta.x * mouseSensitivity, mouseDelta.y * mouseSensitivity);
        }

        // Vuelo con WASD + QE (Shift duplica la velocidad)
        const ComponentTransform* t = cameraObject->GetTransform();
        glm::vec3 moveDir(0.0f);
        if (App->input->IsKeyDown(SDL_SCANCODE_W)) moveDir += t->GetForward();
        if (App->input->IsKeyDown(SDL_SCANCODE_S)) moveDir -= t->GetForward();
        if (App->input->IsKeyDown(SDL_SCANCODE_D)) moveDir += t->GetRight();
        if (App->input->IsKeyDown(SDL_SCANCODE_A)) moveDir -= t->GetRight();
        if (App->input->IsKeyDown(SDL_SCANCODE_E)) moveDir += WORLD_UP;
        if (App->input->IsKeyDown(SDL_SCANCODE_Q)) moveDir -= WORLD_UP;

        if (glm::length(moveDir) > 0.001f) {
            const float speed = shiftDown ? moveSpeed * 2.0f : moveSpeed;
            const glm::vec3 deltaMove = glm::normalize(moveDir) * (speed * dt);
            position += deltaMove;
            target += deltaMove;
            ApplyToTransform();
        }
    } else if (isOrbiting) {
        if (mouseDelta.x != 0.0f || mouseDelta.y != 0.0f) {
            Orbit(mouseDelta.x * orbitSensitivity, -mouseDelta.y * orbitSensitivity);
        }
    } else if (isPanning) {
        if (mouseDelta.x != 0.0f || mouseDelta.y != 0.0f) {
            Pan(mouseDelta.x, mouseDelta.y);
        }
    }

    return UPDATE_CONTINUE;
}

glm::mat4 ModuleCamera::GetViewMatrix() const {
    return camera ? camera->GetViewMatrix() : glm::mat4(1.0f);
}

glm::mat4 ModuleCamera::GetProjectionMatrix() const {
    return camera ? camera->GetProjectionMatrix() : glm::mat4(1.0f);
}

Frustum ModuleCamera::GetFrustum() const {
    return camera ? camera->GetFrustum() : Frustum();
}

Ray ModuleCamera::CastRayFromScreen(float ndcX, float ndcY) const {
    return camera ? camera->CastRay(ndcX, ndcY) : Ray();
}

void ModuleCamera::SetAspectRatio(float aspect) {
    if (camera) camera->SetAspectRatio(aspect);
}

float ModuleCamera::GetAspectRatio() const {
    return camera ? camera->GetAspectRatio() : 16.0f / 9.0f;
}
