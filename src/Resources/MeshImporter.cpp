#include "Resources/MeshImporter.h"
#include "Core/Globals.h"
#include <assimp/mesh.h>
#include <filesystem>
#include <fstream>
#include <format>

namespace Castor {

    namespace {
        #pragma pack(push, 1)
        struct MeshBinaryHeader {
            uint32_t magic = MeshImporter::MAGIC;
            uint32_t version = MeshImporter::VERSION;
            uint32_t nameLength = 0;
            uint32_t numVertices = 0;
            uint32_t numIndices = 0;
            uint32_t flags = 0;
            float aabbMin[3] = { 0.0f, 0.0f, 0.0f };
            float aabbMax[3] = { 0.0f, 0.0f, 0.0f };
        };

        struct SerializedVertex {
            float position[3];
            float normal[3];
            float color[3];
            float texCoords[2];
        };
        #pragma pack(pop)

        static_assert(sizeof(MeshBinaryHeader) == 48, "MeshBinaryHeader must remain 48 bytes");
        static_assert(sizeof(SerializedVertex) == 44, "SerializedVertex must remain 44 bytes");

        enum MeshFlags : uint32_t {
            MESH_FLAG_HAS_NORMALS = 1u << 0,
            MESH_FLAG_HAS_COLORS  = 1u << 1,
            MESH_FLAG_HAS_UVS     = 1u << 2,
            MESH_FLAG_INDEXED     = 1u << 3
        };
    } // namespace

    bool MeshImporter::Save(const Mesh& mesh, const std::string& outputPath) {
        return Save(mesh.GetVertices(), mesh.GetIndices(), mesh.GetName(), outputPath);
    }

    bool MeshImporter::Save(const std::vector<Vertex>& vertices,
                            const std::vector<unsigned int>& indices,
                            const std::string& name,
                            const std::string& outputPath) {
        std::filesystem::path outPath(outputPath);
        if (outPath.has_parent_path()) {
            std::error_code ec;
            std::filesystem::create_directories(outPath.parent_path(), ec);
        }

        std::ofstream file(outputPath, std::ios::binary | std::ios::trunc);
        if (!file.is_open()) {
            LOG("[MeshImporter Error] Cannot open output file for writing: '{}'", outputPath);
            return false;
        }

        AABB bounds;
        bounds.Reset();
        for (const auto& v : vertices) {
            bounds.Enclose(v.position);
        }

        MeshBinaryHeader header;
        header.magic = MAGIC;
        header.version = VERSION;
        header.nameLength = static_cast<uint32_t>(name.size());
        header.numVertices = static_cast<uint32_t>(vertices.size());
        header.numIndices = static_cast<uint32_t>(indices.size());
        header.flags = MESH_FLAG_HAS_NORMALS | MESH_FLAG_HAS_COLORS | MESH_FLAG_HAS_UVS;
        if (!indices.empty()) {
            header.flags |= MESH_FLAG_INDEXED;
        }

        if (bounds.IsValid()) {
            header.aabbMin[0] = bounds.minPoint.x;
            header.aabbMin[1] = bounds.minPoint.y;
            header.aabbMin[2] = bounds.minPoint.z;
            header.aabbMax[0] = bounds.maxPoint.x;
            header.aabbMax[1] = bounds.maxPoint.y;
            header.aabbMax[2] = bounds.maxPoint.z;
        }

        file.write(reinterpret_cast<const char*>(&header), sizeof(header));

        if (header.nameLength > 0) {
            file.write(name.data(), header.nameLength);
        }

        if (!vertices.empty()) {
            std::vector<SerializedVertex> packed(vertices.size());
            for (size_t i = 0; i < vertices.size(); ++i) {
                const Vertex& v = vertices[i];
                SerializedVertex& s = packed[i];
                s.position[0] = v.position.x;
                s.position[1] = v.position.y;
                s.position[2] = v.position.z;
                s.normal[0] = v.normal.x;
                s.normal[1] = v.normal.y;
                s.normal[2] = v.normal.z;
                s.color[0] = v.color.r;
                s.color[1] = v.color.g;
                s.color[2] = v.color.b;
                s.texCoords[0] = v.texCoords.x;
                s.texCoords[1] = v.texCoords.y;
            }
            file.write(reinterpret_cast<const char*>(packed.data()),
                       static_cast<std::streamsize>(packed.size() * sizeof(SerializedVertex)));
        }

        if (!indices.empty()) {
            static_assert(sizeof(unsigned int) == sizeof(uint32_t), "Expected 32-bit unsigned int indices");
            file.write(reinterpret_cast<const char*>(indices.data()),
                       static_cast<std::streamsize>(indices.size() * sizeof(uint32_t)));
        }

        if (!file.good()) {
            LOG("[MeshImporter Error] Write failure while saving '{}'", outputPath);
            return false;
        }

        LOG("[MeshImporter] Exported custom binary mesh '{}' ({} verts, {} indices) -> '{}'",
            name.empty() ? "Unnamed" : name, vertices.size(), indices.size(), outputPath);
        return true;
    }

