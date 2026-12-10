#pragma once

#include "Resources/Resource.h"
#include "Renderer/Mesh.h"
#include <memory>

namespace Castor {

    enum class ProceduralPrimitiveKind {
        None = 0,
        CubeIndexed,
        CubeArrays,
        Sphere,
        Pyramid,
        Cylinder
    };

    class ResourceMesh : public Resource {
    public:
        explicit ResourceMesh(UID uid);
        ~ResourceMesh() override;

        bool IsLoadedInMemory() const override;
        bool LoadInMemory() override;
        void UnloadFromMemory() override;

        std::shared_ptr<Mesh> GetMesh() const { return mesh; }
        void SetMesh(std::shared_ptr<Mesh> m);

        void SetProceduralPrimitive(ProceduralPrimitiveKind kind) { proceduralKind = kind; }
        ProceduralPrimitiveKind GetProceduralPrimitive() const { return proceduralKind; }

        size_t GetVertexCount() const { return mesh ? mesh->GetVertexCount() : cachedVertexCount; }
        size_t GetIndexCount() const { return mesh ? mesh->GetIndexCount() : cachedIndexCount; }
        size_t GetFaceCount() const { return mesh ? mesh->GetFaceCount() : cachedFaceCount; }

    private:
        std::shared_ptr<Mesh> mesh;
        ProceduralPrimitiveKind proceduralKind = ProceduralPrimitiveKind::None;
        size_t cachedVertexCount = 0;
        size_t cachedIndexCount = 0;
        size_t cachedFaceCount = 0;
    };

} // namespace Castor
