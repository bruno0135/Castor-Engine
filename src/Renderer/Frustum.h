#pragma once

#include "Renderer/AABB.h"
#include <glm/glm.hpp>
#include <glm/gtc/matrix_inverse.hpp>
#include <array>
#include <cmath>

// ─── Mathematical Plane ────────────────────────────────────────────────────────
// Equation: normal.x * x + normal.y * y + normal.z * z + distance = 0
// Normal points toward the inside of the frustum half-space.
struct FrustumPlane {
    glm::vec3 normal{0.0f, 1.0f, 0.0f};
    float distance = 0.0f;

    FrustumPlane() = default;
    FrustumPlane(const glm::vec3& n, float d) : normal(n), distance(d) {}
    FrustumPlane(float a, float b, float c, float d) : normal(a, b, c), distance(d) {
        Normalize();
    }

    void Normalize() {
        float len = glm::length(normal);
        if (len > 0.00001f) {
            normal /= len;
            distance /= len;
        }
    }

    // Signed distance from point to plane:
    // > 0 if point is inside the half-space
    // = 0 if point is on the plane
    // < 0 if point is outside the half-space
    float DistanceToPoint(const glm::vec3& point) const {
        return glm::dot(normal, point) + distance;
    }
};

enum class FrustumPlaneIndex {
    Near = 0,
    Far,
    Left,
    Right,
    Top,
    Bottom,
    Count = 6
};

enum class FrustumAABBResult {
    Outside = 0,
    Intersects = 1,
    Inside = 2
};

class Frustum {
public:
    Frustum() = default;
    explicit Frustum(const glm::mat4& viewProj) {
        Update(viewProj);
    }

    // Extracts frustum planes and calculates 8 corner points from the combined View-Projection matrix
    void Update(const glm::mat4& vp) {
        // 1. Extract 8 frustum corners in world-space by unprojecting NDC cube
        glm::mat4 invVP = glm::inverse(vp);
        static const glm::vec4 ndcCorners[8] = {
            {-1.0f, -1.0f, -1.0f, 1.0f}, // 0: Near Bottom-Left
            { 1.0f, -1.0f, -1.0f, 1.0f}, // 1: Near Bottom-Right
            { 1.0f,  1.0f, -1.0f, 1.0f}, // 2: Near Top-Right
            {-1.0f,  1.0f, -1.0f, 1.0f}, // 3: Near Top-Left
            {-1.0f, -1.0f,  1.0f, 1.0f}, // 4: Far Bottom-Left
            { 1.0f, -1.0f,  1.0f, 1.0f}, // 5: Far Bottom-Right
            { 1.0f,  1.0f,  1.0f, 1.0f}, // 6: Far Top-Right
            {-1.0f,  1.0f,  1.0f, 1.0f}  // 7: Far Top-Left
        };

        for (int i = 0; i < 8; ++i) {
            glm::vec4 worldPt = invVP * ndcCorners[i];
            if (std::abs(worldPt.w) > 0.000001f) {
                corners[i] = glm::vec3(worldPt) / worldPt.w;
            } else {
                corners[i] = glm::vec3(worldPt);
            }
        }

        // 2. Extract 6 clipping planes (Gribb-Hartmann method for OpenGL [-1, 1] clip space)
        // GLM matrix access is column-major: vp[col][row]
        glm::vec4 row0(vp[0][0], vp[1][0], vp[2][0], vp[3][0]);
        glm::vec4 row1(vp[0][1], vp[1][1], vp[2][1], vp[3][1]);
        glm::vec4 row2(vp[0][2], vp[1][2], vp[2][2], vp[3][2]);
        glm::vec4 row3(vp[0][3], vp[1][3], vp[2][3], vp[3][3]);

        // Near: OpenGL NDC depth is [-1, 1], so near plane is row3 + row2
        planes[static_cast<size_t>(FrustumPlaneIndex::Near)] =
            FrustumPlane(row3.x + row2.x, row3.y + row2.y, row3.z + row2.z, row3.w + row2.w);

        // Far: row3 - row2
        planes[static_cast<size_t>(FrustumPlaneIndex::Far)] =
            FrustumPlane(row3.x - row2.x, row3.y - row2.y, row3.z - row2.z, row3.w - row2.w);

        // Left: row3 + row0
        planes[static_cast<size_t>(FrustumPlaneIndex::Left)] =
            FrustumPlane(row3.x + row0.x, row3.y + row0.y, row3.z + row0.z, row3.w + row0.w);

        // Right: row3 - row0
        planes[static_cast<size_t>(FrustumPlaneIndex::Right)] =
            FrustumPlane(row3.x - row0.x, row3.y - row0.y, row3.z - row0.z, row3.w - row0.w);

        // Bottom: row3 + row1
        planes[static_cast<size_t>(FrustumPlaneIndex::Bottom)] =
            FrustumPlane(row3.x + row1.x, row3.y + row1.y, row3.z + row1.z, row3.w + row1.w);

        // Top: row3 - row1
        planes[static_cast<size_t>(FrustumPlaneIndex::Top)] =
            FrustumPlane(row3.x - row1.x, row3.y - row1.y, row3.z - row1.z, row3.w - row1.w);
    }

