#pragma once

#include <glm/glm.hpp>
#include <array>
#include <algorithm>
#include <limits>

class Shader;

struct AABB {
    glm::vec3 minPoint{ 0.0f };
    glm::vec3 maxPoint{ 0.0f };

    AABB() {
        Reset();
    }

    AABB(const glm::vec3& minP, const glm::vec3& maxP)
        : minPoint(minP), maxPoint(maxP) {}

    // Resets the bounding box to an invalid inverted state (min = +inf, max = -inf)
    void Reset() {
        minPoint = glm::vec3(std::numeric_limits<float>::max());
        maxPoint = glm::vec3(-std::numeric_limits<float>::max());
    }

    // Check if the AABB contains valid bounds
    bool IsValid() const {
        return minPoint.x <= maxPoint.x &&
               minPoint.y <= maxPoint.y &&
               minPoint.z <= maxPoint.z;
    }

    // Check if a point is contained inside this AABB
    bool Contains(const glm::vec3& point) const {
        if (!IsValid()) return false;
        return (point.x >= minPoint.x && point.x <= maxPoint.x &&
                point.y >= minPoint.y && point.y <= maxPoint.y &&
                point.z >= minPoint.z && point.z <= maxPoint.z);
    }

    // Check if another AABB is completely contained inside this AABB
    bool Contains(const AABB& other) const {
        if (!IsValid() || !other.IsValid()) return false;
        return (other.minPoint.x >= minPoint.x && other.maxPoint.x <= maxPoint.x &&
                other.minPoint.y >= minPoint.y && other.maxPoint.y <= maxPoint.y &&
                other.minPoint.z >= minPoint.z && other.maxPoint.z <= maxPoint.z);
    }

    // Check if this AABB intersects with another AABB
    bool Intersects(const AABB& other) const {
        if (!IsValid() || !other.IsValid()) return false;
        return (minPoint.x <= other.maxPoint.x && maxPoint.x >= other.minPoint.x &&
                minPoint.y <= other.maxPoint.y && maxPoint.y >= other.minPoint.y &&
                minPoint.z <= other.maxPoint.z && maxPoint.z >= other.minPoint.z);
    }

    // Expand the box to enclose a 3D point
    void Enclose(const glm::vec3& point) {
        minPoint = glm::min(minPoint, point);
        maxPoint = glm::max(maxPoint, point);
    }

    // Expand the box to enclose another AABB
    void Enclose(const AABB& other) {
        if (!other.IsValid()) return;
        minPoint = glm::min(minPoint, other.minPoint);
        maxPoint = glm::max(maxPoint, other.maxPoint);
    }

    glm::vec3 GetCenter() const {
        if (!IsValid()) return glm::vec3(0.0f);
        return (minPoint + maxPoint) * 0.5f;
    }

    glm::vec3 GetSize() const {
        if (!IsValid()) return glm::vec3(0.0f);
        return maxPoint - minPoint;
    }

    glm::vec3 GetHalfSize() const {
        return GetSize() * 0.5f;
    }

    // Returns the 8 corner vertices of the bounding box
    std::array<glm::vec3, 8> GetCorners() const {
        return {
            glm::vec3(minPoint.x, minPoint.y, minPoint.z), // 0
            glm::vec3(maxPoint.x, minPoint.y, minPoint.z), // 1
            glm::vec3(maxPoint.x, maxPoint.y, minPoint.z), // 2
            glm::vec3(minPoint.x, maxPoint.y, minPoint.z), // 3
            glm::vec3(minPoint.x, minPoint.y, maxPoint.z), // 4
            glm::vec3(maxPoint.x, minPoint.y, maxPoint.z), // 5
            glm::vec3(maxPoint.x, maxPoint.y, maxPoint.z), // 6
            glm::vec3(minPoint.x, maxPoint.y, maxPoint.z)  // 7
        };
    }

    // Transforms this local AABB by a 4x4 matrix and returns the new world-space axis-aligned bounding box (AABB)
    AABB GetTransformed(const glm::mat4& matrix) const {
        if (!IsValid()) return *this;

        AABB result;
        auto corners = GetCorners();
        for (const auto& corner : corners) {
            glm::vec4 p = matrix * glm::vec4(corner, 1.0f);
            result.Enclose(glm::vec3(p));
        }
        return result;
    }

    void Transform(const glm::mat4& matrix) {
        *this = GetTransformed(matrix);
    }

    // --- Wireframe Debug Rendering Helpers ---
    // Renders the wireframe of this AABB using view and projection matrices
    void Draw(const glm::mat4& view, const glm::mat4& projection,
              const glm::vec4& color = {0.2f, 1.0f, 0.2f, 1.0f}) const;

    // Renders any arbitrary 8-corner 3D box (useful for Oriented Bounding Boxes - OBB)
    static void DrawWireframe(const std::array<glm::vec3, 8>& corners,
                              const glm::mat4& view, const glm::mat4& projection,
                              const glm::vec4& color = {0.2f, 1.0f, 0.2f, 1.0f});

    // Cleanup GPU resources used for debug drawing
    static void CleanUpGL();
};
