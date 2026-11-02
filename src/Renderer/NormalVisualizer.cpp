#include "NormalVisualizer.h"
#include "Renderer/Mesh.h"
#include "Renderer/Shader.h"
#include "Core/Globals.h"
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

// ─── Static shared state ──────────────────────────────────────────────────────
Shader* NormalVisualizer::s_shader   = nullptr;
int     NormalVisualizer::s_refCount = 0;

// Vertex shader:
//   - attrib 0 (aPos): origin point (world-space, stored in VBO for BOTH endpoints)
//   - attrib 1 (aDir): unit normal direction (same value for both endpoints)
//   - gl_VertexID % 2 == 0  → origin position
//   - gl_VertexID % 2 == 1  → origin + dir * lineLength  (the tip)
// This lets us render all segments in ONE glDrawArrays(GL_LINES) call.
static const char* kNormalVertSrc = R"(
#version 460 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aDir;

uniform mat4  u_model;
uniform mat4  u_view;
uniform mat4  u_projection;
uniform float u_lineLength;

void main() {
    vec3 worldPos;
    if (gl_VertexID % 2 == 0) {
        worldPos = aPos;                       // origin
    } else {
        worldPos = aPos + aDir * u_lineLength; // tip
    }
    gl_Position = u_projection * u_view * u_model * vec4(worldPos, 1.0);
}
)";

// Single-color fragment shader
static const char* kNormalFragSrc = R"(
#version 460 core
out vec4 FragColor;
uniform vec4 u_color;
void main() {
    FragColor = u_color;
}
)";

// ─── Constructor / Destructor ─────────────────────────────────────────────────
NormalVisualizer::NormalVisualizer() {
    ++s_refCount;
    GetOrCreateShader();
}

NormalVisualizer::~NormalVisualizer() {
    CleanUp();
    --s_refCount;
    if (s_refCount <= 0) {
        DestroyShader();
    }
}

// ─── Public API ───────────────────────────────────────────────────────────────
void NormalVisualizer::Build(const Mesh& mesh) {
    CleanUp();

    const auto& vertices = mesh.GetVertices();
    const auto& indices  = mesh.GetIndices();

    if (!vertices.empty()) {
        BuildVertexNormalBuffer(vertices);
        BuildFaceNormalBuffer(vertices, indices);
    }
}

void NormalVisualizer::CleanUp() {
    if (vertexNormalVAO != 0) {
        glDeleteVertexArrays(1, &vertexNormalVAO);
        glDeleteBuffers(1, &vertexNormalVBO);
        vertexNormalVAO   = 0;
        vertexNormalVBO   = 0;
        vertexNormalCount = 0;
    }
    if (faceNormalVAO != 0) {
        glDeleteVertexArrays(1, &faceNormalVAO);
        glDeleteBuffers(1, &faceNormalVBO);
        faceNormalVAO   = 0;
        faceNormalVBO   = 0;
        faceNormalCount = 0;
    }
}

void NormalVisualizer::DrawVertexNormals(const glm::mat4& model, const glm::mat4& view,
                                         const glm::mat4& projection, float lineLength,
                                         const glm::vec4& color) const {
    if (!HasVertexNormals() || !s_shader) return;
    DrawBuffer(vertexNormalVAO, vertexNormalCount, model, view, projection, lineLength, color);
}

void NormalVisualizer::DrawFaceNormals(const glm::mat4& model, const glm::mat4& view,
                                       const glm::mat4& projection, float lineLength,
                                       const glm::vec4& color) const {
    if (!HasFaceNormals() || !s_shader) return;
    DrawBuffer(faceNormalVAO, faceNormalCount, model, view, projection, lineLength, color);
}

// ─── Static shader helpers ────────────────────────────────────────────────────
Shader* NormalVisualizer::GetOrCreateShader() {
    if (!s_shader) {
        s_shader = new Shader();
        if (!s_shader->LoadFromSource(kNormalVertSrc, kNormalFragSrc)) {
            LOG("[NormalVisualizer] ERROR: Failed to compile normal debug shader!");
            delete s_shader;
            s_shader = nullptr;
        }
    }
    return s_shader;
}

void NormalVisualizer::DestroyShader() {
    delete s_shader;
    s_shader   = nullptr;
    s_refCount = 0;
}

// ─── Private helpers ──────────────────────────────────────────────────────────

