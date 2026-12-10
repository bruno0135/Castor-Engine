#include "ComponentMesh.h"
#include "Scene/GameObject.h"
#include "Scene/ComponentTransform.h"
#include "Core/Application.h"
#include "Modules/ModuleResources.h"
#include "Core/Globals.h"
#include <glm/glm.hpp>
#include <cstddef>

ComponentMesh::ComponentMesh(GameObject* owner)
    : Component(owner, ComponentType::Mesh) {
}

ComponentMesh::ComponentMesh(GameObject* owner, std::shared_ptr<Mesh> mesh)
    : Component(owner, ComponentType::Mesh) {
    SetMesh(std::move(mesh));
}

ComponentMesh::ComponentMesh(GameObject* owner, std::shared_ptr<Castor::ResourceMesh> inResourceMesh)
    : Component(owner, ComponentType::Mesh) {
    SetResource(std::move(inResourceMesh));
}

ComponentMesh::ComponentMesh(GameObject* owner, GLuint vao, GLuint vbo, GLuint ebo,
                             unsigned int numVertices, unsigned int numIndices, unsigned int numFaces)
    : Component(owner, ComponentType::Mesh) {
    SetBuffers(vao, vbo, ebo, numVertices, numIndices, numFaces);
}

ComponentMesh::~ComponentMesh() {
    CleanUp();
}

bool ComponentMesh::Init() {
    return true;
}

void ComponentMesh::Update() {
    // Nothing to update per-frame currently
}

bool ComponentMesh::CleanUp() {
    ResetGPUBuffers();
    ReleaseCurrentResource();
    return true;
}

void ComponentMesh::ResetGPUBuffers() {
    normalVisualizer.reset(); // Liberar antes que los buffers GL

    if (ownsBuffers) {
        if (ebo != 0) {
            glDeleteBuffers(1, &ebo);
            ebo = 0;
        }
        if (vbo != 0) {
            glDeleteBuffers(1, &vbo);
            vbo = 0;
        }
        if (vao != 0) {
            glDeleteVertexArrays(1, &vao);
            vao = 0;
        }
        ownsBuffers = false;
    }

    ResetBuffers();
    mesh.reset();
}

void ComponentMesh::ReleaseCurrentResource() {
    if (resourceUID != Castor::INVALID_UID) {
        if (App && App->resources) {
            App->resources->ReleaseResource(resourceUID);
        } else if (resourceMesh) {
            resourceMesh->DecrementReference();
        }
        resourceUID = Castor::INVALID_UID;
    }
    resourceMesh.reset();
}

void ComponentMesh::ResetBuffers() {
    vao = 0;
    vbo = 0;
    ebo = 0;
    numVertices = 0;
    numIndices = 0;
    numFaces = 0;
    localAABB.Reset();
    globalAABB.Reset();
}

void ComponentMesh::AssignMeshInternal(std::shared_ptr<Mesh> newMesh) {
    mesh = std::move(newMesh);
    if (mesh) {
        vao = mesh->GetVAO();
        vbo = mesh->GetVBO();
        ebo = mesh->GetEBO();
        numVertices = static_cast<unsigned int>(mesh->GetVertexCount());
        numIndices = static_cast<unsigned int>(mesh->GetIndexCount());
        numFaces = static_cast<unsigned int>(mesh->GetFaceCount());
        meshName = mesh->GetName().empty() ? "Mesh" : mesh->GetName();
        localAABB = mesh->GetAABB();
        ownsBuffers = false;

        LOG("[ComponentMesh] Mesh assigned: '{}' ({} verts, {} faces, VAO: {}, VBO: {}, EBO: {})",
            meshName, numVertices, numFaces, vao, vbo, ebo);

        // Construir visualizador de normales 
        if (!mesh->GetVertices().empty()) {
            normalVisualizer = std::make_unique<NormalVisualizer>();
            normalVisualizer->Build(*mesh);
        }
    } else {
        localAABB.Reset();
    }
}

void ComponentMesh::SetMesh(std::shared_ptr<Mesh> newMesh) {
    ResetGPUBuffers();
    ReleaseCurrentResource();
    AssignMeshInternal(std::move(newMesh));
}

void ComponentMesh::SetResource(std::shared_ptr<Castor::ResourceMesh> resMesh) {
    ResetGPUBuffers();
    ReleaseCurrentResource();

    resourceMesh = std::move(resMesh);
    if (resourceMesh) {
        resourceUID = resourceMesh->GetUID();
        if (App && App->resources) {
            App->resources->AcquireResource(resourceUID);
        } else {
            if (!resourceMesh->IsLoadedInMemory()) {
                resourceMesh->LoadInMemory();
            }
            resourceMesh->IncrementReference();
        }
        AssignMeshInternal(resourceMesh->GetMesh());
    } else {
        localAABB.Reset();
    }
}

void ComponentMesh::SetBuffers(GLuint inVao, GLuint inVbo, GLuint inEbo,
                               unsigned int inNumVertices, unsigned int inNumIndices, unsigned int inNumFaces) {
    CleanUp();

    vao = inVao;
    vbo = inVbo;
    ebo = inEbo;
    numVertices = inNumVertices;
    numIndices = inNumIndices;
    numFaces = inNumFaces;
    ownsBuffers = false;
}

