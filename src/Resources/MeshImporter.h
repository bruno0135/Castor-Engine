#pragma once

#include "Renderer/Mesh.h"
#include "Renderer/AABB.h"
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

struct aiMesh;

namespace Castor {

    // Custom Binary Mesh Format (.cmesh)
    // Header + Name + Tightly-packed Vertices (Pos, Normal, Color, UV) + Indices (uint32)
    class MeshImporter {
    public:
        static constexpr uint32_t MAGIC   = 0x48534D43u; // 'C','M','S','H' (little-endian)
        static constexpr uint32_t VERSION = 1u;

        // Export an existing Mesh (or raw buffers) into our custom binary .cmesh format
        static bool Save(const Mesh& mesh, const std::string& outputPath);
        static bool Save(const std::vector<Vertex>& vertices,
                         const std::vector<unsigned int>& indices,
                         const std::string& name,
                         const std::string& outputPath);

        // Import directly from our custom binary .cmesh format (no Assimp required at runtime)
        static bool LoadRaw(const std::string& filePath,
                            std::vector<Vertex>& outVertices,
                            std::vector<unsigned int>& outIndices,
                            std::string& outName,
                            AABB& outAABB);
        static std::shared_ptr<Mesh> Load(const std::string& filePath);

        // Convert an Assimp mesh to CPU vectors, an engine Mesh, or directly export it to .cmesh
        static bool ExtractFromAssimp(const aiMesh* mesh,
                                      size_t meshIndex,
                                      std::vector<Vertex>& outVertices,
                                      std::vector<unsigned int>& outIndices,
                                      std::string& outName);
        static std::shared_ptr<Mesh> ImportFromAssimp(const aiMesh* mesh, size_t meshIndex = 0);
        static bool ExportFromAssimp(const aiMesh* mesh, size_t meshIndex, const std::string& outputPath);

        // Quickly validate header magic & version
        static bool IsValid(const std::string& filePath);
    };

} // namespace Castor
