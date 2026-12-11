#pragma once

#include "Core/Module.h"
#include "Resources/UUID.h"
#include "Resources/Resource.h"
#include "Resources/ResourceMesh.h"
#include "Resources/ResourceTexture.h"
#include "Resources/AssetMeta.h"
#include <memory>
#include <string>
#include <unordered_map>

class Mesh;

struct AssetSyncReport {
    size_t scannedFiles = 0;
    size_t newMetasCreated = 0;
    size_t compiledAssets = 0;
    size_t upToDateAssets = 0;
    size_t failedAssets = 0;
};

class ModuleResources : public Module {
public:
    ModuleResources();
    ~ModuleResources() override;

    bool Init() override;
    bool CleanUp() override;

    // Normalize asset/key path for consistent deduplication
    static std::string NormalizePath(const std::string& path);

    // Root directories configuration
    void SetRootDirectories(const std::string& assetsDir, const std::string& libraryDir);
    const std::string& GetAssetsDirectory() const { return assetsRoot; }
    const std::string& GetLibraryDirectory() const { return libraryRoot; }

    // .meta & /Library synchronization pipeline
    AssetSyncReport SyncAssets();
    AssetSyncReport RegenerateLibrary();
    bool ImportAsset(const std::string& assetPath, bool forceRecompile = false);
    bool ReimportAsset(const std::string& assetPath);

    // .meta accessors
    const Castor::AssetMeta* FindAssetMeta(const std::string& assetPath) const;
    Castor::AssetMeta* FindAssetMetaMutable(const std::string& assetPath);
    const std::unordered_map<std::string, Castor::AssetMeta>& GetAllAssetMetas() const { return assetMetas; }
    bool UpdateAssetMeta(const Castor::AssetMeta& updatedMeta, bool reimport = true);

    // Lookup by path, library path, or UID
    Castor::UID FindUIDByPath(const std::string& path) const;
    Castor::UID FindUIDByLibraryPath(const std::string& libraryPath) const;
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
    bool DeleteAssetAndLibrary(const std::string& assetPath);

    // Inspection / Editor viewer
    const std::unordered_map<Castor::UID, std::shared_ptr<Castor::Resource>>& GetAllResources() const { return resources; }
    size_t GetTotalResourceCount() const { return resources.size(); }
    size_t GetLoadedResourceCount() const;
    uint32_t GetTotalReferenceCount() const;
    const AssetSyncReport& GetLastSyncReport() const { return lastSyncReport; }

private:
    bool NeedsCompilation(const Castor::AssetMeta& meta, const std::string& assetPath) const;
    bool CompileAsset(Castor::AssetMeta& meta);
    void RegisterMetaResources(const Castor::AssetMeta& meta);
    std::string ResolveModelDiffuseTextureCtex(const std::string& modelAssetPath) const;

private:
    std::string assetsRoot = "Assets";
    std::string libraryRoot = "Library";
    AssetSyncReport lastSyncReport;

    std::unordered_map<Castor::UID, std::shared_ptr<Castor::Resource>> resources;
    std::unordered_map<std::string, Castor::UID> pathToUID;
    std::unordered_map<std::string, Castor::UID> libraryToUID;
    std::unordered_map<std::string, Castor::AssetMeta> assetMetas;
    bool isCleanedUp = false;
};
