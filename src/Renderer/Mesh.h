#pragma once

#include <glad/glad.h>
#include <glm/glm.hpp>
#include <vector>

struct Vertex {
    glm::vec3 position{0.0f};
    glm::vec3 color{1.0f};
    glm::vec2 texCoords{0.0f};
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

private:
    void CleanUp();

    GLuint vao = 0;
    GLuint vbo = 0;
    GLuint ebo = 0;
    size_t vertexCount = 0;
    size_t indexCount = 0;
};
