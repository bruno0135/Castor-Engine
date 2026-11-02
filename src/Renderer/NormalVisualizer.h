#pragma once

#include <glad/glad.h>
#include <glm/glm.hpp>
#include <vector>
#include <memory>

struct Vertex;
class Mesh;
class Shader;

// NormalVisualizer builds and renders debug normal lines for a Mesh using GL_LINES.
// - Vertex normals: one magenta line per vertex, from the vertex position along its normal.
// - Face normals:   one cyan line per triangle, from the triangle centroid along the face normal.
// Uses a dedicated lightweight shader (no texturing).
class NormalVisualizer {
public:
    NormalVisualizer();
    ~NormalVisualizer();

    NormalVisualizer(const NormalVisualizer&) = delete;
    NormalVisualizer& operator=(const NormalVisualizer&) = delete;

    // Build GPU buffers from a Mesh. Call once after assigning a mesh.
    void Build(const Mesh& mesh);

    // Release all GPU resources
    void CleanUp();

    // Render vertex normal lines.
    // lineLength: length in world units; color: default magenta (FF00FF).
    void DrawVertexNormals(const glm::mat4& model, const glm::mat4& view, const glm::mat4& projection,
                           float lineLength, const glm::vec4& color = {1.0f, 0.0f, 1.0f, 1.0f}) const;

    // Render face normal lines.
    // lineLength: length in world units; color: default cyan (00FFFF).
    void DrawFaceNormals(const glm::mat4& model, const glm::mat4& view, const glm::mat4& projection,
                         float lineLength, const glm::vec4& color = {0.0f, 1.0f, 1.0f, 1.0f}) const;

    bool HasVertexNormals() const { return vertexNormalVAO != 0 && vertexNormalCount > 0; }
    bool HasFaceNormals()   const { return faceNormalVAO  != 0 && faceNormalCount  > 0; }

    static Shader* GetOrCreateShader();
    static void    DestroyShader();

private:
    // Build interleaved VBO: [origin.xyz | direction.xyz] per GL line endpoint.
    // Each GL_LINE segment = 2 points with same origin and same unit direction.
    // Vertex shader scales the tip by u_lineLength.
    void BuildVertexNormalBuffer(const std::vector<Vertex>& vertices);
    void BuildFaceNormalBuffer  (const std::vector<Vertex>& vertices,
                                 const std::vector<unsigned int>& indices);

    void UploadBuffer(GLuint& vao, GLuint& vbo, GLsizei& count,
                      const std::vector<float>& data);

    void DrawBuffer(GLuint vao, GLsizei count,
                    const glm::mat4& model, const glm::mat4& view, const glm::mat4& projection,
                    float lineLength, const glm::vec4& color) const;

    // Vertex normal lines
    GLuint  vertexNormalVAO   = 0;
    GLuint  vertexNormalVBO   = 0;
    GLsizei vertexNormalCount = 0; // total GL vertices (2 per normal line)

    // Face normal lines
    GLuint  faceNormalVAO   = 0;
    GLuint  faceNormalVBO   = 0;
    GLsizei faceNormalCount = 0;

    // Shared shader across all NormalVisualizer instances
    static Shader* s_shader;
    static int     s_refCount;
};
