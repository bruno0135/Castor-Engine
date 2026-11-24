#include "Mesh.h"
#include <cstddef>

Mesh::Mesh() = default;

Mesh::Mesh(const std::vector<Vertex>& vertices, const std::vector<unsigned int>& indices) {
    Setup(vertices, indices);
}

Mesh::~Mesh() {
    CleanUp();
}

void Mesh::CleanUp() {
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
    vertexCount = 0;
    indexCount = 0;
    verticesData.clear();
    indicesData.clear();
    localAABB.Reset();
}

void Mesh::Setup(const std::vector<Vertex>& vertices, const std::vector<unsigned int>& indices) {
    std::vector<Vertex> copyVertices = vertices;
    std::vector<unsigned int> copyIndices = indices;

    CleanUp();

    verticesData = std::move(copyVertices);
    indicesData = std::move(copyIndices);
    vertexCount = verticesData.size();
    indexCount = indicesData.size();

    // Calculate local AABB from vertices
    localAABB.Reset();
    for (const auto& v : verticesData) {
        localAABB.Enclose(v.position);
    }

    if (vertexCount == 0) return;

    // Create Vertex Array Object
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);

    // Create Vertex Buffer Object
    glGenBuffers(1, &vbo);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STATIC_DRAW);

    // Create Element Buffer Object if indices are provided
    if (indexCount > 0) {
        glGenBuffers(1, &ebo);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);
    }

    // Vertex Attributes Configuration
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

    // Unbind VAO (EBO remains bound to VAO, do not unbind EBO before VAO)
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void Mesh::Draw() const {
    if (vao == 0) return;

    glBindVertexArray(vao);
    if (indexCount > 0) {
        glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(indexCount), GL_UNSIGNED_INT, 0);
    } else {
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(vertexCount));
    }
    glBindVertexArray(0);
}

void Mesh::DrawArrays() const {
    if (vao == 0 || vertexCount == 0) return;

    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(vertexCount));
    glBindVertexArray(0);
}

void Mesh::DrawElements() const {
    if (vao == 0 || indexCount == 0) return;

    glBindVertexArray(vao);
    glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(indexCount), GL_UNSIGNED_INT, 0);
    glBindVertexArray(0);
}

void Mesh::DrawLines() const {
    if (vao == 0 || vertexCount == 0) return;

    glBindVertexArray(vao);
    glDrawArrays(GL_LINES, 0, static_cast<GLsizei>(vertexCount));
    glBindVertexArray(0);
}
