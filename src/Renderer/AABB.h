#pragma once

#include <glm/glm.hpp>
#include <array>
#include <algorithm>
#include <limits>
#include <cmath>

class Shader;

struct Ray {
    glm::vec3 origin{ 0.0f };
    glm::vec3 direction{ 0.0f, 0.0f, -1.0f }; // Expected to be normalized

    Ray() = default;
    Ray(const glm::vec3& orig, const glm::vec3& dir)
        : origin(orig), direction(glm::length(dir) > 0.00001f ? glm::normalize(dir) : glm::vec3(0.0f, 0.0f, -1.0f)) {}

    glm::vec3 GetPoint(float t) const {
        return origin + direction * t;
    }
};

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

    // Ray-AABB intersection via Slab Method
    bool Intersects(const Ray& ray, float& tNear, float& tFar) const {
        if (!IsValid()) return false;

        float t0 = 0.0f;
        float t1 = std::numeric_limits<float>::max();

        for (int i = 0; i < 3; ++i) {
            float dir = ray.direction[i];
            float orig = ray.origin[i];

            if (std::abs(dir) < 1e-8f) {
                // Ray is parallel to the slab. No hit if origin is outside the slab
                if (orig < minPoint[i] || orig > maxPoint[i]) {
                    return false;
                }
            } else {
                float invDir = 1.0f / dir;
                float tNearAxis = (minPoint[i] - orig) * invDir;
                float tFarAxis = (maxPoint[i] - orig) * invDir;

                if (tNearAxis > tFarAxis) std::swap(tNearAxis, tFarAxis);

                t0 = tNearAxis > t0 ? tNearAxis : t0;
                t1 = tFarAxis < t1 ? tFarAxis : t1;

                if (t0 > t1) return false;
            }
        }

        tNear = t0;
        tFar = t1;
        return true;
    }

    bool Intersects(const Ray& ray, float& hitDistance) const {
        float tNear = 0.0f, tFar = 0.0f;
        if (Intersects(ray, tNear, tFar)) {
            hitDistance = tNear;
            return true;
        }
        return false;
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

    // Renders a 3D line segment between two world-space points (useful for debug rays)
    static void DrawLine(const glm::vec3& start, const glm::vec3& end,
                         const glm::mat4& view, const glm::mat4& projection,
                         const glm::vec4& color = {1.0f, 0.2f, 0.2f, 1.0f});

    // Cleanup GPU resources used for debug drawing
    static void CleanUpGL();
};

struct BoundingSphere {
    glm::vec3 center{ 0.0f };
    float radius = 0.0f;

    BoundingSphere() = default;
    BoundingSphere(const glm::vec3& c, float r) : center(c), radius(r) {}

    bool Intersects(const AABB& aabb) const {
        if (!aabb.IsValid() || radius < 0.0f) return false;
        glm::vec3 closest = glm::clamp(center, aabb.minPoint, aabb.maxPoint);
        glm::vec3 diff = center - closest;
        return glm::dot(diff, diff) <= (radius * radius);
    }

    bool Intersects(const BoundingSphere& other) const {
        float rSum = radius + other.radius;
        glm::vec3 diff = center - other.center;
        return glm::dot(diff, diff) <= (rSum * rSum);
    }
};

// Möller–Trumbore Ray-Triangle intersection algorithm
inline bool IntersectRayTriangle(const Ray& ray, const glm::vec3& v0, const glm::vec3& v1, const glm::vec3& v2, float& outDistance, glm::vec2& outUV) {
    const float EPSILON = 1e-7f;
    glm::vec3 edge1 = v1 - v0;
    glm::vec3 edge2 = v2 - v0;
    glm::vec3 pvec = glm::cross(ray.direction, edge2);
    float det = glm::dot(edge1, pvec);

    if (std::abs(det) < EPSILON) return false;
    float invDet = 1.0f / det;

    glm::vec3 tvec = ray.origin - v0;
    float u = glm::dot(tvec, pvec) * invDet;
    if (u < 0.0f || u > 1.0f) return false;

    glm::vec3 qvec = glm::cross(tvec, edge1);
    float v = glm::dot(ray.direction, qvec) * invDet;
    if (v < 0.0f || u + v > 1.0f) return false;

    float t = glm::dot(edge2, qvec) * invDet;
    if (t < EPSILON) return false;

    outDistance = t;
    outUV = glm::vec2(u, v);
    return true;
}
