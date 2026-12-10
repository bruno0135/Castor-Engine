#pragma once

#include "Scene/Component.h"
#include "Renderer/Mesh.h"
#include "Renderer/NormalVisualizer.h"
#include "Renderer/AABB.h"
#include "Resources/UUID.h"
#include "Resources/ResourceMesh.h"
#include <glad/glad.h>
#include <glm/glm.hpp>
#include <array>
#include <memory>
#include <string>
#include <vector>

class ComponentMesh : public Component {
public:
    ComponentMesh(GameObject* owner);
    ComponentMesh(GameObject* owner, std::shared_ptr<Mesh> mesh);
    ComponentMesh(GameObject* owner, std::shared_ptr<Castor::ResourceMesh> resourceMesh);
    ComponentMesh(GameObject* owner, GLuint vao, GLuint vbo, GLuint ebo,
                  unsigned int numVertices, unsigned int numIndices, unsigned int numFaces);
    ~ComponentMesh() override;

    // Component lifecycle
    bool Init() override;
    void Update() override;
    bool CleanUp() override;

    // --- OpenGL Buffers (VAO, VBO, EBO) ---
    GLuint GetVAO() const { return mesh ? mesh->GetVAO() : vao; }
    GLuint GetVBO() const { return mesh ? mesh->GetVBO() : vbo; }
    GLuint GetEBO() const { return mesh ? mesh->GetEBO() : ebo; }

    // --- Vertex and Face/Triangle Counts ---
    unsigned int GetNumVertices() const { return mesh ? static_cast<unsigned int>(mesh->GetVertexCount()) : numVertices; }
    unsigned int GetNumIndices() const { return mesh ? static_cast<unsigned int>(mesh->GetIndexCount()) : numIndices; }
    unsigned int GetNumFaces() const { return mesh ? static_cast<unsigned int>(mesh->GetFaceCount()) : numFaces; }
    unsigned int GetNumTriangles() const { return GetNumFaces(); }

    size_t GetVertexCount() const { return GetNumVertices(); }
    size_t GetIndexCount() const { return GetNumIndices(); }
    size_t GetFaceCount() const { return GetNumFaces(); }

    // --- Rendering ---
    // Binds VAO and calls glDrawElements (or glDrawArrays as fallback if non-indexed)
    void Draw() const;

    // --- Mesh & Buffer Assignment ---
    void SetMesh(std::shared_ptr<Mesh> mesh);
    void SetResource(std::shared_ptr<Castor::ResourceMesh> resMesh);
    std::shared_ptr<Castor::ResourceMesh> GetResource() const { return resourceMesh; }
    Castor::UID GetResourceUID() const { return resourceUID; }
    Mesh* GetMesh() const { return mesh.get(); }
    std::shared_ptr<Mesh> GetMeshShared() const { return mesh; }
    bool HasMesh() const { return mesh != nullptr || vao != 0; }

    void SetBuffers(GLuint vao, GLuint vbo, GLuint ebo,
                    unsigned int numVertices, unsigned int numIndices, unsigned int numFaces);
    void LoadBuffers(const std::vector<Vertex>& vertices, const std::vector<unsigned int>& indices = {});

    const std::string& GetMeshName() const;
    void SetMeshName(const std::string& name);

    // --- Normal Visualization Options  ---
    bool showVertexNormals = false;
    bool showFaceNormals   = false;
    float normalLineLength = 0.15f;

    // Renderiza las líneas de normales si algún flag está activo.
    void DrawNormals(const glm::mat4& model,
                     const glm::mat4& view,
                     const glm::mat4& projection) const;

    // --- Bounding Volumes (AABB / OBB) & Ray Intersection ---
    const AABB& GetLocalAABB() const { return localAABB; }
    const AABB& GetGlobalAABB() const;
    std::array<glm::vec3, 8> GetOBBCorners() const;
    bool IntersectRay(const Ray& worldRay, float& outHitDist, bool testTriangles = true) const;

    bool showAABB = false; // Bounding Box AABB alineada con los ejes del mundo
    bool showOBB  = false; // Bounding Box OBB orientada según el GameObject
    glm::vec4 aabbColor{0.2f, 1.0f, 0.2f, 1.0f}; // Verde para AABB
    glm::vec4 obbColor{0.2f, 0.6f, 1.0f, 1.0f};  // Azul para OBB

    void DrawAABB(const glm::mat4& view, const glm::mat4& projection) const;

private:
    void ResetBuffers();
    void ResetGPUBuffers();
    void ReleaseCurrentResource();
    void AssignMeshInternal(std::shared_ptr<Mesh> newMesh);

    std::shared_ptr<Castor::ResourceMesh> resourceMesh;
    Castor::UID resourceUID = Castor::INVALID_UID;
    std::shared_ptr<Mesh> mesh;
    std::string meshName{"Mesh"};
    AABB localAABB;
    mutable AABB globalAABB;

    // OpenGL buffer identifiers
    GLuint vao = 0;
    GLuint vbo = 0;
    GLuint ebo = 0;

    // Geometry statistics
    unsigned int numVertices = 0;
    unsigned int numIndices = 0;
    unsigned int numFaces = 0; // Number of triangles

    bool ownsBuffers = false;

    // Visualizador de normales 
    std::unique_ptr<NormalVisualizer> normalVisualizer;
};
