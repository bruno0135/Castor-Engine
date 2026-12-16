#include "ComponentTransform.h"
#include "GameObject.h"
#include "Core/Application.h"
#include "Modules/ModuleScene.h"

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
    // Matrices are evaluated lazily on access when marked dirty.
}

bool ComponentTransform::CleanUp() {
    return true;
}

bool ComponentTransform::IsLockedByStaticInPlayMode() const {
    return App && App->scene && App->scene->IsInPlayMode() && owner && owner->IsStaticInHierarchy();
}

void ComponentTransform::SetPosition(const glm::vec3& pos) {
    if (IsLockedByStaticInPlayMode()) return;
    position = pos;
    MarkDirty();
}

void ComponentTransform::SetPosition(float x, float y, float z) {
    if (IsLockedByStaticInPlayMode()) return;
    position = glm::vec3(x, y, z);
    MarkDirty();
}

void ComponentTransform::SetRotation(const glm::vec3& eulerDegrees) {
    if (IsLockedByStaticInPlayMode()) return;
    rotation = eulerDegrees;
    MarkDirty();
}

void ComponentTransform::SetRotation(float x, float y, float z) {
    if (IsLockedByStaticInPlayMode()) return;
    rotation = glm::vec3(x, y, z);
    MarkDirty();
}

void ComponentTransform::SetScale(const glm::vec3& scl) {
    if (IsLockedByStaticInPlayMode()) return;
    scale = scl;
    MarkDirty();
}

void ComponentTransform::SetScale(float x, float y, float z) {
    if (IsLockedByStaticInPlayMode()) return;
    scale = glm::vec3(x, y, z);
    MarkDirty();
}

void ComponentTransform::SetScale(float uniformScale) {
    if (IsLockedByStaticInPlayMode()) return;
    scale = glm::vec3(uniformScale, uniformScale, uniformScale);
    MarkDirty();
}

void ComponentTransform::Translate(const glm::vec3& delta) {
    if (IsLockedByStaticInPlayMode()) return;
    position += delta;
    MarkDirty();
}

void ComponentTransform::Rotate(const glm::vec3& eulerDeltaDegrees) {
    if (IsLockedByStaticInPlayMode()) return;
    rotation += eulerDeltaDegrees;
    MarkDirty();
}

void ComponentTransform::Reset() {
    if (IsLockedByStaticInPlayMode()) return;
    position = glm::vec3(0.0f);
    rotation = glm::vec3(0.0f);
    scale = glm::vec3(1.0f);
    MarkDirty();
}

void ComponentTransform::MarkDirty() {
    localDirty = true;
    MarkGlobalDirty();
}

void ComponentTransform::MarkGlobalDirty() {
    globalDirty = true;

    // Propagate global dirty flag recursively to all children in hierarchy
    if (owner) {
        for (const auto& child : owner->GetChildren()) {
            if (child) {
                if (auto* childT = child->GetComponent<ComponentTransform>()) {
                    childT->MarkGlobalDirty();
                }
            }
        }
    }
}

glm::mat4 ComponentTransform::CalculateLocalMatrix() const {
    glm::mat4 mat = glm::mat4(1.0f);
    mat = glm::translate(mat, position);
    mat = glm::rotate(mat, glm::radians(rotation.x), glm::vec3(1.0f, 0.0f, 0.0f));
    mat = glm::rotate(mat, glm::radians(rotation.y), glm::vec3(0.0f, 1.0f, 0.0f));
    mat = glm::rotate(mat, glm::radians(rotation.z), glm::vec3(0.0f, 0.0f, 1.0f));
    mat = glm::scale(mat, scale);
    return mat;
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

glm::mat4 ComponentTransform::CalculateWorldMatrix() const {
    glm::mat4 local = GetLocalMatrix();

    if (owner && owner->GetParent()) {
        ComponentTransform* parentTransform = owner->GetParent()->GetComponent<ComponentTransform>();
        if (parentTransform) {
            return parentTransform->CalculateWorldMatrix() * local;
        }
    }
    return local;
}

const glm::mat4& ComponentTransform::GetGlobalMatrix() const {
    if (globalDirty) {
        RecalculateGlobalMatrix();
    }
    return globalMatrix;
}

void ComponentTransform::RecalculateGlobalMatrix() const {
    if (localDirty) {
        RecalculateLocalMatrix();
    }

    if (owner && owner->GetParent()) {
        ComponentTransform* parentTransform = owner->GetParent()->GetComponent<ComponentTransform>();
        if (parentTransform) {
            globalMatrix = parentTransform->GetGlobalMatrix() * localMatrix;
        } else {
            globalMatrix = localMatrix;
        }
    } else {
        globalMatrix = localMatrix;
    }
    globalDirty = false;
}

void ComponentTransform::Decompose(const glm::mat4& mat, glm::vec3& position, glm::vec3& rotation, glm::vec3& scale) {
    position = glm::vec3(mat[3]);

    glm::vec3 col0 = glm::vec3(mat[0]);
    glm::vec3 col1 = glm::vec3(mat[1]);
    glm::vec3 col2 = glm::vec3(mat[2]);

    scale.x = glm::length(col0);
    scale.y = glm::length(col1);
    scale.z = glm::length(col2);

    if (scale.x > 0.00001f) col0 /= scale.x;
    if (scale.y > 0.00001f) col1 /= scale.y;
    if (scale.z > 0.00001f) col2 /= scale.z;

    if (glm::dot(glm::cross(col0, col1), col2) < 0.0f) {
        scale.x = -scale.x;
        col0 = -col0;
    }

    glm::mat3 rotMat(col0, col1, col2);
    // Mismo orden (X, Y, Z) que usa CalculateLocalMatrix
    glm::vec3 radians(0.0f);
    glm::extractEulerAngleXYZ(glm::mat4(rotMat), radians.x, radians.y, radians.z);
    rotation = glm::degrees(radians);
}

void ComponentTransform::SetLocalMatrix(const glm::mat4& mat) {
    if (IsLockedByStaticInPlayMode()) return;
    Decompose(mat, position, rotation, scale);
    MarkDirty();
}

glm::vec3 ComponentTransform::GetGlobalPosition() const {
    const glm::mat4& global = GetGlobalMatrix();
    return glm::vec3(global[3]);
}

glm::vec3 ComponentTransform::GetForward() const {
    const glm::mat4& global = GetGlobalMatrix();
    return glm::normalize(glm::vec3(-global[2])); // -Z forward in OpenGL
}

glm::vec3 ComponentTransform::GetUp() const {
    const glm::mat4& global = GetGlobalMatrix();
    return glm::normalize(glm::vec3(global[1]));
}

glm::vec3 ComponentTransform::GetRight() const {
    const glm::mat4& global = GetGlobalMatrix();
    return glm::normalize(glm::vec3(global[0]));
}
