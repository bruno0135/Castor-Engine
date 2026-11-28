#include "Renderer/DebugDraw.h"
#include "Renderer/Shader.h"
#include "Scene/Octree.h"
#include "Core/Globals.h"
#include <glad/glad.h>
#include <algorithm>

std::vector<DebugVertex> DebugDraw::s_lines;
std::vector<DebugRaycastInfo> DebugDraw::s_raycasts;
GLuint DebugDraw::s_vao = 0;
GLuint DebugDraw::s_vbo = 0;
Shader* DebugDraw::s_shader = nullptr;

// Default configuration settings
bool DebugDraw::showRaycastLines = true;
bool DebugDraw::showHitPointMarker = true;
float DebugDraw::defaultRayLength = 60.0f;
glm::vec4 DebugDraw::rayHitColor{0.15f, 1.0f, 0.35f, 1.0f};  // Bright neon green
glm::vec4 DebugDraw::rayMissColor{1.0f, 0.25f, 0.20f, 0.9f}; // Bright red/orange
float DebugDraw::hitMarkerSize = 0.25f;
bool DebugDraw::keepRaycastHistory = false;
int DebugDraw::maxRaycastHistory = 10;

bool DebugDraw::showFrustumCullingEdges = true;
glm::vec4 DebugDraw::frustumColor{1.0f, 0.85f, 0.15f, 1.0f}; // Amber / Gold

bool DebugDraw::showSelectedAABB = true;
glm::vec4 DebugDraw::selectedAABBColor{1.0f, 0.9f, 0.1f, 1.0f}; // Bright yellow

OctreeDrawMode DebugDraw::octreeDrawMode = OctreeDrawMode::AllNodes;
bool DebugDraw::octreeColorByDepth = true;

static const char* kDebugVertSrc = R"(#version 460 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec4 aColor;

uniform mat4 u_view;
uniform mat4 u_projection;

out vec4 vColor;

void main() {
    vColor = aColor;
    gl_Position = u_projection * u_view * vec4(aPos, 1.0f);
}
)";

static const char* kDebugFragSrc = R"(#version 460 core
in vec4 vColor;
out vec4 FragColor;

void main() {
    FragColor = vColor;
}
)";

void DebugDraw::Init() {
    if (s_vao != 0) return;

    glGenVertexArrays(1, &s_vao);
    glGenBuffers(1, &s_vbo);

    glBindVertexArray(s_vao);
    glBindBuffer(GL_ARRAY_BUFFER, s_vbo);

    // Initial allocate for dynamic line stream
    glBufferData(GL_ARRAY_BUFFER, sizeof(DebugVertex) * 2048, nullptr, GL_DYNAMIC_DRAW);

    // Pos (vec3)
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(DebugVertex), (void*)offsetof(DebugVertex, position));

    // Color (vec4)
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(DebugVertex), (void*)offsetof(DebugVertex, color));

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    s_shader = new Shader();
    if (!s_shader->LoadFromSource(kDebugVertSrc, kDebugFragSrc)) {
        LOG("[DebugDraw] Failed to compile debug line shader!");
        delete s_shader;
        s_shader = nullptr;
    }
}

void DebugDraw::CleanUp() {
    if (s_vbo != 0) {
        glDeleteBuffers(1, &s_vbo);
        s_vbo = 0;
    }
    if (s_vao != 0) {
        glDeleteVertexArrays(1, &s_vao);
        s_vao = 0;
    }
    if (s_shader) {
        delete s_shader;
        s_shader = nullptr;
    }
    s_lines.clear();
    s_raycasts.clear();
}

void DebugDraw::DrawLine(const glm::vec3& start, const glm::vec3& end, const glm::vec4& color) {
    s_lines.push_back({start, color});
    s_lines.push_back({end, color});
}

void DebugDraw::DrawRay(const glm::vec3& origin, const glm::vec3& direction, float length, const glm::vec4& color) {
    glm::vec3 end = origin + glm::normalize(direction) * length;
    DrawLine(origin, end, color);
}

void DebugDraw::DrawCross(const glm::vec3& center, float size, const glm::vec4& color) {
    float h = size * 0.5f;
    DrawLine(center - glm::vec3(h, 0.0f, 0.0f), center + glm::vec3(h, 0.0f, 0.0f), color);
    DrawLine(center - glm::vec3(0.0f, h, 0.0f), center + glm::vec3(0.0f, h, 0.0f), color);
    DrawLine(center - glm::vec3(0.0f, 0.0f, h), center + glm::vec3(0.0f, 0.0f, h), color);
}

void DebugDraw::DrawBox(const AABB& aabb, const glm::vec4& color) {
    if (!aabb.IsValid()) return;
    DrawBox(aabb.GetCorners(), color);
}

void DebugDraw::DrawBox(const std::array<glm::vec3, 8>& c, const glm::vec4& color) {
    // Face 1 (Z min)
    DrawLine(c[0], c[1], color);
    DrawLine(c[1], c[2], color);
    DrawLine(c[2], c[3], color);
    DrawLine(c[3], c[0], color);

    // Face 2 (Z max)
    DrawLine(c[4], c[5], color);
    DrawLine(c[5], c[6], color);
    DrawLine(c[6], c[7], color);
    DrawLine(c[7], c[4], color);

    // Connecting edges
    DrawLine(c[0], c[4], color);
    DrawLine(c[1], c[5], color);
    DrawLine(c[2], c[6], color);
    DrawLine(c[3], c[7], color);
}

