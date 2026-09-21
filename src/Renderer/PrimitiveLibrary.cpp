#include "PrimitiveLibrary.h"
#include <glm/gtc/constants.hpp>
#include <cmath>

std::shared_ptr<Mesh> PrimitiveLibrary::CreateCubeIndexed(float size) {
    float h = size * 0.5f;

    // 8 unique vertices with different colors
    std::vector<Vertex> vertices = {
        { {-h, -h, -h}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f} }, // 0
        { { h, -h, -h}, {1.0f, 0.0f, 0.0f}, {1.0f, 0.0f} }, // 1
        { { h,  h, -h}, {1.0f, 1.0f, 0.0f}, {1.0f, 1.0f} }, // 2
        { {-h,  h, -h}, {0.0f, 1.0f, 0.0f}, {0.0f, 1.0f} }, // 3
        { {-h, -h,  h}, {0.0f, 0.0f, 1.0f}, {0.0f, 0.0f} }, // 4
        { { h, -h,  h}, {1.0f, 0.0f, 1.0f}, {1.0f, 0.0f} }, // 5
        { { h,  h,  h}, {1.0f, 1.0f, 1.0f}, {1.0f, 1.0f} }, // 6
        { {-h,  h,  h}, {0.0f, 1.0f, 1.0f}, {0.0f, 1.0f} }  // 7
    };

    // 36 indices forming 12 triangles (CCW winding)
    std::vector<unsigned int> indices = {
        // Front face (+Z)
        4, 5, 6,
        4, 6, 7,
        // Back face (-Z)
        1, 0, 3,
        1, 3, 2,
        // Left face (-X)
        0, 4, 7,
        0, 7, 3,
        // Right face (+X)
        5, 1, 2,
        5, 2, 6,
        // Top face (+Y)
        7, 6, 2,
        7, 2, 3,
        // Bottom face (-Y)
        0, 1, 5,
        0, 5, 4
    };

    return std::make_shared<Mesh>(vertices, indices);
}

std::shared_ptr<Mesh> PrimitiveLibrary::CreateCubeArrays(float size) {
    float h = size * 0.5f;

    // 36 vertices (6 faces * 2 triangles * 3 vertices) with solid colors per face
    glm::vec3 cFront  = {1.0f, 0.2f, 0.2f}; // Red
    glm::vec3 cBack   = {0.2f, 1.0f, 0.2f}; // Green
    glm::vec3 cLeft   = {0.2f, 0.2f, 1.0f}; // Blue
    glm::vec3 cRight  = {1.0f, 1.0f, 0.2f}; // Yellow
    glm::vec3 cTop    = {0.2f, 1.0f, 1.0f}; // Cyan
    glm::vec3 cBottom = {1.0f, 0.2f, 1.0f}; // Magenta

    std::vector<Vertex> vertices = {
        // Front face (+Z)
        { {-h, -h,  h}, cFront, {0.0f, 0.0f} },
        { { h, -h,  h}, cFront, {1.0f, 0.0f} },
        { { h,  h,  h}, cFront, {1.0f, 1.0f} },
        { {-h, -h,  h}, cFront, {0.0f, 0.0f} },
        { { h,  h,  h}, cFront, {1.0f, 1.0f} },
        { {-h,  h,  h}, cFront, {0.0f, 1.0f} },

        // Back face (-Z)
        { { h, -h, -h}, cBack, {0.0f, 0.0f} },
        { {-h, -h, -h}, cBack, {1.0f, 0.0f} },
        { {-h,  h, -h}, cBack, {1.0f, 1.0f} },
        { { h, -h, -h}, cBack, {0.0f, 0.0f} },
        { {-h,  h, -h}, cBack, {1.0f, 1.0f} },
        { { h,  h, -h}, cBack, {0.0f, 1.0f} },

        // Left face (-X)
        { {-h, -h, -h}, cLeft, {0.0f, 0.0f} },
        { {-h, -h,  h}, cLeft, {1.0f, 0.0f} },
        { {-h,  h,  h}, cLeft, {1.0f, 1.0f} },
        { {-h, -h, -h}, cLeft, {0.0f, 0.0f} },
        { {-h,  h,  h}, cLeft, {1.0f, 1.0f} },
        { {-h,  h, -h}, cLeft, {0.0f, 1.0f} },

        // Right face (+X)
        { { h, -h,  h}, cRight, {0.0f, 0.0f} },
        { { h, -h, -h}, cRight, {1.0f, 0.0f} },
        { { h,  h, -h}, cRight, {1.0f, 1.0f} },
        { { h, -h,  h}, cRight, {0.0f, 0.0f} },
        { { h,  h, -h}, cRight, {1.0f, 1.0f} },
        { { h,  h,  h}, cRight, {0.0f, 1.0f} },

        // Top face (+Y)
        { {-h,  h,  h}, cTop, {0.0f, 0.0f} },
        { { h,  h,  h}, cTop, {1.0f, 0.0f} },
        { { h,  h, -h}, cTop, {1.0f, 1.0f} },
        { {-h,  h,  h}, cTop, {0.0f, 0.0f} },
        { { h,  h, -h}, cTop, {1.0f, 1.0f} },
        { {-h,  h, -h}, cTop, {0.0f, 1.0f} },

        // Bottom face (-Y)
        { {-h, -h, -h}, cBottom, {0.0f, 0.0f} },
        { { h, -h, -h}, cBottom, {1.0f, 0.0f} },
        { { h, -h,  h}, cBottom, {1.0f, 1.0f} },
        { {-h, -h, -h}, cBottom, {0.0f, 0.0f} },
        { { h, -h,  h}, cBottom, {1.0f, 1.0f} },
        { {-h, -h,  h}, cBottom, {0.0f, 1.0f} }
    };

    // Return mesh with empty index buffer to draw via glDrawArrays
    return std::make_shared<Mesh>(vertices);
}