void ComponentMesh::LoadBuffers(const std::vector<Vertex>& vertices, const std::vector<unsigned int>& indices) {
    CleanUp();

    numVertices = static_cast<unsigned int>(vertices.size());
    numIndices = static_cast<unsigned int>(indices.size());
    numFaces = numIndices > 0 ? (numIndices / 3) : (numVertices / 3);

    localAABB.Reset();
    for (const auto& v : vertices) {
        localAABB.Enclose(v.position);
    }

    if (numVertices == 0) return;

    // Create Vertex Array Object
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);

    // Create Vertex Buffer Object
    glGenBuffers(1, &vbo);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STATIC_DRAW);

    // Create Element Buffer Object if indices are provided
    if (numIndices > 0) {
        glGenBuffers(1, &ebo);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);
    }

    // Configure vertex attribute pointers
    // 0: Position
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, position));

    // 1: Normal
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, normal));

    // 2: Color
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, color));

    // 3: Texture Coordinates
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, texCoords));

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    ownsBuffers = true;
}

void ComponentMesh::Draw() const {
    if (!IsActive()) return;

    if (mesh) {
        mesh->Draw();
        return;
    }

    if (vao == 0) return;

    // Enlazar el Vertex Array Object (incluye VBO y EBO asociados)
    glBindVertexArray(vao);

    // Renderizar mediante glDrawElements si la malla tiene índices
    if (numIndices > 0) {
        glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(numIndices), GL_UNSIGNED_INT, nullptr);
    } else if (numVertices > 0) {
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(numVertices));
    }

    // Desenlazar VAO
    glBindVertexArray(0);
}

const std::string& ComponentMesh::GetMeshName() const {
    if (mesh && !mesh->GetName().empty()) {
        return mesh->GetName();
    }
    return meshName;
}

void ComponentMesh::SetMeshName(const std::string& name) {
    meshName = name;
    if (mesh) {
        mesh->SetName(name);
    }
}

// --- Normal Visualization  ---
void ComponentMesh::DrawNormals(const glm::mat4& model,
                                const glm::mat4& view,
                                const glm::mat4& projection) const {
    if (!normalVisualizer) return;

    if (showVertexNormals && normalVisualizer->HasVertexNormals()) {
        normalVisualizer->DrawVertexNormals(
            model, view, projection, normalLineLength,
            glm::vec4(1.0f, 0.0f, 1.0f, 1.0f)); // magenta
    }

    if (showFaceNormals && normalVisualizer->HasFaceNormals()) {
        normalVisualizer->DrawFaceNormals(
            model, view, projection, normalLineLength,
            glm::vec4(0.0f, 1.0f, 1.0f, 1.0f)); // cyan
    }
}

// --- Bounding Volumes (AABB / OBB) ---
const AABB& ComponentMesh::GetGlobalAABB() const {
    if (GetOwner() && GetOwner()->GetTransform()) {
        const glm::mat4& worldMat = GetOwner()->GetTransform()->GetGlobalMatrix();
        globalAABB = localAABB.GetTransformed(worldMat);
    } else {
        globalAABB = localAABB;
    }
    return globalAABB;
}

std::array<glm::vec3, 8> ComponentMesh::GetOBBCorners() const {
    std::array<glm::vec3, 8> transformedCorners{};
    if (!localAABB.IsValid()) return transformedCorners;

    glm::mat4 worldMat(1.0f);
    if (GetOwner() && GetOwner()->GetTransform()) {
        worldMat = GetOwner()->GetTransform()->GetGlobalMatrix();
    }
    auto localCorners = localAABB.GetCorners();
    for (size_t i = 0; i < 8; ++i) {
        transformedCorners[i] = glm::vec3(worldMat * glm::vec4(localCorners[i], 1.0f));
    }
    return transformedCorners;
}

void ComponentMesh::DrawAABB(const glm::mat4& view, const glm::mat4& projection) const {
    if (!localAABB.IsValid()) return;

    if (showAABB) {
        GetGlobalAABB().Draw(view, projection, aabbColor);
    }
    if (showOBB) {
        AABB::DrawWireframe(GetOBBCorners(), view, projection, obbColor);
    }
}

bool ComponentMesh::IntersectRay(const Ray& worldRay, float& outHitDist, bool testTriangles) const {
    if (!IsActive() || !localAABB.IsValid()) return false;

    // 1. Ray-AABB intersection test in world space
    const AABB& worldAABB = GetGlobalAABB();
    float boxNear = 0.0f, boxFar = 0.0f;
    if (!worldAABB.Intersects(worldRay, boxNear, boxFar)) {
        return false;
    }

    // If triangle testing is disabled or mesh object is missing, return AABB hit
    if (!testTriangles || !mesh) {
        outHitDist = (boxNear > 0.0001f) ? boxNear : ((boxFar > 0.0001f) ? boxFar : 0.0f);
        return true;
    }

    // 2. Transform world ray into mesh local space for triangle testing
    if (GetOwner() && GetOwner()->GetTransform()) {
        const glm::mat4& worldMat = GetOwner()->GetTransform()->GetGlobalMatrix();
        glm::mat4 invWorld = glm::inverse(worldMat);

        glm::vec3 localOrigin = glm::vec3(invWorld * glm::vec4(worldRay.origin, 1.0f));
        glm::vec3 localDir = glm::normalize(glm::vec3(invWorld * glm::vec4(worldRay.direction, 0.0f)));
        Ray localRay(localOrigin, localDir);

        float localHitDist = 0.0f;
        if (mesh->IntersectRayTriangles(localRay, localHitDist)) {
            glm::vec3 localHitPoint = localRay.GetPoint(localHitDist);
            glm::vec3 worldHitPoint = glm::vec3(worldMat * glm::vec4(localHitPoint, 1.0f));
            outHitDist = glm::distance(worldRay.origin, worldHitPoint);
            return true;
        }
        return false;
    }

    outHitDist = (boxNear > 0.0001f) ? boxNear : ((boxFar > 0.0001f) ? boxFar : 0.0f);
    return true;
}
