#include "Resources/ResourceMesh.h"
#include "Resources/MeshImporter.h"
#include "Renderer/PrimitiveLibrary.h"
#include "Core/Globals.h"
#include <filesystem>

namespace Castor {

    ResourceMesh::ResourceMesh(UID uid)
        : Resource(uid, ResourceType::Mesh) {
    }

    ResourceMesh::~ResourceMesh() {
        UnloadFromMemory();
    }

    bool ResourceMesh::IsLoadedInMemory() const {
        return mesh != nullptr && mesh->GetVAO() != 0;
    }

    void ResourceMesh::SetMesh(std::shared_ptr<Mesh> m) {
        mesh = std::move(m);
        if (mesh) {
            cachedVertexCount = mesh->GetVertexCount();
            cachedIndexCount = mesh->GetIndexCount();
            cachedFaceCount = mesh->GetFaceCount();
            if (name.empty() && !mesh->GetName().empty()) {
                name = mesh->GetName();
            }
        }
    }

    bool ResourceMesh::LoadInMemory() {
        if (IsLoadedInMemory()) {
            return true;
        }

        // 1. Prefer loading custom binary .cmesh from Library
        if (!libraryFile.empty() && std::filesystem::exists(libraryFile)) {
            auto loaded = MeshImporter::Load(libraryFile);
            if (loaded) {
                SetMesh(loaded);
                return true;
            }
        }

        // 2. If Assets file itself is a .cmesh binary
        if (!assetsFile.empty() && std::filesystem::exists(assetsFile)) {
            std::string ext = std::filesystem::path(assetsFile).extension().string();
            if (ext == ".cmesh" || ext == ".CMESH") {
                auto loaded = MeshImporter::Load(assetsFile);
                if (loaded) {
                    SetMesh(loaded);
                    return true;
                }
            }
        }

        // 3. Procedural primitive fallback
        switch (proceduralKind) {
            case ProceduralPrimitiveKind::CubeIndexed:
                SetMesh(PrimitiveLibrary::CreateCubeIndexed(1.0f));
                return mesh != nullptr;
            case ProceduralPrimitiveKind::CubeArrays:
                SetMesh(PrimitiveLibrary::CreateCubeArrays(1.0f));
                return mesh != nullptr;
            case ProceduralPrimitiveKind::Sphere:
                SetMesh(PrimitiveLibrary::CreateSphere(0.8f, 24, 32));
                return mesh != nullptr;
            case ProceduralPrimitiveKind::Pyramid:
                SetMesh(PrimitiveLibrary::CreatePyramid(1.0f, 1.2f));
                return mesh != nullptr;
            case ProceduralPrimitiveKind::Cylinder:
                SetMesh(PrimitiveLibrary::CreateCylinder(0.6f, 1.2f, 24));
                return mesh != nullptr;
            default:
                break;
        }

        return false;
    }

    void ResourceMesh::UnloadFromMemory() {
        if (mesh) {
            // Only release if it can be reloaded later OR no references remain
            cachedVertexCount = mesh->GetVertexCount();
            cachedIndexCount = mesh->GetIndexCount();
            cachedFaceCount = mesh->GetFaceCount();
            mesh.reset();
            LOG("[ResourceMesh] Unloaded mesh '{}' (UID: {}) from GPU memory.",
                name.empty() ? assetsFile : name, UUID::ToHexString(uid));
        }
    }

} // namespace Castor