// Sube un buffer interleaved [origin.xyz | dir.xyz] al GPU.
// Configura attrib 0 = origin (offset 0), attrib 1 = direction (offset 12 bytes).
void NormalVisualizer::UploadBuffer(GLuint& vao, GLuint& vbo, GLsizei& count,
                                    const std::vector<float>& data) {
    if (data.empty()) return;

    count = static_cast<GLsizei>(data.size() / 6); // 6 floats per GL vertex

    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);

    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(data.size() * sizeof(float)),
                 data.data(), GL_STATIC_DRAW);

    // attrib 0: aPos (origin) — 3 floats, stride = 6 floats
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE,
                          6 * static_cast<GLsizei>(sizeof(float)), (void*)0);

    // attrib 1: aDir (direction) — 3 floats, offset = 3 floats
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE,
                          6 * static_cast<GLsizei>(sizeof(float)),
                          (void*)(3 * sizeof(float)));

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

// Construye el VBO de normales por vértice.
// Para cada vértice genera DOS entradas idénticas [pos, normal]:
//   - índice par  (gl_VertexID % 2 == 0) → shader pinta el origen
//   - índice impar (gl_VertexID % 2 == 1) → shader pinta el extremo (pos + dir * len)
void NormalVisualizer::BuildVertexNormalBuffer(const std::vector<Vertex>& vertices) {
    std::vector<float> data;
    data.reserve(vertices.size() * 2 * 6); // 2 GL verts × 6 floats each

    for (const auto& v : vertices) {
        glm::vec3 n = (glm::length(v.normal) > 0.0001f)
                      ? glm::normalize(v.normal)
                      : glm::vec3(0.0f, 1.0f, 0.0f);

        // origin endpoint (gl_VertexID % 2 == 0)
        data.push_back(v.position.x); data.push_back(v.position.y); data.push_back(v.position.z);
        data.push_back(n.x);          data.push_back(n.y);          data.push_back(n.z);

        // tip endpoint   (gl_VertexID % 2 == 1)
        data.push_back(v.position.x); data.push_back(v.position.y); data.push_back(v.position.z);
        data.push_back(n.x);          data.push_back(n.y);          data.push_back(n.z);
    }

    UploadBuffer(vertexNormalVAO, vertexNormalVBO, vertexNormalCount, data);
}

// Construye el VBO de normales por cara (triángulo).
// Origen = centroide del triángulo; dirección = producto cruzado de las aristas.
void NormalVisualizer::BuildFaceNormalBuffer(const std::vector<Vertex>& vertices,
                                             const std::vector<unsigned int>& indices) {
    std::vector<float> data;

    auto addFace = [&](const Vertex& a, const Vertex& b, const Vertex& c) {
        glm::vec3 centroid = (a.position + b.position + c.position) / 3.0f;
        glm::vec3 edge1    = b.position - a.position;
        glm::vec3 edge2    = c.position - a.position;
        glm::vec3 faceNorm = glm::cross(edge1, edge2);
        if (glm::length(faceNorm) < 0.0001f) return;
        faceNorm = glm::normalize(faceNorm);

        // origin endpoint
        data.push_back(centroid.x); data.push_back(centroid.y); data.push_back(centroid.z);
        data.push_back(faceNorm.x); data.push_back(faceNorm.y); data.push_back(faceNorm.z);
        // tip endpoint
        data.push_back(centroid.x); data.push_back(centroid.y); data.push_back(centroid.z);
        data.push_back(faceNorm.x); data.push_back(faceNorm.y); data.push_back(faceNorm.z);
    };

    if (!indices.empty()) {
        for (size_t i = 0; i + 2 < indices.size(); i += 3) {
            unsigned int ia = indices[i], ib = indices[i + 1], ic = indices[i + 2];
            if (ia < vertices.size() && ib < vertices.size() && ic < vertices.size()) {
                addFace(vertices[ia], vertices[ib], vertices[ic]);
            }
        }
    } else {
        for (size_t i = 0; i + 2 < vertices.size(); i += 3) {
            addFace(vertices[i], vertices[i + 1], vertices[i + 2]);
        }
    }

    if (!data.empty()) {
        UploadBuffer(faceNormalVAO, faceNormalVBO, faceNormalCount, data);
    }
}

// Dibuja el VAO completo con GL_LINES en una sola draw call.
void NormalVisualizer::DrawBuffer(GLuint vao, GLsizei count,
                                  const glm::mat4& model, const glm::mat4& view,
                                  const glm::mat4& projection,
                                  float lineLength, const glm::vec4& color) const {
    if (!s_shader || vao == 0 || count == 0) return;

    s_shader->Use();
    s_shader->SetMat4("u_model",      model);
    s_shader->SetMat4("u_view",       view);
    s_shader->SetMat4("u_projection", projection);
    s_shader->SetFloat("u_lineLength", lineLength);
    s_shader->SetVec4("u_color",      color);

    glBindVertexArray(vao);
    glDrawArrays(GL_LINES, 0, count); // un único draw call; gl_VertexID distingue origen/punta
    glBindVertexArray(0);

    s_shader->Unuse();
}
