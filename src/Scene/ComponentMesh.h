#pragma once

#include "Scene/Component.h"
#include "Renderer/Mesh.h"
#include <memory>

class ComponentMesh : public Component {
public:
    ComponentMesh(GameObject* owner);
    ComponentMesh(GameObject* owner, std::shared_ptr<Mesh> mesh);
    ~ComponentMesh() override = default;

    void Update() override;

    // --- Mesh data ---
    void SetMesh(std::shared_ptr<Mesh> mesh);
    Mesh* GetMesh() const { return mesh.get(); }
    std::shared_ptr<Mesh> GetMeshShared() const { return mesh; }
    bool HasMesh() const { return mesh != nullptr; }

    // --- Draw ---
    void Draw() const;

    // --- Mesh info ---
    size_t GetVertexCount() const { return mesh ? mesh->GetVertexCount() : 0; }
    size_t GetFaceCount() const { return mesh ? mesh->GetFaceCount() : 0; }
    size_t GetIndexCount() const { return mesh ? mesh->GetIndexCount() : 0; }

    // --- Debug draw options ---
    bool showVertexNormals = false;
    bool showFaceNormals = false;
    float normalLineLength = 0.15f;

private:
    std::shared_ptr<Mesh> mesh;
};
