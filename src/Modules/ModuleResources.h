#pragma once

#include "Core/Module.h"
#include "Resources/UUID.h"
#include "Resources/Resource.h"
#include "Resources/ResourceMesh.h"
#include "Resources/ResourceTexture.h"
#include <memory>
#include <string>
#include <unordered_map>

class Mesh;

class ModuleResources : public Module {
public:
    ModuleResources();
    ~ModuleResources() override;

    bool Init() override;
    bool CleanUp() override;

    // Normalize asset/key path for consistent deduplication
    static std::string NormalizePath(const std::string& path);

    // Lookup by path or UID
    Castor::UID FindUIDByPath(const std::string& path) const;
    std::shared_ptr<Castor::Resource> GetResource(Castor::UID uid) const;
    std::shared_ptr<Castor::ResourceMesh> GetMeshResource(Castor::UID uid) const;
    std::shared_ptr<Castor::ResourceTexture> GetTextureResource(Castor::UID uid) const;

    // Register / get resource without incrementing ref count (components call AcquireResource via SetResource)
    std::shared_ptr<Castor::ResourceTexture> GetOrLoadTexture(const std::string& filePath);
    std::shared_ptr<Castor::ResourceMesh> GetOrLoadMesh(const std::string& filePath);
    std::shared_ptr<Castor::ResourceMesh> GetOrRegisterMesh(const std::string& keyOrPath,
                                                              std::shared_ptr<Mesh> mesh,
                                                              Castor::ProceduralPrimitiveKind kind = Castor::ProceduralPrimitiveKind::None,
                                                              const std::string& libraryPath = "");
    std::shared_ptr<Castor::ResourceMesh> GetOrCreateProceduralMesh(Castor::ProceduralPrimitiveKind kind);

    // Reference counting API (loads into memory on 0 -> 1, unloads on 1 -> 0)
    std::shared_ptr<Castor::Resource> AcquireResource(Castor::UID uid);
    std::shared_ptr<Castor::ResourceMesh> AcquireMesh(Castor::UID uid);
    std::shared_ptr<Castor::ResourceTexture> AcquireTexture(Castor::UID uid);
    void ReleaseResource(Castor::UID uid);

    // Maintenance
    void UnloadUnusedResources();
    bool RemoveResource(Castor::UID uid);

    // Inspection / Editor viewer
    const std::unordered_map<Castor::UID, std::shared_ptr<Castor::Resource>>& GetAllResources() const { return resources; }
    size_t GetTotalResourceCount() const { return resources.size(); }
    size_t GetLoadedResourceCount() const;
    uint32_t GetTotalReferenceCount() const;

private:
    std::unordered_map<Castor::UID, std::shared_ptr<Castor::Resource>> resources;
    std::unordered_map<std::string, Castor::UID> pathToUID;
    bool isCleanedUp = false;
};
