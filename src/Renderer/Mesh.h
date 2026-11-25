#pragma once

#include <glad/glad.h>
#include <glm/glm.hpp>
#include "AABB.h"
#include <vector>
#include <string>

struct Vertex {
    glm::vec3 position{0.0f};
    glm::vec3 normal{0.0f, 1.0f, 0.0f};
    glm::vec3 color{1.0f};
    glm::vec2 texCoords{0.0f};

    Vertex() = default;

    // Backward-compatible constructor with primitive library (position, color, texCoords)
    Vertex(const glm::vec3& pos, const glm::vec3& col, const glm::vec2& uv)
        : position(pos), normal(0.0f, 1.0f, 0.0f), color(col), texCoords(uv) {}

    // Full constructor (position, normal, color, texCoords)
    Vertex(const glm::vec3& pos, const glm::vec3& norm, const glm::vec3& col, const glm::vec2& uv)
        : position(pos), normal(norm), color(col), texCoords(uv) {}
};

class Mesh {
public:
    Mesh();
    Mesh(const std::vector<Vertex>& vertices, const std::vector<unsigned int>& indices = {});
    ~Mesh();

    void Setup(const std::vector<Vertex>& vertices, const std::vector<unsigned int>& indices = {});
    void Draw() const;
    void DrawArrays() const;
    void DrawElements() const;
    void DrawLines() const;

    bool IsIndexed() const { return indexCount > 0; }
    size_t GetVertexCount() const { return vertexCount; }
    size_t GetIndexCount() const { return indexCount; }
    size_t GetFaceCount() const { return indexCount > 0 ? (indexCount / 3) : (vertexCount / 3); }

    GLuint GetVAO() const { return vao; }
    GLuint GetVBO() const { return vbo; }
    GLuint GetEBO() const { return ebo; }

    const std::vector<Vertex>& GetVertices() const { return verticesData; }
    const std::vector<unsigned int>& GetIndices() const { return indicesData; }

    const std::string& GetName() const { return name; }
    void SetName(const std::string& n) { name = n; }

    const AABB& GetAABB() const { return localAABB; }
    const AABB& GetLocalAABB() const { return localAABB; }

    // Ray-Triangle intersection test in mesh local coordinates
    bool IntersectRayTriangles(const Ray& localRay, float& closestHitDist) const;

private:
    void CleanUp();

    std::string name;
    AABB localAABB;
    std::vector<Vertex> verticesData;
    std::vector<unsigned int> indicesData;

    GLuint vao = 0;
    GLuint vbo = 0;
    GLuint ebo = 0;
    size_t vertexCount = 0;
    size_t indexCount = 0;
};
