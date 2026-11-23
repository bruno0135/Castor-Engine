#include "Modules/ModuleRender.h"
#include "Modules/ModuleModelLoader.h"
#include "Scene/ComponentMesh.h"
#include <imgui.h>
#include <functional>
#include "ModuleCamera.h"
#include "Core/Application.h"
#include "Modules/ModuleInput.h"
#include "Scene/GameObject.h"
#include "Scene/ComponentTransform.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>

ModuleCamera::ModuleCamera() {
    Reset();
}

bool ModuleCamera::Init() {
    LOG("Initializing Camera Module with Unity-like controls...");
    Reset();
    lastTicks = SDL_GetTicks();
    return true;
}

void ModuleCamera::Reset() {
    target = glm::vec3(0.0f, 1.0f, 0.0f);
    distance = 7.0f;
    yaw = 45.0f;
    pitch = 25.0f;
    fov = 60.0f;
    nearPlane = 0.1f;
    farPlane = 1000.0f;
    up = glm::vec3(0.0f, 1.0f, 0.0f);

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

void ModuleCamera::FreeLook(float deltaYaw, float deltaPitch) {
    // En Free Look (FPS), la posición de la cámara es el pivote y rota la vista
    yaw -= deltaYaw;
    pitch -= deltaPitch;

    pitch = std::clamp(pitch, -89.0f, 89.0f);

    float radYaw = glm::radians(yaw);
    float radPitch = glm::radians(pitch);

    glm::vec3 offset;
    offset.x = distance * std::cos(radPitch) * std::sin(radYaw);
    offset.y = distance * std::sin(radPitch);
    offset.z = distance * std::cos(radPitch) * std::cos(radYaw);

    target = position - offset;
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

    glm::vec3 panDelta = (-right * deltaX * (distance * 0.003f)) + (camUp * deltaY * (distance * 0.003f));
    target += panDelta;
    position += panDelta;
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
    transitionDuration = 0.45f;
    isTransitioning = true;
}

void ModuleCamera::FocusOnSelected(bool smooth) {
    GameObject* selected = App ? App->GetSelectedGameObject() : nullptr;

    if (!selected && App && App->modelLoader && App->modelLoader->GetModelGameObject()) {
        selected = App->modelLoader->GetModelGameObject();
    }

    glm::mat4 baseMat = glm::mat4(1.0f);
    if (App && App->render) {
        baseMat = glm::translate(glm::mat4(1.0f), App->render->modelPosition);
        baseMat = glm::rotate(baseMat, glm::radians(App->render->modelRotation.x), glm::vec3(1.0f, 0.0f, 0.0f));
        baseMat = glm::rotate(baseMat, glm::radians(App->render->modelRotation.y), glm::vec3(0.0f, 1.0f, 0.0f));
        baseMat = glm::rotate(baseMat, glm::radians(App->render->modelRotation.z), glm::vec3(0.0f, 0.0f, 1.0f));
        baseMat = glm::scale(baseMat, App->render->modelScale);
    }

    glm::vec3 minBounds(1e9f);
    glm::vec3 maxBounds(-1e9f);
    bool hasGeometry = false;

    std::function<void(GameObject*)> calcBounds = [&](GameObject* go) {
        if (!go) return;
        glm::mat4 goWorldMat = baseMat * go->GetTransform()->GetGlobalMatrix();

        if (auto* mc = go->GetComponent<ComponentMesh>()) {
            if (mc->GetMesh()) {
                const auto& verts = mc->GetMesh()->GetVertices();
                for (const auto& v : verts) {
                    glm::vec3 worldV = glm::vec3(goWorldMat * glm::vec4(v.position, 1.0f));
                    minBounds = glm::min(minBounds, worldV);
                    maxBounds = glm::max(maxBounds, worldV);
                    hasGeometry = true;
                }
            }
        }
        for (const auto& child : go->GetChildren()) {
            calcBounds(child.get());
        }
    };

    if (selected) {
        calcBounds(selected);
    } else if (App && App->GetRootGameObject()) {
        calcBounds(App->GetRootGameObject());
    }

    glm::vec3 focusCenter(0.0f, 1.0f, 0.0f);
    float focusDist = 5.0f;

    if (hasGeometry && minBounds.x < maxBounds.x) {
        focusCenter = (minBounds + maxBounds) * 0.5f;
        glm::vec3 size = maxBounds - minBounds;
        float radius = glm::length(size) * 0.5f;
        if (radius < 0.2f) radius = 1.0f;

        float halfFovRad = glm::radians(fov * 0.5f);
        focusDist = (radius / std::sin(halfFovRad)) * 1.25f;
        focusDist = std::clamp(focusDist, 1.5f, 100.0f);

        std::string objName = selected ? selected->GetName() : "Scene";
        LOG("[Camera] Focus: Centering on '{}' [Pos: ({:.2f}, {:.2f}, {:.2f}), Dist: {:.2f}]",
            objName, focusCenter.x, focusCenter.y, focusCenter.z, focusDist);
    } else {
        if (App && App->render) {
            focusCenter = App->render->modelPosition;
            focusDist = 6.0f;
        }
        LOG("[Camera] Focus: Fallback on center [Pos: ({:.2f}, {:.2f}, {:.2f}), Dist: {:.2f}]",
            focusCenter.x, focusCenter.y, focusCenter.z, focusDist);
    }

    Focus(focusCenter, focusDist, smooth);
}

UpdateStatus ModuleCamera::Update() {
    uint64_t currentTicks = SDL_GetTicks();
    float dt = (lastTicks > 0) ? (currentTicks - lastTicks) / 1000.0f : (1.0f / 60.0f);
    lastTicks = currentTicks;
    if (dt > 0.1f) dt = 0.1f; // Evitar saltos de frame

    if (!App || !App->input) return UPDATE_CONTINUE;

    // If viewing through an active scene CameraComponent in the viewport, don't update free editor camera
    if (App->render && !App->render->IsUsingEditorCamera()) {
        return UPDATE_CONTINUE;
    }

    bool rightMouseDown  = App->input->IsMouseButtonDown(3);
    bool leftMouseDown   = App->input->IsMouseButtonDown(1);
    bool middleMouseDown = App->input->IsMouseButtonDown(2);
    bool altDown   = App->input->IsKeyDown(SDL_SCANCODE_LALT)   || App->input->IsKeyDown(SDL_SCANCODE_RALT);
    bool shiftDown = App->input->IsKeyDown(SDL_SCANCODE_LSHIFT) || App->input->IsKeyDown(SDL_SCANCODE_RSHIFT);

    glm::vec2 mouseDelta = App->input->GetMouseDelta();
    float wheel = App->input->GetMouseWheel();

    // Tecla 'F' para Focus 
    bool fPressed = App->input->IsKeyPressed(SDL_SCANCODE_F) ||
                    (ImGui::GetCurrentContext() != nullptr && ImGui::IsKeyPressed(ImGuiKey_F, false));
    bool isTyping = (ImGui::GetCurrentContext() != nullptr) && ImGui::GetIO().WantTextInput;

    if (fPressed && !isTyping) {
        LOG("[Camera] 'F' key pressed -> focusing on target");
        FocusOnSelected(true);
    }

    // Cancelar transición suave si el usuario interacciona manualmente con la cámara
    if (isFreeLooking || isOrbiting || isPanning || (viewportHovered && wheel != 0.0f)) {
        isTransitioning = false;
    }

    // Procesar animación suave de enfoque
    if (isTransitioning) {
        transitionTimer += dt;
        float t = std::clamp(transitionTimer / transitionDuration, 0.0f, 1.0f);
        // SmoothStep: 3t^2 - 2t^3
        float smoothT = t * t * (3.0f - 2.0f * t);

        target = glm::mix(startTarget, destTarget, smoothT);
        distance = glm::mix(startDistance, destDistance, smoothT);
        pitch = glm::mix(startPitch, destPitch, smoothT);

        Orbit(0.0f, 0.0f);

        if (t >= 1.0f) {
            isTransitioning = false;
        }
    }

    // 1. Rueda del ratón: Zoom in / zoom out hacia el objetivo (si el ratón está sobre el viewport)
    if (viewportHovered && wheel != 0.0f) {
        Zoom(wheel * zoomSpeed);
    }

    // 2. Gestionar inicio de interacción (debe iniciarse con el cursor sobre el viewport)
    if (viewportHovered) {
        if (rightMouseDown && !isOrbiting && !isPanning) {
            isFreeLooking = true;
        }
        if (altDown && leftMouseDown && !isFreeLooking && !isPanning) {
            isOrbiting = true;
            // Si hay un GameObject seleccionado, orbitar alrededor de él
            if (App->GetSelectedGameObject()) {
                target = App->GetSelectedGameObject()->GetTransform()->GetGlobalPosition();
                distance = std::clamp(glm::length(position - target), 1.0f, 100.0f);
            }
        }
        if (middleMouseDown && !isFreeLooking && !isOrbiting) {
            isPanning = true;
        }
    }

    // Mantener la interacción activa mientras el botón permanezca pulsado
    if (isFreeLooking && !rightMouseDown) isFreeLooking = false;
    if (isOrbiting && (!leftMouseDown || !altDown)) isOrbiting = false;
    if (isPanning && !middleMouseDown) isPanning = false;

    // 3. Botón derecho mantenido: Modo primera persona (Free Look + Vuelo 3D con WASD)
    if (isFreeLooking) {
        // Free look con el ratón
        if (mouseDelta.x != 0.0f || mouseDelta.y != 0.0f) {
            FreeLook(mouseDelta.x * mouseSensitivity, mouseDelta.y * mouseSensitivity);
        }

        // Vuelo 3D con teclado (WASD + QE)
        glm::vec3 forward = glm::normalize(target - position);
        glm::vec3 right = glm::normalize(glm::cross(forward, glm::vec3(0.0f, 1.0f, 0.0f)));
        glm::vec3 worldUp = glm::vec3(0.0f, 1.0f, 0.0f);

        glm::vec3 moveDir(0.0f);
        if (App->input->IsKeyDown(SDL_SCANCODE_W)) moveDir += forward;
        if (App->input->IsKeyDown(SDL_SCANCODE_S)) moveDir -= forward;
        if (App->input->IsKeyDown(SDL_SCANCODE_D)) moveDir += right;
        if (App->input->IsKeyDown(SDL_SCANCODE_A)) moveDir -= right;
        if (App->input->IsKeyDown(SDL_SCANCODE_E)) moveDir += worldUp; // Subir
        if (App->input->IsKeyDown(SDL_SCANCODE_Q)) moveDir -= worldUp; // Bajar

        if (glm::length(moveDir) > 0.001f) {
            moveDir = glm::normalize(moveDir);

            // Tecla SHIFT mantenida: duplica la velocidad de movimiento de la cámara durante el vuelo
            float currentSpeed = moveSpeed;
            if (shiftDown) {
                currentSpeed *= 2.0f;
            }

            glm::vec3 deltaMove = moveDir * (currentSpeed * dt);
            position += deltaMove;
            target += deltaMove;
        }
    }
    // 4. Alt + Clic izquierdo mantenido: Orbitar la cámara alrededor del objetivo
    else if (isOrbiting) {
        if (mouseDelta.x != 0.0f || mouseDelta.y != 0.0f) {
            Orbit(mouseDelta.x * orbitSensitivity, -mouseDelta.y * orbitSensitivity);
        }
    }
    // 5. Botón central: Panorámica (Pan)
    else if (isPanning) {
        if (mouseDelta.x != 0.0f || mouseDelta.y != 0.0f) {
            Pan(mouseDelta.x, mouseDelta.y);
        }
    }

    return UPDATE_CONTINUE;
}

glm::mat4 ModuleCamera::GetViewMatrix() const {
    return glm::lookAt(position, target, up);
}

glm::mat4 ModuleCamera::GetProjectionMatrix() const {
    return glm::perspective(glm::radians(fov), aspectRatio, nearPlane, farPlane);
}
