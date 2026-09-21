#pragma once

#include "Mesh.h"
#include <memory>

class PrimitiveLibrary {
public:
    static std::shared_ptr<Mesh> CreateCubeIndexed(float size = 1.0f);
    static std::shared_ptr<Mesh> CreateCubeArrays(float size = 1.0f);
    static std::shared_ptr<Mesh> CreateSphere(float radius = 0.8f, unsigned int rings = 24, unsigned int sectors = 32);
    static std::shared_ptr<Mesh> CreatePyramid(float baseSize = 1.0f, float height = 1.2f);
    static std::shared_ptr<Mesh> CreateCylinder(float radius = 0.6f, float height = 1.2f, unsigned int sectors = 24);
    static std::shared_ptr<Mesh> CreateGrid(int slices = 20, float spacing = 1.0f);
};
