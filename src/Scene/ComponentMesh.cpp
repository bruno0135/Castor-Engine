#include "ComponentMesh.h"
#include "Core/Globals.h"

ComponentMesh::ComponentMesh(GameObject* owner)
    : Component(owner, ComponentType::Mesh), mesh(nullptr) {
}

ComponentMesh::ComponentMesh(GameObject* owner, std::shared_ptr<Mesh> mesh)
    : Component(owner, ComponentType::Mesh), mesh(std::move(mesh)) {
}

void ComponentMesh::Update() {
    // Nothing to update per-frame currently
}

void ComponentMesh::SetMesh(std::shared_ptr<Mesh> newMesh) {
    mesh = std::move(newMesh);
    if (mesh) {
        LOG("[ComponentMesh] Mesh assigned: '{}' ({} verts, {} faces)",
            mesh->GetName(), mesh->GetVertexCount(), mesh->GetFaceCount());
    }
}

void ComponentMesh::Draw() const {
    if (!IsActive() || !mesh) return;
    mesh->Draw();
}
