#pragma once

#include "Scene/Component.h"
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

class ComponentTransform : public Component {
public:
    ComponentTransform(GameObject* owner);
    ~ComponentTransform() override = default;

    void Update() override;

    // --- Local transform (relative to parent) ---
    const glm::vec3& GetPosition() const { return position; }
    const glm::vec3& GetRotation() const { return rotation; }
    const glm::vec3& GetScale() const { return scale; }

    void SetPosition(const glm::vec3& pos);
    void SetRotation(const glm::vec3& eulerDegrees);
    void SetScale(const glm::vec3& scl);

    void Translate(const glm::vec3& delta);
    void Rotate(const glm::vec3& eulerDeltaDegrees);

    // --- Computed matrices ---
    const glm::mat4& GetLocalMatrix() const;
    const glm::mat4& GetGlobalMatrix() const;

    // Forces recomputation of cached matrices
    void MarkDirty();

    // --- Convenience ---
    glm::vec3 GetGlobalPosition() const;
    glm::vec3 GetForward() const;
    glm::vec3 GetUp() const;
    glm::vec3 GetRight() const;

private:
    void RecalculateLocalMatrix() const;
    void RecalculateGlobalMatrix() const;

    glm::vec3 position{0.0f, 0.0f, 0.0f};
    glm::vec3 rotation{0.0f, 0.0f, 0.0f}; // Euler angles in degrees (pitch, yaw, roll)
    glm::vec3 scale{1.0f, 1.0f, 1.0f};

    // Cached matrices (mutable for lazy evaluation in const getters)
    mutable glm::mat4 localMatrix{1.0f};
    mutable glm::mat4 globalMatrix{1.0f};
    mutable bool localDirty = true;
    mutable bool globalDirty = true;
};
