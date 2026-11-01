#include "ComponentTransform.h"
#include "GameObject.h"

ComponentTransform::ComponentTransform(GameObject* owner)
    : Component(owner, ComponentType::Transform) {
}

void ComponentTransform::Update() {
    // Matrices are recomputed lazily on access, nothing to do here
}

void ComponentTransform::SetPosition(const glm::vec3& pos) {
    position = pos;
    MarkDirty();
}

void ComponentTransform::SetRotation(const glm::vec3& eulerDegrees) {
    rotation = eulerDegrees;
    MarkDirty();
}

void ComponentTransform::SetScale(const glm::vec3& scl) {
    scale = scl;
    MarkDirty();
}

void ComponentTransform::Translate(const glm::vec3& delta) {
    position += delta;
    MarkDirty();
}

void ComponentTransform::Rotate(const glm::vec3& eulerDeltaDegrees) {
    rotation += eulerDeltaDegrees;
    MarkDirty();
}

void ComponentTransform::MarkDirty() {
    localDirty = true;
    globalDirty = true;

    // Propagate global dirty flag to all children that have a transform
    if (owner) {
        for (auto& child : owner->GetChildren()) {
            if (child) {
                ComponentTransform* childT = child->GetComponent<ComponentTransform>();
                if (childT) {
                    childT->globalDirty = true;
                    childT->MarkDirty(); // recursive propagation
                }
            }
        }
    }
}

const glm::mat4& ComponentTransform::GetLocalMatrix() const {
    if (localDirty) {
        RecalculateLocalMatrix();
    }
    return localMatrix;
}

const glm::mat4& ComponentTransform::GetGlobalMatrix() const {
    if (globalDirty) {
        RecalculateGlobalMatrix();
    }
    return globalMatrix;
}

void ComponentTransform::RecalculateLocalMatrix() const {
    localMatrix = glm::mat4(1.0f);
    localMatrix = glm::translate(localMatrix, position);
    localMatrix = glm::rotate(localMatrix, glm::radians(rotation.x), glm::vec3(1, 0, 0));
    localMatrix = glm::rotate(localMatrix, glm::radians(rotation.y), glm::vec3(0, 1, 0));
    localMatrix = glm::rotate(localMatrix, glm::radians(rotation.z), glm::vec3(0, 0, 1));
    localMatrix = glm::scale(localMatrix, scale);
    localDirty = false;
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

glm::vec3 ComponentTransform::GetGlobalPosition() const {
    const glm::mat4& global = GetGlobalMatrix();
    return glm::vec3(global[3]);
}

glm::vec3 ComponentTransform::GetForward() const {
    const glm::mat4& global = GetGlobalMatrix();
    return glm::normalize(glm::vec3(-global[2])); // -Z forward (OpenGL convention)
}

glm::vec3 ComponentTransform::GetUp() const {
    const glm::mat4& global = GetGlobalMatrix();
    return glm::normalize(glm::vec3(global[1]));
}

glm::vec3 ComponentTransform::GetRight() const {
    const glm::mat4& global = GetGlobalMatrix();
    return glm::normalize(glm::vec3(global[0]));
}