std::shared_ptr<Mesh> PrimitiveLibrary::CreateSphere(float radius, unsigned int rings, unsigned int sectors) {
    std::vector<Vertex> vertices;
    std::vector<unsigned int> indices;

    float const R = 1.0f / static_cast<float>(rings - 1);
    float const S = 1.0f / static_cast<float>(sectors - 1);

    for (unsigned int r = 0; r < rings; ++r) {
        float phi = -glm::half_pi<float>() + glm::pi<float>() * r * R;
        float y = std::sin(phi);
        float cosPhi = std::cos(phi);

        for (unsigned int s = 0; s < sectors; ++s) {
            float theta = 2.0f * glm::pi<float>() * s * S;
            float x = cosPhi * std::sin(theta);
            float z = cosPhi * std::cos(theta);

            glm::vec3 pos = glm::vec3(x, y, z) * radius;
            glm::vec3 color = glm::vec3(0.5f + 0.5f * x, 0.5f + 0.5f * y, 0.5f + 0.5f * z);
            glm::vec2 uv = glm::vec2(s * S, r * R);

            vertices.push_back({pos, color, uv});
        }
    }

    for (unsigned int r = 0; r < rings - 1; ++r) {
        for (unsigned int s = 0; s < sectors - 1; ++s) {
            unsigned int cur = r * sectors + s;
            unsigned int next = cur + sectors;

            indices.push_back(cur);
            indices.push_back(cur + 1);
            indices.push_back(next);

            indices.push_back(cur + 1);
            indices.push_back(next + 1);
            indices.push_back(next);
        }
    }

    return std::make_shared<Mesh>(vertices, indices);
}

std::shared_ptr<Mesh> PrimitiveLibrary::CreatePyramid(float baseSize, float height) {
    float h = baseSize * 0.5f;
    float topY = height * 0.5f;
    float botY = -height * 0.5f;

    glm::vec3 apex = {0.0f, topY, 0.0f};
    glm::vec3 v0 = {-h, botY,  h}; // front-left
    glm::vec3 v1 = { h, botY,  h}; // front-right
    glm::vec3 v2 = { h, botY, -h}; // back-right
    glm::vec3 v3 = {-h, botY, -h}; // back-left

    glm::vec3 cApex = {1.0f, 1.0f, 1.0f};
    glm::vec3 cFront = {1.0f, 0.3f, 0.3f};
    glm::vec3 cRight = {0.3f, 1.0f, 0.3f};
    glm::vec3 cBack  = {0.3f, 0.3f, 1.0f};
    glm::vec3 cLeft  = {1.0f, 1.0f, 0.3f};
    glm::vec3 cBase  = {0.5f, 0.5f, 0.5f};

    std::vector<Vertex> vertices;
    std::vector<unsigned int> indices;

    auto addTriangle = [&](const glm::vec3& p0, const glm::vec3& p1, const glm::vec3& p2, const glm::vec3& col) {
        unsigned int idx = static_cast<unsigned int>(vertices.size());
        vertices.push_back({p0, col, {0.0f, 0.0f}});
        vertices.push_back({p1, col, {1.0f, 0.0f}});
        vertices.push_back({p2, col, {0.5f, 1.0f}});
        indices.push_back(idx);
        indices.push_back(idx + 1);
        indices.push_back(idx + 2);
    };

    // Front face
    addTriangle(v0, v1, apex, cFront);
    // Right face
    addTriangle(v1, v2, apex, cRight);
    // Back face
    addTriangle(v2, v3, apex, cBack);
    // Left face
    addTriangle(v3, v0, apex, cLeft);

    // Base (2 triangles)
    unsigned int baseIdx = static_cast<unsigned int>(vertices.size());
    vertices.push_back({v0, cBase, {0.0f, 0.0f}});
    vertices.push_back({v3, cBase, {0.0f, 1.0f}});
    vertices.push_back({v2, cBase, {1.0f, 1.0f}});
    vertices.push_back({v1, cBase, {1.0f, 0.0f}});
    indices.push_back(baseIdx);
    indices.push_back(baseIdx + 1);
    indices.push_back(baseIdx + 2);
    indices.push_back(baseIdx);
    indices.push_back(baseIdx + 2);
    indices.push_back(baseIdx + 3);

    return std::make_shared<Mesh>(vertices, indices);
}

