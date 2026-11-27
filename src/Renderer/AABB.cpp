#include "Renderer/AABB.h"
#include "Renderer/Shader.h"
#include "Core/Globals.h"
#include <glad/glad.h>
#include <memory>

static GLuint s_aabbVAO = 0;
static GLuint s_aabbVBO = 0;
static GLuint s_aabbEBO = 0;
static GLuint s_lineVAO = 0;
static GLuint s_lineVBO = 0;
static std::unique_ptr<Shader> s_aabbShader = nullptr;

static const char* kAABBVertSrc = R"(#version 460 core
layout (location = 0) in vec3 aPos;

uniform mat4 u_view;
uniform mat4 u_projection;

void main() {
    gl_Position = u_projection * u_view * vec4(aPos, 1.0f);
}
)";

static const char* kAABBFragSrc = R"(#version 460 core
out vec4 FragColor;
uniform vec4 u_color;

void main() {
    FragColor = u_color;
}
)";

static void InitAABBGL() {
    if (s_aabbVAO != 0) return;

    glGenVertexArrays(1, &s_aabbVAO);
    glGenBuffers(1, &s_aabbVBO);
    glGenBuffers(1, &s_aabbEBO);

    glBindVertexArray(s_aabbVAO);

    // 8 3D vertices
    glBindBuffer(GL_ARRAY_BUFFER, s_aabbVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(glm::vec3) * 8, nullptr, GL_DYNAMIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(glm::vec3), (void*)0);
    glEnableVertexAttribArray(0);

    // 12 lines connect 8 corners
    static const unsigned int indices[24] = {
        0, 1,  1, 2,  2, 3,  3, 0, // Face 1 (Z min)
        4, 5,  5, 6,  6, 7,  7, 4, // Face 2 (Z max)
        0, 4,  1, 5,  2, 6,  3, 7  // Vertical edges connecting Face 1 & 2
    };

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, s_aabbEBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);

    glBindVertexArray(0);

    s_aabbShader = std::make_unique<Shader>();
    if (!s_aabbShader->LoadFromSource(kAABBVertSrc, kAABBFragSrc)) {
        LOG("[AABB] Failed to compile AABB wireframe shader!");
        s_aabbShader.reset();
    }
}

void AABB::DrawWireframe(const std::array<glm::vec3, 8>& corners,
                          const glm::mat4& view, const glm::mat4& projection,
                          const glm::vec4& color) {
    InitAABBGL();
    if (!s_aabbShader || s_aabbVAO == 0) return;

    // Update 8 corners in dynamic VBO
    glBindBuffer(GL_ARRAY_BUFFER, s_aabbVBO);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(glm::vec3) * 8, corners.data());
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    s_aabbShader->Use();
    s_aabbShader->SetMat4("u_view", view);
    s_aabbShader->SetMat4("u_projection", projection);
    s_aabbShader->SetVec4("u_color", color);

    glBindVertexArray(s_aabbVAO);
    glDrawElements(GL_LINES, 24, GL_UNSIGNED_INT, 0);
    glBindVertexArray(0);

    s_aabbShader->Unuse();
}

void AABB::Draw(const glm::mat4& view, const glm::mat4& projection,
                const glm::vec4& color) const {
    if (!IsValid()) return;
    DrawWireframe(GetCorners(), view, projection, color);
}

void AABB::DrawLine(const glm::vec3& start, const glm::vec3& end,
                    const glm::mat4& view, const glm::mat4& projection,
                    const glm::vec4& color) {
    InitAABBGL();
    if (!s_aabbShader) return;

    if (s_lineVAO == 0) {
        glGenVertexArrays(1, &s_lineVAO);
        glGenBuffers(1, &s_lineVBO);

        glBindVertexArray(s_lineVAO);
        glBindBuffer(GL_ARRAY_BUFFER, s_lineVBO);
        glBufferData(GL_ARRAY_BUFFER, sizeof(glm::vec3) * 2, nullptr, GL_DYNAMIC_DRAW);

        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(glm::vec3), (void*)0);
        glEnableVertexAttribArray(0);

        glBindVertexArray(0);
    }

    glm::vec3 linePoints[2] = { start, end };
    glBindBuffer(GL_ARRAY_BUFFER, s_lineVBO);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(linePoints), linePoints);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    s_aabbShader->Use();
    s_aabbShader->SetMat4("u_view", view);
    s_aabbShader->SetMat4("u_projection", projection);
    s_aabbShader->SetVec4("u_color", color);

    glBindVertexArray(s_lineVAO);
    glDrawArrays(GL_LINES, 0, 2);
    glBindVertexArray(0);

    s_aabbShader->Unuse();
}

void AABB::CleanUpGL() {
    if (s_lineVAO != 0) {
        glDeleteVertexArrays(1, &s_lineVAO);
        s_lineVAO = 0;
    }
    if (s_lineVBO != 0) {
        glDeleteBuffers(1, &s_lineVBO);
        s_lineVBO = 0;
    }
    if (s_aabbEBO != 0) {
        glDeleteBuffers(1, &s_aabbEBO);
        s_aabbEBO = 0;
    }
    if (s_aabbVBO != 0) {
        glDeleteBuffers(1, &s_aabbVBO);
        s_aabbVBO = 0;
    }
    if (s_aabbVAO != 0) {
        glDeleteVertexArrays(1, &s_aabbVAO);
        s_aabbVAO = 0;
    }
    s_aabbShader.reset();
}
