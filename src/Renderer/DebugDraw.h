#pragma once

#include "Renderer/AABB.h"
#include "Renderer/Frustum.h"
#include <glad/glad.h>
#include <glm/glm.hpp>
#include <vector>
#include <array>
#include <string>

class Octree;
class OctreeNode;
class GameObject;

enum class OctreeDrawMode {
    AllNodes = 0,
    OccupiedOnly,
    LeavesOnly
};

struct DebugRaycastInfo {
    glm::vec3 origin{0.0f};
    glm::vec3 direction{0.0f, 0.0f, -1.0f};
    float distance = 50.0f;
    bool hasHit = false;
    glm::vec3 hitPoint{0.0f};
    std::string hitObjectName;
};

struct DebugVertex {
    glm::vec3 position;
    glm::vec4 color;
};

class DebugDraw {
public:
    static void Init();
    static void CleanUp();

    // Line drawing API (buffered per frame)
    static void DrawLine(const glm::vec3& start, const glm::vec3& end, const glm::vec4& color);
    static void DrawRay(const glm::vec3& origin, const glm::vec3& direction, float length, const glm::vec4& color);
    static void DrawCross(const glm::vec3& center, float size, const glm::vec4& color);
    static void DrawBox(const AABB& aabb, const glm::vec4& color);
    static void DrawBox(const std::array<glm::vec3, 8>& corners, const glm::vec4& color);
    static void DrawFrustum(const Frustum& frustum, const glm::vec4& color, const glm::vec3* cameraPos = nullptr);
    static void DrawOctree(const Octree* octree, OctreeDrawMode mode, bool colorByDepth, const glm::vec4& uniformColor);

    // Render all buffered lines to GPU and clear vertex buffer
    static void Render(const glm::mat4& view, const glm::mat4& projection);
    static void Clear();

    // Raycast history & visualization management
    static void RecordRaycast(const glm::vec3& origin, const glm::vec3& direction, float distance, bool hasHit, const std::string& hitName = "");
    static void ClearRaycasts();
    static const std::vector<DebugRaycastInfo>& GetRaycastHistory() { return s_raycasts; }
    static const DebugRaycastInfo* GetLastRaycast();

    // Debug Draw configuration settings
    static bool showRaycastLines;
    static bool showHitPointMarker;
    static float defaultRayLength;
    static glm::vec4 rayHitColor;
    static glm::vec4 rayMissColor;
    static float hitMarkerSize;
    static bool keepRaycastHistory;
    static int maxRaycastHistory;

    // Frustum debug settings
    static bool showFrustumCullingEdges;
    static glm::vec4 frustumColor;

    // AABB debug settings
    static bool showSelectedAABB;
    static glm::vec4 selectedAABBColor;

    // Octree debug settings
    static OctreeDrawMode octreeDrawMode;
    static bool octreeColorByDepth;

private:
    static void DrawOctreeNode(const OctreeNode* node, OctreeDrawMode mode, bool colorByDepth, const glm::vec4& uniformColor);
    static glm::vec4 GetDepthColor(int depth);

    static std::vector<DebugVertex> s_lines;
    static std::vector<DebugRaycastInfo> s_raycasts;

    static GLuint s_vao;
    static GLuint s_vbo;
    static class Shader* s_shader;
};
