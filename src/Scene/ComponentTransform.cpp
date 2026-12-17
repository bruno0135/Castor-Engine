#include "ComponentTransform.h"
#include "GameObject.h"
#include "Core/Application.h"
#include "Modules/ModuleScene.h"
#include <glm/gtc/matrix_transform.hpp>

#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/euler_angles.hpp>

ComponentTransform::ComponentTransform(GameObject* owner)
    : Component(owner, ComponentType::Transform) {
}

bool ComponentTransform::Init() {
    MarkDirty();
    return true;
}

void ComponentTransform::Update() {
    // Las matrices se recalculan bajo demanda cuando estan marcadas como dirty
}

bool ComponentTransform::CleanUp() {
    return true;
}

bool ComponentTransform::IsLockedByStaticInPlayMode() const {
    return App && App->scene && App->scene->IsInPlayMode() && owner && owner->IsStaticInHierarchy();
}

glm::quat ComponentTransform::EulerToQuat(const glm::vec3& degrees) {
    // Mismo orden que la matriz Rx * Ry * Rz
    const glm::vec3 r = glm::radians(degrees);
    return glm::normalize(glm::angleAxis(r.x, glm::vec3(1.0f, 0.0f, 0.0f)) *
                          glm::angleAxis(r.y, glm::vec3(0.0f, 1.0f, 0.0f)) *
                          glm::angleAxis(r.z, glm::vec3(0.0f, 0.0f, 1.0f)));
}

glm::vec3 ComponentTransform::QuatToEuler(const glm::quat& rot) {
    glm::vec3 r(0.0f);
    glm::extractEulerAngleXYZ(glm::mat4_cast(rot), r.x, r.y, r.z);
    return glm::degrees(r);
}

void ComponentTransform::SetPosition(const glm::vec3& pos) {
    if (IsLockedByStaticInPlayMode()) return;
    position = pos;
    MarkDirty();
}

void ComponentTransform::SetRotation(const glm::quat& rot) {
    if (IsLockedByStaticInPlayMode()) return;
    rotation = glm::normalize(rot);
    eulerDegrees = QuatToEuler(rotation);
    MarkDirty();
}

void ComponentTransform::SetEulerAngles(const glm::vec3& degrees) {
    if (IsLockedByStaticInPlayMode()) return;
    eulerDegrees = degrees;
    rotation = EulerToQuat(degrees);
    MarkDirty();
}

void ComponentTransform::SetScale(const glm::vec3& scl) {
    if (IsLockedByStaticInPlayMode()) return;
    scale = scl;
    MarkDirty();
}

void ComponentTransform::Translate(const glm::vec3& delta) {
    if (IsLockedByStaticInPlayMode()) return;
    position += delta;
    MarkDirty();
}

void ComponentTransform::Rotate(const glm::quat& delta) {
    SetRotation(rotation * delta);
}

void ComponentTransform::Reset() {
    if (IsLockedByStaticInPlayMode()) return;
    position = glm::vec3(0.0f);
    rotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    eulerDegrees = glm::vec3(0.0f);
    scale = glm::vec3(1.0f);
    MarkDirty();
}

void ComponentTransform::MarkDirty() {
    localDirty = true;
    MarkGlobalDirty();
}

void ComponentTransform::MarkGlobalDirty() {
    globalDirty = true;

    // La matriz global de los hijos depende de la nuestra
    if (owner) {
        for (const auto& child : owner->GetChildren()) {
            if (auto* childT = child->GetTransform()) {
                childT->MarkGlobalDirty();
            }
        }
    }
}

glm::mat4 ComponentTransform::CalculateLocalMatrix() const {
    glm::mat4 mat = glm::translate(glm::mat4(1.0f), position);
    mat *= glm::mat4_cast(rotation);
    return glm::scale(mat, scale);
}

const glm::mat4& ComponentTransform::GetLocalMatrix() const {
    if (localDirty) {
        RecalculateLocalMatrix();
    }
    return localMatrix;
}

void ComponentTransform::RecalculateLocalMatrix() const {
    localMatrix = CalculateLocalMatrix();
    localDirty = false;
}

const glm::mat4& ComponentTransform::GetGlobalMatrix() const {
    if (globalDirty) {
        RecalculateGlobalMatrix();
    }
    return globalMatrix;
}

void ComponentTransform::RecalculateGlobalMatrix() const {
    const glm::mat4& local = GetLocalMatrix();
    const ComponentTransform* parentTransform =
        (owner && owner->GetParent()) ? owner->GetParent()->GetTransform() : nullptr;

    globalMatrix = parentTransform ? parentTransform->GetGlobalMatrix() * local : local;
    globalDirty = false;
}

void ComponentTransform::Decompose(const glm::mat4& mat, glm::vec3& outPosition, glm::quat& outRotation, glm::vec3& outScale) {
    outPosition = glm::vec3(mat[3]);

    glm::vec3 col0 = glm::vec3(mat[0]);
    glm::vec3 col1 = glm::vec3(mat[1]);
    glm::vec3 col2 = glm::vec3(mat[2]);

    outScale.x = glm::length(col0);
    outScale.y = glm::length(col1);
    outScale.z = glm::length(col2);

    if (outScale.x > 0.00001f) col0 /= outScale.x;
    if (outScale.y > 0.00001f) col1 /= outScale.y;
    if (outScale.z > 0.00001f) col2 /= outScale.z;

    // Una matriz con determinante negativo lleva un espejo: lo pasamos a la escala X
    if (glm::dot(glm::cross(col0, col1), col2) < 0.0f) {
        outScale.x = -outScale.x;
        col0 = -col0;
    }

    outRotation = glm::normalize(glm::quat_cast(glm::mat3(col0, col1, col2)));
}

void ComponentTransform::SetLocalMatrix(const glm::mat4& mat) {
    if (IsLockedByStaticInPlayMode()) return;
    Decompose(mat, position, rotation, scale);
    eulerDegrees = QuatToEuler(rotation);
    MarkDirty();
}

glm::vec3 ComponentTransform::GetGlobalPosition() const {
    return glm::vec3(GetGlobalMatrix()[3]);
}

glm::vec3 ComponentTransform::GetForward() const {
    return glm::normalize(glm::vec3(-GetGlobalMatrix()[2])); // -Z es "delante" en OpenGL
}

glm::vec3 ComponentTransform::GetUp() const {
    return glm::normalize(glm::vec3(GetGlobalMatrix()[1]));
}

glm::vec3 ComponentTransform::GetRight() const {
    return glm::normalize(glm::vec3(GetGlobalMatrix()[0]));
}