std::shared_ptr<Mesh> PrimitiveLibrary::CreateCylinder(float radius, float height, unsigned int sectors) {
    std::vector<Vertex> vertices;
    std::vector<unsigned int> indices;

    float halfH = height * 0.5f;
    float step = 2.0f * glm::pi<float>() / static_cast<float>(sectors);

    // Side tube vertices
    unsigned int sideStart = 0;
    for (unsigned int i = 0; i <= sectors; ++i) {
        float angle = i * step;
        float x = radius * std::cos(angle);
        float z = radius * std::sin(angle);
        float u = static_cast<float>(i) / static_cast<float>(sectors);

        glm::vec3 col = glm::vec3(0.5f + 0.5f * std::cos(angle), 0.7f, 0.5f + 0.5f * std::sin(angle));

        vertices.push_back({{x, -halfH, z}, col, {u, 0.0f}});
        vertices.push_back({{x,  halfH, z}, col, {u, 1.0f}});
    }

    for (unsigned int i = 0; i < sectors; ++i) {
        unsigned int b0 = sideStart + i * 2;
        unsigned int t0 = b0 + 1;
        unsigned int b1 = b0 + 2;
        unsigned int t1 = b0 + 3;

        indices.push_back(b0);
        indices.push_back(b1);
        indices.push_back(t0);

        indices.push_back(t0);
        indices.push_back(b1);
        indices.push_back(t1);
    }

    // Top cap
    unsigned int topCenterIdx = static_cast<unsigned int>(vertices.size());
    vertices.push_back({{0.0f, halfH, 0.0f}, {0.9f, 0.9f, 0.9f}, {0.5f, 0.5f}});
    unsigned int topRingStart = topCenterIdx + 1;

    for (unsigned int i = 0; i <= sectors; ++i) {
        float angle = i * step;
        float x = radius * std::cos(angle);
        float z = radius * std::sin(angle);
        vertices.push_back({{x, halfH, z}, {0.8f, 0.8f, 0.8f}, {0.5f + 0.5f * std::cos(angle), 0.5f + 0.5f * std::sin(angle)}});
    }
    for (unsigned int i = 0; i < sectors; ++i) {
        indices.push_back(topCenterIdx);
        indices.push_back(topRingStart + i);
        indices.push_back(topRingStart + i + 1);
    }

    // Bottom cap
    unsigned int botCenterIdx = static_cast<unsigned int>(vertices.size());
    vertices.push_back({{0.0f, -halfH, 0.0f}, {0.4f, 0.4f, 0.4f}, {0.5f, 0.5f}});
    unsigned int botRingStart = botCenterIdx + 1;

    for (unsigned int i = 0; i <= sectors; ++i) {
        float angle = i * step;
        float x = radius * std::cos(angle);
        float z = radius * std::sin(angle);
        vertices.push_back({{x, -halfH, z}, {0.3f, 0.3f, 0.3f}, {0.5f + 0.5f * std::cos(angle), 0.5f + 0.5f * std::sin(angle)}});
    }
    for (unsigned int i = 0; i < sectors; ++i) {
        indices.push_back(botCenterIdx);
        indices.push_back(botRingStart + i + 1);
        indices.push_back(botRingStart + i);
    }

    return std::make_shared<Mesh>(vertices, indices);
}

std::shared_ptr<Mesh> PrimitiveLibrary::CreateGrid(int slices, float spacing) {
    std::vector<Vertex> vertices;
    float extent = slices * spacing;
    glm::vec3 gridColor(0.28f, 0.28f, 0.32f);
    glm::vec3 xColor(0.85f, 0.2f, 0.2f); // Red X axis
    glm::vec3 zColor(0.2f, 0.3f, 0.9f); // Blue Z axis
    glm::vec3 yColor(0.2f, 0.85f, 0.2f); // Green Y axis

    for (int i = -slices; i <= slices; ++i) {
        float pos = i * spacing;
        glm::vec3 col = (i == 0) ? zColor : gridColor;
        // Lines parallel to Z
        vertices.push_back({{pos, 0.0f, -extent}, col, {0.0f, 0.0f}});
        vertices.push_back({{pos, 0.0f,  extent}, col, {0.0f, 0.0f}});

        col = (i == 0) ? xColor : gridColor;
        // Lines parallel to X
        vertices.push_back({{-extent, 0.0f, pos}, col, {0.0f, 0.0f}});
        vertices.push_back({{ extent, 0.0f, pos}, col, {0.0f, 0.0f}});
    }

    // Y Axis (Green)
    vertices.push_back({{0.0f, 0.0f, 0.0f}, yColor, {0.0f, 0.0f}});
    vertices.push_back({{0.0f, 3.0f, 0.0f}, yColor, {0.0f, 0.0f}});

    return std::make_shared<Mesh>(vertices);
}
