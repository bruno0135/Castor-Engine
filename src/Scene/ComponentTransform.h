#pragma once

#include "Scene/Component.h"
#include <glm/glm.hpp>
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
    const glm::quat& GetRotation() const { return rotation; }
    const glm::vec3& GetScale() const { return scale; }

    // Angulos de Euler (grados, orden XYZ) solo para mostrar/editar en el Inspector.
    // Se guardan aparte para que el usuario vea los valores que ha escrito y no
    // una descomposicion equivalente (p.ej. 180,0,180 en vez de 0,180,0).
    const glm::vec3& GetEulerAngles() const { return eulerDegrees; }
    void SetEulerAngles(const glm::vec3& degrees);

    void SetPosition(const glm::vec3& pos);
    void SetRotation(const glm::quat& rot);
    void SetScale(const glm::vec3& scl);

    void Translate(const glm::vec3& delta);
    void Rotate(const glm::quat& delta);
    void Reset();

    // --- Local matrix calculation ---
    const glm::mat4& GetLocalMatrix() const;
    glm::mat4 CalculateLocalMatrix() const;
    void SetLocalMatrix(const glm::mat4& matrix);
    // Separa una matriz TRS en posicion, rotacion y escala
    static void Decompose(const glm::mat4& matrix, glm::vec3& outPosition, glm::quat& outRotation, glm::vec3& outScale);
    static glm::quat EulerToQuat(const glm::vec3& degrees);
    static glm::vec3 QuatToEuler(const glm::quat& rot);

    // --- Global / World matrix (combina la del padre) ---
    const glm::mat4& GetGlobalMatrix() const;

    // Invalidate cached matrices for this transform and all descendants
    void MarkDirty();

    // --- Convenience / Spatial queries ---
    glm::vec3 GetGlobalPosition() const;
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
    glm::quat rotation{1.0f, 0.0f, 0.0f, 0.0f}; // identidad (w, x, y, z)
    glm::vec3 scale{1.0f, 1.0f, 1.0f};
    glm::vec3 eulerDegrees{0.0f, 0.0f, 0.0f};

    // Cached matrices (mutable for lazy evaluation in const getters)
    mutable glm::mat4 localMatrix{1.0f};
    mutable glm::mat4 globalMatrix{1.0f};
    mutable bool localDirty = true;
    mutable bool globalDirty = true;
};
