#pragma once

#include "Scene/Component.h"
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

class ComponentTransform : public Component {
public:
    ComponentTransform(GameObject* owner);
    ~ComponentTransform() override = default;

    // Component lifecycle
    bool Init() override;
    void Update() override;
    bool CleanUp() override;

    // --- Local transform (relative to parent) ---
    const glm::vec3& GetPosition() const { return position; }
    const glm::vec3& GetRotation() const { return rotation; }
    const glm::vec3& GetEulerAngles() const { return rotation; }
    const glm::vec3& GetScale() const { return scale; }

    void SetPosition(const glm::vec3& pos);
    void SetPosition(float x, float y, float z);

    void SetRotation(const glm::vec3& eulerDegrees);
    void SetRotation(float x, float y, float z);
    void SetEulerAngles(const glm::vec3& eulerDegrees) { SetRotation(eulerDegrees); }

    void SetScale(const glm::vec3& scl);
    void SetScale(float x, float y, float z);
    void SetScale(float uniformScale);

    void Translate(const glm::vec3& delta);
    void Rotate(const glm::vec3& eulerDeltaDegrees);
    void Reset();

    // --- Local matrix calculation ---
    const glm::mat4& GetLocalMatrix() const;
    glm::mat4 CalculateLocalMatrix() const;
    void SetLocalMatrix(const glm::mat4& matrix);
    // Separa una matriz en posicion, rotacion (Euler XYZ en grados) y escala
    static void Decompose(const glm::mat4& matrix, glm::vec3& outPosition, glm::vec3& outRotation, glm::vec3& outScale);

    // --- Global / World matrix calculation (recursive combining parent's) ---
    const glm::mat4& GetGlobalMatrix() const;
    const glm::mat4& GetWorldMatrix() const { return GetGlobalMatrix(); }
    glm::mat4 CalculateWorldMatrix() const;

    // Invalidate cached matrices for this transform and all descendants
    void MarkDirty();

    // --- Convenience / Spatial queries ---
    glm::vec3 GetGlobalPosition() const;
    glm::vec3 GetWorldPosition() const { return GetGlobalPosition(); }
    glm::vec3 GetForward() const;
    glm::vec3 GetUp() const;
    glm::vec3 GetRight() const;

    // Static GameObjects cannot move / rotate / scale during Play mode
    bool IsLockedByStaticInPlayMode() const;

private:
    void RecalculateLocalMatrix() const;
    void RecalculateGlobalMatrix() const;
    void MarkGlobalDirty();

    glm::vec3 position{0.0f, 0.0f, 0.0f};
    glm::vec3 rotation{0.0f, 0.0f, 0.0f}; // Euler angles in degrees (X: Pitch, Y: Yaw, Z: Roll)
    glm::vec3 scale{1.0f, 1.0f, 1.0f};

    // Cached matrices (mutable for lazy evaluation in const getters)
    mutable glm::mat4 localMatrix{1.0f};
    mutable glm::mat4 globalMatrix{1.0f}; // worldMatrix
    mutable bool localDirty = true;
    mutable bool globalDirty = true;
};