    bool MeshImporter::LoadRaw(const std::string& filePath,
                               std::vector<Vertex>& outVertices,
                               std::vector<unsigned int>& outIndices,
                               std::string& outName,
                               AABB& outAABB) {
        std::ifstream file(filePath, std::ios::binary);
        if (!file.is_open()) {
            LOG("[MeshImporter Error] Cannot open mesh file: '{}'", filePath);
            return false;
        }

        MeshBinaryHeader header;
        file.read(reinterpret_cast<char*>(&header), sizeof(header));
        if (!file || header.magic != MAGIC) {
            LOG("[MeshImporter Error] Invalid magic header in '{}'", filePath);
            return false;
        }
        if (header.version != VERSION) {
            LOG("[MeshImporter Error] Unsupported mesh version {} in '{}'", header.version, filePath);
            return false;
        }
        if (header.nameLength > 4096) {
            LOG("[MeshImporter Error] Corrupted name length ({}) in '{}'", header.nameLength, filePath);
            return false;
        }

        outName.clear();
        if (header.nameLength > 0) {
            outName.resize(header.nameLength);
            file.read(outName.data(), header.nameLength);
            if (!file) {
                LOG("[MeshImporter Error] Unexpected EOF reading mesh name in '{}'", filePath);
                return false;
            }
        }

        outAABB.minPoint = glm::vec3(header.aabbMin[0], header.aabbMin[1], header.aabbMin[2]);
        outAABB.maxPoint = glm::vec3(header.aabbMax[0], header.aabbMax[1], header.aabbMax[2]);

        outVertices.resize(header.numVertices);
        if (header.numVertices > 0) {
            std::vector<SerializedVertex> packed(header.numVertices);
            file.read(reinterpret_cast<char*>(packed.data()),
                      static_cast<std::streamsize>(packed.size() * sizeof(SerializedVertex)));
            if (!file) {
                LOG("[MeshImporter Error] Unexpected EOF reading vertices in '{}'", filePath);
                return false;
            }

            for (size_t i = 0; i < packed.size(); ++i) {
                const SerializedVertex& s = packed[i];
                Vertex& v = outVertices[i];
                v.position = glm::vec3(s.position[0], s.position[1], s.position[2]);
                v.normal = glm::vec3(s.normal[0], s.normal[1], s.normal[2]);
                v.color = glm::vec3(s.color[0], s.color[1], s.color[2]);
                v.texCoords = glm::vec2(s.texCoords[0], s.texCoords[1]);
            }
        }

        outIndices.resize(header.numIndices);
        if (header.numIndices > 0) {
            file.read(reinterpret_cast<char*>(outIndices.data()),
                      static_cast<std::streamsize>(outIndices.size() * sizeof(uint32_t)));
            if (!file) {
                LOG("[MeshImporter Error] Unexpected EOF reading indices in '{}'", filePath);
                return false;
            }
        }

        return true;
    }