void DebugDraw::DrawFrustum(const Frustum& frustum, const glm::vec4& color, const glm::vec3* cameraPos) {
    const auto& c = frustum.GetCorners();

    // Near rectangle (0, 1, 2, 3)
    DrawLine(c[0], c[1], color);
    DrawLine(c[1], c[2], color);
    DrawLine(c[2], c[3], color);
    DrawLine(c[3], c[0], color);

    // Far rectangle (4, 5, 6, 7)
    DrawLine(c[4], c[5], color);
    DrawLine(c[5], c[6], color);
    DrawLine(c[6], c[7], color);
    DrawLine(c[7], c[4], color);

    // 4 Connecting edges between near and far corners
    DrawLine(c[0], c[4], color);
    DrawLine(c[1], c[5], color);
    DrawLine(c[2], c[6], color);
    DrawLine(c[3], c[7], color);

    // If camera position (apex) is specified, draw 4 pyramid edges from apex to near corners
    if (cameraPos) {
        glm::vec4 apexCol = color * glm::vec4(1.0f, 1.0f, 1.0f, 0.75f);
        DrawLine(*cameraPos, c[0], apexCol);
        DrawLine(*cameraPos, c[1], apexCol);
        DrawLine(*cameraPos, c[2], apexCol);
        DrawLine(*cameraPos, c[3], apexCol);
    }
}

glm::vec4 DebugDraw::GetDepthColor(int depth) {
    switch (depth) {
        case 0: return {1.0f, 0.25f, 0.25f, 1.0f}; // Level 0 (Raiz): Rojo
        case 1: return {1.0f, 0.60f, 0.10f, 1.0f}; // Level 1: Naranja
        case 2: return {1.0f, 0.90f, 0.15f, 1.0f}; // Level 2: Amarillo
        case 3: return {0.20f, 1.0f, 0.35f, 1.0f}; // Level 3: Verde
        case 4: return {0.10f, 0.85f, 1.0f, 1.0f}; // Level 4: Cyan
        case 5: return {0.35f, 0.50f, 1.0f, 1.0f}; // Level 5: Azul
        default: return {0.90f, 0.30f, 0.90f, 1.0f}; // Level 6+: Magenta / Violeta
    }
}

void DebugDraw::DrawOctreeNode(const OctreeNode* node, OctreeDrawMode mode, bool colorByDepth, const glm::vec4& uniformColor) {
    if (!node) return;

    bool shouldDrawBounds = true;
    if (mode == OctreeDrawMode::LeavesOnly && !node->IsLeaf()) {
        shouldDrawBounds = false;
    } else if (mode == OctreeDrawMode::OccupiedOnly && node->objects.empty()) {
        shouldDrawBounds = false;
    }

    if (shouldDrawBounds) {
        glm::vec4 color = colorByDepth ? GetDepthColor(node->depth) : uniformColor;
        DrawBox(node->bounds, color);
    }

    if (!node->IsLeaf()) {
        for (int i = 0; i < 8; ++i) {
            DrawOctreeNode(node->children[i].get(), mode, colorByDepth, uniformColor);
        }
    }
}

void DebugDraw::DrawOctree(const Octree* octree, OctreeDrawMode mode, bool colorByDepth, const glm::vec4& uniformColor) {
    if (!octree || octree->IsEmpty()) return;
    DrawOctreeNode(octree->GetRoot(), mode, colorByDepth, uniformColor);
}

void DebugDraw::RecordRaycast(const glm::vec3& origin, const glm::vec3& direction, float distance, bool hasHit, const std::string& hitName) {
    DebugRaycastInfo info;
    info.origin = origin;
    info.direction = glm::normalize(direction);
    info.distance = distance;
    info.hasHit = hasHit;
    info.hitPoint = origin + info.direction * distance;
    info.hitObjectName = hitName;

    if (!keepRaycastHistory) {
        s_raycasts.clear();
    }
    s_raycasts.push_back(info);

    if (static_cast<int>(s_raycasts.size()) > maxRaycastHistory) {
        s_raycasts.erase(s_raycasts.begin());
    }
}

void DebugDraw::ClearRaycasts() {
    s_raycasts.clear();
}

const DebugRaycastInfo* DebugDraw::GetLastRaycast() {
    if (s_raycasts.empty()) return nullptr;
    return &s_raycasts.back();
}

void DebugDraw::Clear() {
    s_lines.clear();
}

void DebugDraw::Render(const glm::mat4& view, const glm::mat4& projection) {
    Init();
    if (!s_shader || s_vao == 0) return;

    // Automatically draw recorded raycasts if enabled
    if (showRaycastLines && !s_raycasts.empty()) {
        for (const auto& ray : s_raycasts) {
            glm::vec4 color = ray.hasHit ? rayHitColor : rayMissColor;
            float len = ray.hasHit ? ray.distance : defaultRayLength;
            glm::vec3 endPt = ray.origin + ray.direction * len;

            DrawLine(ray.origin, endPt, color);

            if (ray.hasHit && showHitPointMarker) {
                DrawCross(ray.hitPoint, hitMarkerSize, color);
            }
        }
    }

    if (s_lines.empty()) return;

    glBindBuffer(GL_ARRAY_BUFFER, s_vbo);
    glBufferData(GL_ARRAY_BUFFER, s_lines.size() * sizeof(DebugVertex), s_lines.data(), GL_DYNAMIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    s_shader->Use();
    s_shader->SetMat4("u_view", view);
    s_shader->SetMat4("u_projection", projection);

    glBindVertexArray(s_vao);
    glDrawArrays(GL_LINES, 0, static_cast<GLsizei>(s_lines.size()));
    glBindVertexArray(0);

    s_shader->Unuse();

    // Reset lines after rendering for next frame
    s_lines.clear();
}