    bool ContainsPoint(const glm::vec3& point) const {
        for (const auto& plane : planes) {
            if (plane.DistanceToPoint(point) < 0.0f) return false;
        }
        return true;
    }

    bool ContainsSphere(const glm::vec3& center, float radius) const {
        for (const auto& plane : planes) {
            if (plane.DistanceToPoint(center) < -radius) return false;
        }
        return true;
    }

    // Fast Frustum vs AABB intersection test using positive vertex (p-vertex)
    bool ContainsAABB(const glm::vec3& min, const glm::vec3& max) const {
        for (const auto& plane : planes) {
            glm::vec3 pVertex = min;
            if (plane.normal.x >= 0.0f) pVertex.x = max.x;
            if (plane.normal.y >= 0.0f) pVertex.y = max.y;
            if (plane.normal.z >= 0.0f) pVertex.z = max.z;

            if (plane.DistanceToPoint(pVertex) < 0.0f) {
                return false;
            }
        }
        return true;
    }

    bool ContainsAABB(const AABB& aabb) const {
        if (!aabb.IsValid()) return false;
        return ContainsAABB(aabb.minPoint, aabb.maxPoint);
    }

    bool Intersects(const AABB& aabb) const {
        return ContainsAABB(aabb);
    }

    // Detailed Frustum vs AABB test returning Outside, Intersects, or Inside
    FrustumAABBResult TestAABB(const AABB& aabb) const {
        if (!aabb.IsValid()) return FrustumAABBResult::Outside;

        FrustumAABBResult result = FrustumAABBResult::Inside;
        for (const auto& plane : planes) {
            // Positive vertex (farthest point along plane normal)
            glm::vec3 pVertex = aabb.minPoint;
            if (plane.normal.x >= 0.0f) pVertex.x = aabb.maxPoint.x;
            if (plane.normal.y >= 0.0f) pVertex.y = aabb.maxPoint.y;
            if (plane.normal.z >= 0.0f) pVertex.z = aabb.maxPoint.z;

            // If positive vertex is behind plane, AABB is completely outside
            if (plane.DistanceToPoint(pVertex) < 0.0f) {
                return FrustumAABBResult::Outside;
            }

            // Negative vertex (farthest point against plane normal)
            glm::vec3 nVertex = aabb.maxPoint;
            if (plane.normal.x >= 0.0f) nVertex.x = aabb.minPoint.x;
            if (plane.normal.y >= 0.0f) nVertex.y = aabb.minPoint.y;
            if (plane.normal.z >= 0.0f) nVertex.z = aabb.minPoint.z;

            // If negative vertex is behind plane, AABB crosses the plane boundary
            if (plane.DistanceToPoint(nVertex) < 0.0f) {
                result = FrustumAABBResult::Intersects;
            }
        }
        return result;
    }

    const std::array<FrustumPlane, 6>& GetPlanes() const { return planes; }
    const std::array<glm::vec3, 8>& GetCorners() const { return corners; }

    void DrawWireframe(const glm::mat4& view, const glm::mat4& projection,
                       const glm::vec4& color = {1.0f, 0.85f, 0.2f, 1.0f}) const {
        AABB::DrawWireframe(corners, view, projection, color);
    }

private:
    std::array<FrustumPlane, 6> planes;
    std::array<glm::vec3, 8> corners{};
};