    std::shared_ptr<Mesh> MeshImporter::Load(const std::string& filePath) {
        std::vector<Vertex> vertices;
        std::vector<unsigned int> indices;
        std::string name;
        AABB aabb;

        if (!LoadRaw(filePath, vertices, indices, name, aabb)) {
            return nullptr;
        }

        auto mesh = std::make_shared<Mesh>(vertices, indices);
        if (name.empty()) {
            name = std::filesystem::path(filePath).stem().string();
        }
        mesh->SetName(name);

        LOG("[MeshImporter] Loaded custom binary mesh '{}' ({} verts, {} indices) from '{}'",
            name, vertices.size(), indices.size(), filePath);
        return mesh;
    }

    bool MeshImporter::ExtractFromAssimp(const aiMesh* mesh,
                                         size_t meshIndex,
                                         std::vector<Vertex>& outVertices,
                                         std::vector<unsigned int>& outIndices,
                                         std::string& outName) {
        if (!mesh) return false;

        outVertices.clear();
        outIndices.clear();
        outVertices.reserve(mesh->mNumVertices);

        for (unsigned int i = 0; i < mesh->mNumVertices; ++i) {
            Vertex vertex;
            vertex.position = glm::vec3(mesh->mVertices[i].x, mesh->mVertices[i].y, mesh->mVertices[i].z);

            if (mesh->HasNormals()) {
                vertex.normal = glm::vec3(mesh->mNormals[i].x, mesh->mNormals[i].y, mesh->mNormals[i].z);
            } else {
                vertex.normal = glm::vec3(0.0f, 1.0f, 0.0f);
            }

            if (mesh->HasTextureCoords(0)) {
                vertex.texCoords = glm::vec2(mesh->mTextureCoords[0][i].x, mesh->mTextureCoords[0][i].y);
            } else {
                vertex.texCoords = glm::vec2(0.0f, 0.0f);
            }

            if (mesh->HasVertexColors(0)) {
                vertex.color = glm::vec3(mesh->mColors[0][i].r, mesh->mColors[0][i].g, mesh->mColors[0][i].b);
            } else {
                vertex.color = glm::vec3(1.0f, 1.0f, 1.0f);
            }

            outVertices.push_back(vertex);
        }

        outIndices.reserve(static_cast<size_t>(mesh->mNumFaces) * 3);
        for (unsigned int f = 0; f < mesh->mNumFaces; ++f) {
            const aiFace& face = mesh->mFaces[f];
            // Se dibuja con GL_TRIANGLES: lineas o puntos sueltos desalinearian los indices
            if (face.mNumIndices != 3) continue;
            for (unsigned int j = 0; j < face.mNumIndices; ++j) {
                outIndices.push_back(face.mIndices[j]);
            }
        }

        outName = mesh->mName.length > 0 ? mesh->mName.C_Str() : std::format("Mesh_{}", meshIndex);
        return true;
    }

    std::shared_ptr<Mesh> MeshImporter::ImportFromAssimp(const aiMesh* mesh, size_t meshIndex) {
        std::vector<Vertex> vertices;
        std::vector<unsigned int> indices;
        std::string meshName;
        if (!ExtractFromAssimp(mesh, meshIndex, vertices, indices, meshName)) {
            return nullptr;
        }

        auto createdMesh = std::make_shared<Mesh>(vertices, indices);
        createdMesh->SetName(meshName);
        return createdMesh;
    }

    bool MeshImporter::ExportFromAssimp(const aiMesh* mesh, size_t meshIndex, const std::string& outputPath) {
        std::vector<Vertex> vertices;
        std::vector<unsigned int> indices;
        std::string meshName;
        if (!ExtractFromAssimp(mesh, meshIndex, vertices, indices, meshName)) {
            return false;
        }
        return Save(vertices, indices, meshName, outputPath);
    }

    bool MeshImporter::IsValid(const std::string& filePath) {
        std::ifstream file(filePath, std::ios::binary);
        if (!file.is_open()) return false;

        MeshBinaryHeader header;
        file.read(reinterpret_cast<char*>(&header), sizeof(header));
        return file && header.magic == MAGIC && header.version == VERSION;
    }

} // namespace Castor
